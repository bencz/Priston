// Build-time shader compiler. Every program is written once in GLSL 4.50
// (src/render/shaders) and compiled by glslang to SPIR-V, then translated by
// SPIRV-Cross for the configured renderer: HLSL compiled to DXBC for D3D11, or
// GLSL 4.60 for OpenGL. The result is one generated header of CompiledShader
// records, so no shader is translated or looked up at run time.
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>
#include <spirv_cross/spirv_glsl.hpp>
#include <spirv_cross/spirv_hlsl.hpp>

#ifdef _WIN32
#include <d3dcompiler.h>
#include <windows.h>
#endif

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
enum class Backend
{
    D3D11,
    OpenGL
};

// One manifest line: name stage source profile [DEFINE...] [@backend].
struct Entry
{
    std::string name;
    EShLanguage stage = EShLangVertex;
    std::string file;
    std::string profile;
    std::vector<std::string> defines;
    // Empty for every renderer, otherwise the only one that uses the program.
    std::string backend;
};

std::string ReadText(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("cannot read " + path.u8string());
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

std::vector<Entry> ReadManifest(const std::filesystem::path &path)
{
    std::vector<Entry> entries;
    std::istringstream lines(ReadText(path));
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number)
    {
        if (const auto comment = line.find('#'); comment != std::string::npos) line.erase(comment);
        std::istringstream fields(line);
        Entry entry;
        std::string stage;
        if (!(fields >> entry.name)) continue;
        const std::string where = path.u8string() + ":" + std::to_string(number) + ": ";
        if (!(fields >> stage >> entry.file >> entry.profile))
            throw std::runtime_error(where + "expected name stage source profile");
        if (stage == "vertex") entry.stage = EShLangVertex;
        else if (stage == "fragment") entry.stage = EShLangFragment;
        else throw std::runtime_error(where + "unknown stage " + stage);
        for (std::string token; fields >> token;)
        {
            if (token.front() == '@') entry.backend = token.substr(1);
            else entry.defines.push_back(token);
        }
        if (!entry.backend.empty() && entry.backend != "d3d11" && entry.backend != "opengl")
            throw std::runtime_error(where + "unknown backend " + entry.backend);
        for (const auto &other : entries)
            if (other.name == entry.name) throw std::runtime_error(where + "duplicate shader " + entry.name);
        entries.push_back(std::move(entry));
    }
    return entries;
}

// Resolves #include "name" against the including file's directory, then the
// shader root.
class Includer : public glslang::TShader::Includer
{
  public:
    explicit Includer(std::filesystem::path root) : root_(std::move(root)) {}

    IncludeResult *includeLocal(const char *headerName, const char *includerName, size_t) override
    {
        std::vector<std::filesystem::path> candidates;
        if (includerName && *includerName)
            candidates.push_back(std::filesystem::u8path(includerName).parent_path() / headerName);
        candidates.push_back(root_ / headerName);
        for (const auto &candidate : candidates)
        {
            if (!std::filesystem::is_regular_file(candidate)) continue;
            auto text = std::make_unique<std::string>(ReadText(candidate));
            auto *result = new IncludeResult(candidate.lexically_normal().u8string(), text->data(), text->size(), text.get());
            texts_.push_back(std::move(text));
            return result;
        }
        return nullptr;
    }

    IncludeResult *includeSystem(const char *headerName, const char *includerName, size_t depth) override
    {
        return includeLocal(headerName, includerName, depth);
    }

    void releaseInclude(IncludeResult *result) override
    {
        delete result;
    }

  private:
    std::filesystem::path root_;
    std::vector<std::unique_ptr<std::string>> texts_;
};

