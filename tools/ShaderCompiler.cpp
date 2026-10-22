// Build-time shader compiler. Every program is written once in GLSL 4.50
// (src/render/shaders) and compiled by glslang to SPIR-V, then translated by
// SPIRV-Cross for the configured renderer: HLSL compiled to DXBC for D3D11, or
// GLSL 4.60 for OpenGL; Vulkan takes the SPIR-V itself with its reflected
// descriptor bindings. The result is one generated header of CompiledShader
// records, so no shader is translated or looked up at run time.
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>
#ifdef PRISTON_SPIRV_OPTIMIZER
#include <spirv-tools/optimizer.hpp>
#endif
#include <spirv_cross/spirv_glsl.hpp>
#include <spirv_cross/spirv_hlsl.hpp>

#ifdef _WIN32
#include <d3dcompiler.h>
#include <windows.h>
#endif

#include <algorithm>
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
    OpenGL,
    Vulkan
};

// Mirrors kVulkanTextureBindingBase (render/shared/CompiledShader.h): uniform
// blocks use bindings 0-3, so textures start above them.
constexpr unsigned int kVulkanTextureBindingBase = 8;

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
        if (!entry.backend.empty() && entry.backend != "d3d11" && entry.backend != "opengl" &&
            entry.backend != "vulkan")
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
    std::string preamble = backend == Backend::D3D11 ? "#define PRISTON_D3D11 1\n" :
        backend == Backend::Vulkan ? "#define PRISTON_VULKAN 1\n" : "#define PRISTON_OPENGL 1\n";
    preamble += entry.stage == EShLangVertex ? "#define PRISTON_VERTEX_SHADER 1\n" : "#define PRISTON_FRAGMENT_SHADER 1\n";
    for (const auto &define : entry.defines) preamble += "#define " + define + " 1\n";

    glslang::TShader shader(entry.stage);
    const char *strings[] = {source.c_str()};
    const std::string fileName = path.u8string();
    const char *names[] = {fileName.c_str()};
    shader.setStringsWithLengthsAndNames(strings, nullptr, names, 1);
    shader.setPreamble(preamble.c_str());
    auto messages = static_cast<EShMessages>(EShMsgSpvRules);
    if (backend == Backend::Vulkan)
    {
        shader.setEnvInput(glslang::EShSourceGlsl, entry.stage, glslang::EShClientVulkan, 100);
        shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_3);
        shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_6);
        messages = static_cast<EShMessages>(messages | EShMsgVulkanRules);
    }
    else
    {
        shader.setEnvInput(glslang::EShSourceGlsl, entry.stage, glslang::EShClientOpenGL, 450);
        shader.setEnvClient(glslang::EShClientOpenGL, glslang::EShTargetOpenGL_450);
        shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
    }
    Includer includer(root);
    if (!shader.parse(GetDefaultResources(), 450, false, messages, includer))
        throw std::runtime_error(entry.name + ": " + shader.getInfoLog() + shader.getInfoDebugLog());
    glslang::TProgram program;
    program.addShader(&shader);
    if (!program.link(messages)) throw std::runtime_error(entry.name + ": " + program.getInfoLog());
    std::vector<unsigned int> spirv;
    glslang::SpvOptions options;
    glslang::GlslangToSpv(*program.getIntermediate(entry.stage), spirv, &options);
#ifdef PRISTON_SPIRV_OPTIMIZER
    // Vulkan drivers receive the SPIR-V itself: run the SPIRV-Tools performance
    // passes, as FXC optimizes DXBC. The other backends translate the module.
    if (backend == Backend::Vulkan)
    {
        spvtools::Optimizer optimizer(SPV_ENV_VULKAN_1_3);
        std::string messages;
        optimizer.SetMessageConsumer([&](spv_message_level_t, const char *, const spv_position_t &, const char *text) {
            messages += text;
            messages += "\n";
        });
        optimizer.RegisterPerformancePasses();
        std::vector<unsigned int> optimized;
        if (!optimizer.Run(spirv.data(), spirv.size(), &optimized))
            throw std::runtime_error(entry.name + ": SPIR-V optimization failed: " + messages);
        spirv.swap(optimized);
    }
