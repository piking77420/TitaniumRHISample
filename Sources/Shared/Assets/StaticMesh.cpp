#include <Assets/StaticMesh.hpp>

#include <utility>
#include <Rendering/Mesh.hpp>

namespace Ti::Assets
{
    StaticMesh::StaticMesh(Rendering::RhiThread& rhiThread, std::string name,
                           std::vector<Rendering::StaticMesh::Vertex> vertices, std::vector<uint32_t> indices,
                           std::vector<Assets::MeshSection> sections, std::vector<MeshNode> meshNodes,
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
            const auto& min = assetMeshSection.boundsMin;
            const auto& max = assetMeshSection.boundsMax;
            renderMeshSection.push_back(Rendering::MeshSection{
                .firstIndex = assetMeshSection.firstIndex,
                .indexCount = assetMeshSection.indexCount,
                .vertexOffset = assetMeshSection.vertexOffset,
                .boundsMin = {min[0], min[1], min[2], 0.0f},
                .boundsMax = {max[0], max[1], max[2], 0.0f},
            });
        }

        std::vector<Rendering::MeshNode> renderMeshNodes;
        renderMeshNodes.reserve(meshNodes.size());
        for (const auto& meshNode : meshNodes)
        {
            auto& meshNodeRender = renderMeshNodes.emplace_back();
            static_assert(sizeof(meshNodeRender.modelMatrixL) == sizeof(meshNode.modelMatrixL));
            std::memcpy(meshNodeRender.modelMatrixL.data(), meshNode.modelMatrixL.data(),
                        sizeof(meshNodeRender.modelMatrixL));
            meshNodeRender.materialIndex = meshNode.materialIndex;
            meshNodeRender.meshSectionIndex = meshNode.meshSectionIndex;
        }

        m_staticMesh.reset(new Rendering::StaticMesh(rhiThread, getName(), std::move(vertices), std::move(indices),
                                                     std::move(renderMeshSection), std::move(renderMeshNodes)));
    }

} // namespace Ti::Assets
