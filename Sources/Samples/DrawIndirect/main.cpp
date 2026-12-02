#include <iostream>
#include <print>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <format>
#include <string>
#include <string_view>
#include <span>
#include <optional>

#include <ImGuiIntegration/ImGuiIntegration.hpp>
#include <imgui.h>
#include <GLFW/glfw3.h>

#include <Common/CameraExemple.hpp>
#include <Assets/Image.hpp>
#include <Assets/Texture.hpp>
#include <Assets/ModelImporter.hpp>
#include <Assets/StaticMesh.hpp>
#include <Rendering/Texture.hpp>
#include <Io/File.hpp>
#include <Core/Camera.hpp>
#include <Core/Log.hpp>
#include <Core/Math/EasingFunction.hpp>
#include <Core/Math/Projection.hpp>
#include <Core/Math/View.hpp>
#include <Common/CameraController.hpp>
#include <Rendering/StaticMesh.hpp>
#include <Matrix4x4.hpp>
#include <Vector3.hpp>
#include <Vector2.hpp>
#include <MatrixTransformation.hpp>
using namespace std::literals;
using namespace Ti::ShaderCompiler;
namespace fs = std::filesystem;

struct FrameConstantBuffer
{
    MathLib::Matrix4x4f wvp;
} frameConstantBuffer;

class DrawIndirect : public Ti::Common::CameraExemple
{
public:
    DrawIndirect() = delete;
    virtual ~DrawIndirect() = default;

    DrawIndirect(std::string name)
        : Ti::Common::CameraExemple(std::move(name),
                                    {TiRHI::AdapterFeatures::DrawIndirect, TiRHI::AdapterFeatures::DynamicRendering})
        , m_indirectDrawBuffer(getDevice())
        , m_depthTexture(getDevice())
        , m_renderTargets(getDevice())
        , m_renderPassDescriptor(getDevice())
        , m_rootConstantBuffer(getDevice())
        , m_meshSet(getDevice())
        , m_meshPipeline(getDevice())
    {
        const fs::path meshPath = fs::path(TITANIUM_RESOURCE_DIR) / "Sponza/glTF/Sponza.gltf";
        m_meshToLoad = loadAsyncStaticMesh(meshPath);

        setupSceneRenderPass();
        setupBuffer();
        setupDescriptorSet();
        setupPipeline();
    }

protected:
    enum struct DrawDriveMethod
    {
        Cpu,
        CpuIndirect,
        GpuIndirect,
    } m_drawDriveMethod = DrawDriveMethod::Cpu;

    TiRHI::Buffer m_indirectDrawBuffer;

    std::optional<std::future<Ti::Assets::AssetPtr<Ti::Assets::StaticMesh>>> m_meshToLoad;

    Ti::Assets::AssetPtr<Ti::Assets::StaticMesh> m_staticMesh;

    TiRHI::Texture m_depthTexture;

    TiRHI::RenderTargets m_renderTargets;

    TiRHI::RenderPassDescriptor m_renderPassDescriptor;

    TiRHI::Buffer m_rootConstantBuffer;

    TiRHI::DescriptorSet m_meshSet;

    TiRHI::GraphicPipeline m_meshPipeline;

    MathLib::Vector3f m_meshPosition = MathLib::Vector3f::zero();

    MathLib::Vector3f m_meshRotation = MathLib::Vector3f::zero();

    MathLib::Vector3f m_meshScaling = MathLib::Vector3f(1.f, 1.f, 1.f);

    void onResizeWindow() final
    {
        CameraExemple::onResizeWindow();
        setupSceneRenderPass();
    }