#endif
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

// Offsets every texture binding by kVulkanTextureBindingBase in place: the
// binding decoration's literal is patched in the SPIR-V words.
void OffsetVulkanTextureBindings(const Entry &entry, std::vector<unsigned int> &spirv)
{
    spirv_cross::Compiler compiler(spirv);
    const auto resources = compiler.get_shader_resources();
    // Texel buffers (samplerBuffer) carry no sampler: Vulkan lists them as images.
    std::vector<spirv_cross::Resource> textures(resources.sampled_images.begin(), resources.sampled_images.end());
    for (const auto &resource : resources.separate_images)
        if (compiler.get_type(resource.type_id).image.dim == spv::DimBuffer)
            textures.push_back(resource);
    for (const auto &resource : textures)
    {
        uint32_t offset = 0;
        if (!compiler.get_binary_offset_for_decoration(resource.id, spv::DecorationBinding, offset) ||
            offset >= spirv.size())
            throw std::runtime_error(entry.name + ": " + resource.name + " has no binding");
        spirv[offset] += kVulkanTextureBindingBase;
    }
}

struct Binding
{
    unsigned int binding;
    const char *type;
    unsigned int count;
    const char *dimension;
};

// Descriptor bindings (set 0) of a Vulkan stage, sorted by binding.
std::vector<Binding> ReflectVulkanBindings(const Entry &entry, const std::vector<unsigned int> &spirv)
{
    spirv_cross::Compiler compiler(spirv);
    const auto resources = compiler.get_shader_resources();
    std::vector<Binding> bindings;
    const auto add = [&](const spirv_cross::Resource &resource, const char *type) {
        if (compiler.get_decoration(resource.id, spv::DecorationDescriptorSet) != 0)
            throw std::runtime_error(entry.name + ": " + resource.name + " is not in descriptor set 0");
        const auto &declared = compiler.get_type(resource.type_id);
        const unsigned int count = declared.array.empty() ? 1u : declared.array[0];
        const char *dimension = "None";
        if (declared.basetype == spirv_cross::SPIRType::SampledImage && declared.image.dim != spv::DimBuffer)
            dimension = declared.image.dim == spv::DimCube ? (declared.image.arrayed ? "CubeArray" : "Cube") :
                declared.image.dim == spv::Dim3D ? "Image3D" : declared.image.arrayed ? "Image2DArray" : "Image2D";
        bindings.push_back({compiler.get_decoration(resource.id, spv::DecorationBinding), type, count, dimension});
    };
    for (const auto &resource : resources.uniform_buffers)
        add(resource, "UniformBuffer");
    for (const auto &resource : resources.sampled_images)
        add(resource, compiler.get_type(resource.type_id).image.dim == spv::DimBuffer ? "UniformTexelBuffer" :
            "CombinedImageSampler");
    for (const auto &resource : resources.separate_images)
    {
        if (compiler.get_type(resource.type_id).image.dim != spv::DimBuffer)
            throw std::runtime_error(entry.name + ": " + resource.name + " is a separate image");
        add(resource, "UniformTexelBuffer");
    }
    if (!resources.storage_buffers.empty() || !resources.storage_images.empty() ||
        !resources.separate_samplers.empty() || !resources.push_constant_buffers.empty())
        throw std::runtime_error(entry.name + ": unsupported Vulkan resource kind");
    std::sort(bindings.begin(), bindings.end(), [](const Binding &a, const Binding &b) { return a.binding < b.binding; });
    for (std::size_t index = 1; index < bindings.size(); ++index)
        if (bindings[index].binding == bindings[index - 1].binding)
        {
            std::string list;
            for (const auto &binding : bindings)
                list += " " + std::to_string(binding.binding) + ":" + binding.type;
            throw std::runtime_error(entry.name + ": Vulkan binding " + std::to_string(bindings[index].binding) +
                " is used twice (" + list + " )");
        }
    return bindings;
}

