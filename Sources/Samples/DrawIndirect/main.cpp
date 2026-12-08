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
#include <Rendering/Material.hpp>
#include <Common/CameraController.hpp>
#include <Rendering/StaticMesh.hpp>
#include <Matrix4x4.hpp>
#include <Vector3.hpp>
#include <Vector2.hpp>
#include <MatrixTransformation.hpp>
using namespace std::literals;
using namespace Ti::ShaderCompiler;
namespace fs = std::filesystem;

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
        , m_bindlessMaterialSet(getDevice())
    {
        const fs::path meshPath = fs::path(TITANIUM_RESOURCE_DIR) / "Sponza/glTF/Sponza.gltf";
        m_meshToLoad = loadAsyncStaticMesh(meshPath);
        std::scoped_lock _(getRhiThread().lock());
        pushRhiCommand([this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread) 
            {
                setupSceneRenderPass();

            });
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

    Ti::Assets::AssetWeakRef<const Ti::Assets::StaticMesh> m_staticMesh;

    TiRHI::Texture m_depthTexture;

    TiRHI::RenderTargets m_renderTargets;

    TiRHI::RenderPassDescriptor m_renderPassDescriptor;

    std::optional<TiRHI::GraphicPipeline> m_meshPipeline;

    MathLib::Vector3f m_meshPosition = MathLib::Vector3f::zero();

    MathLib::Vector3f m_meshRotation = MathLib::Vector3f::zero();

    MathLib::Vector3f m_meshScaling = MathLib::Vector3f(1.f, 1.f, 1.f);

    TiRHI::DescriptorSet m_bindlessMaterialSet; // set will be accessible with non uniform indexing

    void onResizeWindow() final
    {
        CameraExemple::onResizeWindow();

        {
            std::scoped_lock _(getRhiThread().lock());
            pushRhiCommand(
                [this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread)
                {
                    setupSceneRenderPass();

                });
        }
    }

    void onUpdateMeshLoaded()
    {
        if (m_meshToLoad && m_meshToLoad->valid() && m_meshToLoad->valid() &&
            m_meshToLoad->wait_for(0ms) == std::future_status::ready)
        {
            if (auto staticMesh = m_meshToLoad->get())
            {
                auto& meshSection = staticMesh->getSections();
                // clang-format off
                if (!m_indirectDrawBuffer
                    .setName(std::format("Indirect Draw Buffer {}", staticMesh->getName()))
                    .setSize(sizeof(TiRHI::DrawIndexedIndirectCommand) * meshSection.size())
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
                m_staticMesh = staticMesh;
                m_meshToLoad.reset();
            }
        }
    }

    void onUpdate() final
    {
        CameraExemple::onUpdate();
        onUpdateMeshLoaded();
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

        if (ImGui::Button("Swap MissingTexture"))
        {
            std::scoped_lock _(getRhiThread().lock());
            getRhiThread().pushRhiCommand(
                [this](Ti::Rendering::RhiThread& thread)
                {
                    static int ping = 0;
                    TiRHI::Texture* tex = ping == 0 ? &m_misingTexture : &m_misingTexture2;
                    using SampledTextureValues = TiRHI::DescriptorSet::SampledTexture::ValueType;
                    m_missingTextureSet.write<TiRHI::DescriptorSet::SampledTexture>(
                        0, SampledTextureValues{{tex, &m_samplerNearestRepeat->getRhiSampler()}});

                    ping = (ping + 1) % 2;
                });
        }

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

            TiRHI::ClearValueDepthStencil clearColorStencil;
            clearColorStencil.depth = 1.0f;
            std::array<std::array<float, 4>, 1> clearColor{AppClearColor};

            TiRHI::BeginRenderPass renderPass{};
            renderPass.setRenderArea(renderArea).setClearColors(clearColor).setClearDepthStencil(clearColorStencil);

            cmd.transitionResource(m_sceneViewTexture, TiRHI::ResourceState::RenderTarget);
            cmd.transitionResource(m_depthTexture, TiRHI::ResourceState::DepthWrite);

            TiRHI::DebugScope _(cmd, "Scene Pass"sv, std::array{0.1f, 1.0f, 0.0f, 1.0f});
            const bool useDynamicRendering = getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering);
            bool renderStarted = false;
            if (useDynamicRendering)
            {
                const std::array colorTargets{TiRHI::BeginRendering::ColorTarget{
                    .loadOp = TiRHI::LoadOp::Clear, .storeOp = TiRHI::StoreOp::Store, .clearColor = AppClearColor}};
                const TiRHI::BeginRendering::DepthTarget depthTarget{.loadOp = TiRHI::LoadOp::Clear,
                                                                     .storeOp = TiRHI::StoreOp::Store,
                                                                     .clearDepthStencil = clearColorStencil};
                TiRHI::BeginRendering beginRendering{};
                beginRendering.colorTargets = colorTargets;
                beginRendering.depthTarget = &depthTarget;
                beginRendering.renderArea = renderArea;
                renderStarted = cmd.beginRendering(beginRendering, m_renderTargets);
            }
            else
            {
                renderStarted = cmd.beginRenderPass(renderPass, m_renderTargets);
            }

            if (renderStarted)
            {
                TiRHI::Viewport viewPort;
                viewPort.setPosition({0, 0}).setExtend(TiRHI::Extend2DF{
                    static_cast<float>(m_renderTargets.getWidth()), static_cast<float>(m_renderTargets.getHeight())});
                cmd.setViewPort(viewPort);

                TiRHI::Rect2D scissors;
                scissors.setOffset({0, 0}).setExtend(getSwapChain().getExtend());
                cmd.setScissors(scissors);

                auto createOrGetPipeline = [&](TiRHI::DescriptorSet& set) -> TiRHI::GraphicPipeline&
                {
                    if (m_meshPipeline.has_value())
                        return *m_meshPipeline;
                    m_meshPipeline.emplace(
                        compilePsoVertexFrag("baseColor.hlsl"sv, L"baseColor.vert.spriv", L"baseColor.pixel.spriv"));
                    ;
                    m_meshPipeline->setName("Mesh Pipeline")
                        .setDescriptorSetLayoutEntries(std::array{m_viewSet.asEntry(0), set.asEntry(1)})
                        .setVertexBindingDescription(Ti::Rendering::StaticMesh::getVertexBindingDescription())
                        .setVertexInputAttributeDescription(
                            Ti::Rendering::StaticMesh::getVertexInputAttributeDescription())
                        .setDepthTest(true)
                        .setDepthCompareOp(TiRHI::CompareOp::Less);

                    if (useDynamicRendering)
                        m_meshPipeline->setRenderTarget(&m_renderTargets);
                    else
                        m_meshPipeline->setRenderPassDescritptor(&m_renderPassDescriptor);

                    if (!m_meshPipeline->build())
                    {
                        TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_meshPipeline->getName());
                    }
                    return *m_meshPipeline;
                };

                if (auto staticMesh = m_staticMesh.lock())
                {
                    std::span<const Ti::Assets::AssetWeakRef<Ti::Assets::Material>> materials =
                        staticMesh->getMaterials(); // if there an render thread make sure to
                                                    // incremeent the counter of share ptr in
                                                    // order to keep alve the ptr
                    cmd.bindPipeline(createOrGetPipeline(materials[0].lock()->getRenderMaterial()->getDescriptorSet()));
                    cmd.bindDescriptorSet(m_viewSet, 0);

                    switch (m_drawDriveMethod)
                    {
                    case DrawIndirect::DrawDriveMethod::Cpu:
                    {
                        if (std::shared_ptr<Ti::Rendering::StaticMesh> renderStaticMesh = staticMesh->getStaticMesh())
                        {
                            if (std::optional<Ti::Rendering::StaticMesh::DrawCommand> drawCommand =
                                    renderStaticMesh->toDrawCommand())
                            {

                                cmd.bindVertexBuffer(0, 0, *drawCommand->vertexBuffer);
                                cmd.bindIndexBuffer(*drawCommand->indexBuffer, 0, drawCommand->indexType);

                                for (const Ti::Assets::MeshSection& section : staticMesh->getSections())
                                {

                                    if (auto lockMaterial = materials[section.materialIndex].lock())
                                    {
                                        if (auto renderMat = lockMaterial->getRenderMaterial())
                                        {
                                            cmd.bindDescriptorSet(renderMat->getDescriptorSet(), 1);
                                        }
                                        else
                                        {
                                            cmd.bindDescriptorSet(m_missingTextureSet, 1);
                                        }
                                    }

                                    cmd.drawIndexed(section.indexCount, 1, section.firstIndex, section.vertexOffset, 0);
                                }
                            }
                        }
                    }
                    break;
                    case DrawIndirect::DrawDriveMethod::CpuIndirect:
                    {
                        if (std::shared_ptr<Ti::Rendering::StaticMesh> renderStaticMesh = staticMesh->getStaticMesh())
                        {
                            if (std::optional<Ti::Rendering::StaticMesh::DrawCommand> drawCommand =
                                    renderStaticMesh->toDrawCommand())
                            {
                                cmd.bindDescriptorSet(m_missingTextureSet, 1);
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

                if (useDynamicRendering)
                    cmd.endRendering();
                else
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
        if (!m_renderTargets.bindColorAttachement(m_sceneViewTexture, 0)
                 .bindDepthAttachement(m_depthTexture, 1)
                 .setWidth(m_sceneViewTexture.getWidth())
                 .setHeight(m_sceneViewTexture.getHeight())
                 .setRenderPassDescriptor(&m_renderPassDescriptor)
                 .setName("SceneViewRenderTarget")
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build {}", m_renderTargets.getName());
        }
    }
};

int main()
{
    DrawIndirect drawIndirect("DrawIndirect");
    drawIndirect.run();
    return 0;
}
