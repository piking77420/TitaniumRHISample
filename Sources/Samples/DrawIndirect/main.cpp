#include <iostream>
#include <print>
#include <algorithm>
#include <array>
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
#include <Core/Frustum.hpp>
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

namespace
{
    using BoundsVertex = std::array<float, 3>;

    constexpr std::array<BoundsVertex, 8> BoxVertices{{
        {-1.0f, -1.0f, -1.0f},
        {1.0f, -1.0f, -1.0f},
        {-1.0f, 1.0f, -1.0f},
        {1.0f, 1.0f, -1.0f},
        {-1.0f, -1.0f, 1.0f},
        {1.0f, -1.0f, 1.0f},
        {-1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f},
    }};

    constexpr std::array<uint16_t, 24> BoxIndices{
        0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7,
    };

    struct alignas(16) PushConstantBound
    {
        MathLib::Matrix4x4f model = MathLib::Matrix4x4f{};
        std::array<float, 3> color;
        uint32_t meshNodeIndex;
    };

    struct PushConstantCpuDrawDrivend
    {
        MathLib::Matrix4x4f model{};
        uint32_t nodeIndex;
    };

    struct PushConstantCpuIndirect
    {
        MathLib::Matrix4x4f model{};
    };
}

struct CloneFrustumView
{
    MathLib::Matrix4x4f cloneClipToCurrentClip;
    MathLib::Vector3f color;
};

class DrawIndirect : public Ti::Common::CameraExemple
{
public:
    DrawIndirect() = delete;
    virtual ~DrawIndirect() = default;

    DrawIndirect(std::string name)
        : Ti::Common::CameraExemple(std::move(name),
                                    {TiRHI::AdapterFeatures::DrawIndirect, TiRHI::AdapterFeatures::DynamicRendering,
                                     TiRHI::AdapterFeatures::BindlessSet})
        , m_depthTexture(getDevice())
        , m_renderTargets(getDevice())
        , m_renderPassDescriptor(getDevice())
        , m_meshBoundsVertexBuffer(getDevice())
        , m_meshBoundsIndexBuffer(getDevice())
        , m_drawCloneFrustum(getDevice())
        , m_indirectMaterialBuffer(getDevice())
        , m_bindlessMaterialSet(getDevice())
        , m_meshIndirectDrawBuffer(getDevice())
    {

        std::scoped_lock _(getRhiThread().lock());
        {
            pushRhiCommand(
                [this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread)
                {
                    setupSceneRenderPass();
                    setupDrawCloneFrustum();
                    setupMeshBoundsBuffers();
                });
        }

        m_meshsToLoad[static_cast<size_t>(MeshExemple::Sponza)] =
            loadAsyncStaticMesh(fs::path(TITANIUM_RESOURCE_DIR) / "Model/Sponza/glTF/Sponza.gltf");
        m_meshsToLoad[static_cast<size_t>(MeshExemple::StandfordDragon)] =
            loadAsyncStaticMesh(fs::path(TITANIUM_RESOURCE_DIR) / "Model/stanford_dragon_vrip.glb");
        m_meshsToLoad[static_cast<size_t>(MeshExemple::Animal)] =
            loadAsyncStaticMesh(fs::path(TITANIUM_RESOURCE_DIR) / "Model/animals.gltf");
    }

protected:
    enum struct DrawDriveMethod
    {
        Cpu,
        CpuIndirect,
        GpuIndirect,
    } m_drawDriveMethod = DrawDriveMethod::Cpu;

    enum struct MeshExemple
    {
        Sponza,
        StandfordDragon,
        Animal,
        Count
    };

    std::array<std::optional<std::future<Ti::Assets::AssetPtr<Ti::Assets::StaticMesh>>>,
               static_cast<size_t>(MeshExemple::Count)>
        m_meshsToLoad;

    std::array<Ti::Assets::AssetWeakRef<const Ti::Assets::StaticMesh>, static_cast<size_t>(MeshExemple::Count)>
        m_meshes;

    TiRHI::Texture m_depthTexture;

    TiRHI::RenderTargets m_renderTargets;

    TiRHI::RenderPassDescriptor m_renderPassDescriptor;

    std::optional<TiRHI::GraphicPipeline> m_meshPipeline;

    std::optional<TiRHI::GraphicPipeline> m_meshPipelineIndirect;

    std::optional<TiRHI::GraphicPipeline> m_meshBoundsPipeline;