std::vector<unsigned char> SpirvBytes(const std::vector<unsigned int> &spirv)
{
    const auto *bytes = reinterpret_cast<const unsigned char *>(spirv.data());
    return {bytes, bytes + spirv.size() * sizeof(unsigned int)};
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
    const std::vector<std::vector<Binding>> &bindings, Backend backend)
{
    std::ostringstream out;
    out << "#pragma once\n// Generated by PristonShaderCompiler from src/render/shaders. Do not edit.\n"
        << "#include \"render/shared/CompiledShader.h\"\n\n"
        << "namespace Priston::Render::CompiledShaders\n{\n";
    const bool text = backend == Backend::OpenGL;
    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        const auto &entry = *entries[index];
        if (backend == Backend::Vulkan)
        {
            // SPIR-V is read as 32-bit words.
            out << "alignas(4) ";
        }
        out << "inline constexpr " << (text ? "char " : "unsigned char ") << entry.name << "Code[] = ";
        WriteBytes(out, outputs[index], text);
        if (backend == Backend::Vulkan)
        {
            out << "inline constexpr ShaderBinding " << entry.name << "Bindings[] = {";
            for (const auto &binding : bindings[index])
                out << "\n    {" << binding.binding << "u, ShaderBindingType::" << binding.type << ", " << binding.count <<
                    "u, ShaderImageDimension::" << binding.dimension << "},";
            if (bindings[index].empty())
                out << "\n    {0u, ShaderBindingType::UniformBuffer, 0u, ShaderImageDimension::None},";
            out << "\n};\n";
            out << "inline constexpr CompiledShader " << entry.name << "{" << entry.name << "Code, "
                << outputs[index].size() << "u, \"" << entry.name << "\", " << entry.name << "Bindings, "
                << bindings[index].size() << "u};\n\n";
        }
        else
            out << "inline constexpr CompiledShader " << entry.name << "{" << entry.name << "Code, "
                << outputs[index].size() << "u, \"" << entry.name << "\"};\n\n";
    }
    out << "} // namespace Priston::Render::CompiledShaders\n";
    return out.str();
}

int Usage()
{
    std::cerr << "usage: PristonShaderCompiler --backend d3d11|opengl|vulkan --manifest <shaders.txt> --output <header>\n";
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
    if (manifest.empty() || output.empty() ||
        (backendName != "d3d11" && backendName != "opengl" && backendName != "vulkan")) return Usage();
    const Backend backend = backendName == "d3d11" ? Backend::D3D11 :
        backendName == "vulkan" ? Backend::Vulkan : Backend::OpenGL;
    try
    {
        const auto manifestPath = std::filesystem::u8path(manifest);
        const auto manifestEntries = ReadManifest(manifestPath);
        std::vector<const Entry *> entries;
        for (const auto &entry : manifestEntries)
            if (entry.backend.empty() || entry.backend == backendName) entries.push_back(&entry);
        glslang::InitializeProcess();
        std::vector<std::vector<unsigned char>> outputs;
        std::vector<std::vector<Binding>> bindings(entries.size());
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const auto &entry = *entries[index];
            auto spirv = CompileSpirv(entry, manifestPath.parent_path(), backend);
            if (backend == Backend::Vulkan)
            {
                OffsetVulkanTextureBindings(entry, spirv);
                bindings[index] = ReflectVulkanBindings(entry, spirv);
                outputs.push_back(SpirvBytes(spirv));
            }
            else
                outputs.push_back(backend == Backend::D3D11 ? TranslateD3D11(entry, spirv) : TranslateOpenGL(entry, spirv));
        }
        glslang::FinalizeProcess();
        const std::string generated = Generate(entries, outputs, bindings, backend);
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
