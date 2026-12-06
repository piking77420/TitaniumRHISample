#ifndef TITANIUM_SAMPLE_ASSETS_IMAGE_H
#define TITANIUM_SAMPLE_ASSETS_IMAGE_H

#include <memory>
#include <string>
#include <string_view>
#include <filesystem>

#include <Assets/Asset.hpp>

namespace Ti::Assets
{
    class Image : public Asset
    {
    public:
        Image();
        virtual ~Image();
        Image(const std::filesystem::path& path);
        Image(std::string name, const std::filesystem::path& path);

        struct ImageLoaded
        {
            size_t width = 0;

            size_t height = 0;

            size_t totalSize = 0;

            size_t channel = 0;

            std::unique_ptr<std::byte[]> data;
        };

        // TODO Return future
        auto load() const -> ImageLoaded;

    private:
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_IMAGE_H
