#include <Common/Exemple.hpp>
#include <Io/File.hpp>

namespace Ti::Common
{
    using namespace std::literals;
    using namespace Ti::ShaderCompiler;

    void Exemple::printCompilerError(Ti::ShaderCompiler::Compiler::GetCodeError error)
    {

        switch (error)
        {
        case Compiler::GetCodeError::EmptyEntryPoints:
            TI_LOG_FATAL(Exemple, "Empty entry points");
            break;

        case Compiler::GetCodeError::InvalidSourceCode:
            TI_LOG_FATAL(Exemple, "Invalid source code");
            break;

        case Compiler::GetCodeError::LoadingCodeFailed:
            TI_LOG_FATAL(Exemple, "Failed to load shader code");
            break;

        case Compiler::GetCodeError::InvalidShaderStage:
            TI_LOG_FATAL(Exemple, "Invalid shader stage");
            break;

        case Compiler::GetCodeError::InvalidApi:
            TI_LOG_FATAL(Exemple, "Invalid API target");
            break;

        case Compiler::GetCodeError::ShaderCompilationFailed:
            TI_LOG_FATAL(Exemple, "Shader compilation failed");
            break;

        case Compiler::GetCodeError::UnexpectedError:
            TI_LOG_FATAL(Exemple, "Unexpected error");
            break;

        default:
            TI_LOG_FATAL(Exemple, "Unknown shader compiler error");
            break;
        }
    }

    auto Common::Exemple::compileShader(
        const char* filePath, const std::span<const Ti::ShaderCompiler::Compiler::ShaderEntryPoint>& shaderEntryPoint,
        const std::vector<std::wstring>& defines) -> std::vector<CompileModuleData>
    {
        namespace fs = std::filesystem;
        using namespace Ti::ShaderCompiler;

        size_t size = 0;
        std::unique_ptr<std::byte[]> data;
        {
            Ti::Io::File file(filePath, Ti::Io::File::OpenMode::Read);

            if (!file.isOpen())
                return {};

            if (file.getSize() == 0)
                return {};

            size = file.getSize();
            std::unique_ptr data2 = std::make_unique<std::byte[]>(size);
            file.read(std::span(data2.get(), size));
            data = std::move(data2);
        }

        auto getShaderCompilerApi = [&]()
        {
            switch (getRHI().getApi())
            {
            case TiRHI::RhiApi::DirectX12:
                return Compiler::ApiTarget::Dxil;
            case TiRHI::RhiApi::Metal:
                return Compiler::ApiTarget::Spirv;
            case TiRHI::RhiApi::Vulkan:
                return Compiler::ApiTarget::Spirv;
            default:
                break;
            }
            return Compiler::ApiTarget::Spirv;
        };

        std::vector<std::wstring_view> definesView;
        definesView.reserve(defines.size() + 2);
#if defined(TITANIUM_VULKAN)
        definesView.push_back(L"VULKAN=1");
#elif defined(TITANIUM_DIRECT_X12)
        definesView.push_back(L"DIRECT_X12=1");
#else
#error "Unsupported graphics API"
#endif

        definesView.push_back(L"PUSH_CONSTANT_SPACE=100");
        definesView.push_back(L"PUSH_CONSTANT_REGISTER=0");

        for (const auto& wstring : defines)
        {
            definesView.emplace_back(std::wstring_view(wstring));
        }

        Compiler::GetCodeInfo info;
        // clang-format off
        info.setCode(std::span(data.get(), size))
        .setApiTarget(getShaderCompilerApi())
        .setEntryPoints(shaderEntryPoint)
            .setIncludePath(m_shaderIncludePath.c_str())
            .setDefines(definesView).setMatrixConvention(Ti::ShaderCompiler::Compiler::MatrixConvention::Coloms);
        // clang-format on

        std::expected modulesCode = m_shaderCompiler.getCode(info);

        if (!modulesCode)
        {
            if (std::holds_alternative<std::string>(modulesCode.error()))
            {
                TI_LOG_FATAL(Exemple, "Failed to compile shader : {}", std::get<std::string>(modulesCode.error()));
            }
            else
            {
                const Compiler::CompileError& error = modulesCode.error();
                printCompilerError(std::get<Compiler::GetCodeError>(error));
            }

            return {};
        }

        std::vector<std::vector<std::byte>>& codes = modulesCode.value();

        if (codes.size() != shaderEntryPoint.size())
        {
            TI_LOG_ERROR(ShaderCompiler, "Missmatch size between entry point and module code");
            return {};
        }

        auto toStringFromW = [](const std::wstring_view& ws) { return std::string{ws.begin(), ws.end()}; };

        auto toRhi = [](Ti::ShaderCompiler::Compiler::ShaderStage compilerStage) -> TiRHI::ShaderStage
        {
            switch (compilerStage)
            {
            case Ti::ShaderCompiler::Compiler::ShaderStage::Vertex:
                return TiRHI::ShaderStage::Vertex;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Hull:
                return TiRHI::ShaderStage::Hull;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Domain:
                return TiRHI::ShaderStage::Domain;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Geometry:
                return TiRHI::ShaderStage::Geometry;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Pixel:
                return TiRHI::ShaderStage::Pixel;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Amplification:
                return TiRHI::ShaderStage::Amplification;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Mesh:
                return TiRHI::ShaderStage::Mesh;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Compute:
                return TiRHI::ShaderStage::Compute;
            case Ti::ShaderCompiler::Compiler::ShaderStage::RayGeneration:
                return TiRHI::ShaderStage::RayGeneration;
            case Ti::ShaderCompiler::Compiler::ShaderStage::AnyHit:
                return TiRHI::ShaderStage::AnyHit;
            case Ti::ShaderCompiler::Compiler::ShaderStage::ClosestHit:
                return TiRHI::ShaderStage::ClosestHit;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Miss:
                return TiRHI::ShaderStage::Miss;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Intersection:
                return TiRHI::ShaderStage::Intersection;
            case Ti::ShaderCompiler::Compiler::ShaderStage::Callable:
                return TiRHI::ShaderStage::Callable;
            default:
                TI_LOG_ERROR(ShaderCompiler, "Unknow shader stage");
            }

            return {};
        };

        std::vector<CompileModuleData> compileModuleData;
        compileModuleData.reserve(codes.size());

        for (size_t i = 0; i < codes.size(); i++)
        {
            auto& moduleData = compileModuleData.emplace_back();
            moduleData.data = std::move(codes[i]);
            moduleData.entryPoint = toStringFromW(shaderEntryPoint[i].entryPoint);
            moduleData.stage = toRhi(shaderEntryPoint[i].stage);
        }

        return compileModuleData;
    }

