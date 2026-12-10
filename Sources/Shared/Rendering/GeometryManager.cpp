#include <Rendering/GeometryManager.hpp>
#include <Rendering/RhiThread.hpp>


namespace Ti::Rendering	
{
    GeometryManager::GeometryManager(RhiThread& RhiThread)
        : m_rhiThread(m_rhiThread)
        , m_vertexBuffer(m_rhiThread.getDevice())
        , m_indexBuffer(m_rhiThread.getDevice())
    {

    }

}