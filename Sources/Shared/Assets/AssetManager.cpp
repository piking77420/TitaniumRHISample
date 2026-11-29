#include <Assets/AssetManager.hpp>

#include <Assets/AssetStorage/AssetStorage.hpp>

namespace Ti::Assets
{
    AssetManager::AssetManager(IAssetStorage& storage)
        : m_storage(storage)
    {
    }

    AssetManager::~AssetManager() = default;

} // namespace Ti::Assets
