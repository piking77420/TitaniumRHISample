#include <Rendering/Material.hpp>
#include <Assets/Texture.hpp>
#include <Core/Log.hpp>
#include <Assets/Sampler.hpp>
#include <Rendering/RhiThread.hpp>
#include <Rendering/Texture.hpp>

namespace Ti::Rendering
{

    Material::Material(RhiThread& rhiThread, std::string_view name, Assets::Texture& assetsTexture,
                       Assets::Sampler& sampler)
        : GpuResource(rhiThread)
        , m_set(rhiThread.getDevice())
    {

        std::shared_ptr<Rendering::Texture> texture = assetsTexture.getTexture();
        if (!texture)
        {
            TI_LOG_ERROR(Rendering, "Failed to build material");
            return;
        }

       std::scoped_lock _(rhiThread.lock());

        rhiThread.pushRhiCommand(
           [this, nameString = std::string(name), texture = texture,
            &sampler = sampler.getRhiSampler()](RhiThread& rhiThread)
           {
               // TODO push on rhi thread record
               const bool success =
                   m_set.declare<TiRHI::DescriptorSet::SampledTexture>(TiRHI::ShaderStageFlags::Pixel, 0)
                       .setName(nameString)
                       .build();

                using SampledTextureValues = TiRHI::DescriptorSet::SampledTexture::ValueType;
                m_set.write<TiRHI::DescriptorSet::SampledTexture>(
                    0, SampledTextureValues{{&texture->getRhiTexture(), &sampler}});
                
                if (!success)
                {
                    TI_LOG_ERROR(Rendering, "Failed to build material descriptor set");
                }
            });
    }
    Material::~Material() = default;

} // namespace Ti::Rendering
