#include <Rendering/GeometryManager.hpp>
#include <Rendering/RhiThread.hpp>
#include <Core/Log.hpp>

namespace Ti::Rendering
{
    GeometryManager::GeometryManager(RhiThread& rhiThread)
        : m_rhiThread(rhiThread)
        , m_vertexBufferAllocator(m_rhiThread)
        , m_indexBufferAllocator(m_rhiThread)
    {

        {
            std::scoped_lock _(rhiThread.lock());

            rhiThread.pushRhiCommand(
                [this](RhiThread& rhiThread)
                {
                    if (!m_vertexBufferAllocator.getRhiBuffer()
                             .setName("GeometryManager VertexBuffer")
                             .setSize(MaxVertexAllocSize)
                             .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::Raw) // for read compute / mesh
                             .build())
                    {
                        TI_LOG_ERROR(Rendering, "Failed to build {}", m_vertexBufferAllocator.getRhiBuffer().getName());
                    }

                    if (!m_indexBufferAllocator.getRhiBuffer()
                             .setName("GeometryManager IndexBuffer")
                             .setSize(MaxIndexAllocSize)
                             .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::Raw) // for read compute / mesh
                             .build())
                    {
                        TI_LOG_ERROR(Rendering, "Failed to build {}", m_indexBufferAllocator.getRhiBuffer().getName());
                    }
                });
        }
    }

    std::optional<GeometryPage> GeometryManager::allocPage(std::span<const std::byte> verticies,
                                                           std::span<const std::byte> indicies)
    {
        if (verticies.empty() || indicies.empty())
            return std::nullopt;

        // may introduces can alloc function instead of alloc and free ?
        const std::optional pageVertex =
            m_vertexBufferAllocator.allocPage(static_cast<uint64_t>(verticies.size_bytes()));
        const std::optional pageIndex = m_indexBufferAllocator.allocPage(static_cast<uint64_t>(indicies.size_bytes()));

        if (!pageVertex || !pageIndex)
        {
            if (pageVertex)
                m_vertexBufferAllocator.freePage(0, *pageVertex);

            if (pageIndex)
                m_indexBufferAllocator.freePage(0, *pageVertex);

            return std::nullopt;
        }

        return GeometryPage{.vertexPage = *pageVertex, .indexPage = *pageIndex};
    }

    void GeometryManager::freePages(RhiThread& rhiThread, const GeometryPage& geometryPage) noexcept
    {
        const uint64_t recorded = rhiThread.getDevice().getRecordedFrameValue();

        m_vertexBufferAllocator.freePage(recorded, geometryPage.vertexPage);
        m_indexBufferAllocator.freePage(recorded, geometryPage.indexPage);
    }

    void GeometryManager::collect(RhiThread& rhiThread)
    {
        m_vertexBufferAllocator.collectGarbage(rhiThread);
        m_indexBufferAllocator.collectGarbage(rhiThread);
    }

}
