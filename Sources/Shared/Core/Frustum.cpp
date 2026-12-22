#include <Core/Frustum.hpp>
#include <utility>

namespace Ti::Core
{
    Frustum::Frustum(const MathLib::Matrix4x4f& inverseViewProjection)
    {
        std::array<MathLib::Vector4f, static_cast<size_t>(FrustumCorner::Count)> cornersWorld = m_ndcCorner;
        for (MathLib::Vector4f& corner : cornersWorld)
        {
            corner = inverseViewProjection * corner;
            corner /= corner.getW();
            assert(corner.getW() == 1.0f);
        }

        auto corner = [&](FrustumCorner corner) -> const MathLib::Vector4f&
        { return cornersWorld[std::to_underlying(corner)]; };

        m_planes[std::to_underlying(FrustumPlane::Left)] =
            Math::Plane(corner(FrustumCorner::FarBottomLeft), corner(FrustumCorner::NearBottomLeft),
                        corner(FrustumCorner::FarTopLeft));

        m_planes[std::to_underlying(FrustumPlane::Right)] =
            Math::Plane(corner(FrustumCorner::FarBottomRight), corner(FrustumCorner::FarTopRight),
                        corner(FrustumCorner::NearBottomRight));

        m_planes[std::to_underlying(FrustumPlane::Top)] = Math::Plane(
            corner(FrustumCorner::FarTopLeft), corner(FrustumCorner::NearTopLeft), corner(FrustumCorner::FarTopRight));

        m_planes[std::to_underlying(FrustumPlane::Bottom)] =
            Math::Plane(corner(FrustumCorner::FarBottomRight), corner(FrustumCorner::NearBottomRight),
                        corner(FrustumCorner::FarBottomLeft));

        m_planes[std::to_underlying(FrustumPlane::Near)] =
            Math::Plane(corner(FrustumCorner::NearBottomLeft), corner(FrustumCorner::NearBottomRight),
                        corner(FrustumCorner::NearTopLeft));

        m_planes[std::to_underlying(FrustumPlane::Far)] =
            Math::Plane(corner(FrustumCorner::FarBottomLeft), corner(FrustumCorner::FarTopLeft),
                        corner(FrustumCorner::FarBottomRight));

        assert(
            [&]() -> bool
                         {
                             MathLib::Vector4f center = MathLib::Vector4f::zero();
                             for (const MathLib::Vector4f& corner : cornersWorld)
                             {
                                 center += corner;
                             }

                             center /= static_cast<float>(cornersWorld.size());

                             const MathLib::Vector3f frustumCenter = center.xyz();
                             for (const auto& plane : m_planes)
                             {
                                 if (plane.signedDistance(frustumCenter) < 0.0f)
                                 {
                                     return false;
                                 }
                             }

                             return true;
                         }() &&
                         "Invalid frustum planes");
    }

    bool Frustum::inside(const MathLib::Vector3f& spherePos, float radiusSq) const
    {
        for (const auto& plane : m_planes)
        {
            if (plane.isSphereOutsideSqRadius(spherePos, radiusSq))
                return false;
        }

        return true;
    }

    bool Frustum::inside(const MathLib::Vector4f& min, const MathLib::Vector4f& max) const
    {
        for (const auto& plane : m_planes)
        {
            if (plane.signedDistance(min, max) < 0.0f)
                return false;
        }

        return true;
    }

}
