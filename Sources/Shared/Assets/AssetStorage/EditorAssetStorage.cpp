#include <Assets/AssetStorage/EditorAssetStorage.hpp>

namespace Ti::Assets
{
    EditorAssetStorage::EditorAssetStorage() = default;

    EditorAssetStorage::~EditorAssetStorage() = default;

    std::vector<std::byte> EditorAssetStorage::read(Core::UUID id)
    {
        return std::vector<std::byte>();
    }

} // namespace Ti::Assets
