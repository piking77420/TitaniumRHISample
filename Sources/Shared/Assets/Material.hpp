#ifndef TITANIUM_SAMPLE_ASSETS_MATERIAL_H
#define TITANIUM_SAMPLE_ASSETS_MATERIAL_H

#include <Assets/AssetReference.hpp>
#include <Assets/Asset.hpp>

#include <string>

namespace Ti::Rendering
{
    class Material;
    class RhiThread;
    class Sampler;
} // namespace Ti::Rendering

namespace Ti::Assets
{
    class Texture;
    class Sampler;

    class Material : public Asset
    {
    public:
        Material();
        ~Material() override;

        Material(Rendering::RhiThread& rhiThread, std::string name, AssetWeakRef<Texture> color, AssetWeakRef<Sampler> sampler);

        AssetWeakRef<Texture> getBaseColor() const;

        std::shared_ptr<Rendering::Material> getRenderMaterial() const;

    private:
        AssetWeakRef<Texture> m_baseColor;

        std::shared_ptr<Rendering::Material> m_material;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_MATERIAL_H
