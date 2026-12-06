#include <Rendering/Texture.hpp>
#include <Rendering/RhiThread.hpp>

#include <Assets/Image.hpp>
#include <Assets/Texture.hpp>
#include <Core/Log.hpp>

#include <limits>
#include <span>
#include <string>
#include <utility>

namespace Ti::Rendering
{

    Texture::Texture(RhiThread& rhiThread, const Assets::Texture& assetsTexture)
        : GpuResource(rhiThread)
        , m_texture(rhiThread.getDevice())
    {
        const auto image = assetsTexture.getImage().lock();
        if (!image)
        {
            TI_LOG_ERROR(Rendering, "Texture '{}' has no source image", assetsTexture.getName());
            return;
        }

        Assets::Image::ImageLoaded loadedImage = image->load();
        if (!loadedImage.data || loadedImage.width == 0 || loadedImage.height == 0 ||
            loadedImage.width > std::numeric_limits<uint32_t>::max() ||
            loadedImage.height > std::numeric_limits<uint32_t>::max())
        {
            TI_LOG_ERROR(Rendering, "Failed to load source image for texture '{}'", assetsTexture.getName());
            return;
        }

        // TODO push on rhi thread record

        if (!m_texture.setName(std::string(assetsTexture.getName()))
                 .setWidth(static_cast<uint32_t>(loadedImage.width))
                 .setHeight(static_cast<uint32_t>(loadedImage.height))
                 .setFlags(TiRHI::TextureFlags::CopyDestination | TiRHI::TextureFlags::ShaderResource |
                           TiRHI::TextureFlags::GenerateMipmaps)
                 .setLevel(
                     static_cast<uint32_t>(std::floor(std::log2(std::max(loadedImage.width, loadedImage.height)))) + 1)
                 .setFormat(TiRHI::Format::R8G8B8A8UNorm)
                 .setType(TiRHI::TextureType::Texture2D)
                 .build())
        {
            TI_LOG_ERROR(Rendering, "Failed to build texture '{}'", assetsTexture.getName());
            return;
        }

        rhiThread.pushOnRecordCommand(
            [this, data = std::move(loadedImage.data), size = loadedImage.totalSize](TiRHI::Device&,
                                                                                     TiRHI::CommandList& command)
            {
                command.transitionResource(m_texture, TiRHI::ResourceState::CopyDestination);
                command.upload2d(m_texture, std::as_bytes(std::span(data.get(), size)));

                command.generateMipmaps(m_texture, TiRHI::ResourceState::ShaderResource);
            });
    }
} // namespace Ti::Rendering
