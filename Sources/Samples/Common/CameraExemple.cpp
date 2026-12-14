#include <Common/CameraExemple.hpp>

#include <span>
#include <Imgui.h>
#include <Assets/ModelImporter.hpp>
#include <Assets/Image.hpp>
#include <Assets/Texture.hpp>
#include <Assets/Sampler.hpp>

namespace Ti::Common
{

    CameraExemple::CameraExemple(std::string name, std::vector<TiRHI::AdapterFeatures> featuresToEnable)
        : Ti::Common::Exemple(std::move(name), std::move(featuresToEnable))
        , m_sceneViewTexture(getDevice())
        , m_viewConstantBuffer(getDevice())
        , m_viewSet(getDevice())
        , m_sceneViewDescriptorSet(getDevice())
        , m_drawTextureToScreenTriangle(getDevice())
        , m_misingTexture(getDevice())
        , m_misingTexture2(getDevice())
        , m_missingTextureSet(getDevice())
    {
        m_camera.setNear(0.1f).setFar(1000.0f).setFov(1.39626f);
        m_camera.setAspectRatio(static_cast<float>(getWindow().getWidth()) /
                                static_cast<float>(getWindow().getHeight()));
        m_camera.handleDirty();

        {
            std::scoped_lock _(getRhiThread().lock());

            getRhiThread().pushRhiCommand(
                [this](Rendering::RhiThread& thread)
                {
                    const bool success = m_viewConstantBuffer.setName("ViewConstantBuffer")
                                             .setUpdateMode(TiRHI::BufferUpdateMode::Dynamic)
                                             .setUsage(TiRHI::BufferUsage::Constant)
                                             .setSize(getDevice().alignConstantBuffer(sizeof(m_viewBuffer)))
                                             .build();

                    if (!success)
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build ConstantBuffer Buffer");
                        return;
                    }
                });
        }

        setupSampler();
        setupSceneView();
        setupDrawSceneViewPipeline();
        loadTexture("Texture/MissingTexture.png", m_misingTexture);
        loadTexture("Texture/DiamondOre.png", m_misingTexture2);

