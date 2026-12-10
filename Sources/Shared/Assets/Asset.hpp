#ifndef TITANIUM_SAMPLE_ASSETS_ASSETS_H
#define TITANIUM_SAMPLE_ASSETS_ASSETS_H

#include <memory>
#include <string>
#include <string_view>
#include <filesystem>

#include <Core/UUID.hpp>

namespace Ti::Assets
{
    class Asset
    {
    public:
        Asset();
        virtual ~Asset();
        Asset(Asset&&) noexcept = default;
        Asset(const Asset&) = delete;
        Asset& operator=(const Asset&) = delete;
        Asset& operator=(Asset&&) noexcept = default;

        Asset(std::string name)
            : m_name(std::move(name))
        {
        }

        Asset(std::string name, std::filesystem::path path)
            : m_name(std::move(name))
            , m_path(std::move(path))
        {
        }

        std::string_view getName() const
        {
            return m_name;
        }

        Asset& setName(std::string_view name)
        {
            m_name = std::string(name);
            return *this;
        }

        const std::filesystem::path& getPath() const
        {
            return m_path;
        }

        operator bool() const
        {
            return !m_name.empty() && !m_path.empty();
        }

        const Core::UUID getuid() const
        {
            return m_uid;
        }

        Asset& setUid(const Core::UUID& newId)
        {
            m_uid = newId;
            return *this;
        }

    private:
        std::string m_name;

        // when packaging it should be a path
        std::filesystem::path m_path;

        Core::UUID m_uid = Core::UUID::generate();
    };

} // namespace Ti::Assets

#endif // TITANIUM_SAMPLE_ASSETS_ASSETS_H
