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

        {
            std::scoped_lock _(getRhiThread().lock());
            m_rhiThread.pushRhiCommand(
                [width, height](Rendering::RhiThread& thread)
                {
                    if (!thread.getSwapChain().setWidth(width).setHeight(height).recreateSwapChain(thread.getSurface()))
                        TI_LOG_ERROR(RHI, "Failed to recreate swap chain after resize");
                });
            // consume imidiate
            m_rhiThread.consumeCommands();
        }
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
                acquire = {swapChain.acquireNextImage()};

                TiRHI::DebugScope _(cmd, "SwapChain Pass"sv, std::array{1.0f, 1.0f, 0.0f, 1.0f});
                TiRHI::RenderTargets& renderTarget = swapChain.getCurrentRenderTargets();

                TiRHI::Rect2D renderArea{};
                renderArea.setExtend(swapChain.getExtend());

                std::array<std::array<float, 4>, 1> clearColor{AppClearColor};

                cmd.transitionResource(swapChain.getCurrentSwapChainTexture(), TiRHI::ResourceState::RenderTarget);

                auto recordSwapChainContents = [&]()
                {
                    onSwapChainRenderPass(cmd, swapChain);

                    {
                        TiRHI::DebugScope _(cmd, "Imgui Pass"sv, std::array{1.0f, 1.0f, 0.0f, 1.0f});
                        m_imguiIntegration.record(cmd);
                    }
                };

                if (getDevice().isUsing(TiRHI::AdapterFeatures::DynamicRendering))
                {
                    const std::array colorTargets{TiRHI::BeginRendering::ColorTarget{
                        .loadOp = TiRHI::LoadOp::Clear, .storeOp = TiRHI::StoreOp::Store, .clearColor = AppClearColor}};
                    TiRHI::BeginRendering beginRendering{};
                    beginRendering.colorTargets = colorTargets;
                    beginRendering.renderArea = renderArea;

                    if (cmd.beginRendering(beginRendering, renderTarget))
                    {
                        recordSwapChainContents();
                        cmd.endRendering();
                    }
                }
                else
                {
                    TiRHI::BeginRenderPass renderPass{};
                    renderPass.setRenderArea(renderArea).setClearColors(clearColor);
                    if (cmd.beginRenderPass(renderPass, renderTarget))
                    {
                        recordSwapChainContents();
                        cmd.endRenderPass();
                    }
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

            // Could on other thread for sake of simplicty of exemple only assets are loaded async
            // but you could put this scope on his own thread
            {
                std::scoped_lock _(m_rhiThread.lock());
                m_rhiThread.consumeCommands();
                TiRHI::Device& device = getDevice();
                TiRHI::SwapChain& swapChain = getSwapChain();
                TiRHI::CommandList& commandList = m_rhiThread.getCommandList();

                render();

                device.beginFrame();
                m_geometryManager.collect(getRhiThread());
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
