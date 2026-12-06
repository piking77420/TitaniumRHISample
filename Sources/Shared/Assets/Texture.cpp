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
        , m_sampler(std::make_unique<Sampler>(thread, std::string(image->getName()) + " Sampler",
                                              image->getPath()))
    {
        m_sampler->build();
        m_texture = std::make_shared<Rendering::Texture>(thread, *this);
    }

} // namespace Ti::Assets
