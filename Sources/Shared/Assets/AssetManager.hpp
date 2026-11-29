#ifndef TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H
#define TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H

namespace Ti::Assets
{
    class IAssetStorage;
}

namespace Ti::Assets
{
    class AssetManager
    {
    public:
        explicit AssetManager(IAssetStorage& storage);
        ~AssetManager();

    private:
        IAssetStorage& m_storage;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H
