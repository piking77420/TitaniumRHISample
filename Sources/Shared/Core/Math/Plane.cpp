#include <Core/Math/Plane.hpp>

namespace Ti::Core::Math
{
    Plane::Plane(const MathLib::Vector3f& normal, float distance)
        : m_plane(normal.getX(), normal.getY(), normal.getZ(), distance)
    {
    }

    Plane::Plane(const MathLib::Vector3f& p1, const MathLib::Vector3f& p2, const MathLib::Vector3f& p3)
    {
        const MathLib::Vector3f normal = MathLib::Vector3f::cross(p3 - p1, p2 - p1).getNormalize();
        const float distance = -MathLib::Vector3f::dot(normal, p1);
        m_plane = MathLib::Vector4f(normal.getX(), normal.getY(), normal.getZ(), distance),
    }

} // Ti::Core::Math