    TiRHI::Buffer m_meshBoundsVertexBuffer;

    TiRHI::Buffer m_meshBoundsIndexBuffer;

    bool m_showMeshBounds = false;

    std::array<float, 3> m_meshBoundsColor{1.0f, 0.8f, 0.1f};

    TiRHI::GraphicPipeline m_drawCloneFrustum;

    struct TransfromDummy
    {
        MathLib::Vector3f position = MathLib::Vector3f::zero();

        MathLib::Vector3f rotation = MathLib::Vector3f::zero();

        MathLib::Vector3f scaling = MathLib::Vector3f(1.f, 1.f, 1.f);

        bool isDirty = false;

        void computeModel()
        {
            if (!isDirty)
                return;
            model = MathLib::trs<float>(position, rotation * MathLib::DegToRadf, scaling);

            isDirty = false;
        }

        MathLib::Matrix4x4f model = MathLib::Matrix4x4f::identity();
    };

    TransfromDummy sponzaTransform;

    TransfromDummy stanforDragonTransform;

    TransfromDummy animalTransfrom;

    TiRHI::Buffer m_indirectMaterialBuffer;

    TiRHI::Buffer m_meshIndirectDrawBuffer;

    TiRHI::DescriptorSet m_bindlessMaterialSet;

    struct CloneCamera
    {
        Ti::Core::Camera camera;
        Ti::Core::Frustum frustumW;
        MathLib::Vector3f frustumColor{1.0f, 1.0f, 1.0f};
        bool freezeCloneCamera = false;
    };

    CloneCamera m_cloneCamera;

    void onResizeWindow() final
    {
        CameraExemple::onResizeWindow();

        {
            std::scoped_lock _(getRhiThread().lock());
            pushRhiCommand([this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread) { setupSceneRenderPass(); });
        }
    }

    void onUpdateMeshLoaded()
    {
        for (size_t i = 0; i < m_meshsToLoad.size(); i++)
        {
            auto& request = m_meshsToLoad[i];
            if (!request)
                continue;

            if (request && request->valid() && request->valid() && request->wait_for(0ms) == std::future_status::ready)
            {
                if (auto staticMesh = request->get())
                {
                    m_meshes[i] = staticMesh;
                    /*
                    std::scoped_lock _(getRhiThread().lock());
                    pushRhiCommand(
                        [this, staticMesh](Ti::Rendering::RhiThread&)
                        {
                            setupIndrectDrawBuffer(*staticMesh);
                            setupIndirectMaterials(*staticMesh);
                        });*/
                }
                request.reset();
            }
        }
    }

    void setupIndrectDrawBuffer(const Ti::Assets::StaticMesh& staticMesh)
    {
        const size_t nodeCount = staticMesh.getNodes().size();

        if (!m_meshIndirectDrawBuffer.setName(" IndirectBuffer Scene")
                 .setSize(nodeCount * sizeof(TiRHI::DrawIndexedIndirectCommand))
                 .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                 .setUsage(TiRHI::BufferUsage::CopyDestination | TiRHI::BufferUsage::Indirect)
                 .build())
        {
            TI_LOG_ERROR(Rendering, "Failed to build {}", m_meshIndirectDrawBuffer.getName());
        }

        pushRhiOnRecordCommand(
            [this, &staticMesh /*unsafe but its ok*/](TiRHI::Device&, TiRHI::CommandList& cmd)
            {
                const std::span nodes = staticMesh.getNodes();
                const std::span section = staticMesh.getSections();

                std::vector<TiRHI::DrawIndexedIndirectCommand> drawIndirects;
                drawIndirects.reserve(nodes.size());

                for (const auto& node : nodes)
                {
                    const Ti::Assets::MeshSection& meshSection = section[node.meshSectionIndex];
                    TiRHI::DrawIndexedIndirectCommand& drawIndirect = drawIndirects.emplace_back();
                    drawIndirect = TiRHI::DrawIndexedIndirectCommand{
                        .indexCount = meshSection.indexCount,
                        .instanceCount = 1,
                        .firstIndex = meshSection.firstIndex,
                        .vertexOffset = static_cast<int32_t>(meshSection.vertexOffset),
                        .firstInstance = 0,
                    };
                }

                cmd.transitionResource(m_meshIndirectDrawBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_meshIndirectDrawBuffer, 0, std::as_bytes(std::span(drawIndirects)));
                cmd.transitionResource(m_meshIndirectDrawBuffer, TiRHI::ResourceState::IndirectArgument);
            });
    }

