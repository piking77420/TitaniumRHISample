#include <Core/Bound/AxisAlignedBoundingBox.hpp>

namespace Ti::Core::Bound
{
    AxisAlignedBoundingBox AxisAlignedBoundingBox::transform(const AxisAlignedBoundingBox& aabb,
                                                             const MathLib::Matrix4x4f& model)
    {
        using namespace MathLib;

        Vector4f center = aabb.getCenter();
        center.setW(1.0f);
        assert(center.getW() == 1.f);
        const Vector4f globalCenter = model * center;

        // Match transformAABB in AABB.hlsl. Each matrix row gives one world-axis extent.
        Vector4f extent = aabb.getExtent();
        extent.setW(0.0f);
        const Vector4f globalExtent(Vector4f::dot(model[0].abs(), extent), Vector4f::dot(model[1].abs(), extent),
                                    Vector4f::dot(model[2].abs(), extent), 0.0f);

        return AxisAlignedBoundingBox::fromCenterExtent(globalCenter.xyz(), globalExtent.xyz());
    }

}
