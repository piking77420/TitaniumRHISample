cmake_minimum_required(VERSION 3.26)

set(SOURCES
    Bound/AxisAlignedBoundingBox.cpp
    Bound/AxisAlignedBoundingBox.hpp
    Math/Constant.hpp
    Math/EasingFunction.hpp
    Math/Projection.hpp
    Math/View.hpp
    Camera.cpp
    Camera.hpp
    EnumToString.hpp
    Log.cpp
    Log.hpp
    Path.hpp
    StrongId.cpp
    StrongId.hpp
    Thread.cpp
    Thread.hpp
    UUID.cpp
    UUID.hpp
)

add_library(Core STATIC ${SOURCES})

target_include_directories(
    Core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

target_link_libraries(Core
        MathLib
)
