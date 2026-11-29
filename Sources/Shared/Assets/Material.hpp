#ifndef TITANIUM_SAMPLE_ASSETS_MATERIAL_H
#define TITANIUM_SAMPLE_ASSETS_MATERIAL_H

#include <Assets/AssetReference.hpp>
#include <Assets/Asset.hpp>

namespace Ti::Rendering
{
    class Material;
} // namespace Ti::Rendering

namespace Ti::Assets
{
    class Texture;

    class Material : public Asset
    {
    public:
        Material();
        ~Material() override;

        Material(AssetWeakRef<const Texture> color);

        AssetWeakRef<const Texture> getBaseColor();

        std::shared_ptr<Material> getRenderMaterial() const;

    private:
        AssetWeakRef<const Texture> m_baseColor;

        std::shared_ptr<Material> m_material;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_MATERIAL_H
