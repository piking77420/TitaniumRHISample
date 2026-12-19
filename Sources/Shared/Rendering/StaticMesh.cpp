#include <Rendering/StaticMesh.hpp>
#include <Rendering/RhiThread.hpp>

#include <limits>
#include <span>
#include <string>
#include <utility>
#include <Core/Log.hpp>

namespace Ti::Rendering
{
    StaticMesh::~StaticMesh()
    {
        if (m_geometryPages.isValid())
        {
            m_geometryManager.freePages(getRhiThread(), m_geometryPages);
            m_geometryPages = {};
        }
    }

    StaticMesh::StaticMesh(RhiThread& rhiThread, GeometryManager& geometryManager, std::string_view staticMeshName,
                           std::vector<Vertex> verticies, std::vector<uint32_t> indicies,
                           std::vector<MeshSection> meshSection, std::vector<Rendering::MeshNode> meshNode)
        : GpuResource(rhiThread)
        , m_geometryManager(geometryManager)
        , m_meshSection(std::move(meshSection))
        , m_meshNodes(std::move(meshNode))
        , m_meshSet(rhiThread.getDevice())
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

        for (const auto& sectionIndex : m_meshNodes)
        {
            if (sectionIndex.meshSectionIndex >= m_meshSection.size())
            {
                TI_LOG_ERROR(Rendering, "Static mesh '{}' contains an out-of-range draw command", staticMeshName);
                return;
            }
        }

        // Serialize page allocation with other async mesh loads and frame collection.
        std::scoped_lock _(rhiThread.lock());
        const std::optional page =
            geometryManager.allocPage(std::as_bytes(std::span(verticies)), std::as_bytes(std::span(indicies)),
                                      std::as_bytes(std::span(m_meshSection)), std::as_bytes(std::span(m_meshNodes)));

        if (!page)
        {
            TI_LOG_ERROR(Rendering, "Static mesh '{}' Failed to alloc geometry page", staticMeshName);
            return;
        }
        m_geometryPages = *page;
        m_indexCount = static_cast<uint32_t>(indicies.size());
        m_indexType = TiRHI::IndexType::UInt32;

        rhiThread.pushRhiCommand(
            [this, stringName = std::string(staticMeshName)](RhiThread& thread)
            {
                using ReadOnlyBuffer = TiRHI::DescriptorSet::ReadOnlyBuffer;

                if (!m_meshSet.setName(std::format("{} MeshSet", stringName))
                         .setType(TiRHI::DescriptorSetType::Traditional)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 0)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 1)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build {}", m_meshSet.getName());
                }
                else
                {
                    const TiRHI::BufferRange rangeSection{.offset = m_geometryPages.meshSectionPage.offset,
                                                          .range = m_geometryPages.meshSectionPage.size};
                    const TiRHI::BufferRange rangeNode{.offset = m_geometryPages.meshNodesPage.offset,
                                                       .range = m_geometryPages.meshNodesPage.size};
                    m_meshSet
                        .write<ReadOnlyBuffer>(
                            0, ReadOnlyBuffer::ValueType{{&m_geometryManager.getMeshSectionBuffer(), rangeSection}})
                        .write<ReadOnlyBuffer>(
                            1, ReadOnlyBuffer::ValueType{{&m_geometryManager.getMeshNodeBuffer(), rangeNode}});
                }
            });

        rhiThread.pushOnRecordCommand(
            [this, vertices = std::move(verticies), indices = std::move(indicies), meshSections = m_meshSection,
             /*we copy it */ meshNodes = m_meshNodes](TiRHI::Device& device, TiRHI::CommandList& cmd) mutable
            {
                // TODO HAD PROFILER SCOPE
                const std::span vertexData = std::as_bytes(std::span(vertices));
                const std::span indexData = std::as_bytes(std::span(indices));
                // Both descriptor ranges start at this mesh's pages, so indices stay local.
                const std::span meshSectionData = std::as_bytes(std::span(meshSections));
                const std::span meshNodesData = std::as_bytes(std::span(meshNodes));

                TiRHI::Buffer& vertexBuffer = m_geometryManager.getVertexBuffer();
                TiRHI::Buffer& indexBuffer = m_geometryManager.getIndexBuffer();
                TiRHI::Buffer& meshSectionBuffer = m_geometryManager.getMeshSectionBuffer();
                TiRHI::Buffer& meshNodeBuffer = m_geometryManager.getMeshNodeBuffer();

                // TODO BATCH BARRIER
                cmd.transitionResource(vertexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(vertexBuffer, m_geometryPages.vertexPage.offset, vertexData);
                cmd.transitionResource(vertexBuffer, TiRHI::ResourceState::VertexBuffer);

                cmd.transitionResource(indexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(indexBuffer, m_geometryPages.indexPage.offset, indexData);
                cmd.transitionResource(indexBuffer, TiRHI::ResourceState::IndexBuffer);

                cmd.transitionResource(meshSectionBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(meshSectionBuffer, m_geometryPages.meshSectionPage.offset, meshSectionData);
                cmd.transitionResource(meshSectionBuffer, TiRHI::ResourceState::ShaderResource);

                cmd.transitionResource(meshNodeBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(meshNodeBuffer, m_geometryPages.meshNodesPage.offset, meshNodesData);
                cmd.transitionResource(meshNodeBuffer, TiRHI::ResourceState::ShaderResource);
            });
    }

    bool StaticMesh::isValid() const
    {
        return m_geometryPages.isValid() && m_meshSection.size() > 0 && m_meshNodes.size() > 0 && m_indexCount != 0;
    }

} // namespace Ti::Rendering
