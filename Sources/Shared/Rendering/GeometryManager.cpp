#include <Rendering/GeometryManager.hpp>
#include <Rendering/RhiThread.hpp>
#include <Core/Log.hpp>

namespace Ti::Rendering
{
    GeometryManager::GeometryManager(RhiThread& RhiThread, const GeometryManagerCreateInfo& geometryManagerCreateInfo)
        : m_rhiThread(m_rhiThread)
        , m_geometryManagerCreateInfo(geometryManagerCreateInfo)
        , m_vertexBuffer(m_rhiThread.getDevice())
        , m_indexBuffer(m_rhiThread.getDevice())
    {
        if (m_geometryManagerCreateInfo.vertexStride == 0 || m_geometryManagerCreateInfo.indexStride == 0)
        {
            TI_LOG_FATAL(Rendering, "Invalid GeometryManager elements stride");
        }

        {
            std::scoped_lock _(RhiThread.lock());

            if (!m_vertexBuffer.setName("GeometryManager VertexBuffer")
                     .setSize(m_geometryManagerCreateInfo.vertexStride * MaxVertexCount)
                     .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::Raw) // for read compute / mesh
                     .build())
            {
                TI_LOG_ERROR(Rendering, "Failed to build {}", m_vertexBuffer.getName());
            }

            if (!m_indexBuffer.setName("GeometryManager VertexBuffer")
                     .setSize(m_geometryManagerCreateInfo.indexStride * MaxIndexCount)
                     .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::Raw) // for read compute / mesh
                     .build())
            {
                TI_LOG_ERROR(Rendering, "Failed to build {}", m_vertexBuffer.getName());
            }
        }
    }

    GeometryId GeometryManager::allocPage(std::span<const std::byte> verticies, std::span<const std::byte> indicies)
    {
        if ((m_allocatedVertexBytes + verticies.size()) > (MaxVertexCount * m_geometryManagerCreateInfo.vertexStride))
        {
            // Error
        }

        if ((m_allocatedIndexBytes + indicies.size()) > (MaxIndexCount * m_geometryManagerCreateInfo.indexStride))
        {
            // Error
        }
    }

}