    void onUpdate() final
    {
        CameraExemple::onUpdate();

        if (m_meshToLoad && m_meshToLoad->valid() && m_meshToLoad->valid() &&
            m_meshToLoad->wait_for(0ms) == std::future_status::ready)
        {
            m_staticMesh = m_meshToLoad->get();

            auto& meshSection = m_staticMesh->getSections();
            // clang-format off
            if (!m_indirectDrawBuffer
                .setName(std::format("Indirect Draw Buffer {}", m_staticMesh->getName()))
                .setSize(sizeof(TiRHI::DrawIndexedIndirectCommand) * meshSection.size())
                .setMemoryType(TiRHI::BufferMemoryType::Default)
                .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                .setUsage(TiRHI::BufferUsage::CopyDestination | TiRHI::BufferUsage::Indirect)
                .build())
            {
                TI_LOG_ERROR(Rendering, "Faile to build {}", m_indirectDrawBuffer.getName());
            }

            std::vector<TiRHI::DrawIndexedIndirectCommand> drawIndirects;
            drawIndirects.reserve(meshSection.size());

            for (size_t i = 0; i < meshSection.size(); i++)
		    {
			    TiRHI::DrawIndexedIndirectCommand& drawIndirect = drawIndirects.emplace_back();
                 drawIndirect = TiRHI::DrawIndexedIndirectCommand{
                      .indexCount = meshSection[i].indexCount,
                      .instanceCount = 1,
                      .firstIndex = meshSection[i].firstIndex,
                      .vertexOffset = meshSection[i].vertexOffset,
                      .firstInstance = 0,
                 };
		    }
            m_drawIndirectCount = static_cast<uint32_t>(drawIndirects.size());

            getRhiThread().pushOnRecordCommand([&buffer = m_indirectDrawBuffer ,drawIndirects = std::move(drawIndirects)](TiRHI::Device&, TiRHI::CommandList& cmd)
                {
                    cmd.transitionResource(buffer, TiRHI::ResourceState::CopyDestination);
                    cmd.uploadBuffer(buffer, 0, std::as_bytes(std::span(drawIndirects)));
                    cmd.transitionResource(buffer, TiRHI::ResourceState::IndirectArgument);
                });

            // clang-format on
            m_meshToLoad.reset();
        }

        ImGui::Begin(std::string(getName()).c_str());

        // Draw Method
        const auto features = getRhiThread().getDevice().getFeaturesEnable();
        const bool isSupported = std::ranges::find(features, TiRHI::AdapterFeatures::DrawIndirect) != features.end();
        if (isSupported)
        {
            constexpr const char* drawMethods[] = {"CPU", "CPU Indirect", "GPU Indirect"};
            int currentMethod = static_cast<int>(m_drawDriveMethod);

            if (ImGui::Combo("Draw Method", &currentMethod, drawMethods, IM_ARRAYSIZE(drawMethods)))
            {
                m_drawDriveMethod = static_cast<DrawDriveMethod>(currentMethod);
            }
            ImGui::Separator();
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "Draw Indirect is not supported.");
        }

        // Mesh transform
        ImGui::DragFloat3("Position", reinterpret_cast<float*>(&m_meshPosition));
        ImGui::DragFloat3("Rotation", reinterpret_cast<float*>(&m_meshRotation));
        ImGui::DragFloat3("Scaling", reinterpret_cast<float*>(&m_meshScaling));

