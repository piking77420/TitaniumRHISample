#include <Core/Math/Plane.hpp>

namespace Ti::Core::Math
{
    Plane::Plane(const MathLib::Vector3f& normal, float distance)
        : m_normal(normal)
        , m_distance(distance)
    {
    }
} // Ti::Core::Math
