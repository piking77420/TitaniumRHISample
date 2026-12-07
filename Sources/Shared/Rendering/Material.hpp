#ifndef TITANIUM_SAMPLE_RENDERING_MATERIAL_H
#define TITANIUM_SAMPLE_RENDERING_MATERIAL_H

#include <string_view>

#include <Rendering/GpuResource.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Assets
{
    class Texture;
    class Sampler;
} // Texture

namespace Ti::Rendering
{
    class Texture;

    class Material : public GpuResource
    {
    public:
        Material() = delete;
        Material(RhiThread& rhiThread, std::string_view name, Assets::Texture& assetsTexture, Assets::Sampler& sampler);
        ~Material() override;

        TiRHI::DescriptorSet& getDescriptorSet()
        {
            return m_set;
        }

    private:
        TiRHI::DescriptorSet m_set;
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_MATERIAL_H