    void setupIndirectMaterials(const Ti::Assets::StaticMesh& staticMesh)
    {
        using DescriptorSet = TiRHI::DescriptorSet;
        using SampledTexture = DescriptorSet::SampledTexture;
        using ReadOnlyBuffer = DescriptorSet::ReadOnlyBuffer;
        const auto baseColorBinding = [](const DescriptorSet& set) -> const SampledTexture::ValueType*
        {
            const auto bindings = set.getBindingValueVariant();
            if (bindings.empty())
                return nullptr;

            const auto* binding = std::get_if<DescriptorSet::BindingStorage<SampledTexture>>(&bindings[0]);
            return binding && !binding->values.empty() ? &binding->values : nullptr;
        };

        const auto materials = staticMesh.getMaterials();
        std::vector<uint32_t> albedoIndices(std::max(size_t{1}, materials.size()), 0);
        SampledTexture::ValueType textures = *baseColorBinding(m_missingTextureSet);
        for (size_t i = 0; i < materials.size(); ++i)
        {
            const auto material = materials[i].lock();
            const auto renderMaterial = material ? material->getRenderMaterial() : nullptr;
            if (!renderMaterial)
                continue;

            const auto* baseColor = baseColorBinding(renderMaterial->getDescriptorSet());
            if (baseColor)
            {
                albedoIndices[i] = static_cast<uint32_t>(textures.size());
                textures.push_back(baseColor->front());
            }
        }

        if (!m_indirectMaterialBuffer.setName("Indirect Material Buffer")
                 .setSize(std::span(albedoIndices).size_bytes())
                 .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                 .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                 .build() ||
            !m_bindlessMaterialSet.setName("Indirect Material Set")
                 .setType(TiRHI::DescriptorSetType::Bindless)
                 .declare<SampledTexture>(TiRHI::ShaderStageFlags::Pixel, 0, static_cast<uint32_t>(textures.size()))
                 .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Pixel, 1)
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build indirect material resources");
        }

        m_bindlessMaterialSet.write<SampledTexture>(0, std::move(textures))
            .write<ReadOnlyBuffer>(1, ReadOnlyBuffer::ValueType{{&m_indirectMaterialBuffer, {}}});

