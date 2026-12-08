#ifndef TITATNIUM_SAMPLE_CAMERA_EXEMPLE_H
#define TITATNIUM_SAMPLE_CAMERA_EXEMPLE_H

#include <Common/Exemple.hpp>
#include <Common/CameraController.hpp>
#include <Core/Camera.hpp>
#include <Assets/AssetReference.hpp>
#include <Assets/StaticMesh.hpp>
#include <Assets/Sampler.hpp>
#include <future>

namespace Ti::Assets
{
    class Sampler;
}

namespace Ti::Common
{
    class CameraExemple : public Ti::Common::Exemple
    {
    public:
        CameraExemple() = delete;
        virtual ~CameraExemple() = default;

        CameraExemple(std::string name, std::vector<TiRHI::AdapterFeatures> featuresToEnable = {});

        virtual void onUpdate();

        virtual void onResizeWindow();

        virtual void onSwapChainRenderPass(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain);

        virtual void onRender() override;

    protected:
        Ti::Core::Camera m_camera;

        TiRHI::Buffer m_rootConstantBuffer;

        TiRHI::DescriptorSet m_viewSet;

        Ti::Common::CameraController m_cameraController;

        Assets::AssetStrongRef<Assets::Sampler> m_samplerNearestRepeat;

        Assets::AssetStrongRef<Assets::Sampler> m_samplerNearestClamp;

        TiRHI::Texture m_sceneViewTexture;

        TiRHI::DescriptorSet m_sceneViewDescriptorSet;

        TiRHI::GraphicPipeline m_drawTextureToScreenTriangle;

        uint32_t m_drawIndirectCount = 0;

        TiRHI::Texture m_misingTexture;

        TiRHI::Texture m_misingTexture2;

        TiRHI::DescriptorSet m_missingTextureSet;

        void setupSampler();

        void setupSceneView();

        void setupDrawSceneViewPipeline();

        void loadTexture(const std::string& name, TiRHI::Texture& texture);

        void drawRHIInformation();

        void drawTimeStamp();

        std::future<Assets::AssetPtr<Assets::StaticMesh>> loadAsyncStaticMesh(const std::filesystem::path& path);
    };

} // namespace Ti::Common

#endif // TITATNIUM_SAMPLE_CAMERA_EXEMPLE_H
