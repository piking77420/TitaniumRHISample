#ifndef TITANIUM_SAMPLE_ASSETS_ASSETS_MANAGER_H
#define TITANIUM_SAMPLE_ASSETS_ASSETS_MANAGER_H

namespace Ti::Assets
{
    class AssetsManager
    {
    public:
        AssetsManager();
        ~AssetsManager();
        AssetsManager(AssetsManager&&) noexcept = default;
        AssetsManager(const AssetsManager&) = delete;
        AssetsManager& operator=(const AssetsManager&) = delete;
        AssetsManager& operator=(AssetsManager&&) noexcept = default;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSETS_MANAGER_H
