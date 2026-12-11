#ifndef TITANIUM_SAMPLE_CORE_MATH_CONSTANT_H
#define TITANIUM_SAMPLE_CORE_MATH_CONSTANT_H

namespace Ti::Core::Math::Constant
{
    template<typename T>
    inline constexpr T TinyNumber = static_cast<T>(1e-6);

    template<>
    inline constexpr double TinyNumber<double> = 1e-12;

} // Ti::Core::Math::Constant

#endif // TITANIUM_SAMPLE_CORE_MATH_CONSTANT_H
