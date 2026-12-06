#include <Assets/Sampler.hpp>

#include <Core/Log.hpp>
#include <Rendering/RhiThread.hpp>

#include <utility>

namespace Ti::Assets
{
    Sampler::Sampler(Rendering::RhiThread& rhiThread, std::string name, std::filesystem::path path)
        : Asset(std::move(name), std::move(path))
        , m_sampler(rhiThread.getDevice())
    {
        m_sampler.setName(std::string(getName()));
    }

    bool Sampler::build()
    {
        if (!m_sampler.setName(std::string(getName())).build())
        {
            TI_LOG_ERROR(Rendering, "Failed to build sampler '{}'", getName());
            return false;
        }
        return true;
    }
}
