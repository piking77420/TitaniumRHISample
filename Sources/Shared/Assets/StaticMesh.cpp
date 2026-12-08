#include <Assets/StaticMesh.hpp>

#include <utility>
#include <Rendering/Mesh.hpp>

namespace Ti::Assets
{
    StaticMesh::StaticMesh(Rendering::RhiThread& rhiThread, std::string name,
                           std::vector<Rendering::StaticMesh::Vertex> vertices, std::vector<uint32_t> indices,
                           std::vector<Assets::MeshSection> sections,
                           std::vector<uint32_t> drawCommand,
                           std::vector<Assets::AssetWeakRef<Assets::Material>> materials)
        : Asset(std::move(name))
        , m_materials(std::move(materials))
    {
        if (m_cpuAccesible)
        {
            m_vertices = vertices;
            m_indices = indices;
            m_sections = sections;
        }
        
        std::vector<Rendering::MeshSection> renderMeshSection;
        renderMeshSection.reserve(sections.size());

        for (const auto& assetMeshSection : sections)
        {
            auto& meshSect = renderMeshSection.emplace_back();
            meshSect.firstIndex = assetMeshSection.firstIndex;
            meshSect.indexCount = assetMeshSection.indexCount;
            meshSect.vertexOffset = assetMeshSection.vertexOffset;
            meshSect.materialIndex = assetMeshSection.materialIndex;
        }

        m_staticMesh.reset(new Rendering::StaticMesh(rhiThread, getName(), std::move(vertices), std::move(indices),
                                                     std::move(renderMeshSection), std::move(drawCommand)));
    }

} // namespace Ti::Assets
