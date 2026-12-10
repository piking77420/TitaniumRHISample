#ifndef TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_EDITOR_ASSET_STORAGE_H
#define TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_EDITOR_ASSET_STORAGE_H

#include <Assets/AssetStorage/AssetStorage.hpp>

namespace Ti::Assets
{
    class EditorAssetStorage : public IAssetStorage
    {
    public:
        EditorAssetStorage();
        ~EditorAssetStorage() override;

        // Inherited via IAssetStorage
        std::vector<std::byte> read(Core::UUID id) override;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_EDITOR_ASSET_STORAGE_H
