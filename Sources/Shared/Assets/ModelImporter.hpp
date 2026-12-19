#ifndef TITANIUM_SAMPLE_ASSETS_MESH_IMPORTER_H
#define TITANIUM_SAMPLE_ASSETS_MESH_IMPORTER_H

#include <filesystem>
#include <Assets/AssetReference.hpp>

namespace Ti::Rendering
{
    class RhiThread;
    class GeometryManager;
}

namespace Ti::Assets
{
    class StaticMesh;
    class AssetManager;

    class ModelImporter
    {
    public:
        ModelImporter() = delete;
        ~ModelImporter() = default;
        ModelImporter(const std::filesystem::path& path);

        AssetPtr<StaticMesh> makeStaticMesh(AssetManager& assetManager, Rendering::RhiThread& rhiThread,
                                            Rendering::GeometryManager& geometryManager);

    private:
        std::filesystem::path m_path;
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_MESH_IMPORTER_H
