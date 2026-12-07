#include <Assets/Sampler.hpp>

#include <Core/Log.hpp>
#include <Rendering/RhiThread.hpp>

#include <utility>

namespace Ti::Assets
{
    Sampler::Sampler(Rendering::RhiThread& rhiThread, std::string name,
                     std::move_only_function<void(TiRHI::Sampler&)> samplerCreateFunc,
                     std::filesystem::path path)
        : Asset(std::move(name), std::move(path))
        , m_sampler(rhiThread.getDevice())
    {
        if (samplerCreateFunc)
            samplerCreateFunc(m_sampler);

        // TODO MAKE an Render Sampler in order to be consistant with the artitecture
        std::scoped_lock _(rhiThread.lock());

        rhiThread.pushRhiCommand([this](Rendering::RhiThread& thread) 
            {
                if (!m_sampler.setName(std::string(getName())).build())
                {
                    TI_LOG_ERROR(Rendering, "Failed to build sampler '{}'", getName());
                    return false;
                }
            });
    }
}
