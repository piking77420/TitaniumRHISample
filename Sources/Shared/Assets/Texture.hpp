#ifndef TITANIUM_SAMPLE_ASSETS_TEXTURE_H
#define TITANIUM_SAMPLE_ASSETS_TEXTURE_H

#include <string_view>
#include <filesystem>

#include <Assets/AssetReference.hpp>
#include <Assets/Image.hpp>
#include <Assets/Sampler.hpp>

namespace Ti::Rendering
{
    class Texture;
    class RhiThread;
} // namespace Rendering

namespace Ti::Assets
{
    class Texture : public Asset
    {
    public:
        ~Texture() = default;
        explicit Texture() = default;

        explicit Texture(Rendering::RhiThread& thread, AssetStrongRef<const Image> image);

        std::shared_ptr<const Rendering::Texture> getTexture() const
        {
            return m_texture;
        }

        std::shared_ptr<Rendering::Texture> getTexture()
        {
            return m_texture;
        }

        AssetWeakRef<const Image> getImage() const
        {
            return m_image;
        }

        Sampler* getSampler()
        {
            return m_sampler.get();
        }

        const Sampler* getSampler() const
        {
            return m_sampler.get();
        }

    private:
        AssetWeakRef<const Image> m_image;

        std::shared_ptr<Rendering::Texture> m_texture;

        std::unique_ptr<Sampler> m_sampler;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_TEXTURE_H
