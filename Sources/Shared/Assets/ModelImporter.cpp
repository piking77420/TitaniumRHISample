#include <Assets/ModelImporter.hpp>

#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <Vector3.hpp>
#include <Vector2.hpp>
#include <limits>
#include <vector>
#include <string>
#include <Assets/AssetManager.hpp>
#include <Assets/StaticMesh.hpp>
#include <Assets/Mesh.hpp>
#include <Assets/Material.hpp>
#include <Assets/Image.hpp>
#include <Assets/Texture.hpp>
#include <Core/Bound/AxisAlignedBoundingBox.hpp>
#include <Core/Log.hpp>
#include <Rendering/RhiThread.hpp>

namespace Ti::Assets
{
    namespace
    {
        void generateMeshSectionFromAssimpNode(const aiScene* scene, const aiNode& node,
                                               const MathLib::Matrix4x4f& parentMatrix,
                                               const std::vector<Assets::MeshSection>& sectionsByMesh,
                                               std::vector<MeshNode>& meshDrawCommand)
        {
            MathLib::Matrix4x4f nodeLocalMatrix{};
            static_assert(sizeof(node.mTransformation) == sizeof(nodeLocalMatrix));
            std::memcpy(nodeLocalMatrix.data(), &node.mTransformation, sizeof(node.mTransformation));
            // now nodeLocalMatrix has transform local to his parent

            // apply parent LocalMatrix
            nodeLocalMatrix = parentMatrix * nodeLocalMatrix; // now we have the matrix of the node in local space

            for (uint32_t i = 0; i < node.mNumMeshes; ++i)
            {
                const uint32_t meshSectionIndex = static_cast<uint32_t>(node.mMeshes[i]);
                aiMesh* aiMesh = scene->mMeshes[meshSectionIndex];

                meshDrawCommand.push_back(MeshNode{.modelMatrixL = nodeLocalMatrix,
                                                   .materialIndex = static_cast<uint32_t>(aiMesh->mMaterialIndex),
                                                   .meshSectionIndex = meshSectionIndex});
            }

            for (uint32_t i = 0; i < node.mNumChildren; ++i)
                generateMeshSectionFromAssimpNode(scene, *node.mChildren[i], nodeLocalMatrix, sectionsByMesh,
                                                  meshDrawCommand);
        }

        std::vector<Assets::AssetWeakRef<Assets::Material>> importMaterials(AssetManager& assetManager,
                                                                            Rendering::RhiThread& rhiThread,
                                                                            const aiScene* scene,
                                                                            const std::filesystem::path& modelPath)
        {
            if (!scene)
                return {};

            Assets::AssetStrongRef samplerNearestRepeat = assetManager.get<Ti::Assets::Sampler>("SamplerNearestRepeat");
            Assets::AssetStrongRef samplerNearestClamp = assetManager.get<Ti::Assets::Sampler>("SamplerNearestClamp");
            if (!samplerNearestRepeat || !samplerNearestClamp)
            {
                TI_LOG_FATAL(Assets, "Failed to get Sampler {}",
                             !samplerNearestRepeat ? samplerNearestClamp->getName() : samplerNearestRepeat->getName());
            }

            std::vector<Assets::AssetWeakRef<Assets::Material>> result(scene->mNumMaterials);
            for (unsigned int i = 0; i < scene->mNumMaterials; i++)
            {

                const aiMaterial* importedMaterial = scene->mMaterials[i];
                if (!importedMaterial || importedMaterial->GetTextureCount(aiTextureType_BASE_COLOR) == 0)
                    continue;

                aiString texturePath;
                if (importedMaterial->GetTexture(aiTextureType_BASE_COLOR, 0, &texturePath) != AI_SUCCESS)
                {
                    TI_LOG_ERROR(Assets, "Failed to get base-color texture for material index {}", i);
                    continue;
                }

                if (scene->GetEmbeddedTexture(texturePath.C_Str()))
                {
                    TI_LOG_ERROR(Assets, "Embedded base-color texture '{}' is not supported", texturePath.C_Str());
                    continue;
                }

                std::filesystem::path imagePath(texturePath.C_Str());
                if (imagePath.is_relative())
                    imagePath = modelPath.parent_path() / imagePath;

                if (!std::filesystem::exists(imagePath))
                {
                    TI_LOG_ERROR(Assets, "Base-color texture file '{}' does not exist", imagePath.generic_string());
                    continue;
                }

                aiString importedName;
                std::string materialName = "Material";
                if (importedMaterial->Get(AI_MATKEY_NAME, importedName) == AI_SUCCESS && importedName.length > 0)
                    materialName = importedName.C_Str();

                const std::string assetName = modelPath.stem().string() + "_" + materialName + "_" + std::to_string(i);
                const std::string imageName = assetName + " Base Color Image";
                auto imageResult = assetManager.getOrCreate<Assets::Image>(imageName, imageName, imagePath);
                auto image = std::move(imageResult.first);
                if (!image)
                    continue;

                const std::string textureName = imageName + " Texture";
                auto textureResult = assetManager.getOrCreate<Assets::Texture>(textureName, rhiThread, image);
                auto texture = std::move(textureResult.first);
                if (!texture)
                    continue;

                auto materialResult = assetManager.getOrCreate<Assets::Material>(
                    assetName, rhiThread, assetName, Assets::AssetWeakRef<Assets::Texture>(texture),
                    samplerNearestRepeat);
                result[i] = std::move(materialResult.first);
            }
            return result;
        }
    }

