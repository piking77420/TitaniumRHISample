#ifndef TITANIUM_SAMPLE_RENDERING_GPU_RESOURCE_H
#define TITANIUM_SAMPLE_RENDERING_GPU_RESOURCE_H

namespace Ti::Rendering
{
    class RhiThread;

    class GpuResource
    {
    public:
        GpuResource() = delete;
        GpuResource(RhiThread& rhiThread)
            : m_rhiThread(m_rhiThread)
        {
        }
        virtual ~GpuResource();
        GpuResource(GpuResource&&) = default;
        GpuResource(const GpuResource&) = delete;
        GpuResource& operator=(const GpuResource&) = delete;
        GpuResource& operator=(GpuResource&&) = default;

        RhiThread& getRhiThread()
        {
            return m_rhiThread;
        }

    private:
        RhiThread& m_rhiThread;
    };

} // namespace Ti::Rendering

#endif // TITANIUM_SAMPLE_RENDERING_GPU_RESOURCE_H
