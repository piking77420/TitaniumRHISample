#include <Assets/Texture.hpp>
#include <Rendering/RhiThread.hpp>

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
        if (auto imageLocked = m_image.lock())
        {
        }
    }

} // namespace Ti::Assets
