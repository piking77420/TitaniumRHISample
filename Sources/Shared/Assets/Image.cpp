#include <Assets/Image.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <Io/File.hpp>

#include <utility>

namespace Ti::Assets
{
    Image::Image() = default;

    Image::~Image() = default;

    Image::Image(const std::filesystem::path& path)
        : Asset(path.filename().generic_string(), path)
    {
    }

    Image::Image(std::string name, const std::filesystem::path& path)
        : Asset(std::move(name), path)
    {
    }

    auto Image::load() const -> ImageLoaded
    {
        if (getPath().empty())
            return {};

        std::unique_ptr<std::byte[]> fileData;
        uint64_t fileSize = 0;

        {
            Io::File file(getPath(), Io::File::OpenMode::Read);
            if (!file.isOpen())
                return {};

            fileSize = file.getSize();

            if (fileSize == 0 || fileSize > static_cast<uint64_t>(std::numeric_limits<int>::max()))
            {
                return {};
            }

            fileData = file.clone();
        }

        if (!fileData)
            return {};

        int width = 0;
        int height = 0;
        int sourceChannels = 0;

        stbi_uc* pixels =
            stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(fileData.get()), static_cast<int>(fileSize), &width,
                                  &height, &sourceChannels, STBI_rgb_alpha);

        if (!pixels)
            return {};
        const size_t channel = static_cast<size_t>(STBI_rgb_alpha);
        const size_t totalSize = static_cast<size_t>(width) * static_cast<size_t>(height) * channel;
        ImageLoaded imageLoaded = {.width = static_cast<size_t>(width),
                                   .height = static_cast<size_t>(height),
                                   .totalSize = totalSize,
                                   .channel = STBI_rgb_alpha,
                                   .data = std::make_unique<std::byte[]>(totalSize)};

        std::memcpy(imageLoaded.data.get(), pixels, totalSize);

        stbi_image_free(pixels);

        return imageLoaded;
    }

} // namespace Ti::Assets
