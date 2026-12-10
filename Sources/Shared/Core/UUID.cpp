#include <Core/UUID.hpp>

#include <random>

namespace Ti::Core
{
    UUID UUID::generate()
    {
        UUID uuid;
        static std::random_device randomDevice;
        static std::uniform_int_distribution<unsigned int> distribution(0, 255);

        for (std::uint8_t& byte : uuid.m_bytes)
            byte = static_cast<std::uint8_t>(distribution(randomDevice));

        uuid.m_bytes[6] = static_cast<std::uint8_t>((uuid.m_bytes[6] & 0x0F) | 0x40);
        uuid.m_bytes[8] = static_cast<std::uint8_t>((uuid.m_bytes[8] & 0x3F) | 0x80);
        return uuid;
    }

    std::string UUID::toString() const
    {
        constexpr char hexDigits[] = "0123456789abcdef";
        std::string result;
        result.reserve(36);

        for (std::size_t index = 0; index < m_bytes.size(); ++index)
        {
            if (index == 4 || index == 6 || index == 8 || index == 10)
                result.push_back('-');

            const std::uint8_t byte = m_bytes[index];
            result.push_back(hexDigits[byte >> 4]);
            result.push_back(hexDigits[byte & 0x0F]);
        }

        return result;
    }

} // namespace Ti::Core
