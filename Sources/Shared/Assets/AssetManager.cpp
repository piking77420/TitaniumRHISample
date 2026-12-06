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

        for (const auto& asset : m_assetsByName)
        {
            if (asset.second.use_count() != 1)
            {
                TI_LOG_FATAL(Assets, "Asset in m_assetsByName still has external references");
            }
        }

        for (const auto& asset : m_assets)
        {
            if (asset.second.use_count() != 1)
            {
                TI_LOG_FATAL(Assets, "Asset in m_assets still has external references");
            }
        }
    }

} // namespace Ti::Assets
