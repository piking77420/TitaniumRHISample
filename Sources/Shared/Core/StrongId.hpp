#ifndef TITANIUM_SAMPLE_STRONG_ID_H
#define TITANIUM_SAMPLE_STRONG_ID_H

#include <limits>
#include <type_traits>

namespace Ti::Core
{
    template<typename T, typename Tag>
    requires(std::is_integral_v<T> && !std::is_signed_v<T>)
    class StrongId
    {
    public:
        explicit StrongId();
        ~StrongId() = default;

        static constexpr T Max = std::numeric_limits<T>::max();

        static StrongId FromUnderlying(T value)
        {
            StrongId type{};
            type.m_id = value;
            return type;
        }

        T toUnderlying() const
        {
            return m_id;
        }

        auto operator<=>(const StrongId&) const = default;

    private:
        T m_id{Max};
    };

 
}

#endif // TITANIUM_SAMPLE_STRONG_ID_H