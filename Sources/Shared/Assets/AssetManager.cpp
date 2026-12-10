#include <Assets/AssetManager.hpp>

// USE ONLY THIS ONE FOR NOW
#include <Assets/AssetStorage/EditorAssetStorage.hpp>

namespace Ti::Assets
{
    AssetManager::AssetManager()
        : m_storage(new EditorAssetStorage())
    {
    }

    AssetManager::~AssetManager()
    {
        if (m_assetsByName.size() != m_assets.size())
        {
            TI_LOG_FATAL(Assets, "m_assetsByName and m_assets size missmatch");
        }

        static constexpr size_t ExpectedRefCount = 2; // we used 2 map so 2 strong ref

        for (const auto& asset : m_assetsByName)
        {
            if (asset.second.use_count() != ExpectedRefCount)
            {
                TI_LOG_FATAL(Assets, "Asset in m_assetsByName still has unexpected external references");
            }
        }

        for (const auto& asset : m_assets)
        {
            if (asset.second.use_count() != ExpectedRefCount)
            {
                TI_LOG_FATAL(Assets, "Asset in m_assets still has unexpected external references");
            }
        }
    }

} // namespace Ti::Assets
