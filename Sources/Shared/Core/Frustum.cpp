#include <Core/Frustum.hpp>

namespace Ti::Core
{
    Frustum::Frustum(const MathLib::Matrix4x4f& inverseViewProjection)
    {
        const std::array<MathLib::Vector4f, static_cast<size_t>(FrustumCorner::Count)> cornersWorld = m_ndcCorner;
        for (auto& corner : cornersWorld)
        {
            corner = inverseViewProjection * cornersWorld;
            corner /= corner.getW();
        }
    }
}
