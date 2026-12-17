#ifndef TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
#define TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H

#include <cstdint>
#include <memory>
#include <vector>
#include <span>
#include <Core/StrongId.hpp>
#include <Rendering/BufferPageAllocator.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class RhiThread;

    struct GeometryPage
    {
        BufferPage vertexPage;
        BufferPage indexPage;
    };

    /*
     * Allocator of geometry
     *
     *
     * TODO handle buffer dynamic resize for descriptor set or let the user do it(since for meshlet vertex buffer need
     * to be access from descritpor set)
     * TODO make google test
     * TODO FOR NOW IT DONT HANDLE RELEASE SINC YOU NEED TO WAIT THAT THE GPU FINISH TO USE AN ALLOCATED PAGE
     * so in a future update the GeometryManager will be aware of completion value of an device (will be expose)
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
        GeometryManager(RhiThread& RhiThread);
        ~GeometryManager() = default;

        std::optional<GeometryPage> allocPage(std::span<const std::byte> verticies,
                                              std::span<const std::byte> indicies);

        void freePages(RhiThread& rhiThread, const GeometryPage& geometryPage) noexcept;

        TiRHI::Buffer& getVertexBuffer()
        {
            return m_vertexBufferAllocator.getRhiBuffer();
        }

        TiRHI::Buffer& getIndexBuffer()
        {
            return m_indexBufferAllocator.getRhiBuffer();
        }

    private:
        RhiThread& m_rhiThread;

        Rendering::BufferPageAllocator m_vertexBufferAllocator;

        Rendering::BufferPageAllocator m_indexBufferAllocator;

        static constexpr uint64_t MaxVertexAllocSize = uint64_t{1} << 20;

        static constexpr uint64_t MaxIndexAllocSize = uint64_t{1} << 20;
    };

} // Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
