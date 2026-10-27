// Build-time shader compiler. Every program is written once in GLSL 4.50
// (src/render/shaders), compiled by glslang to SPIR-V for Vulkan 1.3 and
// optimized by SPIRV-Tools; SPIRV-Cross reflects its descriptor bindings. The
// result is one generated header of CompiledShader records, so no shader is
// compiled or looked up at run time.
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>
#include <spirv-tools/optimizer.hpp>
#include <spirv_cross/spirv_cross.hpp>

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
// Mirrors kVulkanTextureBindingBase (render/shared/CompiledShader.h): uniform
// blocks use bindings 0-3, so textures start above them.
constexpr unsigned int kVulkanTextureBindingBase = 8;

// One manifest line: name stage source [DEFINE...]; stage "data" embeds the
// source's bytes as an array instead of compiling it.
struct Entry
{
    std::string name;
    bool data = false;
    EShLanguage stage = EShLangVertex;
    std::string file;
    std::vector<std::string> defines;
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
        if (!(fields >> stage >> entry.file))
            throw std::runtime_error(where + "expected name stage source");
        if (stage == "vertex") entry.stage = EShLangVertex;
        else if (stage == "fragment") entry.stage = EShLangFragment;
        else if (stage == "data") entry.data = true;
        else throw std::runtime_error(where + "unknown stage " + stage);
        for (std::string token; fields >> token;)
            entry.defines.push_back(token);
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

std::vector<unsigned int> CompileSpirv(const Entry &entry, const std::filesystem::path &root)
{
    const auto path = root / entry.file;
    const std::string source = ReadText(path);
    std::string preamble = entry.stage == EShLangVertex ? "#define PRISTON_VERTEX_SHADER 1\n" : "#define PRISTON_FRAGMENT_SHADER 1\n";
    // NAME defines NAME as 1; NAME=VALUE defines it as VALUE.
    for (const auto &define : entry.defines)
    {
        const auto equals = define.find('=');
        preamble += "#define " + (equals == std::string::npos ? define + " 1" :
            define.substr(0, equals) + " " + define.substr(equals + 1)) + "\n";
    }

    glslang::TShader shader(entry.stage);
    const char *strings[] = {source.c_str()};
    const std::string fileName = path.u8string();
    const char *names[] = {fileName.c_str()};
    shader.setStringsWithLengthsAndNames(strings, nullptr, names, 1);
    shader.setPreamble(preamble.c_str());
    const auto messages = static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules);
    shader.setEnvInput(glslang::EShSourceGlsl, entry.stage, glslang::EShClientVulkan, 100);
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_3);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_6);
    Includer includer(root);
    if (!shader.parse(GetDefaultResources(), 450, false, messages, includer))
        throw std::runtime_error(entry.name + ": " + shader.getInfoLog() + shader.getInfoDebugLog());
    glslang::TProgram program;
    program.addShader(&shader);
    if (!program.link(messages)) throw std::runtime_error(entry.name + ": " + program.getInfoLog());
    std::vector<unsigned int> spirv;
    glslang::SpvOptions options;
    glslang::GlslangToSpv(*program.getIntermediate(entry.stage), spirv, &options);
    spvtools::Optimizer optimizer(SPV_ENV_VULKAN_1_3);
    std::string log;
    optimizer.SetMessageConsumer([&](spv_message_level_t, const char *, const spv_position_t &, const char *text) {
        log += text;
        log += "\n";
    });
    optimizer.RegisterPerformancePasses();
    std::vector<unsigned int> optimized;
    if (!optimizer.Run(spirv.data(), spirv.size(), &optimized))
        throw std::runtime_error(entry.name + ": SPIR-V optimization failed: " + log);
    return optimized;
}

