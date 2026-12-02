#include <Plateform/BaseExemple.hpp>
#include <Core/Log.hpp>
#include <utility>
using namespace std::literals;
namespace Ti::Plateform
{
    BaseExemple::~BaseExemple()
    {
    }

    BaseExemple::BaseExemple(std::string name, std::vector<TiRHI::AdapterFeatures> featuresToEnable)
        : App(std::move(name))
        , m_window(static_cast<int>(WindowWidthBaseSize), static_cast<int>(WindowHeightBaseSize), getName().data())
        , m_rhiThread(m_window.getWindowHandle(), static_cast<uint32_t>(m_window.getWidth()),
                      static_cast<uint32_t>(m_window.getHeight()), featuresToEnable)
        , m_geometryManager(m_rhiThread)
    {
        if (!m_imguiIntegration.build(getDevice(), getWindow(), getSwapChain()))
            TI_LOG_ERROR(Core, "Failed to Init Imgui");
    }

    void BaseExemple::handleResize()
    {
        if (!m_window.resized())
        {
            return;
        }
        // To avoid device wait we need to use deferred destroy
        // m_device.wait();
        const uint32_t width = static_cast<uint32_t>(m_window.getWidth());
        const uint32_t height = static_cast<uint32_t>(m_window.getHeight());
        m_rhiThread.pushRhiCommand(
            [width, height](Rendering::RhiThread& thread)
            {
                if (!thread.getSwapChain().setWidth(width).setHeight(height).recreateSwapChain(thread.getSurface()))
                    TI_LOG_ERROR(RHI, "Failed to recreate swap chain after resize");
            });
        m_rhiThread.consumeCommands();
        onResizeWindow();
    }

    std::optional<TiRHI::AcquiredFrame> BaseExemple::record(TiRHI::CommandList& cmd, TiRHI::SwapChain& swapChain)
    {
        if (!cmd.beginRecord())
            return std::nullopt;

        // TODO change acquire strategy
        std::optional<TiRHI::AcquiredFrame> acquire;
        {
            TiRHI::TimeStampScope frameTimeStamp(cmd, "Frame");

            m_rhiThread.consumeOnRecordRhiCommands();
            onRecord(cmd, swapChain);

            {
                TiRHI::TimeStampScope timeStampSwapChain(cmd, "SwapChain Pass");
                TiRHI::DebugScope _(cmd, "SwapChain Pass"sv, std::array{1.0f, 1.0f, 0.0f, 1.0f});

                acquire = {swapChain.acquireNextImage()}; // Important !! it increment image index so all swapchain call
                                                          // to render target mist be done after
                TiRHI::RenderTargets& renderTarget = swapChain.getCurrentRenderTargets();
                cmd.transitionResource(swapChain.getCurrentSwapChainTexture(), TiRHI::ResourceState::RenderTarget);

                TiRHI::Rect2D renderArea{};
                renderArea.setExtend(swapChain.getExtend());
                bool isOk = false;
                const bool useDynamic = getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering);
                if (useDynamic)
                {
                    const std::array colorTarget = {TiRHI::BeginRendering::ColorTarget{
                        .loadOp = TiRHI::LoadOp::Clear, .storeOp = TiRHI::StoreOp::Store, .clearColor = {}}};

                    TiRHI::BeginRendering beginRendering;
                    beginRendering.colorTargets = colorTarget;
                    beginRendering.renderArea = renderArea;
                    isOk = cmd.beginRendering(beginRendering, renderTarget);
                }
                else
                {
                    TiRHI::BeginRenderPass renderPass{};
                    renderPass.setRenderArea(renderArea)
                        .setClearColors(std::array<std::array<float, 4>, 1>{AppClearColor});
                    isOk = cmd.beginRenderPass(renderPass, renderTarget);
                }

                if (isOk)
                {
                    onSwapChainRenderPass(cmd, swapChain);
                    {
                        TiRHI::DebugScope _(cmd, "Imgui Pass"sv, std::array{1.0f, 1.0f, 0.0f, 1.0f});
                        m_imguiIntegration.record(cmd);
                    }
                    (useDynamic ? cmd.endRendering() : cmd.endRenderPass());
                }
                cmd.transitionResource(swapChain.getCurrentSwapChainTexture(), TiRHI::ResourceState::Present);
            }
        }

        cmd.endRecord();

        return *acquire;
    }

    void BaseExemple::update()
    {
        onUpdate();
        m_imguiIntegration.update();
    }

    void BaseExemple::render()
    {
        onRender();
    }

    void BaseExemple::run()
    {
        while (!m_window.shouldClose())
        {
            m_window.prepareForCurrentFrame();
            m_io.poolEvents();
            m_imguiIntegration.newFrame();
            handleResize();
            update();
            {
                m_rhiThread.consumeCommands();
                TiRHI::Device& device = getDevice();
                TiRHI::SwapChain& swapChain = getSwapChain();
                TiRHI::CommandList& commandList = m_rhiThread.getCommandList();

                render();

                device.beginFrame();
                // TODO change acquire struct
                std::optional<TiRHI::AcquiredFrame> acquire = record(commandList, swapChain);
                if (acquire)
                {
                    std::array<TiRHI::AcquiredFrame, 1> acFrame = {*acquire};

                    const std::array submitDesc = {
                        TiRHI::Device::SubmitPresentDesc{.commandList = &commandList, .acquireFrames = acFrame}};

                    device.submitPresent(submitDesc);
                }

                getRHI().nextFrame();
            }
        }
        getDevice().wait();
    }

} // Ti::Core::Platerform
