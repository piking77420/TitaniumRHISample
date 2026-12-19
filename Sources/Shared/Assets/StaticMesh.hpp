#ifndef TITANIUM_SAMPLE_ASSETS_STATIC_MESH_H
#define TITANIUM_SAMPLE_ASSETS_STATIC_MESH_H

#include <cstdint>
#include <string>
#include <vector>

#include <Assets/Asset.hpp>
#include <Assets/Mesh.hpp>
#include <Assets/Material.hpp>
#include <Rendering/StaticMesh.hpp>

namespace Ti::Assets
{
    class StaticMesh : public Asset
    {
    public:
        StaticMesh() = delete;
        ~StaticMesh() = default;
        StaticMesh(Rendering::RhiThread& rhiThread, Rendering::GeometryManager& geometryManager, std::string name,
                   std::vector<Rendering::StaticMesh::Vertex> vertices, std::vector<uint32_t> indices,
                   std::vector<Assets::MeshSection> sections, std::vector<MeshNode> meshNodes,
                   std::vector<Assets::AssetWeakRef<Assets::Material>> materials);

        bool isCpuAccesible() const
        {
            return m_cpuAccesible;
        }

        std::shared_ptr<Rendering::StaticMesh> getStaticMesh() const
        {
            return m_staticMesh;
        }

        const std::vector<Assets::MeshSection>& getSections() const noexcept
        {
            return m_sections;
        }

        std::span<const Assets::MeshNode> getNodes() const noexcept
        {
            return m_meshNodes;
        }

        std::span<const Assets::AssetWeakRef<Assets::Material>> getMaterials() const
        {
            return m_materials;
        }

    private:
        std::vector<Rendering::StaticMesh::Vertex> m_vertices;
        std::vector<uint32_t> m_indices;
        std::vector<Assets::MeshSection> m_sections;
        std::vector<Assets::AssetWeakRef<Assets::Material>> m_materials;
        std::vector<MeshNode> m_meshNodes;
        std::shared_ptr<Rendering::StaticMesh> m_staticMesh;
        bool m_cpuAccesible = false;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_STATIC_MESH_H
