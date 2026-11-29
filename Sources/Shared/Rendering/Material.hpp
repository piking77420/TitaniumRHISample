#ifndef TITANIUM_SAMPLE_RENDERING_MATERIAL_H
#define TITANIUM_SAMPLE_RENDERING_MATERIAL_H

#include <Rendering/GpuResource.hpp>

namespace Ti::Rendering
{
    class Material : public GpuResource
    {
    public:
        Material() = delete;
        ~Material() override;

    private:
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_MATERIAL_H
