#ifndef TITANIUM_SAMPLE_CORE_MATH_PLANE_H
#define TITANIUM_SAMPLE_CORE_MATH_PLANE_H

#include <Vector3.hpp>
#include <Vector4.hpp>
#include <Core/Math/Constant.hpp>

namespace Ti::Core::Math
{
    /*
     * Plane equation: dot(n, p) + d = 0
     *
     * The normal n is normalized and inward-facing.
     *
     * Signed distance:
     *   > 0 : Inside
     *   = 0 : On the plane
     *   < 0 : Outside
     *
     * A sphere is completely outside when:
     *   signedDistance(center) < -radius
     */
    class Plane
    {
    public:
        explicit Plane() = default;
        ~Plane() = default;

        explicit Plane(const MathLib::Vector3f& normal, float distance);

        explicit Plane(const MathLib::Vector3f& p1, const MathLib::Vector3f& p2, const MathLib::Vector3f& p3);

        MathLib::Vector3f getNormal() const noexcept
        {
            return MathLib::Vector3f(m_plane.xyz());
        }

        float getDistance() const noexcept
        {
            return m_plane.getW();
        }

        inline float signedDistance(const MathLib::Vector3f& point) const noexcept
        {
            return MathLib::Vector4f::dot(MathLib::Vector4f(point.getX(), point.getY(), point.getZ(), 1.0f), m_plane);
        }

        inline float signedDistance(const MathLib::Vector4f& min, const MathLib::Vector4f& max) const noexcept
        {
            const MathLib::Vector3f normal = getNormal();
            // Compute the positive vertex
            const MathLib::Vector3f positiveVertex(normal.getX() >= 0.0f ? max.getX() : min.getX(),
                                                   normal.getY() >= 0.0f ? max.getY() : min.getY(),
                                                   normal.getZ() >= 0.0f ? max.getZ() : min.getZ());

            return signedDistance(positiveVertex);
        }

        inline bool isSphereOutside(const MathLib::Vector3f& center, float radius) const noexcept
        {
            return signedDistance(center) < -radius - Math::Constant::TinyNumber<float>;
        }

        inline bool isSphereOutsideSqRadius(const MathLib::Vector3f& center, float radiusSq) const noexcept
        {
            const float distance = signedDistance(center);
            const float adjustedDistance = -distance - Math::Constant::TinyNumber<float>;

            return adjustedDistance > 0.0f && (adjustedDistance * adjustedDistance) > radiusSq;
        }

    private:
        MathLib::Vector4f m_plane; // Normal.xyz, distance.w
    };

}

#endif // #define TITANIUM_SAMPLE_CORE_MATH_PLANE_H
