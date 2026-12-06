#ifndef TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H
#define TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H

#include <concepts>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include <Assets/Asset.hpp>
#include <Assets/AssetReference.hpp>
#include <Core/Log.hpp>

namespace Ti::Assets
{
    class IAssetStorage;
}

namespace Ti::Assets
{
    template<typename T>
    concept AssetsConcept = std::derived_from<T, Asset> && !std::same_as<T, Asset>;

    class AssetManager
    {
    public:
        explicit AssetManager();
        ~AssetManager();

        template<AssetsConcept T, typename... Args>
        AssetStrongRef<T> create(Args&&... args)
        {
            AssetStrongRef<T> assetStrongRef = std::make_shared<T>(std::forward<Args>(args)...);
            const Core::UUID uid = assetStrongRef->getuid();
            const std::string name(assetStrongRef->getName());
            std::scoped_lock _(m_lock);

            if (m_assets.contains(uid))
            {
                TI_LOG_ERROR(Assets, "An asset with UUID '{}' already exists", uid);
                return {};
            }

            if (m_assetsByName.contains(name))
            {
                TI_LOG_ERROR(Assets, "An asset named '{}' already exists", name);
                return {};
            }

            m_assets.emplace(uid, assetStrongRef);
            m_assetsByName.emplace(name, assetStrongRef);
            return assetStrongRef;
        }

        template<AssetsConcept T, typename... Args>
        std::pair<AssetStrongRef<T>, bool> getOrCreate(std::string_view name, Args&&... args)
        {
            std::scoped_lock _(m_lock);
            const std::string key(name);
            if (const auto it = m_assetsByName.find(key); it != m_assetsByName.end())
            {
                auto existing = std::dynamic_pointer_cast<T>(it->second);
                if (!existing)
                {
                    TI_LOG_ERROR(Assets, "An asset named '{}' exists with a different type", name);
                    return {};
                }
                return {std::move(existing), true};
            }

            AssetStrongRef<T> assetStrongRef = std::make_shared<T>(std::forward<Args>(args)...);
            if (assetStrongRef->getName() != name)
            {
                TI_LOG_ERROR(Assets, "Created asset name '{}' does not match requested name '{}'",
                             assetStrongRef->getName(), name);
                return {};
            }

            const Core::UUID uid = assetStrongRef->getuid();
            if (m_assets.contains(uid))
            {
                TI_LOG_ERROR(Assets, "An asset with UUID '{}' already exists", uid);
                return {};
            }

            m_assets.emplace(uid, assetStrongRef);
            m_assetsByName.emplace(key, assetStrongRef);
            return {std::move(assetStrongRef), false};
        }

        template<AssetsConcept T>
        AssetStrongRef<T> get(const Core::UUID& uid)
        {
            std::scoped_lock _(m_lock);

            auto it = m_assets.find(uid);

            if (it == m_assets.end())
                return {};

            return std::dynamic_pointer_cast<T>(it->second);
        }

        template<AssetsConcept T>
        AssetStrongRef<T> get(std::string_view view)
        {
            std::scoped_lock _(m_lock);

            auto it = m_assetsByName.find(std::string(view)); // TODO avoid alloc

            if (it == m_assetsByName.end())
                return {};

            return std::dynamic_pointer_cast<T>(it->second);
        }

    private:
        std::mutex m_lock;

        std::unique_ptr<IAssetStorage> m_storage;

        // Those who are in memory
        std::unordered_map<Core::UUID, AssetStrongRef<Asset>> m_assets;

        std::unordered_map<std::string, AssetStrongRef<Asset>> m_assetsByName;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSET_MANAGER_H
