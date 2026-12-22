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
#include <unordered_map>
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
    struct VisibleNode
    {
        uint32_t nodeIndex;
        uint32_t instanceIndex;
    };

    // Matches DrawInstance in mesh.hlsl. Geometry offsets are in elements.
    struct DrawInstance
    {
        uint32_t modelIndex;
        uint32_t meshNodeIndex;
        uint32_t textureIndex;
        uint32_t firstMeshSection;
        uint32_t firstIndex;
        int32_t baseVertex;
    };
    static_assert(sizeof(DrawInstance) == 24);

    TiRHI::BufferRange wholeElements(TiRHI::Buffer& buffer)
    {
        // Geometry arenas can end with fewer bytes than one full structure.
        const auto size = buffer.getSize();
        return {.range = size - size % buffer.getStructureStride()};
    }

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
        , m_meshDraw(getDevice())
        , m_drawCloneFrustum(getDevice())
        , m_models(getDevice())
        , m_drawSet(getDevice())
        , m_instanceBuffer(getDevice())
        , m_indirectCpuBuffer(getDevice())
        , m_gpuDrivenCulling(getDevice())
    {
        // for now this is usless but one day it will be implemented
        // but need to have an double buffer class implemented first
        std::scoped_lock _(getRhiThread().lock());
        {
            pushRhiCommand(
                [this]([[maybe_unsed]] Ti::Rendering::RhiThread& thread)
                {
                    using Matrix = MathLib::Matrix4x4f;
                    m_instances.reserve(MaxIndirectDrawCount);
                    if (!m_models.setName("Mesh models")
                             .setSize(m_transforms.size() * sizeof(Matrix))
                             .setStructureStride(sizeof(Matrix))
                             .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                             .setMemory(TiRHI::BufferMemory::DeviceLocal)
                             .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                             .build())
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build model matrix buffer");
                    }

                    if (!m_instanceBuffer.setName("Draw instances")
                             .setSize(MaxIndirectDrawCount * sizeof(DrawInstance))
                             .setStructureStride(sizeof(DrawInstance))
                             .setUsage(TiRHI::BufferUsage::Structured | TiRHI::BufferUsage::CopyDestination)
                             .setMemory(TiRHI::BufferMemory::DeviceLocal)
                             .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                             .build())
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build draw instance buffer");
                    }

                    setupDrawSet(m_drawSet);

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
                    m_meshDraw.setupBounds(*this);
                });
        }
        // LOAD async meshes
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

    struct MeshDrawResources
    {
        explicit MeshDrawResources(TiRHI::Device& device)
            : boundsVertices(device)
            , boundsIndices(device)
        {
        }

        std::optional<TiRHI::GraphicPipeline> directPipeline;

        std::optional<TiRHI::GraphicPipeline> indirectPipeline;

        std::optional<TiRHI::GraphicPipeline> boundsPipeline;

        TiRHI::Buffer boundsVertices;

        TiRHI::Buffer boundsIndices;

        bool showBounds = false;

        std::array<float, 3> boundsColor{1.0f, 0.8f, 0.1f};

        void drawBoundsControls()
        {
            ImGui::Checkbox("Show mesh AABBs", &showBounds);
            ImGui::ColorEdit3("AABB color", boundsColor.data());
        }

        void setupBounds(DrawIndirect& sample)
        {
            if (!boundsVertices.setName("Mesh AABB Vertex Buffer")
                     .setSize(std::span(BoxVertices).size_bytes())
                     .setMemory(TiRHI::BufferMemory::DeviceLocal)
                     .setFrameMode(TiRHI::BufferFrameMode::Single)
                     .setUsage(TiRHI::BufferUsage::Vertex | TiRHI::BufferUsage::CopyDestination)
                     .build() ||
                !boundsIndices.setName("Mesh AABB Index Buffer")
                     .setSize(std::span(BoxIndices).size_bytes())
                     .setMemory(TiRHI::BufferMemory::DeviceLocal)
                     .setFrameMode(TiRHI::BufferFrameMode::Single)
                     .setUsage(TiRHI::BufferUsage::Index | TiRHI::BufferUsage::CopyDestination)
                     .build())
            {
                TI_LOG_FATAL(Rendering, "Failed to build mesh AABB geometry buffers");
            }

            sample.pushRhiOnRecordCommand(
                [this](TiRHI::Device&, TiRHI::CommandList& cmd)
                {
                    cmd.transitionResource(boundsVertices, TiRHI::ResourceState::CopyDestination);
                    cmd.uploadBuffer(boundsVertices, 0, std::as_bytes(std::span(BoxVertices)));
                    cmd.transitionResource(boundsVertices, TiRHI::ResourceState::VertexBuffer);

                    cmd.transitionResource(boundsIndices, TiRHI::ResourceState::CopyDestination);
                    cmd.uploadBuffer(boundsIndices, 0, std::as_bytes(std::span(BoxIndices)));
                    cmd.transitionResource(boundsIndices, TiRHI::ResourceState::IndexBuffer);
                });
        }

        void drawBounds(DrawIndirect& sample, TiRHI::CommandList& cmd)
        {
            if (!showBounds)
                return;

            TiRHI::DebugScope _(cmd, "Draw Mesh AABBs");
            if (!boundsPipeline)
            {
                boundsPipeline.emplace(
                    sample.compilePsoVertexFrag("Shaders/DrawIndirectExemple/DrawInstancedDrawDebug.hlsl"sv,
                                                L"drawMeshBounds.vert.spriv", L"drawMeshBounds.pixel.spriv"));

                auto& pipeline = *boundsPipeline;
                pipeline.setName("Mesh AABB Pipeline")
                    .setDescriptorSetLayoutEntries(std::array{sample.m_viewSet.asEntry(0)})
                    .setVertexBindingDescription(
                        std::array{TiRHI::VertexBindingDescription{.binding = 0,
                                                                   .stride = sizeof(BoundsVertex),
                                                                   .vertexInputRate = TiRHI::VertexInputRate::Vertex}})
                    .setVertexInputAttributeDescription(std::array{TiRHI::VertexInputAttributeDescription{
                        .binding = 0, .location = 0, .format = TiRHI::Format::R32G32B32Float, .offset = 0}})
                    .setPushConstant(
                        TiRHI::PushConstant{.flag = TiRHI::ShaderStageFlags::Vertex | TiRHI::ShaderStageFlags::Pixel,
                                            .size = sizeof(PushConstantBound)})
                    .setPrimitiveTopology(TiRHI::PrimitiveTopology::LineList)
                    .setDepthTest(false);

                if (sample.m_isUsingDynamicRendering)
                    pipeline.setRenderTarget(&sample.m_renderTargets);
                else
                    pipeline.setRenderPassDescritptor(&sample.m_renderPassDescriptor);

                if (!pipeline.build())
                {
                    TI_LOG_FATAL(Core, "Failed to build pipeline {}", pipeline.getName());
                }
            }

            PushConstantBound pushConstant{};

            cmd.bindPipeline(*boundsPipeline);
            cmd.bindDescriptorSet(sample.m_viewSet, 0);
            cmd.bindVertexBuffer(0, 0, boundsVertices);
            cmd.bindIndexBuffer(boundsIndices, 0, TiRHI::IndexType::UInt16);

            pushConstant.color = boundsColor;
            for (size_t i = 0; i < sample.m_meshes.size(); ++i)
            {
                auto mesh = sample.m_meshes[i].lock();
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
                        sections[node.meshSectionIndex].aabb, sample.m_transforms[i].model * node.modelMatrixL);
                    pushConstant.model = MathLib::trs(bounds.getCenter().xyz(), MathLib::Quaternionf::identity(),
                                                      bounds.getExtent().xyz());
                    pushConstant.meshNodeIndex =
                        j; // we used j because descriptor set of static mesh offset by there page alloc
                    cmd.pushConstant(&pushConstant, sizeof(pushConstant));
                    cmd.drawIndexed(static_cast<uint32_t>(BoxIndices.size()), 1, 0, 0, 0);
                }
            }
        }

    private:
        using BoundsVertex = std::array<float, 3>;

        static constexpr std::array<BoundsVertex, 8> BoxVertices{{
            {-1.0f, -1.0f, -1.0f},
            {1.0f, -1.0f, -1.0f},
            {-1.0f, 1.0f, -1.0f},
            {1.0f, 1.0f, -1.0f},
            {-1.0f, -1.0f, 1.0f},
            {1.0f, -1.0f, 1.0f},
            {-1.0f, 1.0f, 1.0f},
            {1.0f, 1.0f, 1.0f},
        }};

        static constexpr std::array<uint16_t, 24> BoxIndices{
            0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7,
        };

        struct alignas(16) PushConstantBound
        {
            MathLib::Matrix4x4f model = MathLib::Matrix4x4f{};
            std::array<float, 3> color;
            uint32_t meshNodeIndex;
        };
    } m_meshDraw;

    TiRHI::GraphicPipeline m_drawCloneFrustum;

    TiRHI::Buffer m_models;

    TiRHI::DescriptorSet m_drawSet;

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

    struct CullParameters
    {
        std::array<Ti::Core::Math::Plane, 6> planes;
        uint32_t instanceCount;
    };

    struct GpuDrivenCulling
    {
        TiRHI::Buffer visibleInstanceIndices;
        TiRHI::Buffer drawCount;
        TiRHI::Buffer commands;

        TiRHI::DescriptorSet inputs;
        TiRHI::DescriptorSet geometry;
        TiRHI::DescriptorSet outputs;
        TiRHI::DescriptorSet drawSet;

        std::optional<TiRHI::ComputePipeline> pipeline;
        std::optional<TiRHI::GraphicPipeline> graphics;

        explicit GpuDrivenCulling(TiRHI::Device& device)
            : visibleInstanceIndices(device)
            , drawCount(device)
            , commands(device)
            , inputs(device)
            , geometry(device)
            , outputs(device)
            , drawSet(device)
        {
        }
    } m_gpuDrivenCulling;

    void setupDrawSet(TiRHI::DescriptorSet& set, TiRHI::Buffer* visibleIndices = nullptr)
    {
        using Read = TiRHI::DescriptorSet::ReadOnlyBuffer;
        constexpr auto vertex = TiRHI::ShaderStageFlags::Vertex;
        set.setName(visibleIndices ? "GPU draw data" : "CPU draw data")
            .declare<Read>(vertex, 0)
            .declare<Read>(vertex, 1)
            .declare<Read>(vertex, 2);
        if (visibleIndices)
            set.declare<Read>(vertex, 3);
        if (!set.build())
            TI_LOG_FATAL(Rendering, "Failed to build draw data descriptor set");

        auto& nodes = getGeometryManager().getMeshNodeBuffer();
        // TODO THIS IS HORRIBLE SENTAX
        // Find another way of writtin
        set.write<Read>(0, {{&m_models, {}}})
            .write<Read>(1, {{&m_instanceBuffer, {}}})
            .write<Read>(2, {{&nodes, wholeElements(nodes)}});
        if (visibleIndices)
            set.write<Read>(3, {{visibleIndices, {}}});
    }

    void setupGpuCulling()
    {
        auto& gpu = m_gpuDrivenCulling;
        using Usage = TiRHI::BufferUsage;
        using Read = TiRHI::DescriptorSet::ReadOnlyBuffer;
        using Write = TiRHI::DescriptorSet::UnorderedAccessBuffer;
        constexpr auto compute = TiRHI::ShaderStageFlags::Compute;
        const auto buildBuffer =
            [](TiRHI::Buffer& buffer, const char* name, uint32_t stride, uint64_t count, Usage usage)
        {
            if (!buffer.setName(name)
                     .setSize(count * stride)
                     .setStructureStride(stride)
                     .setUsage(Usage::Structured | usage)
                     .setMemory(TiRHI::BufferMemory::DeviceLocal)
                     .setFrameMode(TiRHI::BufferFrameMode::PerFrame)
                     .build())
            {

                TI_LOG_FATAL(Rendering, "Failed to build {}", name);
            }
        };
        buildBuffer(gpu.visibleInstanceIndices, "Visible instances", sizeof(uint32_t), MaxIndirectDrawCount,
                    Usage::UnorderedAccess);
        buildBuffer(gpu.drawCount, "Visible draw count", sizeof(uint32_t), 1,
                    Usage::UnorderedAccess | Usage::CopyDestination | Usage::Indirect);
        buildBuffer(gpu.commands, "GPU draw commands", sizeof(TiRHI::DrawIndexedIndirectCommand), MaxIndirectDrawCount,
                    Usage::UnorderedAccess | Usage::Indirect);

        // Declare Culling Passe Layout
        if (!gpu.inputs.setName("Cull inputs").declare<Read>(compute, 0).declare<Read>(compute, 1).build() ||
            !gpu.geometry.setName("Cull geometry").declare<Read>(compute, 0).declare<Read>(compute, 1).build() ||
            !gpu.outputs.setName("Cull outputs")
                 .declare<Write>(compute, 0)
                 .declare<Write>(compute, 1)
                 .declare<Write>(compute, 2)
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build GPU culling descriptor sets");
        }

        gpu.inputs.write<Read>(0, {{&m_models, {}}}).write<Read>(1, {{&m_instanceBuffer, {}}});
        auto& sections = getGeometryManager().getMeshSectionBuffer();
        auto& nodes = getGeometryManager().getMeshNodeBuffer();

        // Global Meshes Data for culling
        gpu.geometry.write<Read>(0, {{&sections, wholeElements(sections)}})
            .write<Read>(1, {{&nodes, wholeElements(nodes)}});

        // Write output
        gpu.outputs.write<Write>(0, {{&gpu.visibleInstanceIndices, {}}})
            .write<Write>(1, {{&gpu.drawCount, {}}})
            .write<Write>(2, {{&gpu.commands, {}}});
        setupDrawSet(gpu.drawSet, &gpu.visibleInstanceIndices);

        const std::array entries{Compiler::ShaderEntryPoint{.stage = Compiler::ShaderStage::Compute,
                                                            .entryPoint = L"CSMain"sv,
                                                            .outPutModuleName = L"CullInstance.comp.spriv"sv}};
        auto& pipeline = gpu.pipeline.emplace(getDevice());
        std::vector compiledShader =
            compileShader((fs::path(TITANIUM_RESOURCE_DIR) / "Shaders/DrawIndirectExemple/CullInstance.hlsl")
                              .generic_string()
                              .c_str(),
                          entries);
        for (auto& module : compiledShader)
            pipeline.addModule(module.stage, std::move(module.data), std::move(module.entryPoint));

        if (!pipeline.setName("Cull mesh sections")
                 .setDescriptorSetLayoutEntries(
                     std::array{gpu.inputs.asEntry(0), gpu.geometry.asEntry(1), gpu.outputs.asEntry(2)})
                 .setPushConstant(TiRHI::PushConstant{.flag = compute, .size = sizeof(CullParameters)})
                 .build())
        {
            TI_LOG_FATAL(Rendering, "Failed to build GPU culling pipeline");
        }
    }

    void recordGpuCulling(TiRHI::CommandList& cmd)
    {
        TiRHI::DebugScope scope(cmd, "Cull mesh sections", std::array{1.0f, 0.0f, 1.0f, 1.0f});
        auto& gpu = m_gpuDrivenCulling;
        if (!gpu.pipeline)
            setupGpuCulling();

        static constexpr uint32_t LocalSize = 64;

        TiRHI::TimeStampScope stamp(cmd, "Culling Instance");
        using State = TiRHI::ResourceState;
        constexpr std::array<uint32_t, 1> zero{0};
        cmd.transitionResource(gpu.drawCount, State::CopyDestination);
        cmd.uploadBuffer(gpu.drawCount, 0, std::as_bytes(std::span(zero)));
        cmd.transitionResource(gpu.drawCount, State::UnorderedAccess);
        cmd.transitionResource(gpu.commands, State::UnorderedAccess);
        cmd.transitionResource(gpu.visibleInstanceIndices, State::UnorderedAccess);

        CullParameters params{m_cloneCamera.frustumW.getPlanes(), static_cast<uint32_t>(m_instances.size())};
        cmd.bindPipeline(*gpu.pipeline);
        cmd.bindDescriptorSet(gpu.inputs, 0);
        cmd.bindDescriptorSet(gpu.geometry, 1);
        cmd.bindDescriptorSet(gpu.outputs, 2);
        cmd.pushConstant(&params, sizeof(params));
        cmd.dispatch((params.instanceCount + LocalSize - 1) / LocalSize);

        cmd.transitionResource(gpu.commands, State::IndirectArgument);
        cmd.transitionResource(gpu.drawCount, State::IndirectArgument);
        cmd.transitionResource(gpu.visibleInstanceIndices, State::ShaderResource);
    }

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
        if (getDevice().isUsing(TiRHI::AdapterFeatures::DrawIndirect) &&
            getDevice().isUsing(TiRHI::AdapterFeatures::BindlessSet))
        {
            constexpr const char* drawMethods[] = {"CPU", "CPU Indirect", "GPU Indirect"};
            int currentMethod = static_cast<int>(m_drawDriveMethod);

            if (ImGui::Combo("Draw method", &currentMethod, drawMethods, IM_ARRAYSIZE(drawMethods)))
            {
                m_drawDriveMethod = static_cast<DrawDriveMethod>(currentMethod);
            }
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f),
                               "Indirect drawing requires DrawIndirect and BindlessSet.");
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
            m_meshDraw.drawBoundsControls();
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
        CameraExemple::onRender();
    }

    TiRHI::GraphicPipeline& createOrGetPipeline(std::optional<TiRHI::GraphicPipeline>& pipeline, std::string_view name,
                                                TiRHI::DescriptorSet& set, TiRHI::DescriptorSet& set2,
                                                TiRHI::PushConstant pushConstant,
                                                const std::vector<std::wstring>& define = {})
    {
        if (pipeline.has_value())
            return *pipeline;
        pipeline.emplace(compilePsoVertexFrag("Shaders/DrawIndirectExemple/DrawIndirectExemple.hlsl"sv,
                                              L"baseColor.vert.spriv", L"baseColor.pixel.spriv", define));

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

    void updateTextureSet(std::vector<TiRHI::Texture*> textures)
    {
        if (textures == m_textures)
            return;

        // A changed array length requires matching layouts in both indirect pipelines.
        if (m_textures.size() != textures.size())
        {
            m_meshDraw.indirectPipeline.reset();
            m_gpuDrivenCulling.graphics.reset();
        }

        m_textures = textures;
        auto& set = m_textureSet.emplace(getDevice());
        constexpr auto pixel = TiRHI::ShaderStageFlags::Pixel;
        if (!set.setName("Indirect materials")
                 .setType(TiRHI::DescriptorSetType::Bindless)
                 .declare<TiRHI::DescriptorSet::SampledImage>(pixel, 0, static_cast<uint32_t>(textures.size()))
                 .declare<TiRHI::DescriptorSet::SamplerBinding>(pixel, 1)
                 .build())
            TI_LOG_FATAL(Rendering, "Failed to build indirect material set");
        set.write<TiRHI::DescriptorSet::SampledImage>(0, std::move(textures))
            .write<TiRHI::DescriptorSet::SamplerBinding>(1, {&m_samplerNearestRepeat->getRhiSampler()});
    }

    void drawIndirect(TiRHI::CommandList& cmd)
    {
        if (m_instances.empty())
            return;
        const bool gpu = m_drawDriveMethod == DrawDriveMethod::GpuIndirect;
        auto& culling = m_gpuDrivenCulling;
        auto& drawSet = gpu ? culling.drawSet : m_drawSet;
        auto& graphics = gpu ? culling.graphics : m_meshDraw.indirectPipeline;
        if (!graphics)
        {
            using Mesh = Ti::Rendering::StaticMesh;
            std::vector<std::wstring> defines{L"DRAW_INDIRECT_EXAMPLE_BINDLESS=1"};
            if (gpu)
                defines.emplace_back(L"GPU_CULLING=1");
            constexpr auto vertexProfile = L"vs_6_8";
            auto& pipeline = graphics.emplace(compilePsoVertexFrag(
                "Shaders/DrawIndirectExemple/DrawIndirectExemple.hlsl"sv,
                gpu ? L"gpuIndirect.vert.spriv" : L"indirect.vert.spriv",
                gpu ? L"gpuIndirect.pixel.spriv" : L"indirect.pixel.spriv", defines, vertexProfile));
            pipeline.setName(gpu ? "GPU indirect" : "CPU indirect")
                .setDescriptorSetLayoutEntries(
                    std::array{m_viewSet.asEntry(0), m_textureSet->asEntry(1), drawSet.asEntry(2)})
                .setVertexBindingDescription(Mesh::getVertexBindingDescription())
                .setVertexInputAttributeDescription(Mesh::getVertexInputAttributeDescription())
                .setDepthTest(true)
                .setDepthCompareOp(TiRHI::CompareOp::Less);
            if (m_isUsingDynamicRendering)
                pipeline.setRenderTarget(&m_renderTargets);
            else
                pipeline.setRenderPassDescritptor(&m_renderPassDescriptor);
            if (!pipeline.build())
                TI_LOG_FATAL(Rendering, "Failed to build indirect pipeline");
        }
        cmd.bindPipeline(*graphics);
        cmd.bindDescriptorSet(m_viewSet, 0);
        cmd.bindDescriptorSet(*m_textureSet, 1);
        cmd.bindDescriptorSet(drawSet, 2);
        cmd.bindVertexBuffer(0, 0, getGeometryManager().getVertexBuffer());
        cmd.bindIndexBuffer(getGeometryManager().getIndexBuffer(), 0, TiRHI::IndexType::UInt32);
        if (gpu)
            cmd.drawIndexedIndirectCount(culling.commands, 0, culling.drawCount, 0,
                                         static_cast<uint32_t>(m_instances.size()));
        else
            cmd.drawIndexedIndirect(m_indirectCpuBuffer, 0, static_cast<uint32_t>(m_indirectCommands.size()));
    }

    void prepareDraws(TiRHI::CommandList& cmd)
    {
        const bool indirect = m_drawDriveMethod != DrawDriveMethod::Cpu;
        const bool gpu = m_drawDriveMethod == DrawDriveMethod::GpuIndirect;
        m_indirectCommands.clear();
        m_instances.clear();
        std::array<MathLib::Matrix4x4f, static_cast<size_t>(MeshExemple::Count)> models;
        for (size_t i = 0; i < models.size(); ++i)
            models[i] = m_transforms[i].model;

        std::vector<TiRHI::Texture*> textures;
        std::unordered_map<TiRHI::Texture*, uint32_t> textureSlots;
        constexpr uint32_t missingIndex = 0;
        if (indirect)
        {
            m_indirectCommands.reserve(MaxIndirectDrawCount);
            textures.push_back(&m_misingTexture);
            textureSlots.emplace(&m_misingTexture, missingIndex);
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
                    const auto [slot, inserted] =
                        textureSlots.try_emplace(image, static_cast<uint32_t>(textures.size()));
                    if (inserted)
                        textures.push_back(image);
                    textureIndices.push_back(slot->second);
                }
            }
            const auto& nodes = mesh->getNodes();
            const auto& sections = mesh->getSections();
            const auto& renderNodes = renderMesh->getMeshNodes();
            const auto renderSections = renderMesh->getMeshSection();
            // In page offset and size are in bytes
            const auto firstIndex = static_cast<uint32_t>(page.indexPage.offset / sizeof(uint32_t));
            const int32_t baseVertex =
                static_cast<int32_t>(page.vertexPage.offset / sizeof(Ti::Rendering::StaticMesh::Vertex));
            const uint32_t firstNode =
                static_cast<uint32_t>(page.meshNodesPage.offset / sizeof(Ti::Rendering::MeshNode));
            const uint32_t firstSection =
                static_cast<uint32_t>(page.meshSectionPage.offset / sizeof(Ti::Rendering::MeshSection));
            for (uint32_t j = 0; j < renderNodes.size() && m_instances.size() < MaxIndirectDrawCount; ++j)
            {
                const auto& node = renderNodes[j];
                if (!gpu)
                {
                    const auto world = models[i] * nodes[j].modelMatrixL;
                    const auto bounds =
                        Ti::Core::Bound::AxisAlignedBoundingBox::transform(sections[node.meshSectionIndex].aabb, world);
                    if (!m_cloneCamera.frustumW.inside(bounds.min, bounds.max))
                        continue;
                }

                const auto instanceIndex = static_cast<uint32_t>(m_instances.size());
                const auto textureIndex =
                    node.materialIndex < textureIndices.size() ? textureIndices[node.materialIndex] : missingIndex;
                m_instances.push_back(
                    {static_cast<uint32_t>(i), firstNode + j, textureIndex, firstSection, firstIndex, baseVertex});
                if (!indirect)
                    m_visibleNodes[i].push_back({j, instanceIndex});
                else if (!gpu)
                {
                    const auto& section = renderSections[node.meshSectionIndex];
                    m_indirectCommands.push_back({section.indexCount, 1, firstIndex + section.firstIndex,
                                                  baseVertex + section.vertexOffset, instanceIndex});
                }
            }
        }

        if (m_instances.empty())
            return;

        if (indirect)
            updateTextureSet(std::move(textures));

        cmd.transitionResource(m_models, TiRHI::ResourceState::CopyDestination);
        cmd.uploadBuffer(m_models, 0, std::as_bytes(std::span(models)));
        cmd.transitionResource(m_models, TiRHI::ResourceState::ShaderResource);
        cmd.transitionResource(m_instanceBuffer, TiRHI::ResourceState::CopyDestination);
        cmd.uploadBuffer(m_instanceBuffer, 0, std::as_bytes(std::span(m_instances)));
        cmd.transitionResource(m_instanceBuffer, TiRHI::ResourceState::ShaderResource);

        if (gpu)
            recordGpuCulling(cmd);

        if (!m_indirectCommands.empty())
        {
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
            m_meshDraw.directPipeline, "Mesh Pipeline", materialSet, m_drawSet,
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
            cmd.pushConstant(&visible.instanceIndex, sizeof(visible.instanceIndex));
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
                case DrawIndirect::DrawDriveMethod::GpuIndirect:
                    drawIndirect(cmd);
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

                default:
                    break;
                }

                m_meshDraw.drawBounds(*this, cmd);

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
        prepareDraws(cmd);
        drawForward(cmd, swapChain);
    }

    void setupDrawCloneFrustum()
    {
        m_drawCloneFrustum = TiRHI::GraphicPipeline(compilePsoVertexFrag(
            "Shaders/DrawIndirectExemple/DrawFrustum.hlsl"sv, L"drawFrustum.vert.spriv", L"drawFrustum.pixel.spriv"));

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
