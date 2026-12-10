#ifndef TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_ASSET_STORAGE_H
#define TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_ASSET_STORAGE_H

#include <cstddef>
#include <vector>

#include <Core/UUID.hpp>

namespace Ti::Assets
{
    class IAssetStorage
    {
    public:
        IAssetStorage();
        virtual ~IAssetStorage();

        virtual std::vector<std::byte> read(Core::UUID id) = 0;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSET_STORAGE_ASSET_STORAGE_H
