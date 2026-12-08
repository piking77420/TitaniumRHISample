#include <Assets/StaticMesh.hpp>

#include <utility>

namespace Ti::Assets
{
    StaticMesh::StaticMesh(Rendering::RhiThread& rhiThread, std::string name,
                           std::vector<Rendering::StaticMesh::Vertex> vertices, std::vector<uint32_t> indices,
                           std::vector<Rendering::MeshSection> sections,
                           std::vector<uint32_t> drawCommand,
                           std::vector<Assets::AssetWeakRef<Assets::Material>> materials)
        : Asset(std::move(name))
        , m_sections(std::move(sections))
        , m_materials(std::move(materials))
    {
        if (m_cpuAccesible)
        {
            m_vertices = vertices;
            m_indices = indices;
        }

        m_drawCommandIndex = std::move(drawCommand); // require in order to record draw command
        m_staticMesh.reset(new Rendering::StaticMesh(rhiThread, getName(), std::move(vertices), std::move(indices),
                                                     m_sections, m_drawCommandIndex));
    }

} // namespace Ti::Assets
