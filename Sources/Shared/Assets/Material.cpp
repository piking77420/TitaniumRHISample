#include <Assets/Material.hpp>
#include <Rendering/Material.hpp>

namespace Ti::Assets
{
    Material::Material() = default;

    Material::~Material() = default;

    Material::Material(Rendering::RhiThread& rhiThread, AssetWeakRef<const Texture> color)
        : m_baseColor(color)

    {
        m_material.reset(new Rendering::Material(rhiThread, getName(), m_baseColor, ));
    }

    AssetWeakRef<const Texture> Material::getBaseColor()
    {
        return m_baseColor;
    }

    std::shared_ptr<Material> Material::getRenderMaterial() const
    {
        return m_material;
    }

} // namespace Ti::Assets
