#include <iostream>
#include <print>
#include <fstream>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <format>
#include <string>
#include <string_view>
#include <span>

#include <Common/Exemple.hpp>
#include <Assets/Image.hpp>
#include <Assets/Texture.hpp>
#include <Rendering/Texture.hpp>
#include <Io/File.hpp>
#include <Core/Log.hpp>

using namespace std::literals;

class TriangleCompute : public Ti::Common::Exemple
{
public:
    TriangleCompute() = delete;
    virtual ~TriangleCompute() = default;

    TriangleCompute(std::string name)
        : Ti::Common::Exemple(std::move(name))
        , m_samplerNearestClamp(getDevice())
        , m_drawTextureToScreen(getDevice())
        , m_computePipeline(getDevice())
        , m_renderTarget(getDevice())
        , m_renderTargetSet(getDevice())
        , m_renderTargetComputeSet(getDevice())
    {

        setupSampler();
        setupRenderTargets();
        setupPipeline();
    }

protected:
    TiRHI::Sampler m_samplerNearestClamp;

    TiRHI::GraphicPipeline m_drawTextureToScreen;

    TiRHI::ComputePipeline m_computePipeline;

    TiRHI::DescriptorSet m_renderTargetComputeSet;

    TiRHI::Texture m_renderTarget;

    TiRHI::DescriptorSet m_renderTargetSet;

    void setupSampler()
    {
        const bool success = m_samplerNearestClamp.setName("SamplerNearestClamp")
                                 .setMinFilter(TiRHI::Filter::Nearest)
                                 .setMagFilter(TiRHI::Filter::Nearest)
                                 .setMipMapFilter(TiRHI::Filter::Nearest)
                                 .setAddressModeU(TiRHI::SamplerAddressMode::ClampToEdge)
                                 .setAddressModeV(TiRHI::SamplerAddressMode::ClampToEdge)
                                 .setAddressModeW(TiRHI::SamplerAddressMode::ClampToEdge)
                                 .setMinLod(0.0f)
                                 .setAnisotropyEnabled(false)
                                 .setDepthCompareEnabled(false)
                                 .build();
        if (!success)
        {
            TI_LOG_FATAL(Rendering, "Failed to build sampler");
        }
    }

