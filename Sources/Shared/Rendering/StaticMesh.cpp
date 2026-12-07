#include <Rendering/StaticMesh.hpp>
#include <Rendering/RhiThread.hpp>

#include <limits>
#include <span>
#include <string>
#include <utility>
#include <Core/Log.hpp>

namespace Ti::Rendering
{
    StaticMesh::StaticMesh(RhiThread& rhiThread, std::string_view staticMeshName, std::vector<Vertex> verticies,
                           std::vector<uint32_t> indices, std::vector<Assets::MeshSection> meshSection)
        : GpuResource(rhiThread)

    {
        if (verticies.empty() || indices.empty() || indices.size() > std::numeric_limits<uint32_t>::max())
        {
            TI_LOG_ERROR(Rendering, "Empty Static Mesh");
            return;
        }

        for (const uint32_t index : indices)
        {
            if (index >= verticies.size())
            {
                TI_LOG_ERROR(Rendering, "Static mesh '{}' contains an out-of-range index", staticMeshName);
                return;
            }
        }

        std::scoped_lock _(rhiThread.lock());

        // may delete this class in order to copy shared in place of this
        rhiThread.pushRhiCommand(
            [this, name = std::string(staticMeshName), indexCount = indices.size(),
             vertexBufferSize = std::span(verticies).size_bytes(), indexBufferSize = std::span(indices).size_bytes(),
             meshSectionBufferSize = std::span(meshSection).size_bytes()](RhiThread& rhiThread)
            {
                m_staticMeshResource.emplace(rhiThread.getDevice(), static_cast<uint32_t>(indexCount),
                                             TiRHI::IndexType::UInt32);

                if (!m_staticMeshResource->vertexBuffer.setName(name + " VertexBuffer")
                         .setMemoryType(TiRHI::BufferMemoryType::Default)
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::CopyDestination)
                         .setSize(vertexBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build vertex buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->indexBuffer.setName(name + " IndexBuffer")
                         .setMemoryType(TiRHI::BufferMemoryType::Default)
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::CopyDestination)
                         .setSize(indexBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build index buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->meshSectionSSBOBuffer.setName(name + " IndexBuffer")
                         .setMemoryType(TiRHI::BufferMemoryType::Default)
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                         .setSize(meshSectionBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build mesh section SSBO buffer for static mesh '{}'", name);
                }
            });

        rhiThread.pushOnRecordCommand(
            [this, vertices = std::move(verticies), indices = std::move(indices),
             meshSections = std::move(meshSection)](TiRHI::Device& device, TiRHI::CommandList& cmd) mutable
            {
                // TODO HAD PROFILER SCOPE
                const std::span vertexData = std::as_bytes(std::span(vertices));
                const std::span indexData = std::as_bytes(std::span(indices));
                const std::span meshSectioData = std::as_bytes(std::span(meshSections));

                // TODO BATCH BARRIER
                cmd.transitionResource(m_staticMeshResource->vertexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->vertexBuffer, 0, vertexData);
                cmd.transitionResource(m_staticMeshResource->vertexBuffer, TiRHI::ResourceState::VertexBuffer);

                cmd.transitionResource(m_staticMeshResource->indexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->indexBuffer, 0, indexData);
                cmd.transitionResource(m_staticMeshResource->indexBuffer, TiRHI::ResourceState::IndexBuffer);

                cmd.transitionResource(m_staticMeshResource->meshSectionSSBOBuffer,
                                       TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->meshSectionSSBOBuffer, 0, meshSectioData);
                cmd.transitionResource(m_staticMeshResource->meshSectionSSBOBuffer,
                                       TiRHI::ResourceState::ShaderResource);
            });
    }

    bool StaticMesh::isValid() const
    {
        return m_staticMeshResource && m_staticMeshResource->vertexBuffer && m_staticMeshResource->indexBuffer &&
               m_staticMeshResource->indexCount > 0;
    }

} // namespace Ti::Rendering
