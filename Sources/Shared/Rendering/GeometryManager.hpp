#ifndef TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
#define TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H

#include <vector>
#include <memory>
#include <Core/StrongId.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class RhiThread;

    struct GeometryIdTag;
    using GeometryId = Core::StrongId<uint64_t, GeometryIdTag>;

    class GeometryManager
    {
    public:
        GeometryManager() = default;
        GeometryManager(RhiThread& RhiThread);
        ~GeometryManager() = default;

        GeometryId appendGeometry();

    private:
        RhiThread& m_rhiThread;

        TiRHI::Buffer m_vertexBuffer;

        TiRHI::Buffer m_indexBuffer;
    };

    
} // Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H