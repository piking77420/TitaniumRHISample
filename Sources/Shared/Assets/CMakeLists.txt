cmake_minimum_required(VERSION 3.26)

set(SOURCES
    Asset.hpp
    Asset.cpp
    AssetsManager.cpp
    AssetsManager.hpp
    AssetReference.hpp
    Image.cpp
    Image.hpp
    Material.cpp
    Material.hpp
    MeshSection.hpp
    ModelImporter.cpp
    ModelImporter.hpp
    StaticMesh.cpp
    StaticMesh.hpp
    Texture.cpp
    Texture.hpp
)

add_library(Assets STATIC ${SOURCES})


target_link_libraries(
    Assets
    PUBLIC
        Rendering
    PRIVATE
        MathLib
        assimp::assimp
)

target_include_directories(
    Assets
    PUBLIC
        "${THIRD_PARTY_DIR}/stb"
        "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
