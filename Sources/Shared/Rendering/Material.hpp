#ifndef TITANIUM_SAMPLE_RENDERING_MATERIAL_H
#define TITANIUM_SAMPLE_RENDERING_MATERIAL_H

#include <Rendering/GpuResource.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class Texture;

    class Material : public GpuResource
    {
    public:
        Material() = delete;
        Material(RhiThread& rhiThread, std::string_view name, Assets::Texture& assetsTexture, TiRHI::Sampler& sampler);
        ~Material() override;

    private:
        TiRHI::DescriptorSet m_set;
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_MATERIAL_H
