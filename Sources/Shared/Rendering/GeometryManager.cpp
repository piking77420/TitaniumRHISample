#include <Rendering/GeometryManager.hpp>
#include <Rendering/RhiThread.hpp>
#include <Core/Log.hpp>

namespace Ti::Rendering
{
    GeometryManager::GeometryManager(RhiThread& rhiThread)
        : m_vertexBufferAllocator(rhiThread, MaxVertexAllocSize)
        , m_indexBufferAllocator(rhiThread, MaxIndexAllocSize)
        , m_meshSectionAllocator(rhiThread, MaxMeshSectionAllocSize)
        , m_meshNodeAllocator(rhiThread, MaxMeshNodeAllocSize)
        , m_indirectBufferAllocator(rhiThread, MaxIndirectAllocSize)
        , m_meshSet(rhiThread.getDevice())
    {
        std::scoped_lock _(rhiThread.lock());
        rhiThread.pushRhiCommand(
            [this](RhiThread&)
            {
                using Usage = TiRHI::BufferUsage;
                const auto buildBuffer = [](BufferPageAllocator& allocator, const char* name, Usage usage)
                {
                    allocator.getRhiBuffer()
                        .setName(name)
                        .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                        .setUsage(usage | Usage::CopyDestination);

                    if (!allocator.build())
                        TI_LOG_ERROR(Rendering, "Failed to build {}", name);
                };

                buildBuffer(m_vertexBufferAllocator, "GeometryManager VertexBuffer", Usage::Vertex | Usage::Raw);
                buildBuffer(m_indexBufferAllocator, "GeometryManager IndexBuffer", Usage::Index | Usage::Raw);
                buildBuffer(m_meshSectionAllocator, "GeometryManager MeshSections", Usage::Structured);
                buildBuffer(m_meshNodeAllocator, "GeometryManager MeshNodes", Usage::Structured);
                buildBuffer(m_indirectBufferAllocator, "GeometryManager IndirectBuffer", Usage::Indirect);

                using ReadOnlyBuffer = TiRHI::DescriptorSet::ReadOnlyBuffer;

                if (!m_meshSet.setName("GeometryManager MeshSet")
                         .setType(TiRHI::DescriptorSetType::Traditional)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 0)
                         .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 1)
                         .build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build {}", m_meshSet.getName());
                }
                else
                {
                    m_meshSet.write<ReadOnlyBuffer>(0, {&m_meshSectionAllocator.getRhiBuffer()})
                        .write<ReadOnlyBuffer>(1, {&m_meshNodeAllocator.getRhiBuffer()});
                }
            });
    }

    std::optional<GeometryPage> GeometryManager::allocPage(std::span<const std::byte> verticies,
                                                           std::span<const std::byte> indicies,
                                                           std::span<const std::byte> meshSection,
                                                           std::span<const std::byte> meshNodes)
    {
        if (verticies.empty() || indicies.empty() || meshSection.empty() || meshNodes.empty())
            return std::nullopt;

        // TODO REFACTOR

        // may introduces can alloc function instead of alloc and free ?
        const std::optional pageVertex =
            m_vertexBufferAllocator.allocPage(static_cast<uint64_t>(verticies.size_bytes()));
        const std::optional pageIndex = m_indexBufferAllocator.allocPage(static_cast<uint64_t>(indicies.size_bytes()));

        const std::optional pageSection =
            m_meshSectionAllocator.allocPage(static_cast<uint64_t>(meshSection.size_bytes()));

        const std::optional pageNodes = m_meshNodeAllocator.allocPage(static_cast<uint64_t>(meshNodes.size_bytes()));

        if (!pageVertex || !pageIndex || !pageSection || !pageNodes)
        {
            if (pageVertex)
                m_vertexBufferAllocator.freePage(0, *pageVertex);

            if (pageIndex)
                m_indexBufferAllocator.freePage(0, *pageIndex);

            if (pageSection)
                m_meshSectionAllocator.freePage(0, *pageSection);

            if (pageNodes)
                m_meshNodeAllocator.freePage(0, *pageNodes);

            return std::nullopt;
        }

        return GeometryPage{.vertexPage = *pageVertex,
                            .indexPage = *pageIndex,
                            .meshSectionPage = *pageSection,
                            .meshNodesPage = *pageNodes};
    }

    void GeometryManager::freePages(RhiThread& rhiThread, const GeometryPage& geometryPage) noexcept
    {
        const uint64_t recorded = rhiThread.getDevice().getRecordedFrameValue();

        m_vertexBufferAllocator.freePage(recorded, geometryPage.vertexPage);
        m_indexBufferAllocator.freePage(recorded, geometryPage.indexPage);
        m_meshSectionAllocator.freePage(recorded, geometryPage.meshSectionPage);
        m_meshNodeAllocator.freePage(recorded, geometryPage.meshNodesPage);
    }

    void GeometryManager::collect(RhiThread& rhiThread)
    {
        m_vertexBufferAllocator.collectGarbage(rhiThread);
        m_indexBufferAllocator.collectGarbage(rhiThread);
        m_meshSectionAllocator.collectGarbage(rhiThread);
        m_meshNodeAllocator.collectGarbage(rhiThread);
        m_indirectBufferAllocator.collectGarbage(rhiThread);
    }

}