    void setupRenderTargets()
    {
        m_renderTarget = TiRHI::Texture{getDevice()};
        if (!m_renderTarget.setName("Compute output")
                 .setWidth(getSwapChain().getWidth())
                 .setHeight(getSwapChain().getHeight())
                 .setFormat(getSwapChain().getFormat())
                 .setFlags(TiRHI::TextureFlags::UnorderedAccess | TiRHI::TextureFlags::ShaderResource)
                 .setType(TiRHI::TextureType::Texture2D)
                 .build())
        {
            TI_LOG_FATAL(Core, "Failed to build {}", m_renderTarget.getName());
        }

        m_renderTargetSet = TiRHI::DescriptorSet{getDevice()};
        const bool renderTargetSetBuilt =
            m_renderTargetSet.declare<TiRHI::DescriptorSet::SampledTexture>(TiRHI::ShaderStageFlags::Pixel, 0)
                .setName("SceneViewDescriptorSet")
                .build();
        using SampledTextureValues = TiRHI::DescriptorSet::SampledTexture::ValueType;
        m_renderTargetSet.write<TiRHI::DescriptorSet::SampledTexture>(
            0, SampledTextureValues{{&m_renderTarget, &m_samplerNearestClamp}});
        if (!renderTargetSetBuilt)
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_renderTargetSet.getName());
        }

        m_renderTargetComputeSet = TiRHI::DescriptorSet{getDevice()};
        const bool renderTargetComputeSetBuilt =
            m_renderTargetComputeSet
                .declare<TiRHI::DescriptorSet::UnorderedAccessTexture>(TiRHI::ShaderStageFlags::Compute, 0)
                .setName("RenderTargetComputeSet")
                .build();
        using UnorderedAccessTextureValues = TiRHI::DescriptorSet::UnorderedAccessTexture::ValueType;
        m_renderTargetComputeSet.write<TiRHI::DescriptorSet::UnorderedAccessTexture>(
            0, UnorderedAccessTextureValues{&m_renderTarget});
        if (!renderTargetComputeSetBuilt)
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_renderTargetComputeSet.getName());
        }
    }

    void setupPipeline()
    {
        m_drawTextureToScreen = std::move(compilePsoVertexFrag("drawTextureToScreenTriangle.hlsl",
                                                               L"drawTextureToScreenTriangle.vert.spriv",
                                                               L"drawTextureToScreenTriangle.pixel.spriv"));

        if (!m_drawTextureToScreen.setName("DrawTextureToScreen Pipeline")
                 .setDescriptorSetLayoutEntries(std::array{
                     TiRHI::GraphicPipeline::DescriptorSetLayoutEntry{m_renderTargetSet.getBindingsLayout(), 0}})
                 .setRenderPassDescritptor(&getSwapChain().getRenderPassDescriptor())
                 .build())
        {
            TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_drawTextureToScreen.getName());
        }

        {
            using namespace Ti::ShaderCompiler;
            const std::vector<Compiler::ShaderEntryPoint> entryPoint = {
                Compiler::ShaderEntryPoint{.stage = Compiler::ShaderStage::Compute,
                                           .entryPoint = L"CSMain"sv,
                                           .outPutModuleName = L"RasterizedTiriangleOutPut.comp.spriv"}};

            std::vector<CompileModuleData> moduleDatas = compileShader(
                (std::filesystem::path(TITANIUM_RESOURCE_DIR) / "triangleCompute.hlsl").generic_string().c_str(),
                entryPoint);

            for (auto& moduleDatas : moduleDatas)
                m_computePipeline.addModule(moduleDatas.stage, std::move(moduleDatas.data),
                                            std::move(moduleDatas.entryPoint));
            if (!m_computePipeline.setName("ComputePipeline Pipeline")
                     .setDescriptorSetLayoutEntries(std::array{TiRHI::GraphicPipeline::DescriptorSetLayoutEntry{
                         m_renderTargetComputeSet.getBindingsLayout(), 0}})
                     .build())
            {
                TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_drawTextureToScreen.getName());
            }
        }
    }

    void onResizeWindow() final
    {
        setupRenderTargets();
    }

    void onSwapChainRenderPass(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain) final
    {
        TiRHI::Viewport viewPort;
        viewPort.setPosition({0, 0}).setExtend(static_cast<TiRHI::Extend2DF>(getSwapChain().getExtend()));

        cmd.setViewPort(viewPort);

        TiRHI::Rect2D scissors;
        scissors.setOffset({0, 0}).setExtend(getSwapChain().getExtend());
        cmd.setScissors(scissors);
        cmd.bindPipeline(m_drawTextureToScreen);
        cmd.bindDescriptorSet(m_renderTargetSet, 0);

        cmd.draw(3, 1, 0, 0);
    }

    void onRecord(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain) final
    {
        TiRHI::DebugScope _(cmd, "Draw Triangle Compute"sv, std::array{1.0f, 0.0f, 1.0f, 0.5f});
        cmd.transitionResource(m_renderTarget, TiRHI::ResourceState::UnorderedAccess);
        cmd.bindPipeline(m_computePipeline);
        cmd.bindDescriptorSet(m_renderTargetComputeSet, 0);
        constexpr uint32_t threadGroupSize = 8;
        const uint32_t width = m_renderTarget.getWidth();
        const uint32_t height = m_renderTarget.getHeight();
        const uint32_t groupCountX = (width + threadGroupSize - 1) / threadGroupSize;
        const uint32_t groupCountY = (height + threadGroupSize - 1) / threadGroupSize;
        cmd.dispatch(groupCountX, groupCountY);
        cmd.transitionResource(m_renderTarget, TiRHI::ResourceState::ShaderResource);
    }

    void onUpdate() final
    {
    }

    void onRender() final
    {
    }
};

int main()
{
    TriangleCompute triangleCompute("TriangleCompute");
    triangleCompute.run();
    return 0;
}
