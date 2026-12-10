#ifndef TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_PACKAGE_ASSET_STORAGE_H
#define TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_PACKAGE_ASSET_STORAGE_H

#include <Assets/AssetStorage/AssetStorage.hpp>

namespace Ti::Assets
{
    class PackageAssetStorage : public IAssetStorage
    {
    public:
        PackageAssetStorage();
        ~PackageAssetStorage() override;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_PACKAGE_ASSET_STORAGE_H
