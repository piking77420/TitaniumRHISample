#include <Assets/Texture.hpp>
#include <Core/Log.hpp>
#include <Rendering/RhiThread.hpp>
#include <Rendering/Texture.hpp>

#include <utility>

namespace Ti::Assets
{
    Texture::Texture(Rendering::RhiThread& thread, AssetStrongRef<const Image> image)
        : Asset(std::string(image->getName()) + " Texture", image->getPath())
        , m_image(image)
        , m_sampler(std::make_unique<Sampler>(thread, std::string(image->getName()) + " Sampler", image->getPath()))
    {
        const float anisotropyFiltering =
            thread.getDevice().getSourceAdapter(thread.getRHI()).getProperties().limits.maxAnisotropy;

        m_sampler->getRhiSampler()
            .setMinFilter(TiRHI::Filter::Linear)
            .setMagFilter(TiRHI::Filter::Linear)
            .setMipMapFilter(TiRHI::Filter::Linear)
            .setAddressModeU(TiRHI::SamplerAddressMode::Repeat)
            .setAddressModeV(TiRHI::SamplerAddressMode::Repeat)
            .setAddressModeW(TiRHI::SamplerAddressMode::Repeat)
            .setMinLod(0.0f)
            .setMaxLod(std::numeric_limits<float>::max())
            .setAnisotropyEnabled(true)
            .setDepthCompareEnabled(false)
            .setMaxAnisotropy(anisotropyFiltering)
            .setAnisotropyEnabled(anisotropyFiltering != 0.f);
        m_sampler->build();
        m_texture = std::make_shared<Rendering::Texture>(thread, *this);
    }

} // namespace Ti::Assets