        getRhiThread().pushOnRecordCommand(
            [this, albedoIndices = std::move(albedoIndices)](TiRHI::Device&, TiRHI::CommandList& cmd)
            {
                cmd.transitionResource(m_indirectMaterialBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_indirectMaterialBuffer, 0, std::as_bytes(std::span(albedoIndices)));
                cmd.transitionResource(m_indirectMaterialBuffer, TiRHI::ResourceState::ShaderResource);
            });
    }

    void updateCloneCamera()
    {
        if (m_cloneCamera.freezeCloneCamera)
            return;
        m_cloneCamera.camera = m_camera;
        m_cloneCamera.frustumW = Ti::Core::Frustum(m_cloneCamera.camera.getViewProjectionInverse());
    }

    void drawRenderingControls()
    {
        const auto features = getRhiThread().getDevice().getFeaturesEnable();
        const bool isSupported = std::ranges::find(features, TiRHI::AdapterFeatures::DrawIndirect) != features.end();
        if (isSupported)
        {
            constexpr const char* drawMethods[] = {"CPU", "CPU Indirect", "GPU Indirect"};
            int currentMethod = static_cast<int>(m_drawDriveMethod);

            if (ImGui::Combo("Draw method", &currentMethod, drawMethods, IM_ARRAYSIZE(drawMethods)))
            {
                m_drawDriveMethod = static_cast<DrawDriveMethod>(currentMethod);
            }
            if (m_drawDriveMethod == DrawDriveMethod::GpuIndirect)
            {
                ImGui::TextDisabled("GPU indirect mode currently draws debug geometry only.");
            }
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "Draw Indirect is not supported.");
        }

        for (auto& pendingLoad : m_meshsToLoad)
        {
            if (pendingLoad)
            {
                ImGui::TextDisabled("Loading Meshs  ...");
                break;
            }
        }

        ImGui::Separator();
        if (ImGui::Button("Swap fallback texture"))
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
                    if (m_indirectMaterialBuffer)
                    {
                        m_bindlessMaterialSet.write<TiRHI::DescriptorSet::SampledTexture>(
                            0, SampledTextureValues{{tex, &m_samplerNearestRepeat->getRhiSampler()}});
                    }

                    ping = (ping + 1) % 2;
                });
        }
    }

    void drawDebugControls()
    {
        if (!ImGui::BeginTabBar("DebugTabs"))
            return;

        if (ImGui::BeginTabItem("Mesh Bounds"))
        {
            ImGui::Checkbox("Show mesh AABBs", &m_showMeshBounds);
            ImGui::ColorEdit3("AABB color", m_meshBoundsColor.data());
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Camera Frustum"))
        {
            ImGui::Checkbox("Freeze clone camera", &m_cloneCamera.freezeCloneCamera);
            ImGui::ColorEdit3("Frustum color", reinterpret_cast<float*>(&m_cloneCamera.frustumColor));
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    void onUpdate() final
    {
        CameraExemple::onUpdate();
        onUpdateMeshLoaded();
        updateCloneCamera();

        auto printTransform = [](TransfromDummy& t)
        {
            ImGui::PushID(&t);
            if (ImGui::DragFloat3("Position", reinterpret_cast<float*>(&t.position)))
            {
                t.isDirty = true;
            }
            if (ImGui::DragFloat3("Rotation", reinterpret_cast<float*>(&t.rotation)))
            {
                t.isDirty = true;
            }
            if (ImGui::DragFloat3("Scale", reinterpret_cast<float*>(&t.scaling)))
            {
                t.isDirty = true;
            }
            ImGui::PopID();
        };

        ImGui::SetNextWindowSize(ImVec2(370.0f, 190.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin(getName().data()) && ImGui::BeginTabBar("SampleTabs"))
        {
            if (ImGui::BeginTabItem("Rendering"))
            {
                drawRenderingControls();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Transform"))
            {
                ImGui::Text("Sponza");
                printTransform(sponzaTransform);

                ImGui::Text("Dragon");
                printTransform(stanforDragonTransform);

                ImGui::Text("Animal");
                printTransform(animalTransfrom);

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Debug"))
            {
                drawDebugControls();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();

        sponzaTransform.computeModel();
        stanforDragonTransform.computeModel();
        animalTransfrom.computeModel();
    }

    void onRender()
    {
        CameraExemple::onRender();
    }

    void drawCloneFrustum(TiRHI::CommandList& cmd)
    {
        TiRHI::DebugScope _(cmd, "Draw Frustum");
        CloneFrustumView cloneFrustumView;
        cloneFrustumView.cloneClipToCurrentClip =
            m_camera.getViewProjection() * m_cloneCamera.camera.getViewProjectionInverse();
        cloneFrustumView.color = m_cloneCamera.frustumColor;

        cmd.bindPipeline(m_drawCloneFrustum);
        cmd.pushConstant(&cloneFrustumView, sizeof(cloneFrustumView));
        cmd.draw(24, 1, 0, 0);
    }

    void setupMeshBoundsBuffers()
    {
        if (!m_meshBoundsVertexBuffer.setName("Mesh AABB Vertex Buffer")
                 .setSize(std::span(BoxVertices).size_bytes())
                 .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                 .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::CopyDestination)
                 .build() ||
            !m_meshBoundsIndexBuffer.setName("Mesh AABB Index Buffer")
                 .setSize(std::span(BoxIndices).size_bytes())
                 .setUpdateMode(TiRHI::BufferUpdateMode::Static)
                 .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::CopyDestination)
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build mesh AABB geometry buffers");
        }

        pushRhiOnRecordCommand(
            [this](TiRHI::Device&, TiRHI::CommandList& cmd)
            {
                cmd.transitionResource(m_meshBoundsVertexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_meshBoundsVertexBuffer, 0, std::as_bytes(std::span(BoxVertices)));
                cmd.transitionResource(m_meshBoundsVertexBuffer, TiRHI::ResourceState::VertexBuffer);

                cmd.transitionResource(m_meshBoundsIndexBuffer, TiRHI::ResourceState::CopyDestination);
                cmd.uploadBuffer(m_meshBoundsIndexBuffer, 0, std::as_bytes(std::span(BoxIndices)));
                cmd.transitionResource(m_meshBoundsIndexBuffer, TiRHI::ResourceState::IndexBuffer);
            });
    }

    void drawMeshBounds(TiRHI::CommandList& cmd, Ti::Assets::AssetPtr<const Ti::Assets::StaticMesh> staticMesh,
                        TiRHI::DescriptorSet& meshSet, uint32_t nodeCount, const TransfromDummy& t)
    {
        TiRHI::DebugScope _(cmd, "Draw Mesh AABBs");
        if (!m_meshBoundsPipeline)
        {
            m_meshBoundsPipeline.emplace(compilePsoVertexFrag(
                "Shaders/DrawInstancedDrawDebug.hlsl"sv, L"drawMeshBounds.vert.spriv", L"drawMeshBounds.pixel.spriv"));

            auto& pipeline = *m_meshBoundsPipeline;
            pipeline.setName("Mesh AABB Pipeline")
                .setDescriptorSetLayoutEntries(std::array{m_viewSet.asEntry(0), meshSet.asEntry(1)})
                .setVertexBindingDescription(std::array{TiRHI::VertexBindingDescription{
                    .binding = 0, .stride = sizeof(BoundsVertex), .vertexInputRate = TiRHI::VertexInputRate::Vertex}})
                .setVertexInputAttributeDescription(std::array{TiRHI::VertexInputAttributeDescription{
                    .binding = 0, .location = 0, .format = TiRHI::Format::R32G32B32Float, .offset = 0}})
                .setPushConstant(
                    TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex | TiRHI::ShaderStageFlags::Pixel,
                                        .size = sizeof(PushConstantBound)})
                .setPrimitiveTopology(TiRHI::PrimitiveTopology::LineList)
                .setDepthTest(false);

            if (getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
                pipeline.setRenderTarget(&m_renderTargets);
            else
                pipeline.setRenderPassDescritptor(&m_renderPassDescriptor);

            if (!pipeline.build())
            {
                TI_LOG_FATAL(Core, "Failed to build pipeline {}", pipeline.getName());
            }
        }

        PushConstantBound pushConstant{};

        cmd.bindPipeline(*m_meshBoundsPipeline);
        cmd.bindDescriptorSet(m_viewSet, 0);
        cmd.bindDescriptorSet(meshSet, 1);
        cmd.bindVertexBuffer(0, 0, m_meshBoundsVertexBuffer);
        cmd.bindIndexBuffer(m_meshBoundsIndexBuffer, 0, TiRHI::IndexType::UInt16);

        const auto& nodes = staticMesh->getNodes();
        for (uint32_t nodeIndex = 0; nodeIndex < nodeCount; ++nodeIndex)
        {
            const auto& node = nodes[nodeIndex];
            const auto& meshSection = staticMesh->getSections()[node.meshSectionIndex];
            Ti::Core::Bound::AxisAlignedBoundingBox aabb =
                Ti::Core::Bound::AxisAlignedBoundingBox::transform(meshSection.aabb, t.model * node.modelMatrixL);
            // TODO write element by end to avoid Vector3 cast
            pushConstant.model =
                MathLib::trs(aabb.getCenter().xyz(), MathLib::Quaternionf::identity(), aabb.getExtent().xyz());
            pushConstant.color = m_meshBoundsColor;
            pushConstant.meshNodeIndex = nodeIndex;
            cmd.pushConstant(&pushConstant, sizeof(pushConstant));
            cmd.drawIndexed(static_cast<uint32_t>(BoxIndices.size()), 1, 0, 0, 0);
        }
    }

    void drawMesh(TiRHI::CommandList& cmd, const TransfromDummy& t,
                  Ti::Assets::AssetPtr<const Ti::Assets::StaticMesh> staticMesh)
    {
        if (!staticMesh)
            return;

        TiRHI::DebugScope _(cmd, std::format("Draw {}", staticMesh->getName()));

        const bool useDynamicRendering = getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering);

        auto createOrGetPipeline = [&](std::optional<TiRHI::GraphicPipeline>& pipeline, std::string_view name,
                                       TiRHI::DescriptorSet& set, TiRHI::DescriptorSet& set2,
                                       TiRHI::PushConstant pushConstant,
                                       const std::vector<std::wstring>& define = {}) -> TiRHI::GraphicPipeline&
        {
            if (pipeline.has_value())
                return *pipeline;
            pipeline.emplace(compilePsoVertexFrag("Shaders/DrawIndirectExemple.hlsl"sv, L"baseColor.vert.spriv",
                                                  L"baseColor.pixel.spriv", define));

            pipeline->setName(std::string(name))
                .setDescriptorSetLayoutEntries(std::array{m_viewSet.asEntry(0), set.asEntry(1), set2.asEntry(2)})
                .setVertexBindingDescription(Ti::Rendering::StaticMesh::getVertexBindingDescription())
                .setVertexInputAttributeDescription(Ti::Rendering::StaticMesh::getVertexInputAttributeDescription())
                .setDepthTest(true)
                .setDepthCompareOp(TiRHI::CompareOp::Less);
            pipeline->setPushConstant(pushConstant);

            if (useDynamicRendering)
                pipeline->setRenderTarget(&m_renderTargets);
            else
                pipeline->setRenderPassDescritptor(&m_renderPassDescriptor);

            if (!pipeline->build())
            {
                TI_LOG_FATAL(Core, "Failed to build pipeline {}", pipeline->getName());
            }
            return *pipeline;
        };

        std::span<const Ti::Assets::AssetWeakRef<Ti::Assets::Material>> materials =
            staticMesh->getMaterials(); // if there an render thread make sure to
                                        // incremeent the counter of share ptr in
                                        // order to keep alve the ptr
        if (std::shared_ptr<Ti::Rendering::StaticMesh> renderStaticMesh = staticMesh->getStaticMesh())
        {
            auto& descriptorSetMesh = renderStaticMesh->getSet();

            const Ti::Rendering::GeometryPage geoPage = renderStaticMesh->getGeometryPage();
            if (geoPage.isValid())
            {
                const auto& meshNodesAssets = staticMesh->getSections();
                const auto& meshNodesNodes = staticMesh->getNodes();
                const std::span meshSection = renderStaticMesh->getMeshSection();

                switch (m_drawDriveMethod)
                {
                case DrawIndirect::DrawDriveMethod::Cpu:
                {
                    PushConstantCpuDrawDrivend pushConstant{};
                    pushConstant.model = t.model;
                    pushConstant.nodeIndex = 0;

                    TiRHI::DescriptorSet& materialSet =
                        materials[0].lock() ? materials[0].lock()->getRenderMaterial()->getDescriptorSet()
                                            : m_missingTextureSet;
                    cmd.bindPipeline(
                        createOrGetPipeline(m_meshPipeline, "Mesh Pipeline", materialSet, descriptorSetMesh,
                                            TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex,
                                                                .size = sizeof(PushConstantCpuDrawDrivend)}));
                    cmd.bindDescriptorSet(m_viewSet, 0);
                    cmd.bindVertexBuffer(0, geoPage.vertexPage.offset, getGeometryManager().getVertexBuffer());
                    cmd.bindIndexBuffer(getGeometryManager().getIndexBuffer(), geoPage.indexPage.offset,
                                        renderStaticMesh->getIndexType());
                    cmd.bindDescriptorSet(descriptorSetMesh, 2);

                    for (const auto& node : renderStaticMesh->getMeshNodes())
                    {
                        const auto& section = meshSection[node.meshSectionIndex];
                        Ti::Core::Bound::AxisAlignedBoundingBox aabbW =
                            Ti::Core::Bound::AxisAlignedBoundingBox::transform(
                                meshNodesAssets[node.meshSectionIndex].aabb,
                                t.model * meshNodesNodes[pushConstant.nodeIndex].modelMatrixL);

                        if (m_cloneCamera.frustumW.inside(aabbW.min, aabbW.max))
                        {
                            if (auto lockMaterial = materials[node.materialIndex].lock())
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
                            else
                            {
                                cmd.bindDescriptorSet(m_missingTextureSet, 1);
                            }
                            cmd.pushConstant(&pushConstant, sizeof(pushConstant));
                            cmd.drawIndexed(section.indexCount, 1, section.firstIndex, section.vertexOffset, 0);
                        }

                        pushConstant.nodeIndex++;
                    }
                }
                break;
                case DrawIndirect::DrawDriveMethod::CpuIndirect:
                {
                    /*
                    uint32_t nodeIndex = 0;

                    for (const auto& node : renderStaticMesh->getMeshNodes())
                    {
                        const auto& section = meshSection[node.meshSectionIndex];
                        Ti::Core::Bound::AxisAlignedBoundingBox aabbW =
                            Ti::Core::Bound::AxisAlignedBoundingBox::transform(
                                meshNodesAssets[node.meshSectionIndex].aabb,
                                m_meshModel * meshNodesNodes[nodeIndex++].modelMatrixL);

                        if (m_cloneCamera.frustumW.inside(aabbW.min, aabbW.max))
                        {
                        }
                    }

                    cmd.bindPipeline(createOrGetPipeline(
                        m_meshPipelineIndirect, "Mesh Pipeline Indirect", m_bindlessMaterialSet,
                        staticMeshResource->meshSet,
                        TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex,
                                            .size = sizeof(PushConstantCpuIndirect)},
                        std::vector{std::wstring(L"DRAW_INDIRECT_EXAMPLE_BINDLESS=1")}));

                    static_assert(sizeof(m_meshModel) == sizeof(PushConstantCpuIndirect));

                    cmd.bindDescriptorSet(m_viewSet, 0);
                    cmd.bindDescriptorSet(m_bindlessMaterialSet, 1);
                    cmd.bindDescriptorSet(staticMeshResource->meshSet, 2);
                    cmd.bindVertexBuffer(0, geoPage.vertexPage.offset,
                                         getGeometryManager().getVertexBuffer());
                    cmd.bindIndexBuffer(getGeometryManager().getIndexBuffer(), geoPage.indexPage.offset,
                                        renderStaticMesh->getIndexType());
                    cmd.pushConstant(&m_meshModel, sizeof(m_meshModel));
                    cmd.drawIndexedIndirect(m_meshIndirectDrawBuffer, 0ull,
                                            renderStaticMesh->getMeshNodes().size());*/
                }
                break;
                case DrawIndirect::DrawDriveMethod::GpuIndirect:
                    break;
                default:
                    break;
                }

                if (m_showMeshBounds && !renderStaticMesh->getMeshNodes().empty())
                {
                    drawMeshBounds(cmd, staticMesh, descriptorSetMesh,
                                   static_cast<uint32_t>(renderStaticMesh->getMeshNodes().size()), t);
                }
            }
        }
    }

    void drawForward(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain)
    {
        TiRHI::TimeStampScope stamp(cmd, "Forward Pass");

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

                // draw the frustum first
                drawCloneFrustum(cmd);

                // draw meshes
                if (m_meshes[static_cast<size_t>(MeshExemple::Sponza)].lock())
                    drawMesh(cmd, sponzaTransform, m_meshes[static_cast<size_t>(MeshExemple::Sponza)].lock());

                if (m_meshes[static_cast<size_t>(MeshExemple::StandfordDragon)].lock())
                    drawMesh(cmd, stanforDragonTransform,
                             m_meshes[static_cast<size_t>(MeshExemple::StandfordDragon)].lock());

                if (m_meshes[static_cast<size_t>(MeshExemple::Animal)].lock())
                    drawMesh(cmd, animalTransfrom, m_meshes[static_cast<size_t>(MeshExemple::Animal)].lock());

                if (useDynamicRendering)
                    cmd.endRendering();
                else
                    cmd.endRenderPass();
            }
        }
        cmd.transitionResource(m_sceneViewTexture, TiRHI::ResourceState::ShaderResource);
    }

    void onRecord(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain) final
    {
        drawForward(cmd, swapChain);
    }

    void setupDrawCloneFrustum()
    {
        m_drawCloneFrustum = TiRHI::GraphicPipeline(
            compilePsoVertexFrag("Shaders/DrawFrustum.hlsl"sv, L"drawFrustum.vert.spriv", L"drawFrustum.pixel.spriv"));

        m_drawCloneFrustum.setName(std::string("Draw Frsutum"))
            .setDepthTest(true)
            .setPrimitiveTopology(TiRHI::PrimitiveTopology::LineList)
            .setDepthCompareOp(TiRHI::CompareOp::Less);

        m_drawCloneFrustum.setPushConstant(
            TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex | TiRHI::ShaderStageFlags::Pixel,
                                .size = sizeof(CloneFrustumView)});
        const bool useDynamicRendering = getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering);

        if (useDynamicRendering)
            m_drawCloneFrustum.setRenderTarget(&m_renderTargets);
        else
            m_drawCloneFrustum.setRenderPassDescritptor(&m_renderPassDescriptor);

        if (!m_drawCloneFrustum.build())
        {
            TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_drawCloneFrustum.getName());
        }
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
