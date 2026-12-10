#ifndef TITANIUM_SAMPLE_ASSETS_MESH_SECTION_H
#define TITANIUM_SAMPLE_ASSETS_MESH_SECTION_H

#include <array>
#include <cstdint>
#include <Matrix4x4.hpp>

namespace Ti::Assets
{
    struct MeshSection
    {
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        int32_t vertexOffset = 0;
        std::array<float, 3> boundsMin{};
        std::array<float, 3> boundsMax{};
    };

    struct MeshNode // may encodes it
    {
        MathLib::Matrix4x4f modelMatrixL;
        uint32_t materialIndex;
        uint32_t meshSectionIndex;
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_ASSETS_MESH_SECTION_H
