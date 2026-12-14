#ifndef TITANIUM_SAMPLE_CORE_BOUND_AXIS_ALIGNED_BOUNDING_BOX_H
#define TITANIUM_SAMPLE_CORE_BOUND_AXIS_ALIGNED_BOUNDING_BOX_H

#include <Vector4.hpp>
#include <Vector3.hpp>
#include <Matrix4x4.hpp>

namespace Ti::Core::Bound
{
    // min -> minimum
    // max -> maximum
    // size -> maximum - minimum
    // extend -> size *0.5f

    struct AxisAlignedBoundingBox
    {
        MathLib::Vector4f min;
        MathLib::Vector4f max;

        AxisAlignedBoundingBox(const MathLib::Vector3f& newMin, const MathLib::Vector3f& newMax)
            : min(newMin.getX(), newMin.getY(), newMin.getZ(), 0.0f)
            , max(newMax.getX(), newMax.getY(), newMax.getZ(), 0.0f)
        {
        }

        AxisAlignedBoundingBox(const MathLib::Vector4f& newMin, const MathLib::Vector4f& newMax)
            : min(newMin)
            , max(newMax)
        {
        }

        static AxisAlignedBoundingBox empty()
        {
            constexpr float inf = std::numeric_limits<float>::infinity();

            return AxisAlignedBoundingBox(MathLib::Vector4f(inf, inf, inf, 0.0f),
                                          MathLib::Vector4f(-inf, -inf, -inf, 0.0f));
        }

        static AxisAlignedBoundingBox fromPoint(const MathLib::Vector3f& point)
        {
            return AxisAlignedBoundingBox(point, point);
        }

        static AxisAlignedBoundingBox fromCenterExtent(const MathLib::Vector3f& center, const MathLib::Vector3f& extent)
        {
            return AxisAlignedBoundingBox(center - extent, center + extent);
        }

        static AxisAlignedBoundingBox merge(const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b)
        {
            return AxisAlignedBoundingBox(MathLib::Vector4f::min(a.min, b.min), MathLib::Vector4f::max(a.max, b.max));
        }

        static AxisAlignedBoundingBox transform(const AxisAlignedBoundingBox& aabb, const MathLib::Matrix4x4f& model);

        bool isEmpty() const
        {
            return min.getX() > max.getX() || min.getY() > max.getY() || min.getZ() > max.getZ();
        }

        MathLib::Vector4f getCenter() const
        {
            return (min + max) * 0.5f;
        }

        MathLib::Vector4f getExtent() const
        {
            return (max - min) * 0.5f;
        }

        MathLib::Vector4f getSize() const
        {
            return max - min;
        }

        void encapsulate(const MathLib::Vector3f& point)
        {
            const MathLib::Vector4f point4 = MathLib::Vector4f(point.getX(), point.getY(), point.getZ(), 0.0f);
            min = MathLib::Vector4f::min(min, point4);
            max = MathLib::Vector4f::max(max, point4);
        }

        void encapsulate(const MathLib::Vector4f& point)
        {
            min = MathLib::Vector4f::min(min, point);
            max = MathLib::Vector4f::max(max, point);
        }

        void encapsulate(const AxisAlignedBoundingBox& other)
        {
            min = MathLib::Vector4f::min(min, other.min);
            max = MathLib::Vector4f::max(max, other.max);
        }

        // TODO implement intersect and overlapp(bool only) and contains
    };
}

#endif // TITANIUM_SAMPLE_CORE_BOUND_AXIS_ALIGNED_BOUNDING_BOX_H
