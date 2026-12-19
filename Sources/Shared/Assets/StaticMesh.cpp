#include <Assets/StaticMesh.hpp>

#include <utility>
#include <Rendering/Mesh.hpp>

namespace Ti::Assets
{
    StaticMesh::StaticMesh(Rendering::RhiThread& rhiThread, Rendering::GeometryManager& geometryManager,
                           std::string name, std::vector<Rendering::StaticMesh::Vertex> vertices,
                           std::vector<uint32_t> indices, std::vector<Assets::MeshSection> sections,
                           std::vector<MeshNode> meshNodes,
                           std::vector<Assets::AssetWeakRef<Assets::Material>> materials)
        : Asset(std::move(name))
        , m_materials(std::move(materials))
        , m_sections(std::move(sections))
        , m_meshNodes(std::move(meshNodes))
    {
        if (m_cpuAccesible)
        {
            m_vertices = vertices;
            m_indices = indices;
        }

        std::vector<Rendering::MeshSection> renderMeshSection;
        renderMeshSection.reserve(m_sections.size());

        for (const auto& assetMeshSection : m_sections)
        {
            Rendering::MeshSection& meshSection = renderMeshSection.emplace_back(Rendering::MeshSection{
                .firstIndex = assetMeshSection.firstIndex,
                .indexCount = assetMeshSection.indexCount,
                .vertexOffset = assetMeshSection.vertexOffset,
                .padding = 0u,
                .boundsMin = {},
                .boundsMax = {},
            });

            std::memcpy(meshSection.boundsMin.data(), reinterpret_cast<const float*>(&assetMeshSection.aabb.min),
                        sizeof(meshSection.boundsMin));

            std::memcpy(meshSection.boundsMax.data(), reinterpret_cast<const float*>(&assetMeshSection.aabb.max),
                        sizeof(meshSection.boundsMax));
        }

        std::vector<Rendering::MeshNode> renderMeshNodes;
        renderMeshNodes.reserve(m_meshNodes.size());
        for (const auto& meshNode : m_meshNodes)
        {
            auto& meshNodeRender = renderMeshNodes.emplace_back();
            static_assert(sizeof(meshNodeRender.modelMatrixL) == sizeof(meshNode.modelMatrixL));
            std::memcpy(meshNodeRender.modelMatrixL.data(), meshNode.modelMatrixL.data(),
                        sizeof(meshNodeRender.modelMatrixL));
            meshNodeRender.materialIndex = meshNode.materialIndex;
            meshNodeRender.meshSectionIndex = meshNode.meshSectionIndex;
        }

        m_staticMesh.reset(new Rendering::StaticMesh(rhiThread, geometryManager, getName(), std::move(vertices),
                                                     std::move(indices), std::move(renderMeshSection),
                                                     std::move(renderMeshNodes)));
    }

} // namespace Ti::Assets
