#ifndef TITANIUM_SAMPLE_ASSETS_SAMPLER_H
#define TITANIUM_SAMPLE_ASSETS_SAMPLER_H

#include <filesystem>
#include <string>

#include <Assets/Asset.hpp>
#include <Titanium/TitaniumHeader.hpp>

namespace Ti::Rendering
{
    class RhiThread;
}

namespace Ti::Assets
{
    class Sampler : public Asset
    {
    public:
        Sampler() = delete;
        Sampler(Rendering::RhiThread& rhiThread, std::string name,
                std::move_only_function<void(TiRHI::Sampler&)> samplerCreateFunc, std::filesystem::path path = {});


        TiRHI::Sampler& getRhiSampler()
        {
            return m_sampler;
        }

        const TiRHI::Sampler& getRhiSampler() const
        {
            return m_sampler;
        }

    private:
        TiRHI::Sampler m_sampler;
    };
}

#endif // TITANIUM_SAMPLE_ASSETS_SAMPLER_H
