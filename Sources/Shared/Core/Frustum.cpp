#include <Core/Frustum.hpp>
#include <utility>

namespace Ti::Core
{
    Frustum::Frustum(const MathLib::Matrix4x4f& inverseViewProjection)
    {
        const std::array<MathLib::Vector4f, static_cast<size_t>(FrustumCorner::Count)> cornersWorld = m_ndcCorner;
        for (auto& corner : cornersWorld)
        {
            corner = inverseViewProjection * cornersWorld;
            corner /= corner.getW();
            assert(corner.getW() == 1.0f);
        }

        auto corner = [&](FrustumCorner corner) -> const MathLib::Vector4f&
        { return cornersWorld[std::to_underlying(corner)]; };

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

        assert([&](

                   for (const auto& plane : m_planes) {
                       if (plane.signedDistance(frustumCenter) < 0.0f)
                       {
                           return false;
                       }
                   } return true;) -> bool {}());
    }
}