std::vector<unsigned int> CompileSpirv(const Entry &entry, const std::filesystem::path &root, Backend backend)
{
    const auto path = root / entry.file;
    const std::string source = ReadText(path);
    std::string preamble = backend == Backend::D3D11 ? "#define PRISTON_D3D11 1\n" : "#define PRISTON_OPENGL 1\n";
    preamble += entry.stage == EShLangVertex ? "#define PRISTON_VERTEX_SHADER 1\n" : "#define PRISTON_FRAGMENT_SHADER 1\n";
    for (const auto &define : entry.defines) preamble += "#define " + define + " 1\n";

    glslang::TShader shader(entry.stage);
    const char *strings[] = {source.c_str()};
    const std::string fileName = path.u8string();
    const char *names[] = {fileName.c_str()};
    shader.setStringsWithLengthsAndNames(strings, nullptr, names, 1);
    shader.setPreamble(preamble.c_str());
    shader.setEnvInput(glslang::EShSourceGlsl, entry.stage, glslang::EShClientOpenGL, 450);
    shader.setEnvClient(glslang::EShClientOpenGL, glslang::EShTargetOpenGL_450);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
    const auto messages = static_cast<EShMessages>(EShMsgSpvRules);
    Includer includer(root);
    if (!shader.parse(GetDefaultResources(), 450, false, messages, includer))
        throw std::runtime_error(entry.name + ": " + shader.getInfoLog() + shader.getInfoDebugLog());
    glslang::TProgram program;
    program.addShader(&shader);
    if (!program.link(messages)) throw std::runtime_error(entry.name + ": " + program.getInfoLog());
    std::vector<unsigned int> spirv;
    glslang::SpvOptions options;
    glslang::GlslangToSpv(*program.getIntermediate(entry.stage), spirv, &options);
    return spirv;
}

// Explicit bindings and locations are kept; interstage variables must carry a
// location in the source so that both stages agree on it.
std::vector<unsigned char> TranslateOpenGL(const Entry &entry, const std::vector<unsigned int> &spirv)
{
    spirv_cross::CompilerGLSL compiler(spirv);
    spirv_cross::CompilerGLSL::Options options;
    options.version = 460;
    options.es = false;
    options.vertex.fixup_clipspace = entry.stage == EShLangVertex;
    compiler.set_common_options(options);
    const auto resources = compiler.get_shader_resources();
    for (const auto &variable : entry.stage == EShLangVertex ? resources.stage_outputs : resources.stage_inputs)
        if (!compiler.has_decoration(variable.id, spv::DecorationLocation))
            throw std::runtime_error(entry.name + ": interstage variable " + variable.name + " has no location");
    const std::string text = compiler.compile();
    return {text.begin(), text.end()};
}

