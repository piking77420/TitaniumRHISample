#ifndef TITANIUM_SAMPLE_CORE_UUID_H
#define TITANIUM_SAMPLE_CORE_UUID_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <string>

namespace Ti::Core
{
    class UUID
    {
    public:
        UUID() = default;

        static UUID generate();

        std::string toString() const;

        bool operator==(const UUID&) const = default;
        bool operator!=(const UUID& other) const
        {
            return !(*this == other);
        }

    private:
        friend struct std::hash<UUID>;

        std::array<uint8_t, 16> m_bytes{};
    };

} // namespace Ti::Core

namespace std
{
    template<>
    struct formatter<Ti::Core::UUID> : formatter<string>
    {
        auto format(const Ti::Core::UUID& uuid, format_context& context) const
        {
            return formatter<string>::format(uuid.toString(), context);
        }
    };

    template<>
    struct hash<Ti::Core::UUID>
    {
        size_t operator()(const Ti::Core::UUID& uuid) const noexcept
        {
            uint64_t hashValue = 14695981039346656037ull;
            for (uint8_t byte : uuid.m_bytes)
            {
                hashValue ^= byte;
                hashValue *= 1099511628211ull;
            }

            return static_cast<size_t>(hashValue);
        }
    };
} // namespace std

#endif // TITANIUM_SAMPLE_CORE_UUID_H