        ImGui::End();
    }

    void onRender()
    {
        CameraExemple::onRender();
        const float aspect = static_cast<float>(getWindow().getWidth()) / static_cast<float>(getWindow().getHeight());
        const MathLib::Matrix4x4f projection = Ti::Core::Math::perspectiveRH(1.39626f, aspect, 0.1f, 1000.0f);
        assert(projection == m_camera.getProjection());
        const MathLib::Matrix4x4f model =
            MathLib::trs<float>(m_meshPosition, m_meshRotation * MathLib::DegToRadf, m_meshScaling);
        const MathLib::Matrix4x4f wvp = projection * m_camera.getView() * model;

        if (std::byte* ptr = m_rootConstantBuffer.beginDynamicUpdate())
        {
            MathLib::Matrix4x4f* m = reinterpret_cast<MathLib::Matrix4x4f*>(ptr);
            *m = wvp;

            m_rootConstantBuffer.endDynamicUpdate();
        }
    }

    void onRecord(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain) final
    {
        TiRHI::TimeStampScope stamp(cmd, "Scene Pass");

        // nothing
        {
            TiRHI::Rect2D renderArea{};
            renderArea.setExtend(getSwapChain().getExtend());

            TiRHI::DebugScope _(cmd, "Scene Pass"sv, std::array{0.1f, 1.0f, 0.0f, 1.0f});
            const bool useDynamic = getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering);

            cmd.transitionResource(m_sceneViewTexture, TiRHI::ResourceState::RenderTarget);
            cmd.transitionResource(m_depthTexture, TiRHI::ResourceState::DepthWrite);

            TiRHI::ClearValueDepthStencil clearColorStencil;
            clearColorStencil.depth = 1.0f;

            if (useDynamic)
            {
                const std::array colorTarget = {TiRHI::BeginRendering::ColorTarget{
                    .loadOp = TiRHI::LoadOp::Clear, .storeOp = TiRHI::StoreOp::Store, .clearColor = {}}};

                const TiRHI::BeginRendering::DepthTarget depthTarget =
                    TiRHI::BeginRendering::DepthTarget{.loadOp = TiRHI::LoadOp::Clear,
                                                       .storeOp = TiRHI::StoreOp::Store,
                                                       .clearDepthStencil = clearColorStencil};

                TiRHI::BeginRendering beginRendering;
                beginRendering.colorTargets = colorTarget;
                beginRendering.depthTarget = &depthTarget;
                beginRendering.renderArea = renderArea;
                cmd.beginRendering(beginRendering, m_renderTargets);
            }
            else
            {
                TiRHI::BeginRenderPass renderPass{};
                renderPass.setRenderArea(renderArea)
                    .setClearColors(std::array<std::array<float, 4>, 1>{AppClearColor})
                    .setClearDepthStencil(clearColorStencil);
                cmd.beginRenderPass(renderPass, m_renderTargets);
            }

            TiRHI::Viewport viewPort;
            viewPort.setPosition({0, 0}).setExtend(TiRHI::Extend2DF{static_cast<float>(m_renderTargets.getWidth()),
                                                                    static_cast<float>(m_renderTargets.getHeight())});
            cmd.setViewPort(viewPort);

            TiRHI::Rect2D scissors;
            scissors.setOffset({0, 0}).setExtend(getSwapChain().getExtend());
            cmd.setScissors(scissors);

            if (m_staticMesh)
            {
                switch (m_drawDriveMethod)
                {
                case DrawIndirect::DrawDriveMethod::Cpu:
                {
                    if (std::shared_ptr<Ti::Rendering::StaticMesh> renderStaticMesh = m_staticMesh->getStaticMesh())
                    {
                        if (std::optional<Ti::Rendering::StaticMesh::DrawCommand> drawCommand =
                                renderStaticMesh->toDrawCommand())
                        {
                            cmd.bindPipeline(m_meshPipeline);
                            cmd.bindDescriptorSet(m_meshSet, 0);
                            cmd.bindVertexBuffer(0, 0, *drawCommand->vertexBuffer);
                            cmd.bindIndexBuffer(*drawCommand->indexBuffer, 0, drawCommand->indexType);

                            for (const Ti::Assets::MeshSection& section : m_staticMesh->getSections())
                            {
                                cmd.drawIndexed(section.indexCount, 1, section.firstIndex, section.vertexOffset, 0);
                            }
                        }
                    }
                }
                break;
                case DrawIndirect::DrawDriveMethod::CpuIndirect:
                {
                    if (std::shared_ptr<Ti::Rendering::StaticMesh> renderStaticMesh = m_staticMesh->getStaticMesh())
                    {
                        if (std::optional<Ti::Rendering::StaticMesh::DrawCommand> drawCommand =
                                renderStaticMesh->toDrawCommand())
                        {
                            cmd.bindPipeline(m_meshPipeline);
                            cmd.bindDescriptorSet(m_meshSet, 0);
                            cmd.bindVertexBuffer(0, 0, *drawCommand->vertexBuffer);
                            cmd.bindIndexBuffer(*drawCommand->indexBuffer, 0, drawCommand->indexType);

                            cmd.drawIndexedIndirect(m_indirectDrawBuffer, 0ull, m_drawIndirectCount);
                        }
                    }
                }
                break;
                case DrawIndirect::DrawDriveMethod::GpuIndirect:
                    break;
                default:
                    break;
                }
            }

            if (useDynamic)
            {
                cmd.endRendering();
            }
            else
            {
                cmd.endRenderPass();
            }
        }
        cmd.transitionResource(m_sceneViewTexture, TiRHI::ResourceState::ShaderResource);
    }

    void setupSceneRenderPass()
    {
        m_depthTexture = TiRHI::Texture{getDevice()};
        if (!m_depthTexture.setName("SceneDepth")
                 .setFlags(TiRHI::TextureFlags::RenderTarget | TiRHI::TextureFlags::ShaderResource)
                 .setType(TiRHI::TextureType::Texture2D)
                 .setWidth(static_cast<uint32_t>(getSwapChain().getWidth()))
                 .setHeight(static_cast<uint32_t>(getSwapChain().getHeight()))
                 .setFormat(TiRHI::Format::D32FloatS8UInt)
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_depthTexture.getName());
        }

        TiRHI::AttachmentDescriptor colorDescriptor{};
        m_sceneViewTexture.set(colorDescriptor);
        colorDescriptor.setLoadOp(TiRHI::LoadOp::Clear).setStoreOp(TiRHI::StoreOp::Store);
        TiRHI::AttachmentDescriptor depthDescriptor{};
        m_depthTexture.set(depthDescriptor);
        depthDescriptor.setLoadOp(TiRHI::LoadOp::Clear).setStoreOp(TiRHI::StoreOp::Store);

        m_renderPassDescriptor = TiRHI::RenderPassDescriptor{getDevice()};
        if (!m_renderPassDescriptor.setName("Scene RenderPassDescriptor")
                 .setColorAttachments(std::array{colorDescriptor})
                 .setDepthAttachement(depthDescriptor)
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_renderPassDescriptor.getName());
        }

        m_renderTargets = TiRHI::RenderTargets{getDevice()};

        if (!getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
        {
            m_renderTargets.setRenderPassDescriptor(&m_renderPassDescriptor);
        }
        if (!m_renderTargets.bindColorAttachement(m_sceneViewTexture, 0)
                 .bindDepthAttachement(m_depthTexture, 1)
                 .setWidth(m_sceneViewTexture.getWidth())
                 .setHeight(m_sceneViewTexture.getHeight())
                 .setName("SceneViewRenderTarget")
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_renderTargets.getName());
        }
    }

    void setupPipeline()
    {
        m_meshPipeline =
            std::move(compilePsoVertexFrag("baseColor.hlsl"sv, L"baseColor.vert.spriv", L"baseColor.pixel.spriv"));

        if (!getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
        {
            m_meshPipeline.setRenderPassDescritptor(&m_renderPassDescriptor);
        }
        else
        {
            m_meshPipeline.setRenderTarget(&m_renderTargets);
        }

        m_meshPipeline.setName("Mesh Pipeline")
            .setDescriptorSetLayoutEntries(
                std::array{TiRHI::GraphicPipeline::DescriptorSetLayoutEntry{m_meshSet.getBindingsLayout(), 0}})
            .setVertexBindingDescription(Ti::Rendering::StaticMesh::getVertexBindingDescription())
            .setVertexInputAttributeDescription(Ti::Rendering::StaticMesh::getVertexInputAttributeDescription())
            .setDepthTest(true)
            .setDepthCompareOp(TiRHI::CompareOp::Less);

        if (!m_meshPipeline.build())
        {
            TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_meshPipeline.getName());
        }
    }

    void setupDescriptorSet()
    {
        const bool success =
            m_meshSet.setName("Mesh Set")
                .bindSampledTexture(TiRHI::ShaderStageFlags::Pixel, &m_misingTexture, &m_samplerNearestRepeat, 0)
                .bindConstantBuffer(TiRHI::ShaderStageFlags::Vertex, &m_rootConstantBuffer, 1)
                .build();

        if (!success)
        {
            TI_LOG_FATAL(Rendering, "Failed to build descriptor set");
        }
    }

    void setupBuffer()
    {
        const bool success = m_rootConstantBuffer.setName("ConstantBuffer")
                                 .setMemoryType(TiRHI::BufferMemoryType::Upload)
                                 .setUpdateMode(TiRHI::BufferUpdateMode::Dynamic)
                                 .setUsage(TiRHI::BufferUsage::Constant)
                                 .setSize(getDevice().alignConstantBuffer(sizeof(frameConstantBuffer)))
                                 .build();

        if (!success)
        {
            TI_LOG_FATAL(Rendering, "Failed to build ConstantBuffer Buffer");
            return;
        }
    }
};

int main()
{
    DrawIndirect drawIndirect("DrawIndirect");
    drawIndirect.run();
    return 0;
}