#ifdef _WIN32
std::vector<unsigned char> CompileDxbc(const Entry &entry, const std::string &hlsl)
{
    const std::string target = std::string(entry.stage == EShLangVertex ? "vs_" : "ps_") + entry.profile;
    ID3DBlob *code = nullptr, *errors = nullptr;
    const HRESULT result = D3DCompile(hlsl.data(), hlsl.size(), entry.name.c_str(), nullptr, nullptr, "main",
        target.c_str(), D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    const std::string message = errors ?
        std::string(static_cast<const char *>(errors->GetBufferPointer()), errors->GetBufferSize()) : "";
    if (errors) errors->Release();
    if (FAILED(result) || !code)
        throw std::runtime_error(entry.name + ": D3DCompile " + target + " failed: " + message + "\n" + hlsl);
    const auto *bytes = static_cast<const unsigned char *>(code->GetBufferPointer());
    std::vector<unsigned char> dxbc(bytes, bytes + code->GetBufferSize());
    code->Release();
    return dxbc;
}
#endif

// Registers follow the source bindings (t/s for a combined sampler, b for a
// uniform block); vertex attributes use TEXCOORD<location>.
std::vector<unsigned char> TranslateD3D11(const Entry &entry, const std::vector<unsigned int> &spirv)
{
    spirv_cross::CompilerHLSL compiler(spirv);
    spirv_cross::CompilerHLSL::Options options;
    options.shader_model = entry.profile == "4_1" ? 41 : entry.profile == "5_0" ? 50 : 40;
    compiler.set_hlsl_options(options);
    const std::string hlsl = compiler.compile();
#ifdef _WIN32
    return CompileDxbc(entry, hlsl);
#else
    (void)hlsl;
    throw std::runtime_error(entry.name + ": D3D11 shaders require the Windows shader compiler");
#endif
}

void WriteBytes(std::ostream &out, const std::vector<unsigned char> &bytes, bool terminate)
{
    out << "{";
    char hex[8];
    for (std::size_t index = 0; index < bytes.size(); ++index)
    {
        if (index % 24 == 0) out << "\n    ";
        std::snprintf(hex, sizeof(hex), "0x%02x,", bytes[index]);
        out << hex;
    }
    if (terminate) out << "\n    0x00";
    out << "\n};\n";
}

std::string Generate(const std::vector<const Entry *> &entries, const std::vector<std::vector<unsigned char>> &outputs,
    Backend backend)
{
    std::ostringstream out;
    out << "#pragma once\n// Generated by PristonShaderCompiler from src/render/shaders. Do not edit.\n"
        << "#include \"render/shared/CompiledShader.h\"\n\n"
        << "namespace Priston::Render::CompiledShaders\n{\n";
    const bool text = backend == Backend::OpenGL;
    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        const auto &entry = *entries[index];
        out << "inline constexpr " << (text ? "char " : "unsigned char ") << entry.name << "Code[] = ";
        WriteBytes(out, outputs[index], text);
        out << "inline constexpr CompiledShader " << entry.name << "{" << entry.name << "Code, "
            << outputs[index].size() << "u, \"" << entry.name << "\"};\n\n";
    }
    out << "} // namespace Priston::Render::CompiledShaders\n";
    return out.str();
}

int Usage()
{
    std::cerr << "usage: PristonShaderCompiler --backend d3d11|opengl --manifest <shaders.txt> --output <header>\n";
    return 2;
}
} // namespace

int main(int argc, char **argv)
{
    std::string backendName, manifest, output;
    for (int index = 1; index + 1 < argc; index += 2)
    {
        const std::string option = argv[index];
        if (option == "--backend") backendName = argv[index + 1];
        else if (option == "--manifest") manifest = argv[index + 1];
        else if (option == "--output") output = argv[index + 1];
        else return Usage();
    }
    if (manifest.empty() || output.empty() || (backendName != "d3d11" && backendName != "opengl")) return Usage();
    const Backend backend = backendName == "d3d11" ? Backend::D3D11 : Backend::OpenGL;
    try
    {
        const auto manifestPath = std::filesystem::u8path(manifest);
        const auto manifestEntries = ReadManifest(manifestPath);
        std::vector<const Entry *> entries;
        for (const auto &entry : manifestEntries)
            if (entry.backend.empty() || entry.backend == backendName) entries.push_back(&entry);
        glslang::InitializeProcess();
        std::vector<std::vector<unsigned char>> outputs;
        for (const auto *entry : entries)
        {
            const auto spirv = CompileSpirv(*entry, manifestPath.parent_path(), backend);
            outputs.push_back(backend == Backend::D3D11 ? TranslateD3D11(*entry, spirv) : TranslateOpenGL(*entry, spirv));
        }
        glslang::FinalizeProcess();
        const std::string generated = Generate(entries, outputs, backend);
        const auto outputPath = std::filesystem::u8path(output);
        if (std::filesystem::exists(outputPath) && ReadText(outputPath) == generated) return 0;
        std::filesystem::create_directories(outputPath.parent_path());
        const auto temporary = std::filesystem::u8path(output + ".tmp");
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            stream << generated;
            if (!stream) throw std::runtime_error("cannot write " + temporary.u8string());
        }
        std::filesystem::rename(temporary, outputPath);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "PristonShaderCompiler: " << error.what() << "\n";
        return 1;
    }
}
