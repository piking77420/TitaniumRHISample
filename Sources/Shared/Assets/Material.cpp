#include <Assets/Material.hpp>
#include <Assets/Texture.hpp>
#include <Core/Log.hpp>
#include <Rendering/Material.hpp>
#include <Rendering/RhiThread.hpp>

#include <utility>

namespace Ti::Assets
{
    Material::Material() = default;

    Material::~Material() = default;

    Material::Material(Rendering::RhiThread& rhiThread, std::string name, AssetWeakRef<Texture> color,
                       AssetWeakRef<Sampler> sampler)
        : Asset(std::move(name))
        , m_baseColor(color)
    {
        const auto texture = m_baseColor.lock();
        if (!texture)
        {
            TI_LOG_ERROR(Assets, "Material '{}' has no base-color texture", getName());
            return;
        }

        const auto sampl = sampler.lock();
        if (!sampl)
        {
            TI_LOG_ERROR(Assets, "Material '{}' has no sampler", getName());
            return;
        }
        m_material = std::make_shared<Rendering::Material>(rhiThread, getName(), *texture, *sampl);
    }

    AssetWeakRef<Texture> Material::getBaseColor() const
    {
        return m_baseColor;
    }

    std::shared_ptr<Rendering::Material> Material::getRenderMaterial() const
    {
        return m_material;
    }

} // namespace Ti::Assets
