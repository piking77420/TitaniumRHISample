#ifndef TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
#define TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H

#include <cstdint>
#include <memory>
#include <vector>
#include <span>
#include <Core/StrongId.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class RhiThread;

    struct GeometryIdTag;
    using GeometryId = Core::StrongId<uint64_t, GeometryIdTag>;

    struct Range
    {
        uint64_t byteOffset;
        uint64_t byteSize;
    };

    struct GeometryPage
    {
        GeometryId geometryId;
        Range vertexRange;
        Range indexRange;
        // Range meshletRange
    };

    struct GeometryPageSlot
    {
        GeometryPage page;
        uint32_t generation = 0;
        bool allocated = false;
    };

    /*
     * Allocator of geometry
     *
     *
     * TODO handle buffer dynamic resize for descriptor set or let the user do it
     * TODO make google test
     */
    class GeometryManager
    {
    public:
        struct GeometryManagerCreateInfo
        {
            uint32_t vertexStride{0};
            uint32_t indexStride{0};
            // meshlet stride
        };

        GeometryManager() = default;
        GeometryManager(RhiThread& RhiThread, const GeometryManagerCreateInfo& geometryManagerCreateInfo);
        ~GeometryManager() = default;

        GeometryId allocPage(std::span<const std::byte> verticies, std::span<const std::byte> indicies);

        GeometryId isValid() const noexcept;

        TiRHI::Buffer& getVertexBuffer()
        {
            return m_vertexBuffer;
        }

        TiRHI::Buffer& getIndexBuffer()
        {
            return m_indexBuffer;
        }

    private:
        RhiThread& m_rhiThread;

        GeometryManagerCreateInfo m_geometryManagerCreateInfo;

        TiRHI::Buffer m_vertexBuffer;

        TiRHI::Buffer m_indexBuffer;

        std::vector<GeometryPageSlot> m_pages;

        std::vector<uint32_t> m_freePages;

        std::vector<Range> m_freeVertexRanges;

        std::vector<Range> m_freeIndexRanges;

        uint64_t m_allocatedVertexBytes = 0;

        uint64_t m_allocatedIndexBytes = 0;

        static constexpr uint64_t MaxVertexCount = uint64_t{1} << 20;

        static constexpr uint64_t MaxIndexCount = uint64_t{1} << 20;
    };

} // Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
