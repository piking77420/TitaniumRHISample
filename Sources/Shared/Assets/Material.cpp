#include <Assets/Material.hpp>

namespace Ti::Assets
{
    Material::Material() = default;

    Material::~Material() = default;

    Material::Material(AssetWeakRef<const Texture> color)
        : m_baseColor(color)
    {

        if (auto texture = color.lock())
        {
        }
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