    TiRHI::GraphicPipeline Exemple::compilePsoVertexFrag(std::string_view shaderName,
                                                         std::wstring_view vertexModuleOutPutName,
                                                         std::wstring_view pixelModuleOutPutName,
                                                         const std::vector<std::wstring>& defines,
                                                         const wchar_t* vertexProfile)
    {
        using namespace Ti::ShaderCompiler;

        const std::vector<Compiler::ShaderEntryPoint> entryPoint = {
            Compiler::ShaderEntryPoint{.stage = Compiler::ShaderStage::Vertex,
                                       .entryPoint = L"VSMain"sv,
                                       .outPutModuleName = vertexModuleOutPutName,
                                       .profile = vertexProfile},
            Compiler::ShaderEntryPoint{.stage = Compiler::ShaderStage::Pixel,
                                       .entryPoint = L"PSMain"sv,
                                       .outPutModuleName = pixelModuleOutPutName}};

        std::vector<CompileModuleData> moduleDatas = compileShader(
            (std::filesystem::path(TITANIUM_RESOURCE_DIR) / shaderName).generic_string().c_str(), entryPoint, defines);

        TiRHI::GraphicPipeline pipeline(getDevice());
        for (auto& moduleDatas : moduleDatas)
            pipeline.addModule(moduleDatas.stage, std::move(moduleDatas.data), std::move(moduleDatas.entryPoint));

        return std::move(pipeline);
    }

} // Ti::Common
