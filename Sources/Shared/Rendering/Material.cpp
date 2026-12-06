#include <Rendering/Material.hpp>
#include <Assets/Texture.hpp>
#include <Core/Log.hpp>
#include <Rendering/RhiThread.hpp>
#include <Rendering/Texture.hpp>

namespace Ti::Rendering
{

    Material::Material(RhiThread& rhiThread, std::string_view name, Assets::Texture& assetsTexture,
                       TiRHI::Sampler& sampler)
        : GpuResource(rhiThread)
        , m_set(rhiThread.getDevice())
    {

        std::shared_ptr<Rendering::Texture> texture = assetsTexture.getTexture();
        if (!texture || !texture->getRhiTexture().isValid())
        {
        failed_exit:
            TI_LOG_ERROR(Rendering, "Failed to build material");
            return;
        }

        // TODO push on rhi thread record
        bool success = m_set.bindSampledTexture(TiRHI::ShaderStageFlags::Pixel, &texture->getRhiTexture(), &sampler, 0)
                           .setName(std::string(name))
                           .build();
        if (!success)
        {
            goto failed_exit;
        }
    }
    Material::~Material() = default;

} // namespace Ti::Rendering
