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
                           std::vector<uint32_t> indicies, std::vector<MeshSection> meshSection,
                           std::vector<uint32_t> meshDrawCommand)
        : GpuResource(rhiThread)
        , m_meshSection(std::move(meshSection))
        , m_drawCommand(std::move(meshDrawCommand))
    {
        if (verticies.empty() || indicies.empty() || indicies.size() > std::numeric_limits<uint32_t>::max())
        {
            TI_LOG_ERROR(Rendering, "Empty Static Mesh");
            return;
        }

        for (const uint32_t index : indicies)
        {
            if (index >= verticies.size())
            {
                TI_LOG_ERROR(Rendering, "Static mesh '{}' contains an out-of-range index", staticMeshName);
                return;
            }
        }

        for (const uint32_t sectionIndex : m_drawCommand)
        {
            if (sectionIndex >= m_meshSection.size())
            {
                TI_LOG_ERROR(Rendering, "Static mesh '{}' contains an out-of-range draw command", staticMeshName);
                return;
            }
        }

        m_indexCount = static_cast<uint32_t>(indicies.size());
        m_indexType = TiRHI::IndexType::UInt32;

        std::scoped_lock _(rhiThread.lock());

        // may delete this class in order to copy shared in place of this
        rhiThread.pushRhiCommand(
            [this, name = std::string(staticMeshName), indexCount = indicies.size(),
             vertexBufferSize = std::span(verticies).size_bytes(),
             indexBufferSize = std::span(indicies).size_bytes(),
             meshSectionBufferSize = std::span(m_meshSection).size_bytes(),
             drawBufferIndirectCount = m_drawCommand.size()](RhiThread& rhiThread)
            {
                m_staticMeshResource.emplace(rhiThread.getDevice(), static_cast<uint32_t>(indexCount),
                                             TiRHI::IndexType::UInt32);

                if (!m_staticMeshResource->vertexBuffer.setName(name + " VertexBuffer")
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::CopyDestination)
                         .setSize(vertexBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build vertex buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->indexBuffer.setName(name + " IndexBuffer")
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::CopyDestination)
                         .setSize(indexBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build index buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->meshSectionSSBOBuffer.setName(name + " IndexBuffer")
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                         .setSize(meshSectionBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build mesh section SSBO buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->indirectBuffer.setName(name + " IndirectBuffer Cpu")
                         .setSize(drawBufferIndirectCount * sizeof(TiRHI::DrawIndexedIndirectCommand))
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::CopyDestination | TiRHI::BufferUsage::Indirect)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build {}", m_staticMeshResource->indirectBuffer.getName());
                }
            });

        rhiThread.pushOnRecordCommand(
            [this, vertices = std::move(verticies), indices = std::move(indicies), meshSections = m_meshSection,
             /*we copy it */ drawCommand = m_drawCommand](TiRHI::Device& device, TiRHI::CommandList& cmd) mutable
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

                // Draw indirect
                {
                    std::vector<TiRHI::DrawIndexedIndirectCommand> drawIndirects;
                    drawIndirects.reserve(drawCommand.size());

                    for (const uint32_t sectionIndex : drawCommand)
                    {
                        const MeshSection& meshSection = meshSections[sectionIndex];
                        TiRHI::DrawIndexedIndirectCommand& drawIndirect = drawIndirects.emplace_back();
                        drawIndirect = TiRHI::DrawIndexedIndirectCommand{
                            .indexCount = meshSection.indexCount,
                            .instanceCount = 1,
                            .firstIndex = meshSection.firstIndex,
                            .vertexOffset = meshSection.vertexOffset,
                            .firstInstance = 0,
                        };
                    }

                    cmd.transitionResource(m_staticMeshResource->indirectBuffer, TiRHI::ResourceState::CopyDestination);
                    cmd.uploadBuffer(m_staticMeshResource->indirectBuffer, 0, std::as_bytes(std::span(drawIndirects)));
                    cmd.transitionResource(m_staticMeshResource->indirectBuffer,
                                           TiRHI::ResourceState::IndirectArgument);
                }

            });
    }

    bool StaticMesh::isValid() const
    {
        return m_staticMeshResource.has_value() && m_meshSection.size() > 0 && m_drawCommand.size() > 0 && m_indexCount != 0;
    }

} // namespace Ti::Rendering
