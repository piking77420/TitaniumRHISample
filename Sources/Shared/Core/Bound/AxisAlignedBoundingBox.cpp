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

        const Vector4f extend = aabb.getExtent();

        const Vector4f globalExtent =
            model[0].abs() * extend.getX() + model[1].abs() * extend.getY() + model[2].abs() * extend.getZ();

        return AxisAlignedBoundingBox::fromCenterExtent(globalCenter.xyz(), globalExtent.xyz());
    }

}
