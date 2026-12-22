#ifndef TITANIUM_SAMPLE_RENDERING_MESH_SECTION_H
#define TITANIUM_SAMPLE_RENDERING_MESH_SECTION_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace Ti::Rendering
{
    // Keep both float4 bounds aligned with MeshSection in mesh.hlsl.
    struct alignas(16) MeshSection
    {
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        int32_t vertexOffset = 0;
        uint32_t padding = 0;
        std::array<float, 4> boundsMin{};
        std::array<float, 4> boundsMax{};
    };

    struct alignas(16) MeshNode
    {
        std::array<float, 16> modelMatrixL;
        uint32_t materialIndex;
        uint32_t meshSectionIndex;
        uint32_t padding[2] = {};
    };

    static_assert(offsetof(MeshSection, boundsMin) == 16);
    static_assert(offsetof(MeshSection, boundsMax) == 32);
    static_assert(sizeof(MeshSection) == 48);
    static_assert(sizeof(MeshNode) == 80);

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_MESH_SECTION_H