// Offsets every texture binding of set 0 by kVulkanTextureBindingBase in
// place: the binding decoration's literal is patched in the SPIR-V words.
void OffsetVulkanTextureBindings(const Entry &entry, std::vector<unsigned int> &spirv)
{
    spirv_cross::Compiler compiler(spirv);
    const auto resources = compiler.get_shader_resources();
    // Texel buffers (samplerBuffer) carry no sampler: Vulkan lists them as
    // images. Storage images share the texture numbering.
    std::vector<spirv_cross::Resource> textures(resources.sampled_images.begin(), resources.sampled_images.end());
    textures.insert(textures.end(), resources.storage_images.begin(), resources.storage_images.end());
    for (const auto &resource : resources.separate_images)
        if (compiler.get_type(resource.type_id).image.dim == spv::DimBuffer)
            textures.push_back(resource);
    for (const auto &resource : textures)
    {
        if (compiler.get_decoration(resource.id, spv::DecorationDescriptorSet) != 0)
            continue;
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

struct Reflection
{
    std::vector<Binding> bindings;
    // The stage reads the scene's texture array (set 1, binding 0).
    bool sceneTextures = false;
};

// Descriptor bindings (set 0) of a Vulkan stage, sorted by binding. Set 1 may
// only hold the scene's runtime-sized texture array at binding 0.
Reflection ReflectVulkanBindings(const Entry &entry, const std::vector<unsigned int> &spirv)
{
    spirv_cross::Compiler compiler(spirv);
    const auto resources = compiler.get_shader_resources();
    Reflection reflection;
    std::vector<Binding> &bindings = reflection.bindings;
    const auto add = [&](const spirv_cross::Resource &resource, const char *type) {
        const auto set = compiler.get_decoration(resource.id, spv::DecorationDescriptorSet);
        const auto &declared = compiler.get_type(resource.type_id);
        if (set == 1 && compiler.get_decoration(resource.id, spv::DecorationBinding) == 0 &&
            declared.basetype == spirv_cross::SPIRType::SampledImage && declared.array.size() == 1 &&
            declared.array[0] == 0)
        {
            reflection.sceneTextures = true;
            return;
        }
        if (set != 0)
            throw std::runtime_error(entry.name + ": " + resource.name + " is not in descriptor set 0");
        const unsigned int count = declared.array.empty() ? 1u : declared.array[0];
        const char *dimension = "None";
        if ((declared.basetype == spirv_cross::SPIRType::SampledImage ||
                declared.basetype == spirv_cross::SPIRType::Image) && declared.image.dim != spv::DimBuffer)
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
    for (const auto &resource : resources.storage_buffers)
        add(resource, "StorageBuffer");
    for (const auto &resource : resources.storage_images)
    {
        if (compiler.get_type(resource.type_id).image.dim == spv::DimBuffer)
            throw std::runtime_error(entry.name + ": " + resource.name + " is a storage texel buffer");
        add(resource, "StorageImage");
    }
    for (const auto &resource : resources.acceleration_structures)
        add(resource, "AccelerationStructure");
    if (!resources.separate_samplers.empty() || !resources.push_constant_buffers.empty())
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
    return reflection;
}

std::vector<unsigned char> SpirvBytes(const std::vector<unsigned int> &spirv)
{
    const auto *bytes = reinterpret_cast<const unsigned char *>(spirv.data());
    return {bytes, bytes + spirv.size() * sizeof(unsigned int)};
}

void WriteBytes(std::ostream &out, const std::vector<unsigned char> &bytes)
{
    out << "{";
    char hex[8];
    for (std::size_t index = 0; index < bytes.size(); ++index)
    {
        if (index % 24 == 0) out << "\n    ";
        std::snprintf(hex, sizeof(hex), "0x%02x,", bytes[index]);
        out << hex;
    }
    out << "\n};\n";
}

std::string Generate(const std::vector<Entry> &entries, const std::vector<std::vector<unsigned char>> &outputs,
    const std::vector<Reflection> &reflections)
{
    std::ostringstream out;
    out << "#pragma once\n// Generated by PristonShaderCompiler from src/render/shaders. Do not edit.\n"
        << "#include \"render/shared/CompiledShader.h\"\n\n"
        << "namespace Priston::Render::CompiledShaders\n{\n";
    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        const auto &entry = entries[index];
        if (entry.data)
        {
            out << "inline constexpr unsigned char " << entry.name << "[] = ";
            WriteBytes(out, outputs[index]);
            out << "\n";
            continue;
        }
        // SPIR-V is read as 32-bit words.
        out << "alignas(4) inline constexpr unsigned char " << entry.name << "Code[] = ";
        WriteBytes(out, outputs[index]);
        const auto &bindings = reflections[index].bindings;
        out << "inline constexpr ShaderBinding " << entry.name << "Bindings[] = {";
        for (const auto &binding : bindings)
            out << "\n    {" << binding.binding << "u, ShaderBindingType::" << binding.type << ", " << binding.count <<
                "u, ShaderImageDimension::" << binding.dimension << "},";
        if (bindings.empty())
            out << "\n    {0u, ShaderBindingType::UniformBuffer, 0u, ShaderImageDimension::None},";
        out << "\n};\n";
        out << "inline constexpr CompiledShader " << entry.name << "{" << entry.name << "Code, "
            << outputs[index].size() << "u, \"" << entry.name << "\", " << entry.name << "Bindings, "
            << bindings.size() << "u, " << (reflections[index].sceneTextures ? "true" : "false") << "};\n\n";
    }
    out << "} // namespace Priston::Render::CompiledShaders\n";
    return out.str();
}

int Usage()
{
    std::cerr << "usage: PristonShaderCompiler --manifest <shaders.txt> --output <header>\n";
    return 2;
}
} // namespace

int main(int argc, char **argv)
{
    std::string manifest, output;
    for (int index = 1; index + 1 < argc; index += 2)
    {
        const std::string option = argv[index];
        if (option == "--manifest") manifest = argv[index + 1];
        else if (option == "--output") output = argv[index + 1];
        else return Usage();
    }
    if (manifest.empty() || output.empty()) return Usage();
    try
    {
        const auto manifestPath = std::filesystem::u8path(manifest);
        const auto entries = ReadManifest(manifestPath);
        glslang::InitializeProcess();
        std::vector<std::vector<unsigned char>> outputs;
        std::vector<Reflection> reflections(entries.size());
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const auto &entry = entries[index];
            if (entry.data)
            {
                const std::string bytes = ReadText(manifestPath.parent_path() / entry.file);
                outputs.emplace_back(bytes.begin(), bytes.end());
                continue;
            }
            auto spirv = CompileSpirv(entry, manifestPath.parent_path());
            OffsetVulkanTextureBindings(entry, spirv);
            reflections[index] = ReflectVulkanBindings(entry, spirv);
            outputs.push_back(SpirvBytes(spirv));
        }
        glslang::FinalizeProcess();
        const std::string generated = Generate(entries, outputs, reflections);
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
