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
    {
        m_texture = std::make_shared<Rendering::Texture>(thread, m_image, std::string(getName()));
    }

} // namespace Ti::Assets
