#include <Rendering/Texture.hpp>
#include <Rendering/RhiThread.hpp>

namespace Ti::Rendering
{

    Texture::Texture(RhiThread& rhiThread, const Assets::Texture& assetsTexture)
        : GpuResource(rhiThread)
        , m_texture(rhiThread.getDevice())
    {
    }
} // namespace Ti::Rendering
