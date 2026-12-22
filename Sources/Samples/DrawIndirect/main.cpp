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
#include <vector>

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

    struct VisibleNode
    {
        uint32_t nodeIndex;
        uint32_t matrixIndex;
    };

    struct DrawInstance
    {
        uint32_t textureIndex;
    };

    constexpr uint32_t MaxTextures = 64;
    static constexpr uint64_t MaxIndirectDrawCount = 4096;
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
        , m_isUsingDynamicRendering(getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
        , m_depthTexture(getDevice())
        , m_renderTargets(getDevice())
        , m_renderPassDescriptor(getDevice())
        , m_meshBoundsVertexBuffer(getDevice())
        , m_meshBoundsIndexBuffer(getDevice())
        , m_drawCloneFrustum(getDevice())
        , m_matrixBuffer(getDevice())
        , m_drawSet(getDevice())
        , m_instanceBuffer(getDevice())
        , m_indirectCpuBuffer(getDevice())
    {

        std::scoped_lock _(getRhiThread().lock());
        {
            pushRhiCommand(
                [this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread)
                {
                    using Matrix = MathLib::Matrix4x4f;
                    using ReadOnlyBuffer = TiRHI::DescriptorSet::ReadOnlyBuffer;
                    m_worldMatrices.reserve(MaxIndirectDrawCount);
                    if (!m_matrixBuffer.setName("Visible world matrices")
                             .setSize(MaxIndirectDrawCount * sizeof(Matrix))
                             .setStructureStride(sizeof(Matrix))
                             .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                             .setMemory(TiRHI::BufferMemory::DeviceLocal)
                             .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                             .build())
                        TI_LOG_FATAL(Rendering, "Failed to build world matrix buffer");

                    if (!m_instanceBuffer.setName("Indirect instances")
                             .setSize(MaxIndirectDrawCount * sizeof(DrawInstance))
                             .setStructureStride(sizeof(DrawInstance))
                             .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                             .setMemory(TiRHI::BufferMemory::DeviceLocal)
                             .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                             .build())
                        TI_LOG_FATAL(Rendering, "Failed to build indirect instance buffer");

                    if (!m_drawSet.setName("Draw data")
                             .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 0)
                             .declare<ReadOnlyBuffer>(TiRHI::ShaderStageFlags::Vertex, 1)
                             .build())
                        TI_LOG_FATAL(Rendering, "Failed to build draw data descriptor set");
                    m_drawSet.write<ReadOnlyBuffer>(0, ReadOnlyBuffer::ValueType{{&m_matrixBuffer, {}}})
                        .write<ReadOnlyBuffer>(1, ReadOnlyBuffer::ValueType{{&m_instanceBuffer, {}}});

                    if (!m_indirectCpuBuffer.setName("IndirectCpuBuffer")
                             .setSize(MaxIndirectDrawCount * sizeof(TiRHI::DrawIndexedIndirectCommand))
                             .setUsage(TiRHI::BufferUsage::Indirect | TiRHI::BufferUsage::CopyDestination)
                             .setMemory(TiRHI::BufferMemory::DeviceLocal)
                             .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                             .build())
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build {}", m_indirectCpuBuffer.getName());
                    }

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

    bool m_isUsingDynamicRendering = false;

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

    TiRHI::Buffer m_matrixBuffer;

    TiRHI::DescriptorSet m_drawSet;

    std::vector<MathLib::Matrix4x4f> m_worldMatrices;

    TiRHI::Buffer m_instanceBuffer;

    TiRHI::Buffer m_indirectCpuBuffer;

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

    std::array<TransfromDummy, static_cast<size_t>(MeshExemple::Count)> m_transforms;

    struct CloneCamera
    {
        Ti::Core::Camera camera;
        Ti::Core::Frustum frustumW;
        MathLib::Vector3f frustumColor{1.0f, 1.0f, 1.0f};
        bool freezeCloneCamera = false;
    };

    CloneCamera m_cloneCamera;

    std::array<std::vector<VisibleNode>, static_cast<size_t>(MeshExemple::Count)> m_visibleNodes;

    std::vector<TiRHI::DrawIndexedIndirectCommand> m_indirectCommands;

    std::vector<DrawInstance> m_instances;

    std::optional<TiRHI::DescriptorSet> m_textureSet;

    std::vector<TiRHI::Texture*> m_textures;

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
                }
                request.reset();
            }
        }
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
                printTransform(m_transforms[0]);

                ImGui::Text("Dragon");
                printTransform(m_transforms[1]);

                ImGui::Text("Animal");
                printTransform(m_transforms[2]);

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

        for (auto& t : m_transforms)
            t.computeModel();
    }

    void onRender()
    {
        // CameraExemple::onRender();
        if (std::byte* ptr = m_viewConstantBuffer.beginDynamicUpdate())
        {
            ViewBuffer* viewBuffer = reinterpret_cast<ViewBuffer*>(ptr);
            viewBuffer->projection = m_camera.getProjection();
            viewBuffer->view = m_camera.getView();
            viewBuffer->viewProjection = m_camera.getViewProjection();

            float* furstumPlanePtr = &viewBuffer->planes[0][0];
            const float* furstumPlanePtrCpu = reinterpret_cast<const float*>(&m_cloneCamera.frustumW.getPlanes()[0]);

            std::memcpy(furstumPlanePtr, furstumPlanePtrCpu, sizeof(Ti::Core::Math::Plane) * 6);

            m_viewConstantBuffer.endDynamicUpdate();
        }
    }

    TiRHI::GraphicPipeline& createOrGetPipeline(std::optional<TiRHI::GraphicPipeline>& pipeline, std::string_view name,
                                                TiRHI::DescriptorSet& set, TiRHI::DescriptorSet& set2,
                                                TiRHI::PushConstant pushConstant,
                                                const std::vector<std::wstring>& define = {})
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

        if (m_isUsingDynamicRendering)
            pipeline->setRenderTarget(&m_renderTargets);
        else
            pipeline->setRenderPassDescritptor(&m_renderPassDescriptor);

        if (!pipeline->build())
        {
            TI_LOG_FATAL(Core, "Failed to build pipeline {}", pipeline->getName());
        }
        return *pipeline;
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
                 .setMemory(TiRHI::BufferMemory::DeviceLocal)
                 .setFrameMode(TiRHI::BufferFrameMode::Single)
                 .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::CopyDestination)
                 .build() ||
            !m_meshBoundsIndexBuffer.setName("Mesh AABB Index Buffer")
                 .setSize(std::span(BoxIndices).size_bytes())
                 .setMemory(TiRHI::BufferMemory::DeviceLocal)
                 .setFrameMode(TiRHI::BufferFrameMode::Single)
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

    void drawMeshBounds(TiRHI::CommandList& cmd)
    {
        TiRHI::DebugScope _(cmd, "Draw Mesh AABBs");
        if (!m_meshBoundsPipeline)
        {
            m_meshBoundsPipeline.emplace(compilePsoVertexFrag(
                "Shaders/DrawInstancedDrawDebug.hlsl"sv, L"drawMeshBounds.vert.spriv", L"drawMeshBounds.pixel.spriv"));

            auto& pipeline = *m_meshBoundsPipeline;
            pipeline.setName("Mesh AABB Pipeline")
                .setDescriptorSetLayoutEntries(std::array{m_viewSet.asEntry(0)})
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
        cmd.bindVertexBuffer(0, 0, m_meshBoundsVertexBuffer);
        cmd.bindIndexBuffer(m_meshBoundsIndexBuffer, 0, TiRHI::IndexType::UInt16);

        pushConstant.color = m_meshBoundsColor;
        for (size_t i = 0; i < m_meshes.size(); ++i)
        {
            auto mesh = m_meshes[i].lock();
            if (!mesh)
                continue;
            const auto renderMesh = mesh->getStaticMesh();
            if (!renderMesh || !renderMesh->getGeometryPage().isValid())
                continue;

            const auto& nodes = mesh->getNodes();
            const auto& sections = mesh->getSections();
            for (uint32_t j = 0; j < nodes.size(); ++j)
            {
                const auto& node = nodes[j];
                const auto bounds = Ti::Core::Bound::AxisAlignedBoundingBox::transform(
                    sections[node.meshSectionIndex].aabb, m_transforms[i].model * node.modelMatrixL);
                pushConstant.model =
                    MathLib::trs(bounds.getCenter().xyz(), MathLib::Quaternionf::identity(), bounds.getExtent().xyz());
                pushConstant.meshNodeIndex = j;
                cmd.pushConstant(&pushConstant, sizeof(pushConstant));
                cmd.drawIndexed(static_cast<uint32_t>(BoxIndices.size()), 1, 0, 0, 0);
            }
        }
    }

    void updateTextureSet(const std::vector<TiRHI::Texture*>& textures)
    {
        if (textures == m_textures)
            return;
        m_textures = textures;
        auto& set = m_textureSet.emplace(getDevice());
        if (!set.setName("Indirect materials")
                 .declare<TiRHI::DescriptorSet::SampledImage>(TiRHI::ShaderStageFlags::Pixel, 0, MaxTextures)
                 .declare<TiRHI::DescriptorSet::SamplerBinding>(TiRHI::ShaderStageFlags::Pixel, 1)
                 .build())
            TI_LOG_FATAL(Rendering, "Failed to build indirect material set");
        auto images = textures;
        images.resize(MaxTextures, &m_misingTexture);
        set.write<TiRHI::DescriptorSet::SampledImage>(0, std::move(images))
            .write<TiRHI::DescriptorSet::SamplerBinding>(1, {&m_samplerNearestRepeat->getRhiSampler()});
    }

    void drawCpuIndirect(TiRHI::CommandList& cmd)
    {
        if (m_indirectCommands.empty())
            return;

        if (!m_meshPipelineIndirect)
        {
            using Mesh = Ti::Rendering::StaticMesh;

            auto& pipeline = m_meshPipelineIndirect.emplace(compilePsoVertexFrag(
                "Shaders/DrawIndirectExemple.hlsl"sv, L"indirect.vert.spriv", L"indirect.pixel.spriv",
                {L"DRAW_INDIRECT_EXAMPLE_BINDLESS=1", std::format(L"MAX_TEXTURES={}", MaxTextures)}));
            pipeline.setName("CPU indirect")
                .setDescriptorSetLayoutEntries(
                    std::array{m_viewSet.asEntry(0), m_textureSet->asEntry(1), m_drawSet.asEntry(2)})
                .setVertexBindingDescription(Mesh::getVertexBindingDescription())
                .setVertexInputAttributeDescription(Mesh::getVertexInputAttributeDescription())
                .setDepthTest(true)
                .setDepthCompareOp(TiRHI::CompareOp::Less);
            if (m_isUsingDynamicRendering)
                pipeline.setRenderTarget(&m_renderTargets);
            else
                pipeline.setRenderPassDescritptor(&m_renderPassDescriptor);
            if (!pipeline.build())
                TI_LOG_FATAL(Rendering, "Failed to build CPU indirect pipeline");
        }
        cmd.bindPipeline(*m_meshPipelineIndirect);
        cmd.bindDescriptorSet(m_viewSet, 0);
        cmd.bindDescriptorSet(*m_textureSet, 1);
        cmd.bindDescriptorSet(m_drawSet, 2);
        cmd.bindVertexBuffer(0, 0, getGeometryManager().getVertexBuffer());
        cmd.bindIndexBuffer(getGeometryManager().getIndexBuffer(), 0, TiRHI::IndexType::UInt32);
        cmd.drawIndexedIndirect(m_indirectCpuBuffer, 0, static_cast<uint32_t>(m_indirectCommands.size()));
    }

    void prepareCpuDraws(TiRHI::CommandList& cmd)
    {
        const bool indirect = m_drawDriveMethod == DrawDriveMethod::CpuIndirect;
        m_indirectCommands.clear();
        m_instances.clear();
        m_worldMatrices.clear();
        std::vector<TiRHI::Texture*> textures;
        if (indirect)
        {
            m_indirectCommands.reserve(MaxIndirectDrawCount);
            m_instances.reserve(MaxIndirectDrawCount);
            textures.push_back(&m_misingTexture);
        }

        for (size_t i = 0; i < m_meshes.size(); ++i)
        {
            m_visibleNodes[i].clear();
            auto mesh = m_meshes[i].lock();
            if (!mesh)
                continue;
            auto renderMesh = mesh->getStaticMesh();
            if (!renderMesh || !renderMesh->getGeometryPage().isValid())
                continue;

            const auto page = renderMesh->getGeometryPage();
            std::vector<uint32_t> textureIndices;
            if (indirect)
            {
                for (const auto& ref : mesh->getMaterials())
                {
                    auto material = ref.lock();
                    auto baseColor = material ? material->getBaseColor().lock() : nullptr;
                    auto texture = baseColor ? baseColor->getTexture() : nullptr;
                    auto* image = texture ? &texture->getRhiTexture() : &m_misingTexture;
                    auto index = std::ranges::find(textures, image) - textures.begin();
                    if (index == textures.size() && textures.size() < MaxTextures)
                        textures.push_back(image);
                    textureIndices.push_back(index < MaxTextures ? static_cast<uint32_t>(index) : 0);
                }
            }
            const auto& nodes = mesh->getNodes();
            const auto& sections = mesh->getSections();
            const auto& renderNodes = renderMesh->getMeshNodes();
            const auto renderSections = renderMesh->getMeshSection();
            for (uint32_t j = 0; j < renderNodes.size(); ++j)
            {
                if (m_worldMatrices.size() >= MaxIndirectDrawCount)
                    break;
                const auto sectionIndex = renderNodes[j].meshSectionIndex;
                const auto world = m_transforms[i].model * nodes[j].modelMatrixL;
                const auto bounds =
                    Ti::Core::Bound::AxisAlignedBoundingBox::transform(sections[sectionIndex].aabb, world);
                if (!m_cloneCamera.frustumW.inside(bounds.min, bounds.max))
                    continue;

                const auto matrixIndex = static_cast<uint32_t>(m_worldMatrices.size());
                m_worldMatrices.push_back(world);
                if (!indirect)
                {
                    m_visibleNodes[i].push_back({j, matrixIndex});
                    continue;
                }

                // Both geometry buffers are bound at zero for the entire batch.
                const auto& section = renderSections[sectionIndex];
                const auto firstIndex = static_cast<uint32_t>(page.indexPage.offset / sizeof(uint32_t));
                const auto baseVertex =
                    static_cast<int32_t>(page.vertexPage.offset / sizeof(Ti::Rendering::StaticMesh::Vertex));
                const auto material = renderNodes[j].materialIndex;
                // Append one command per visible matrix so DrawIndex is the matrix index.
                const auto drawIndex = static_cast<uint32_t>(m_indirectCommands.size());
                m_indirectCommands.push_back({section.indexCount, 1, firstIndex + section.firstIndex,
                                              baseVertex + section.vertexOffset, drawIndex});
                m_instances.push_back({material < textureIndices.size() ? textureIndices[material] : 0u});
            }
        }

        if (m_worldMatrices.empty())
            return;

        cmd.transitionResource(m_matrixBuffer, TiRHI::ResourceState::CopyDestination);
        cmd.uploadBuffer(m_matrixBuffer, 0, std::as_bytes(std::span(m_worldMatrices)));
        cmd.transitionResource(m_matrixBuffer, TiRHI::ResourceState::ShaderResource);

        if (!m_indirectCommands.empty())
        {
            updateTextureSet(textures);
            cmd.transitionResource(m_instanceBuffer, TiRHI::ResourceState::CopyDestination);
            cmd.uploadBuffer(m_instanceBuffer, 0, std::as_bytes(std::span(m_instances)));
            cmd.transitionResource(m_instanceBuffer, TiRHI::ResourceState::ShaderResource);
            cmd.transitionResource(m_indirectCpuBuffer, TiRHI::ResourceState::CopyDestination);
            cmd.uploadBuffer(m_indirectCpuBuffer, 0, std::as_bytes(std::span(m_indirectCommands)));
            cmd.transitionResource(m_indirectCpuBuffer, TiRHI::ResourceState::IndirectArgument);
        }
    }

    void drawMeshCpu(TiRHI::CommandList& cmd, size_t i, Ti::Assets::AssetPtr<const Ti::Assets::StaticMesh> staticMesh)
    {
        const auto& visibleNodes = m_visibleNodes[i];
        if (visibleNodes.empty())
            return;
        auto renderStaticMesh = staticMesh->getStaticMesh();
        if (!renderStaticMesh || !renderStaticMesh->getGeometryPage().isValid())
            return;

        TiRHI::DebugScope _(cmd, std::format("Draw {}", staticMesh->getName()));
        const auto materials = staticMesh->getMaterials();
        const auto geoPage = renderStaticMesh->getGeometryPage();
        const auto nodes = renderStaticMesh->getMeshNodes();
        const auto sections = renderStaticMesh->getMeshSection();
        auto material = materials[nodes[visibleNodes.front().nodeIndex].materialIndex].lock();
        auto renderMaterial = material ? material->getRenderMaterial() : nullptr;
        auto& materialSet = renderMaterial ? renderMaterial->getDescriptorSet() : m_missingTextureSet;
        cmd.bindPipeline(createOrGetPipeline(
            m_meshPipeline, "Mesh Pipeline", materialSet, m_drawSet,
            TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex, .size = sizeof(uint32_t)}));
        cmd.bindDescriptorSet(m_viewSet, 0);
        cmd.bindVertexBuffer(0, geoPage.vertexPage.offset, getGeometryManager().getVertexBuffer());
        cmd.bindIndexBuffer(getGeometryManager().getIndexBuffer(), geoPage.indexPage.offset,
                            renderStaticMesh->getIndexType());
        cmd.bindDescriptorSet(m_drawSet, 2);
        for (auto visible : visibleNodes)
        {
            const auto& node = nodes[visible.nodeIndex];
            material = materials[node.materialIndex].lock();
            renderMaterial = material ? material->getRenderMaterial() : nullptr;
            cmd.bindDescriptorSet(renderMaterial ? renderMaterial->getDescriptorSet() : m_missingTextureSet, 1);
            cmd.pushConstant(&visible.matrixIndex, sizeof(visible.matrixIndex));
            const auto& section = sections[node.meshSectionIndex];
            cmd.drawIndexed(section.indexCount, 1, section.firstIndex, section.vertexOffset, 0);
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

                switch (m_drawDriveMethod)
                {
                case DrawIndirect::DrawDriveMethod::CpuIndirect:
                    drawCpuIndirect(cmd);
                    break;
                case DrawIndirect::DrawDriveMethod::Cpu:
                    for (size_t i = 0; i < static_cast<size_t>(MeshExemple::Count); i++)
                    {
                        if (auto mesh = m_meshes[i].lock())
                        {
                            drawMeshCpu(cmd, i, mesh);
                        }
                    }
                    break;
                case DrawIndirect::DrawDriveMethod::GpuIndirect:
                    break;
                default:
                    break;
                }

                if (m_showMeshBounds)
                    drawMeshBounds(cmd);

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
        if (m_drawDriveMethod != DrawDriveMethod::GpuIndirect)
            prepareCpuDraws(cmd);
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

        if (m_isUsingDynamicRendering)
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