    ModelImporter::ModelImporter(const std::filesystem::path& path)
        : m_path(path)
    {
    }

    AssetPtr<StaticMesh> ModelImporter::makeStaticMesh(AssetManager& assetManager, Rendering::RhiThread& rhiThread,
                                                       Rendering::GeometryManager& geometryManager)
    {
        if (!std::filesystem::exists(m_path))
            return {};

        Assimp::Importer importer;

        const aiScene* scene = importer.ReadFile(
            m_path.string(), aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices |
                                 aiProcess_ImproveCacheLocality | aiProcess_PreTransformVertices | aiProcess_FlipUVs |
                                 aiProcess_GenBoundingBoxes);

        if (!scene || !scene->HasMeshes())
            return {};

        const std::vector<Assets::AssetWeakRef<Assets::Material>> materials =
            importMaterials(assetManager, rhiThread, scene, m_path);

        std::vector<Rendering::StaticMesh::Vertex> vertices;
        std::vector<uint32_t> indices;
        std::vector<Assets::MeshSection> sectionsByMesh;
        sectionsByMesh.reserve(scene->mNumMeshes);

        for (uint32_t m = 0; m < scene->mNumMeshes; ++m)
        {
            const aiMesh* mesh = scene->mMeshes[m];

            if (vertices.size() > static_cast<size_t>(std::numeric_limits<int32_t>::max()) ||
                indices.size() > std::numeric_limits<uint32_t>::max())
            {
                return {};
            }

            const uint32_t firstIndex = static_cast<uint32_t>(indices.size());
            const int32_t vertexOffset = static_cast<int32_t>(vertices.size());

            // Vertices
            for (uint32_t i = 0; i < mesh->mNumVertices; ++i)
            {
                Rendering::StaticMesh::Vertex vertex{.position = MathLib::Vector3f::zero(),
                                                     .normal = MathLib::Vector3f::zero(),
                                                     .uv = MathLib::Vector2f::zero()};

                const aiVector3D& position = mesh->mVertices[i];

                vertex.position = MathLib::Vector3f{position.x, position.y, position.z};

                if (mesh->HasNormals())
                {
                    const aiVector3D& normal = mesh->mNormals[i];

                    vertex.normal = MathLib::Vector3f{normal.x, normal.y, normal.z};
                }

                if (mesh->HasTextureCoords(0))
                {
                    const aiVector3D& uv = mesh->mTextureCoords[0][i];

                    vertex.uv = MathLib::Vector2f{uv.x, uv.y};
                }

                vertices.push_back(vertex);
            }

            // Indices
            for (uint32_t i = 0; i < mesh->mNumFaces; ++i)
            {
                const aiFace& face = mesh->mFaces[i];

                if (face.mNumIndices != 3)
                    continue;

                for (uint32_t j = 0; j < face.mNumIndices; ++j)
                {
                    indices.push_back(face.mIndices[j]);
                }
            }

            if (vertices.size() > static_cast<size_t>(std::numeric_limits<int32_t>::max()) ||
                indices.size() > std::numeric_limits<uint32_t>::max())
            {
                return {};
            }

            sectionsByMesh.emplace_back(Assets::MeshSection{
                .firstIndex = firstIndex,
                .indexCount = static_cast<uint32_t>(indices.size() - firstIndex),
                .vertexOffset = vertexOffset,
                .aabb = Core::Bound::AxisAlignedBoundingBox(
                    MathLib::Vector3f(mesh->mAABB.mMin.x, mesh->mAABB.mMin.y, mesh->mAABB.mMin.z),
                    MathLib::Vector3f(mesh->mAABB.mMax.x, mesh->mAABB.mMax.y, mesh->mAABB.mMax.z))});
        }

        if (!scene->mRootNode)
        {
            return {};
        }

        std::vector<MeshNode> meshDrawCommandIndex;
        generateMeshSectionFromAssimpNode(scene, *scene->mRootNode, MathLib::Matrix4x4f::identity(), sectionsByMesh,
                                          meshDrawCommandIndex);

        return assetManager.create<StaticMesh>(rhiThread, geometryManager, m_path.stem().string(), std::move(vertices),
                                               std::move(indices), std::move(sectionsByMesh),
                                               std::move(meshDrawCommandIndex), std::move(materials));
    }

} // namespace Ti::Assets