        {
            std::scoped_lock _(getRhiThread().lock());
            getRhiThread().pushRhiCommand(
                [this](Rendering::RhiThread& thread)
                {
                    bool success =
                        m_viewSet.declare<TiRHI::DescriptorSet::ConstantBuffer>(TiRHI::ShaderStageFlags::Vertex, 1)
                            .setName("View Set")
                            .build();
                    using ConstantBufferValues = TiRHI::DescriptorSet::ConstantBuffer::ValueType;
                    m_viewSet.write<TiRHI::DescriptorSet::ConstantBuffer>(1,
                                                                          ConstantBufferValues{&m_viewConstantBuffer});

                    if (!success)
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build descriptor set");
                    }

                    success = m_missingTextureSet
                                  .declare<TiRHI::DescriptorSet::SampledTexture>(TiRHI::ShaderStageFlags::Pixel, 0)
                                  .setName("MissingTexture Set")
                                  .build();
                    using SampledTextureValues = TiRHI::DescriptorSet::SampledTexture::ValueType;
                    m_missingTextureSet.write<TiRHI::DescriptorSet::SampledTexture>(
                        0, SampledTextureValues{{&m_misingTexture, &m_samplerNearestRepeat->getRhiSampler()}});

                    if (!success)
                    {
                        TI_LOG_FATAL(Rendering, "Failed to build descriptor set");
                    }
                });
        }
    }

    void CameraExemple::setupSampler()
    {
        auto& assetManager = getAssetManager();
        m_samplerNearestRepeat =
            assetManager.create<Assets::Sampler>(getRhiThread(), "SamplerNearestRepeat",
                                                 [](TiRHI::Sampler& sampler)
                                                 {
                                                     sampler.setMinFilter(TiRHI::Filter::Nearest)
                                                         .setMagFilter(TiRHI::Filter::Nearest)
                                                         .setMipMapFilter(TiRHI::Filter::Nearest)
                                                         .setAddressModeU(TiRHI::SamplerAddressMode::Repeat)
                                                         .setAddressModeV(TiRHI::SamplerAddressMode::Repeat)
                                                         .setAddressModeW(TiRHI::SamplerAddressMode::Repeat)
                                                         .setMinLod(0.0f)
                                                         .setAnisotropyEnabled(false)
                                                         .setDepthCompareEnabled(false);
                                                 });
        m_samplerNearestClamp =
            assetManager.create<Assets::Sampler>(getRhiThread(), "SamplerNearestClamp",
                                                 [](TiRHI::Sampler& sampler)
                                                 {
                                                     sampler.setMinFilter(TiRHI::Filter::Nearest)
                                                         .setMagFilter(TiRHI::Filter::Nearest)
                                                         .setMipMapFilter(TiRHI::Filter::Nearest)
                                                         .setAddressModeU(TiRHI::SamplerAddressMode::ClampToEdge)
                                                         .setAddressModeV(TiRHI::SamplerAddressMode::ClampToEdge)
                                                         .setAddressModeW(TiRHI::SamplerAddressMode::ClampToEdge)
                                                         .setMinLod(0.0f)
                                                         .setAnisotropyEnabled(false)
                                                         .setDepthCompareEnabled(false);
                                                 });
    }

    void CameraExemple::setupSceneView()
    {
        std::scoped_lock _(getRhiThread().lock());

        getRhiThread().pushRhiCommand(
            [this](Rendering::RhiThread& thread)
            {
                m_sceneViewTexture = TiRHI::Texture{getDevice()};
                if (!m_sceneViewTexture.setName("SceneViewTexture")
                         .setFlags(TiRHI::TextureFlags::RenderTarget | TiRHI::TextureFlags::ShaderResource)
                         .setType(TiRHI::TextureType::Texture2D)
                         .setWidth(static_cast<uint32_t>(getSwapChain().getWidth()))
                         .setHeight(static_cast<uint32_t>(getSwapChain().getHeight()))
                         .setFormat(getSwapChain().getFormat())
                         .build())
                {
                    TI_LOG_FATAL(Rendering, "Failed to build {}", m_sceneViewTexture.getName());
                }
                m_sceneViewDescriptorSet = TiRHI::DescriptorSet{getDevice()};
                const bool descriptorSetBuilt =
                    m_sceneViewDescriptorSet
                        .declare<TiRHI::DescriptorSet::SampledTexture>(TiRHI::ShaderStageFlags::Pixel, 0)
                        .setName("SceneViewDescriptorSet")
                        .build();
                using SampledTextureValues = TiRHI::DescriptorSet::SampledTexture::ValueType;
                m_sceneViewDescriptorSet.write<TiRHI::DescriptorSet::SampledTexture>(
                    0, SampledTextureValues{{&m_sceneViewTexture, &m_samplerNearestClamp->getRhiSampler()}});
                if (!descriptorSetBuilt)
                {
                    TI_LOG_FATAL(Rendering, "Failed to build {}", m_sceneViewDescriptorSet.getName());
                }
            });
    }

    void CameraExemple::onSwapChainRenderPass(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain)
    {
        TiRHI::Viewport viewPort;
        viewPort.setPosition({0, 0}).setExtend(static_cast<TiRHI::Extend2DF>(getSwapChain().getExtend()));

        cmd.setViewPort(viewPort);

        TiRHI::Rect2D scissors;
        scissors.setOffset({0, 0}).setExtend(getSwapChain().getExtend());
        cmd.setScissors(scissors);
        cmd.bindPipeline(m_drawTextureToScreenTriangle);
        cmd.bindDescriptorSet(m_sceneViewDescriptorSet, 0);

        cmd.draw(3, 1, 0, 0);
    }

    void CameraExemple::onRender()
    {
        if (std::byte* ptr = m_viewConstantBuffer.beginDynamicUpdate())
        {
            ViewBuffer* viewBuffer = reinterpret_cast<ViewBuffer*>(ptr);
            viewBuffer->projection = m_camera.getProjection();
            viewBuffer->view = m_camera.getView();
            viewBuffer->viewProjection = m_camera.getViewProjection();

            m_viewConstantBuffer.endDynamicUpdate();
        }
    }

    void CameraExemple::setupDrawSceneViewPipeline()
    {
        std::scoped_lock _(getRhiThread().lock());
        pushRhiOnRecordCommand(
            [this](TiRHI::Device& device, TiRHI::CommandList& command)
            {
                m_drawTextureToScreenTriangle = std::move(compilePsoVertexFrag(
                    "Shaders/drawTextureToScreenTriangle.hlsl", L"drawTextureToScreenTriangle.vert.spriv",
                    L"drawTextureToScreenTriangle.pixel.spriv"));

                m_drawTextureToScreenTriangle.setName("DrawTextureToScreenTriangle Pipeline")
                    .setDescriptorSetLayoutEntries(std::array{m_sceneViewDescriptorSet.asEntry(0)});

                if (getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
                    m_drawTextureToScreenTriangle.setRenderTarget(&getSwapChain().getCurrentRenderTargets());
                else
                    m_drawTextureToScreenTriangle.setRenderPassDescritptor(&getSwapChain().getRenderPassDescriptor());

                if (!m_drawTextureToScreenTriangle.build())
                {
                    TI_LOG_FATAL(Core, "Failed to build pipeline {}", m_drawTextureToScreenTriangle.getName());
                }
            });
    }

    void CameraExemple::loadTexture(const std::string& name, TiRHI::Texture& texture)
    {
        Ti::Assets::Image image(std::filesystem::path(TITANIUM_RESOURCE_DIR) / name);
        Ti::Assets::Image::ImageLoaded load = image.load();

        if (!image || !load.data)
        {
            TI_LOG_FATAL(Core, "Failed to load image");
        }
        std::scoped_lock _(getRhiThread().lock());

        pushRhiCommand(
            [this, width = load.width, height = load.height, &texture, textureName = name](Rendering::RhiThread& thread)
            {
                const bool result =
                    texture.setName(textureName)
                        .setWidth(width)
                        .setHeight(height)
                        .setLevel(static_cast<uint32_t>(std::floor(std::log2(std::max(width, height)))) + 1)
                        .setFlags(TiRHI::TextureFlags::GenerateMipmaps | TiRHI::TextureFlags::CopyDestination |
                                  TiRHI::TextureFlags::ShaderResource)
                        .setFormat(TiRHI::Format::R8G8B8A8UNorm)
                        .setType(TiRHI::TextureType::Texture2D)
                        .build();
                if (!result)
                {
                    TI_LOG_FATAL(Core, "Failed to build texure");
                }
            });

        pushRhiOnRecordCommand(
            [this, loadedImage = std::move(load), &texture](TiRHI::Device& device, TiRHI::CommandList& command)
            {
                {
                    TiRHI::TextureSubresourceRange range{};
                    range.setBaseMipLevel(0).setMipLevelCount(1);
                    command.transitionResource(texture, TiRHI::ResourceState::CopyDestination, range);
                }

                command.upload2d(texture, std::as_bytes(std::span(loadedImage.data.get(), loadedImage.totalSize)));

                command.generateMipmaps(texture, TiRHI::ResourceState::ShaderResource);
            });
    }

    void CameraExemple::drawRHIInformation()
    {
        const std::string_view api = TiRHI::toString(getRHI().getApi());
        const std::string_view deviceName = getDevice().getSourceAdapter(getRHI()).getName();

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 6));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 4));
        ImGui::SetNextWindowBgAlpha(0.85f);
        const ImGuiViewport* viewport = ImGui::GetMainViewport();

        constexpr float padding = 10.0f;

        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - padding,
                                       viewport->WorkPos.y + viewport->WorkSize.y - padding),
                                ImGuiCond_Always, ImVec2(1.0f, 1.0f));

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar |
                                           /*ImGuiWindowFlags_NoDocking |*/ ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav;
        if (ImGui::Begin("RHI Information", nullptr, flags))
        {
            ImVec4 apiColor(0.7f, 0.7f, 0.7f, 1.0f);

            if (api == "Vulkan")
                apiColor = ImVec4(0.95f, 0.3f, 0.3f, 1.0f);
            else if (api == "DirectX12")
                apiColor = ImVec4(0.3f, 0.75f, 0.4f, 1.0f);
            else if (api == "Metal")
                apiColor = ImVec4(0.4f, 0.65f, 1.0f, 1.0f);

            ImGui::TextColored(apiColor, "%.*s", static_cast<int>(api.size()), api.data());
            ImGui::Separator();
            ImGui::TextUnformatted(deviceName.data(), deviceName.data() + deviceName.size());

            std::span<const TiRHI::AdapterFeatures> features = getDevice().getFeaturesEnable();
            for (const auto& feature : features)
            {
                const std::string_view view = TiRHI::toString(feature);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.8f, 0.5f, 1.0f));

                ImGui::Bullet();
                ImGui::PopStyleColor();

                ImGui::SameLine();

                ImGui::TextDisabled("%.*s", static_cast<int>(view.size()), view.data());
            }
        }

        ImGui::End();
        ImGui::PopStyleVar(2);
    }

    void CameraExemple::drawTimeStamp()
    {
        auto timeStamp = getRhiThread().getCommandList().collectTimeStamp();
        if (timeStamp.empty())
            return;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 6));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 4));
        ImGui::SetNextWindowBgAlpha(0.85f);

        const ImGuiViewport* viewport = ImGui::GetMainViewport();

        constexpr float padding = 10.0f;

        ImGui::SetNextWindowPos(
            ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - padding, viewport->WorkPos.y + padding),
            ImGuiCond_Always, ImVec2(1.0f, 0.0f));

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar |
                                           ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

        if (ImGui::Begin("GPU Profiling", nullptr, flags))
        {
            ImGui::TextColored(ImVec4(0.4f, 0.65f, 1.0f, 1.0f), "GPU Profiling");

            ImGui::Separator();

            if (ImGui::BeginTable("##GpuTimings", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
            {
                ImGui::TableSetupColumn("Name");
                ImGui::TableSetupColumn("GPU Time");

                for (const auto& stamp : timeStamp)
                {
                    const double timeInMs = stamp.timeInNanoSecond / 1e6;

                    ImVec4 timeColor(0.4f, 0.8f, 0.5f, 1.0f);

                    if (timeInMs > 33.33)
                        timeColor = ImVec4(0.95f, 0.3f, 0.3f, 1.0f);
                    else if (timeInMs > 16.67)
                        timeColor = ImVec4(0.95f, 0.75f, 0.3f, 1.0f);

                    ImGui::TableNextRow();

                    // Timestamp name
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(stamp.name.data(), stamp.name.data() + stamp.name.size());

                    // GPU duration
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextColored(timeColor, "%8.3f ms", timeInMs);
                }

                ImGui::EndTable();
            }

            ImGui::Separator();
            ImGui::TextDisabled("FPS: %.1f", ImGui::GetIO().Framerate);
        }

        ImGui::End();
        ImGui::PopStyleVar(2);
    }

    void CameraExemple::onUpdate()
    {
        drawTimeStamp();
        drawRHIInformation();
        if (!ImGui::GetIO().WantCaptureKeyboard)
        {
            m_cameraController.update(getIo(), getWindow(), m_camera);
        }

        m_camera.handleDirty();
    }

    void CameraExemple::onResizeWindow()
    {
        const float aspect = static_cast<float>(getWindow().getWidth()) / static_cast<float>(getWindow().getHeight());
        m_camera.setAspectRation(aspect);
        setupSceneView();
    }

    std::future<Assets::AssetPtr<Assets::StaticMesh>>
    CameraExemple::loadAsyncStaticMesh(const std::filesystem::path& path)
    {
        return std::async(std::launch::async,
                          [path = path, &assetManager = getAssetManager(),
                           &rhiThread = getRhiThread()]() mutable -> Assets::AssetPtr<Assets::StaticMesh>
                          {
                              using namespace std::chrono_literals;

                              Assets::ModelImporter modelLoad(path);
                              auto staticMesh = modelLoad.makeStaticMesh(assetManager, rhiThread);
                              if (!staticMesh)
                              {
                                  TI_LOG_FATAL(Plateform, "Failed to load mesh {}", path.generic_string());
                              }
                              return staticMesh;
                          });
    }

} // Ti::Common
