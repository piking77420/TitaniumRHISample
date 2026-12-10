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
                           std::vector<Rendering::MeshNode> meshNode)
        : GpuResource(rhiThread)
        , m_meshSection(std::move(meshSection))
        , m_meshNodes(std::move(meshNode))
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

        for (const auto& sectionIndex : meshNode)
        {
            if (sectionIndex.meshSectionIndex >= m_meshSection.size())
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
             vertexBufferSize = std::span(verticies).size_bytes(), indexBufferSize = std::span(indicies).size_bytes(),
             meshSectionBufferSize = std::span(m_meshSection).size_bytes(),
             meshNodesBufferSize = std::span(m_meshNodes).size_bytes(),
             drawBufferIndirectCount = m_meshNodes.size()](RhiThread& rhiThread)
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

                if (!m_staticMeshResource->meshSectionStructuredBuffer.setName(name + "Mesh Section")
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                         .setSize(meshSectionBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build mesh section buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->meshNodeStructuredBuffer.setName(name + " Mesh Nodes")
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                         .setSize(meshNodesBufferSize)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build mesh nodes buffer for static mesh '{}'", name);
                }

                if (!m_staticMeshResource->indirectBuffer.setName(name + " IndirectBuffer Cpu")
                         .setSize(drawBufferIndirectCount * sizeof(TiRHI::DrawIndexedIndirectCommand))
                         .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                         .setUsage(TiRHI::BufferUsage::CopyDestination | TiRHI::BufferUsage::Indirect)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build {}", m_staticMeshResource->indirectBuffer.getName());
                }

                using ReadOnlyBuffer = TiRHI::DescriptorSet::ReadOnlyBuffer;
                auto& meshSet = m_staticMeshResource->meshSet;
                if (!meshSet.setName(name + " set")
                         .setType(TiRHI::DescriptorSetType::Traditional)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 0)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 1)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build {}", meshSet.getName());
                }
                else
                {
                    meshSet.write<ReadOnlyBuffer>(0, {&m_staticMeshResource->meshSectionStructuredBuffer})
                        .write<ReadOnlyBuffer>(1, {&m_staticMeshResource->meshNodeStructuredBuffer});
                }
            });

        rhiThread.pushOnRecordCommand(
            [this, vertices = std::move(verticies), indices = std::move(indicies), meshSections = m_meshSection,
             /*we copy it */ meshNodes = m_meshNodes](TiRHI::Device& device, TiRHI::CommandList& cmd) mutable
            {
                // TODO HAD PROFILER SCOPE
                const std::span vertexData = std::as_bytes(std::span(vertices));
                const std::span indexData = std::as_bytes(std::span(indices));
                const std::span meshSectioData = std::as_bytes(std::span(meshSections));
                const std::span meshNodesData = std::as_bytes(std::span(meshNodes));

                // TODO BATCH BARRIER
                cmd.transitionResource(m_staticMeshResource->vertexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->vertexBuffer, 0, vertexData);
                cmd.transitionResource(m_staticMeshResource->vertexBuffer, TiRHI::ResourceState::VertexBuffer);

                cmd.transitionResource(m_staticMeshResource->indexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->indexBuffer, 0, indexData);
                cmd.transitionResource(m_staticMeshResource->indexBuffer, TiRHI::ResourceState::IndexBuffer);

                cmd.transitionResource(m_staticMeshResource->meshSectionStructuredBuffer,
                                       TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->meshSectionStructuredBuffer, 0, meshSectioData);
                cmd.transitionResource(m_staticMeshResource->meshSectionStructuredBuffer,
                                       TiRHI::ResourceState::ShaderResource);

                cmd.transitionResource(m_staticMeshResource->meshNodeStructuredBuffer,
                                       TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_staticMeshResource->meshNodeStructuredBuffer, 0, meshNodesData);
                cmd.transitionResource(m_staticMeshResource->meshNodeStructuredBuffer,
                                       TiRHI::ResourceState::ShaderResource);

                // Draw indirect
                {
                    std::vector<TiRHI::DrawIndexedIndirectCommand> drawIndirects;
                    drawIndirects.reserve(meshNodes.size());

                    for (const auto& node : meshNodes)
                    {
                        const MeshSection& meshSection = meshSections[node.meshSectionIndex];
                        TiRHI::DrawIndexedIndirectCommand& drawIndirect = drawIndirects.emplace_back();
                        drawIndirect = TiRHI::DrawIndexedIndirectCommand{
                            .indexCount = meshSection.indexCount,
                            .instanceCount = 1,
                            .firstIndex = meshSection.firstIndex,
                            .vertexOffset = static_cast<int32_t>(meshSection.vertexOffset),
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
        return m_staticMeshResource.has_value() && m_meshSection.size() > 0 && m_meshNodes.size() > 0 &&
               m_indexCount != 0;
    }

} // namespace Ti::Rendering
