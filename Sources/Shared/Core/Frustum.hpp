#ifndef TITANIUM_SAMPLE_CORE_FRUSTUM_H
#define TITANIUM_SAMPLE_CORE_FRUSTUM_H

#include <array>
#include <Vector3.hpp>
#include <Vector4.hpp>
#include <Matrix4x4.hpp>
#include <Core/Math/Plane.hpp>

namespace Ti::Core
{
    class Frustum
    {
    public:
        explicit Frustum() = default;
        ~Frustum() = default;

        enum struct FrustumPlane : uint32_t
        {
            Left = 0,
            Right,
            Bottom,
            Top,
            Near,
            Far,

            Count
        };

        explicit Frustum(const MathLib::Matrix4x4f& inverseViewProjection);

        bool inside(const MathLib::Vector3f& spherePos, float radiusSq) const;

        bool inside(const MathLib::Vector4f& min, const MathLib::Vector4f& max) const;

        const std::array<Core::Math::Plane, static_cast<uint32_t>(FrustumPlane::Count)>& getPlanes()
        {
            return m_planes;
        }

    private:
        std::array<Core::Math::Plane, static_cast<uint32_t>(FrustumPlane::Count)> m_planes;

        enum struct FrustumCorner : uint32_t
        {
            NearBottomLeft = 0,
            NearBottomRight,
            NearTopRight,
            NearTopLeft,

            FarBottomLeft,
            FarBottomRight,
            FarTopRight,
            FarTopLeft,

            Count
        };

        // TODO constexpr
        static inline std::array<MathLib::Vector4f, static_cast<size_t>(FrustumCorner::Count)> m_ndcCorner = {
            // Near plane
            MathLib::Vector4f(-1.0f, -1.0f, 0.0f, 1.0f), MathLib::Vector4f(1.0f, -1.0f, 0.0f, 1.0f),
            MathLib::Vector4f(1.0f, 1.0f, 0.0f, 1.0f), MathLib::Vector4f(-1.0f, 1.0f, 0.0f, 1.0f),

            // Far plane
            MathLib::Vector4f(-1.0f, -1.0f, 1.0f, 1.0f), MathLib::Vector4f(1.0f, -1.0f, 1.0f, 1.0f),
            MathLib::Vector4f(1.0f, 1.0f, 1.0f, 1.0f), MathLib::Vector4f(-1.0f, 1.0f, 1.0f, 1.0f)};
    };

} // namespace Ti::Core

#endif // TITANIUM_SAMPLE_CORE_FRUSTUM_H
