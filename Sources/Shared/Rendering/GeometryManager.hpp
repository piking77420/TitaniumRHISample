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
        BufferPage vertexPage{};
        BufferPage indexPage{};
        BufferPage meshSectionPage{};
        BufferPage meshNodesPage{};

        bool isValid() const noexcept
        {
            return vertexPage.isValid() && indexPage.isValid() && meshSectionPage.isValid() && meshNodesPage.isValid();
        }

        bool isInvalidValid() const noexcept
        {
            return !isValid();
        }

        operator bool() const noexcept
        {
            return isValid();
        }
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
        GeometryManager() = default;
        GeometryManager(RhiThread& RhiThread);
        ~GeometryManager() = default;

        std::optional<GeometryPage> allocPage(std::span<const std::byte> verticies, std::span<const std::byte> indicies,
                                              std::span<const std::byte> meshSection,
                                              std::span<const std::byte> meshNodes);

        void freePages(RhiThread& rhiThread, const GeometryPage& geometryPage) noexcept;

        void collect(RhiThread& rhiThread);

        TiRHI::Buffer& getVertexBuffer()
        {
            return m_vertexBufferAllocator.getRhiBuffer();
        }

        TiRHI::Buffer& getIndexBuffer()
        {
            return m_indexBufferAllocator.getRhiBuffer();
        }

        TiRHI::Buffer& getMeshSectionBuffer()
        {
            return m_meshSectionAllocator.getRhiBuffer();
        }

        TiRHI::Buffer& getMeshNodeBuffer()
        {
            return m_meshNodeAllocator.getRhiBuffer();
        }

        TiRHI::Buffer& getIndirectBufferBuffer()
        {
            return m_indirectBufferAllocator.getRhiBuffer();
        }

        TiRHI::DescriptorSet& getMeshSet()
        {
            return m_meshSet;
        }

    private:
        Rendering::BufferPageAllocator m_vertexBufferAllocator;

        Rendering::BufferPageAllocator m_indexBufferAllocator;

        Rendering::BufferPageAllocator m_meshSectionAllocator;

        Rendering::BufferPageAllocator m_meshNodeAllocator;

        Rendering::BufferPageAllocator m_indirectBufferAllocator;

        // Combine m_meshSectionAllocator and m_meshNodeAllocator
        TiRHI::DescriptorSet m_meshSet;

        static constexpr uint64_t MaxVertexAllocSize = uint64_t{1} << 30; // 1 Gio;

        static constexpr uint64_t MaxIndexAllocSize = uint64_t{1} << 29; // 512 Mio;

        static constexpr uint64_t MaxMeshSectionAllocSize = uint64_t{1} << 23; // 8 MiB
        static constexpr uint64_t MaxMeshNodeAllocSize = uint64_t{1} << 24;    // 16 MiB
        static constexpr uint64_t MaxIndirectAllocSize = uint64_t{1} << 23;    // 8 MiB
    };

} // Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_GEOMETRY_MANAGER_H
