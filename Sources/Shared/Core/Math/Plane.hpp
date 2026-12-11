#ifndef TITANIUM_SAMPLE_CORE_MATH_PLANE_H
#define TITANIUM_SAMPLE_CORE_MATH_PLANE_H

#include <Vector3.hpp>

namespace Ti::Core::Math
{
    class Plane
    {
    public:
        explicit Plane() = default;
        ~Plane() = default;

        explicit Plane(const MathLib::Vector3f& normal, float distance);

    private:
        MathLib::Vector3f m_normal{};
        float m_distance{0.0f};
    };

}

#endif // #define TITANIUM_SAMPLE_CORE_MATH_PLANE_H
