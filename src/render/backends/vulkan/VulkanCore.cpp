#include "render/backends/vulkan/VulkanCore.h"

#include "core/diagnostics/Log.h"
#include "platform/AtomicFile.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <SDL.h>
#include <SDL_vulkan.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace Priston::Render::Vulkan
{
namespace
{
// The stages that write the acquired swapchain image. The frame's submission
// waits for the acquire only there, so its earlier passes run meanwhile; the
// image's first barrier starts from them, which chains it to that wait.
constexpr VkPipelineStageFlags2 kSwapchainWriteStages =
    VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;

std::filesystem::path pipelineCacheDirectory;

std::filesystem::path PipelineCacheDirectory()
{
    return pipelineCacheDirectory.empty() ? std::filesystem::current_path() / "cache" : pipelineCacheDirectory;
}

// The driver's compiled pipelines, kept between runs beside the texture cache.
std::filesystem::path PipelineCachePath()
{
    return PipelineCacheDirectory() / "vulkan-pipelines.bin";
}

std::filesystem::path PipelineRecipesPath()
{
    return PipelineCacheDirectory() / "vulkan-pipelines.list";
}

// Recipes the file keeps at most: the newest past this many are dropped.
constexpr std::size_t kMaxPipelineRecipes = 4096;

// A blob another device or driver wrote, or a truncated one, is not passed on:
// some drivers trust the data they are given.
std::vector<char> LoadPipelineCache(const VkPhysicalDeviceProperties &properties)
{
    std::ifstream stream(PipelineCachePath(), std::ios::binary);
    std::vector<char> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    VkPipelineCacheHeaderVersionOne header{};
    if(bytes.size() < sizeof(header))
        return {};
    std::memcpy(&header, bytes.data(), sizeof(header));
    if(header.headerSize < sizeof(header) || header.headerSize > bytes.size() ||
        header.headerVersion != VK_PIPELINE_CACHE_HEADER_VERSION_ONE || header.vendorID != properties.vendorID ||
        header.deviceID != properties.deviceID ||
        std::memcmp(header.pipelineCacheUUID, properties.pipelineCacheUUID, VK_UUID_SIZE) != 0)
        return {};
    return bytes;
}

constexpr VkDeviceSize kUploadChunk = 16u << 20;
constexpr VkDeviceSize kLoadingUploadLimit = 128u << 20;
constexpr VkBufferUsageFlags kUploadUsage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT;
constexpr VkFormat kEmptyTexelFormat = VK_FORMAT_R32_UINT;

bool DepthFormat(VkFormat format)
{
    return format == VK_FORMAT_D16_UNORM || format == VK_FORMAT_D32_SFLOAT || format == VK_FORMAT_D24_UNORM_S8_UINT ||
        format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D16_UNORM_S8_UINT;
}

bool StencilFormat(VkFormat format)
{
    return format == VK_FORMAT_D24_UNORM_S8_UINT || format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
        format == VK_FORMAT_D16_UNORM_S8_UINT;
}

// Bytes per texel of the uncompressed formats the renderer reads back.
std::uint32_t TexelBytes(VkFormat format)
{
    switch(format)
    {
    case VK_FORMAT_R8_UNORM: return 1;
    case VK_FORMAT_R16_UNORM: case VK_FORMAT_R16_SFLOAT: case VK_FORMAT_D16_UNORM: case VK_FORMAT_R8G8_UNORM: return 2;
    case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB: case VK_FORMAT_B8G8R8A8_UNORM:
    case VK_FORMAT_B8G8R8A8_SRGB: case VK_FORMAT_R32_SFLOAT: case VK_FORMAT_D32_SFLOAT: case VK_FORMAT_R16G16_SFLOAT:
    case VK_FORMAT_R32_UINT: case VK_FORMAT_A2B10G10R10_UNORM_PACK32: case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
        return 4;
    case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R32G32_SFLOAT: return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT: case VK_FORMAT_R32G32B32A32_UINT: return 16;
    default: return 0;
    }
}

// Bytes per 4x4 block of the compressed formats textures use.
std::uint32_t BlockBytes(VkFormat format)
{
    switch(format)
    {
    case VK_FORMAT_BC4_UNORM_BLOCK: return 8;
    case VK_FORMAT_BC5_UNORM_BLOCK: case VK_FORMAT_BC7_UNORM_BLOCK: case VK_FORMAT_BC7_SRGB_BLOCK: return 16;
    default: return 0;
    }
}

VkImageAspectFlags AspectOf(VkFormat format)
{
    if(!DepthFormat(format))
        return VK_IMAGE_ASPECT_COLOR_BIT;
    return StencilFormat(format) ? VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT : VK_IMAGE_ASPECT_DEPTH_BIT;
}

// Views sample depth only.
VkImageAspectFlags ViewAspect(VkImageAspectFlags aspect)
{
    return (aspect & VK_IMAGE_ASPECT_DEPTH_BIT) ? VK_IMAGE_ASPECT_DEPTH_BIT : aspect;
}

constexpr VkAccessFlags2 kWriteAccess = VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
    VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_HOST_WRITE_BIT |
    VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
constexpr VkPipelineStageFlags2 kSampledStages =
    VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;

std::uint64_t Hash(std::uint64_t seed, std::uint64_t value)
{
    return seed ^ (value + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2));
}

VKAPI_ATTR VkBool32 VKAPI_CALL DebugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT *data, void *user)
{
    if(severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT && user)
        static_cast<Device *>(user)->CountValidationError();
    if(severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT && data && data->pMessage)
        Log::getInstance()->output(severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT ? LOG_ERROR : LOG_DEBUG,
            "Vulkan validation: %s", data->pMessage);
    return VK_FALSE;
}
}

const char *ResultName(VkResult result)
{
    switch(result)
    {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
    case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
    default: return "VkResult";
    }
}

bool SamplerDesc::operator==(const SamplerDesc &other) const
{
    return filter == other.filter && minFilter == other.minFilter && mipmap == other.mipmap && addressU == other.addressU &&
        addressV == other.addressV && addressW == other.addressW && anisotropy == other.anisotropy &&
        maxLod == other.maxLod && compare == other.compare && compareOp == other.compareOp;
}

Image::~Image()
{
    if(device_)
        device_->RetireImage(*this);
}

Image &Device::DefaultTexture(ShaderImageDimension dimension)
{
    return *defaultTextures_[dimension == ShaderImageDimension::Image2DArray ? 1 :
        dimension == ShaderImageDimension::Cube ? 2 : dimension == ShaderImageDimension::Image3D ? 3 : 0];
}

VkImageView Image::SubresourceView(std::uint32_t mip, std::uint32_t layer)
{
    if(!device_ || mip >= desc_.mipLevels || layer >= desc_.layers)
        return VK_NULL_HANDLE;
    if(desc_.mipLevels == 1 && desc_.layers == 1 && !desc_.cube)
        return view_;
    const std::uint32_t key = (mip << 16) | layer;
    std::lock_guard<std::mutex> lock(device_->mutex_);
    if(const auto found = subresourceViews_.find(key); found != subresourceViews_.end())
        return found->second;
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image_;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = desc_.format;
    info.subresourceRange = {ViewAspect(aspect_), mip, 1, layer, 1};
    VkImageView view = VK_NULL_HANDLE;
    if(vkCreateImageView(device_->Handle(), &info, nullptr, &view) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    subresourceViews_[key] = view;
    return view;
}

Program::~Program()
{
    Destroy();
}

void SetPipelineCacheDirectory(const std::filesystem::path &directory)
{
    pipelineCacheDirectory = directory;
}

std::string EncodePipelineRecipe(const PipelineRecipe &recipe)
{
    std::string line = recipe.program;
    const auto add = [&](std::uint64_t value) { line += ' ' + std::to_string(value); };
    add(recipe.colorCount);
    for(std::uint32_t index = 0; index < recipe.colorCount && index < kMaxColorTargets; ++index)
    {
        const BlendState &state = recipe.blend[index];
        add(static_cast<std::uint64_t>(recipe.colors[index]));
        for(const std::uint64_t value : {std::uint64_t(state.enable), std::uint64_t(state.sourceColor),
                 std::uint64_t(state.destinationColor), std::uint64_t(state.colorOp), std::uint64_t(state.sourceAlpha),
                 std::uint64_t(state.destinationAlpha), std::uint64_t(state.alphaOp), std::uint64_t(state.writeMask)})
            add(value);
    }
    add(static_cast<std::uint64_t>(recipe.depth));
    add(static_cast<std::uint64_t>(recipe.samples));
    add(recipe.alphaToCoverage ? 1u : 0u);
    return line;
}

bool DecodePipelineRecipe(const std::string &line, PipelineRecipe *recipe)
{
    if(!recipe)
        return false;
    // The program's name holds no spaces.
    const std::size_t space = line.find(' ');
    if(space == 0 || space == std::string::npos)
        return false;
    PipelineRecipe result;
    result.program = line.substr(0, space);
    std::vector<std::uint64_t> values;
    std::size_t position = space;
    while(position < line.size())
    {
        while(position < line.size() && line[position] == ' ')
            ++position;
        if(position >= line.size())
            break;
        std::uint64_t value = 0;
        bool digits = false;
        for(; position < line.size() && line[position] != ' '; ++position)
        {
            if(line[position] < '0' || line[position] > '9' || value > (~0ull) / 10)
                return false;
            value = value * 10 + static_cast<std::uint64_t>(line[position] - '0');
            digits = true;
        }
        if(!digits)
            return false;
        values.push_back(value);
    }
    if(values.empty() || values[0] > kMaxColorTargets || values.size() != 1 + values[0] * 9 + 3)
        return false;
    result.colorCount = static_cast<std::uint32_t>(values[0]);
    std::size_t next = 1;
    for(std::uint32_t index = 0; index < result.colorCount; ++index)
    {
        result.colors[index] = static_cast<VkFormat>(values[next++]);
        BlendState &state = result.blend[index];
        state.enable = values[next++] != 0;
        state.sourceColor = static_cast<VkBlendFactor>(values[next++]);
        state.destinationColor = static_cast<VkBlendFactor>(values[next++]);
        state.colorOp = static_cast<VkBlendOp>(values[next++]);
        state.sourceAlpha = static_cast<VkBlendFactor>(values[next++]);
        state.destinationAlpha = static_cast<VkBlendFactor>(values[next++]);
        state.alphaOp = static_cast<VkBlendOp>(values[next++]);
        state.writeMask = static_cast<VkColorComponentFlags>(values[next++]);
    }
    result.depth = static_cast<VkFormat>(values[next++]);
    result.samples = static_cast<VkSampleCountFlagBits>(values[next++]);
    result.alphaToCoverage = values[next++] != 0;
    *recipe = std::move(result);
    return true;
}

bool Program::Create(Device &device, const CompiledShader &vertex, const CompiledShader *fragment,
    VertexLayout layout)
{
    Destroy();
    device_ = &device;
    name_ = vertex.name ? vertex.name : "program";
    if(fragment && fragment->name)
        name_ += std::string("+") + fragment->name;
    vertexLayout_ = std::move(layout);
    const auto createModule = [&](const CompiledShader &shader, VkShaderModule *module) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = shader.size;
        info.pCode = static_cast<const std::uint32_t *>(shader.code);
        return vkCreateShaderModule(device.Handle(), &info, nullptr, module) == VK_SUCCESS;
    };
    // The union of both stages' bindings.
    const auto merge = [&](const CompiledShader &shader, VkShaderStageFlags stage) {
        for(std::size_t index = 0; index < shader.bindingCount; ++index)
        {
            const ShaderBinding &binding = shader.bindings[index];
            const VkDescriptorType type = binding.type == ShaderBindingType::UniformBuffer ?
                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : binding.type == ShaderBindingType::UniformTexelBuffer ?
                VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER : binding.type == ShaderBindingType::StorageBuffer ?
                VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : binding.type == ShaderBindingType::AccelerationStructure ?
                VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : binding.type == ShaderBindingType::StorageImage ?
                VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            auto existing = std::find_if(bindings_.begin(), bindings_.end(),
                [&](const VkDescriptorSetLayoutBinding &other) { return other.binding == binding.binding; });
            if(existing != bindings_.end())
            {
                if(existing->descriptorType != type)
                    return false;
                existing->stageFlags |= stage;
                existing->descriptorCount = std::max(existing->descriptorCount, binding.count);
                continue;
            }
            if(binding.binding >= kMaxBindings)
                return false;
            bindings_.push_back({binding.binding, type, binding.count, stage, nullptr});
            dimensions_.push_back(binding.dimension);
        }
        return true;
    };
    bool created = createModule(vertex, &vertex_) && merge(vertex, VK_SHADER_STAGE_VERTEX_BIT);
    if(created && fragment)
        created = createModule(*fragment, &fragment_) && merge(*fragment, VK_SHADER_STAGE_FRAGMENT_BIT);
    sceneTextures_ = vertex.sceneTextures || (fragment && fragment->sceneTextures);
    if(sceneTextures_ && !device.SceneTextureLayout())
        created = false;
    if(created)
    {
        VkDescriptorSetLayoutCreateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        setInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
        setInfo.bindingCount = static_cast<std::uint32_t>(bindings_.size());
        setInfo.pBindings = bindings_.data();
        created = vkCreateDescriptorSetLayout(device.Handle(), &setInfo, nullptr, &setLayout_) == VK_SUCCESS;
    }
    if(created)
    {
        const VkDescriptorSetLayout layouts[] = {setLayout_, device.SceneTextureLayout()};
        VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layoutInfo.setLayoutCount = sceneTextures_ ? 2u : 1u;
        layoutInfo.pSetLayouts = layouts;
        created = vkCreatePipelineLayout(device.Handle(), &layoutInfo, nullptr, &pipelineLayout_) == VK_SUCCESS;
    }
    if(!created)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan program %s creation failed", name_.c_str());
        Destroy();
        return false;
    }
    id_ = device.NextProgramId();
    device.Precompile(*this);
    return true;
}

void Program::Destroy()
{
    if(precompileCancel_)
    {
        precompileCancel_->store(true);
        if(Jobs::JobSystem::Alive())
            Jobs::JobSystem::Instance().Wait(precompile_);
        precompile_ = {};
        precompileCancel_.reset();
    }
    if(!device_)
        return;
    VkDevice device = device_->Handle();
    const VkShaderModule vertex = vertex_, fragment = fragment_;
    const VkDescriptorSetLayout setLayout = setLayout_;
    const VkPipelineLayout pipelineLayout = pipelineLayout_;
    // Pipelines reference the modules and layouts only at creation; recorded
    // commands still use the layout until their frame completes.
    device_->DestroyLater([device, vertex, fragment, setLayout, pipelineLayout] {
        if(vertex) vkDestroyShaderModule(device, vertex, nullptr);
        if(fragment) vkDestroyShaderModule(device, fragment, nullptr);
        if(pipelineLayout) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        if(setLayout) vkDestroyDescriptorSetLayout(device, setLayout, nullptr);
    });
    vertex_ = fragment_ = VK_NULL_HANDLE;
    setLayout_ = VK_NULL_HANDLE;
    pipelineLayout_ = VK_NULL_HANDLE;
    bindings_.clear();
    dimensions_.clear();
    sceneTextures_ = false;
    device_ = nullptr;
}

// ---------------------------------------------------------------- Context

void Context::Begin(VkCommandBuffer commandBuffer, bool keepState)
{
    commandBuffer_ = commandBuffer;
    rendering_ = false;
    recorded_ = {};
    pipelineDirty_ = true;
    sceneTexturesDirty_ = true;
    MarkAllDirty();
    if(keepState)
        return;
    sceneTextures_ = VK_NULL_HANDLE;
    colorCount_ = 0;
    depth_ = {};
    renderExtent_ = {};
    viewport_ = {};
    scissor_ = {};
    program_ = nullptr;
    vertexBuffers_ = {};
    indexBuffer_ = VK_NULL_HANDLE;
    ClearBindings();
}

void Context::Finish()
{
    EndRendering();
    commandBuffer_ = VK_NULL_HANDLE;
}

void Context::EndRendering()
{
    if(rendering_)
    {
        vkCmdEndRendering(commandBuffer_);
        rendering_ = false;
    }
}

void Context::Transition(Image &image, std::uint32_t mip, std::uint32_t layer, VkImageLayout layout,
    VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    if(section_ && image.sampledSection_ == section_ && (image.sampledSlots_ & (1u << slot_)) &&
        layout == VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL && !(access & kWriteAccess))
        return;
    if(image.sampled_ && layout == VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL && !(stages & ~kSampledStages) &&
        !(access & ~VK_ACCESS_2_SHADER_SAMPLED_READ_BIT))
        return;
    const std::uint32_t mipBegin = mip == kAllSubresources ? 0 : mip;
    const std::uint32_t mipEnd = mip == kAllSubresources ? image.desc_.mipLevels : mip + 1;
    const std::uint32_t layerBegin = layer == kAllSubresources ? 0 : layer;
    const std::uint32_t layerEnd = layer == kAllSubresources ? image.desc_.layers : layer + 1;
    std::vector<VkImageMemoryBarrier2> &barriers = transitionBarriers_;
    barriers.clear();
    bool claimed = false;
    const auto claim = [&] {
        if(section_ && !claimed)
            Claim(image);
        claimed = true;
    };
    for(std::uint32_t l = layerBegin; l < layerEnd; ++l)
        for(std::uint32_t m = mipBegin; m < mipEnd; ++m)
        {
            Image::State &state = image.StateOf(m, l);
            const bool hazard = (state.access & kWriteAccess) || (access & kWriteAccess);
            // Reads in the state the image is in change nothing, so that
            // contexts recording in parallel may share sampled images.
            if(!state.prepared && state.layout == layout && !hazard && (state.stages & stages) == stages &&
                (state.access & access) == access)
                continue;
            claim();
            if(state.prepared && state.layout == layout)
            {
                state.prepared = false;
                continue;
            }
            state.prepared = false;
            if(state.layout == layout && !hazard)
            {
                state.stages |= stages;
                state.access |= access;
                continue;
            }
            VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            barrier.srcStageMask = state.stages ? state.stages : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            barrier.srcAccessMask = state.access & kWriteAccess;
            barrier.dstStageMask = stages;
            barrier.dstAccessMask = access;
            barrier.oldLayout = state.layout;
            barrier.newLayout = layout;
            barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = image.image_;
            barrier.subresourceRange = {image.aspect_, m, 1, l, 1};
            barriers.push_back(barrier);
            state = {layout, stages, access};
        }
    if(claimed)
        image.sampled_ = layout == VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL &&
            std::all_of(image.states_.begin(), image.states_.end(), [](const Image::State &state) {
                return state.layout == VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL && !state.prepared &&
                    (state.stages & kSampledStages) == kSampledStages &&
                    (state.access & VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) && !(state.access & kWriteAccess);
            });
    if(barriers.empty())
        return;
    device_.imageBarriers_.fetch_add(barriers.size(), std::memory_order_relaxed);
    EndRendering();
    VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.imageMemoryBarrierCount = static_cast<std::uint32_t>(barriers.size());
    dependency.pImageMemoryBarriers = barriers.data();
    vkCmdPipelineBarrier2(commandBuffer_, &dependency);
}

void Context::Claim(Image &image)
{
    std::lock_guard<std::mutex> lock(device_.mutex_);
    if(image.claimSection_ != section_)
    {
        image.claimSection_ = section_;
        image.claimSlot_ = slot_;
    }
    else if(image.claimSlot_ != slot_)
        Log::getInstance()->output(LOG_ERROR, "Vulkan parallel contexts %u and %u both change image %s", image.claimSlot_,
            slot_, image.name_.c_str());
}

void Context::AssumeSampled(Image &image)
{
    if(!section_)
        return;
    if(image.sampledSection_ != section_)
    {
        image.sampledSection_ = section_;
        image.sampledSlots_ = 0;
    }
    image.sampledSlots_ |= 1u << slot_;
}

void Context::SetRenderTargets(const RenderTarget *colors, unsigned int colorCount, const RenderTarget *depth)
{
    colorCount = std::min(colorCount, kMaxColorTargets);
    bool same = colorCount == colorCount_ && (depth ? depth_.image == depth->image && depth_.mip == depth->mip &&
        depth_.layer == depth->layer : depth_.image == nullptr);
    for(unsigned int index = 0; same && index < colorCount; ++index)
        same = colors_[index].image == colors[index].image && colors_[index].mip == colors[index].mip &&
            colors_[index].layer == colors[index].layer;
    if(same)
        return;
    EndRendering();
    pipelineDirty_ = true;
    colorCount_ = colorCount;
    for(unsigned int index = 0; index < colorCount; ++index)
        colors_[index] = colors[index];
    depth_ = depth ? *depth : RenderTarget{};
    for(std::size_t binding = 0; binding < slots_.size(); ++binding)
        for(std::size_t element = 0; element < slots_[binding].imageObjects.size(); ++element)
        {
            BindingSlot &slot = slots_[binding];
            Image *image = slot.imageObjects[element];
            if(!image)
                continue;
            bool target = depth_.image == image;
            for(unsigned int index = 0; !target && index < colorCount_; ++index)
                target = colors_[index].image == image;
            if(target)
            {
                slot.imageObjects[element] = nullptr;
                slot.images[element] = {};
                dirty_[binding] = true;
            }
        }
    const RenderTarget *first = colorCount ? &colors_[0] : depth ? &depth_ : nullptr;
    renderExtent_ = {};
    if(first && first->image)
    {
        renderExtent_.width = std::max(1u, first->image->desc_.width >> first->mip);
        renderExtent_.height = std::max(1u, first->image->desc_.height >> first->mip);
    }
}

void Context::SetRenderTarget(Image *color, Image *depth)
{
    RenderTarget colorTarget{color};
    RenderTarget depthTarget{depth};
    SetRenderTargets(color ? &colorTarget : nullptr, color ? 1u : 0u, depth ? &depthTarget : nullptr);
}

bool Context::BeginRendering()
{
    if(rendering_)
        return true;
    if(!commandBuffer_ || (!colorCount_ && !depth_.image) || !renderExtent_.width || !renderExtent_.height)
        return false;
    std::array<VkRenderingAttachmentInfo, kMaxColorTargets> colorInfos{};
    for(unsigned int index = 0; index < colorCount_; ++index)
    {
        RenderTarget &target = colors_[index];
        Transition(*target.image, target.mip, target.layer, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
        VkRenderingAttachmentInfo &info = colorInfos[index];
        info.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        info.imageView = target.image->SubresourceView(target.mip, target.layer);
        info.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
        info.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        info.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    }
    VkRenderingAttachmentInfo depthInfo{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    if(depth_.image)
    {
        Transition(*depth_.image, depth_.mip, depth_.layer, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
        depthInfo.imageView = depth_.image->SubresourceView(depth_.mip, depth_.layer);
        depthInfo.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
        depthInfo.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        depthInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    }
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea = {{0, 0}, renderExtent_};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = colorCount_;
    rendering.pColorAttachments = colorInfos.data();
    rendering.pDepthAttachment = depth_.image ? &depthInfo : nullptr;
    rendering.pStencilAttachment = depth_.image && (depth_.image->aspect_ & VK_IMAGE_ASPECT_STENCIL_BIT) ?
        &depthInfo : nullptr;
    vkCmdBeginRendering(commandBuffer_, &rendering);
    rendering_ = true;
    return true;
}

void Context::ClearRect(unsigned int target, const float color[4], int x, int y, int width, int height)
{
    if(target >= colorCount_ || !BeginRendering())
        return;
    VkClearAttachment attachment{VK_IMAGE_ASPECT_COLOR_BIT, target};
    std::memcpy(attachment.clearValue.color.float32, color, sizeof(float) * 4);
    const int left = std::max(0, x), top = std::max(0, y);
    const int right = std::min(static_cast<int>(renderExtent_.width), x + width);
    const int bottom = std::min(static_cast<int>(renderExtent_.height), y + height);
    if(right <= left || bottom <= top)
        return;
    VkClearRect rect{{{left, top}, {static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top)}}, 0, 1};
    vkCmdClearAttachments(commandBuffer_, 1, &attachment, 1, &rect);
}

void Context::ClearColor(unsigned int target, const float color[4])
{
    ClearRect(target, color, 0, 0, static_cast<int>(renderExtent_.width), static_cast<int>(renderExtent_.height));
}

void Context::ClearDepth(float depth)
{
    if(!depth_.image || !BeginRendering())
        return;
    VkClearAttachment attachment{depth_.image->aspect_, 0};
    attachment.clearValue.depthStencil = {depth, 0};
    VkClearRect rect{{{0, 0}, renderExtent_}, 0, 1};
    vkCmdClearAttachments(commandBuffer_, 1, &attachment, 1, &rect);
}

void Context::ClearImage(Image &image, const float color[4], std::uint32_t mip, std::uint32_t layer)
{
    Transition(image, mip, layer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT,
        VK_ACCESS_2_TRANSFER_WRITE_BIT);
    EndRendering();
    VkClearColorValue value{};
    std::memcpy(value.float32, color, sizeof(float) * 4);
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, mip == kAllSubresources ? 0 : mip,
        mip == kAllSubresources ? VK_REMAINING_MIP_LEVELS : 1u, layer == kAllSubresources ? 0 : layer,
        layer == kAllSubresources ? VK_REMAINING_ARRAY_LAYERS : 1u};
    vkCmdClearColorImage(commandBuffer_, image.image_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
}

void Context::ClearDepthImage(Image &image, float depth, std::uint32_t stencil)
{
    Transition(image, kAllSubresources, kAllSubresources, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    EndRendering();
    const VkClearDepthStencilValue value{depth, stencil};
    const VkImageSubresourceRange range{image.aspect_, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
    vkCmdClearDepthStencilImage(commandBuffer_, image.image_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
}

void Context::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
    // Clip y points up as in Direct3D: the viewport is flipped.
    viewport_ = {x, y + height, width, -height, minDepth, maxDepth};
}

void Context::SetScissor(int x, int y, int width, int height)
{
    const int left = std::max(0, x), top = std::max(0, y);
    scissor_ = {{left, top}, {static_cast<std::uint32_t>(std::max(0, width - (left - x))),
        static_cast<std::uint32_t>(std::max(0, height - (top - y)))}};
}

void Context::SetProgram(const Program *program)
{
    if(program != program_)
        pipelineDirty_ = true;
    program_ = program;
}

void Context::SetBlend(const BlendState &blend, unsigned int target)
{
    if(target < kMaxColorTargets && !(blend_[target] == blend))
    {
        blend_[target] = blend;
        pipelineDirty_ = true;
    }
}

void Context::SetBlendAll(const BlendState &blend)
{
    for(unsigned int target = 0; target < kMaxColorTargets; ++target)
        SetBlend(blend, target);
}

void Context::SetRaster(const RasterState &raster)
{
    if(raster.alphaToCoverage != raster_.alphaToCoverage)
        pipelineDirty_ = true;
    raster_ = raster;
}

void Context::SetVertexBuffer(unsigned int stream, VkBuffer buffer, VkDeviceSize offset)
{
    if(stream < kMaxVertexStreams)
    {
        vertexBuffers_[stream] = buffer;
        vertexOffsets_[stream] = offset;
    }
}

void Context::SetIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType type)
{
    indexBuffer_ = buffer;
    indexOffset_ = offset;
    indexType_ = type;
}

UploadRange Context::AllocateUpload(VkDeviceSize size, VkDeviceSize alignment)
{
    if(!section_)
        return device_.AllocateUpload(size, alignment);
    alignment = std::max<VkDeviceSize>(alignment, 16);
    const auto align = [alignment](VkDeviceSize value) { return (value + alignment - 1) / alignment * alignment; };
    VkDeviceSize offset = align(block_.offset + blockUsed_);
    if(blockSection_ != section_ || !block_.data || offset + size > block_.offset + blockSize_)
    {
        constexpr VkDeviceSize kBlock = 64u << 10;
        blockSize_ = std::max(kBlock, size + alignment);
        block_ = device_.AllocateUpload(blockSize_, 256);
        blockSection_ = section_;
        blockUsed_ = 0;
        if(!block_.data)
            return {};
        offset = align(block_.offset);
    }
    blockUsed_ = offset + size - block_.offset;
    return {block_.buffer, offset, static_cast<unsigned char *>(block_.data) + (offset - block_.offset)};
}

void Context::SetUniform(std::uint32_t binding, const void *data, std::size_t size)
{
    const UploadRange range = AllocateUpload(size, device_.Info().limits.minUniformBufferOffsetAlignment);
    if(!range.data)
        return;
    std::memcpy(range.data, data, size);
    SetUniformBuffer(binding, range.buffer, range.offset, size);
}

void Context::SetUniformBuffer(std::uint32_t binding, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize size)
{
    if(binding >= kMaxBindings)
        return;
    BindingSlot &slot = slots_[binding];
    // A null buffer unbinds: draws read the device's empty buffer.
    const VkDescriptorType type = buffer ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_MAX_ENUM;
    if(slot.type == type && slot.buffer.buffer == buffer && slot.buffer.offset == offset && slot.buffer.range == size)
        return;
    dirty_[binding] = true;
    slot.type = type;
    slot.buffer = {buffer, offset, size};
}

void Context::SetTexture(std::uint32_t binding, Image *image, VkSampler sampler, std::uint32_t element,
    std::uint32_t mip, std::uint32_t layer)
{
    if(binding >= kMaxBindings || element >= 8)
        return;
    BindingSlot &slot = slots_[binding];
    const VkSampler resolved = sampler ? sampler : device_.DefaultSampler();
    const VkImageView view = !image ? VK_NULL_HANDLE :
        mip == kAllSubresources || layer == kAllSubresources ? image->View() : image->SubresourceView(mip, layer);
    VkDescriptorImageInfo &info = slot.images[element];
    if(slot.type == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER && slot.imageObjects[element] == image &&
        slot.mips[element] == mip && slot.layers[element] == layer && info.sampler == resolved &&
        info.imageView == view)
        return;
    dirty_[binding] = true;
    slot.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    slot.imageObjects[element] = image;
    slot.mips[element] = mip;
    slot.layers[element] = layer;
    info.sampler = resolved;
    info.imageLayout = VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL;
    info.imageView = view;
}

void Context::SetStorageImage(std::uint32_t binding, Image *image)
{
    if(binding >= kMaxBindings)
        return;
    BindingSlot &slot = slots_[binding];
    dirty_[binding] = true;
    slot = {};
    slot.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    slot.imageObjects[0] = image;
    slot.mips[0] = slot.layers[0] = kAllSubresources;
    slot.images[0] = {VK_NULL_HANDLE, image ? image->View() : VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL};
}

void Context::SetTexelBuffer(std::uint32_t binding, VkBufferView view)
{
    if(binding >= kMaxBindings)
        return;
    if(slots_[binding].type == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER && slots_[binding].texelBuffer == view)
        return;
    dirty_[binding] = true;
    slots_[binding].type = VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
    slots_[binding].texelBuffer = view;
}

void Context::SetStorageBuffer(std::uint32_t binding, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize size)
{
    if(binding >= kMaxBindings)
        return;
    dirty_[binding] = true;
    slots_[binding].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    slots_[binding].buffer = {buffer, offset, size};
}

void Context::SetAccelerationStructure(std::uint32_t binding, VkAccelerationStructureKHR structure)
{
    if(binding >= kMaxBindings)
        return;
    dirty_[binding] = true;
    slots_[binding].type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    slots_[binding].accelerationStructure = structure;
}

void Context::SetSceneTextures(VkDescriptorSet set)
{
    if(set != sceneTextures_)
        sceneTexturesDirty_ = true;
    sceneTextures_ = set;
}

void Context::GlobalBarrier(VkPipelineStageFlags2 sourceStages, VkAccessFlags2 sourceAccess,
    VkPipelineStageFlags2 destinationStages, VkAccessFlags2 destinationAccess)
{
    if(!commandBuffer_)
        return;
    EndRendering();
    VkMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    barrier.srcStageMask = sourceStages;
    barrier.srcAccessMask = sourceAccess;
    barrier.dstStageMask = destinationStages;
    barrier.dstAccessMask = destinationAccess;
    VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commandBuffer_, &dependency);
}

void Context::ClearBindings()
{
    slots_ = {};
    MarkAllDirty();
}

void Context::UnbindTextures(std::uint32_t firstBinding, std::uint32_t count)
{
    for(std::uint32_t binding = firstBinding; binding < kMaxBindings && binding < firstBinding + count; ++binding)
        if(slots_[binding].type == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
            slots_[binding].type == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE)
        {
            slots_[binding] = {};
            dirty_[binding] = true;
        }
}

TargetState Context::SaveTargets() const
{
    TargetState state;
    state.colors = colors_;
    state.colorCount = colorCount_;
    state.depth = depth_;
    state.viewport = viewport_;
    state.scissor = scissor_;
    return state;
}

void Context::RestoreTargets(const TargetState &state)
{
    SetRenderTargets(state.colors.data(), state.colorCount, state.depth.image ? &state.depth : nullptr);
    viewport_ = state.viewport;
    scissor_ = state.scissor;
}

void Context::TransitionForSampling(Image &image)
{
    Transition(image, kAllSubresources, kAllSubresources, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
        kSampledStages, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

void Context::TransitionForRendering(Image &image)
{
    if(image.aspect_ & VK_IMAGE_ASPECT_DEPTH_BIT)
        Transition(image, kAllSubresources, kAllSubresources, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    else
        Transition(image, kAllSubresources, kAllSubresources, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    if(section_)
        Claim(image);
    for(Image::State &state : image.states_)
        state.prepared = true;
    image.sampled_ = false;
}

VkPipeline Context::Pipeline()
{
    std::array<VkFormat, kMaxColorTargets> formats{};
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    for(unsigned int index = 0; index < colorCount_; ++index)
    {
        formats[index] = colors_[index].image->desc_.format;
        samples = colors_[index].image->desc_.samples;
    }
    const VkFormat depth = depth_.image ? depth_.image->desc_.format : VK_FORMAT_UNDEFINED;
    if(depth_.image)
        samples = depth_.image->desc_.samples;
    return device_.Pipeline(*program_, blend_, formats.data(), colorCount_, depth, samples, raster_.alphaToCoverage,
        &pipelines_);
}

bool Context::PrepareDraw()
{
    if(!program_ || !program_->Valid() || !commandBuffer_)
        return false;
    // Sampled images leave any attachment or transfer state before rendering;
    // storage images enter the general layout, after earlier writes.
    for(const auto &binding : program_->Bindings())
    {
        BindingSlot &slot = slots_[binding.binding];
        if(binding.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE)
        {
            if(slot.type != VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || !slot.imageObjects[0])
                return false;
            Transition(*slot.imageObjects[0], kAllSubresources, kAllSubresources, VK_IMAGE_LAYOUT_GENERAL,
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            continue;
        }
        if(binding.descriptorType != VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
            slot.type != VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)
            continue;
        for(std::uint32_t element = 0; element < binding.descriptorCount && element < 8; ++element)
            if(Image *image = slot.imageObjects[element])
                Transition(*image, slot.mips[element], slot.layers[element], VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
                    kSampledStages, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    if(!BeginRendering())
        return false;
    if(pipelineDirty_ || !recorded_.pipeline)
    {
        const VkPipeline pipeline = Pipeline();
        if(!pipeline)
            return false;
        pipelineDirty_ = false;
        if(pipeline != recorded_.pipeline)
        {
            vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            recorded_.pipeline = pipeline;
        }
    }
    const VkViewport viewport = viewport_.width > 0.0f ? viewport_ : VkViewport{0.0f,
        static_cast<float>(renderExtent_.height), static_cast<float>(renderExtent_.width),
        -static_cast<float>(renderExtent_.height), 0.0f, 1.0f};
    VkRect2D scissor{{0, 0}, renderExtent_};
    if(raster_.scissor)
    {
        const std::int32_t right = std::min<std::int32_t>(static_cast<std::int32_t>(renderExtent_.width),
            scissor_.offset.x + static_cast<std::int32_t>(scissor_.extent.width));
        const std::int32_t bottom = std::min<std::int32_t>(static_cast<std::int32_t>(renderExtent_.height),
            scissor_.offset.y + static_cast<std::int32_t>(scissor_.extent.height));
        scissor.offset = {std::min(scissor_.offset.x, right), std::min(scissor_.offset.y, bottom)};
        scissor.extent = {static_cast<std::uint32_t>(right - scissor.offset.x),
            static_cast<std::uint32_t>(bottom - scissor.offset.y)};
    }
    const bool depthAttached = depth_.image != nullptr;
    const bool all = !recorded_.dynamic;
    const RasterState &last = recorded_.raster;
    if(all)
    {
        vkCmdSetStencilTestEnable(commandBuffer_, VK_FALSE);
        vkCmdSetDepthBoundsTestEnable(commandBuffer_, VK_FALSE);
        vkCmdSetPrimitiveRestartEnable(commandBuffer_, VK_FALSE);
    }
    if(all || raster_.rasterizerDiscard != recorded_.rasterizerDiscard)
        vkCmdSetRasterizerDiscardEnable(commandBuffer_, raster_.rasterizerDiscard);
    if(all || std::memcmp(&viewport, &recorded_.viewport, sizeof(viewport)) != 0)
        vkCmdSetViewport(commandBuffer_, 0, 1, &viewport);
    if(all || std::memcmp(&scissor, &recorded_.scissor, sizeof(scissor)) != 0)
        vkCmdSetScissor(commandBuffer_, 0, 1, &scissor);
    if(all || raster_.cull != last.cull)
        vkCmdSetCullMode(commandBuffer_, raster_.cull);
    if(all || raster_.frontFace != last.frontFace)
        vkCmdSetFrontFace(commandBuffer_, raster_.frontFace);
    if(all || raster_.topology != last.topology)
        vkCmdSetPrimitiveTopology(commandBuffer_, raster_.topology);
    if(all || raster_.depthTest != last.depthTest || depthAttached != recorded_.depthAttached)
        vkCmdSetDepthTestEnable(commandBuffer_, raster_.depthTest && depthAttached);
    if(all || raster_.depthWrite != last.depthWrite || depthAttached != recorded_.depthAttached)
        vkCmdSetDepthWriteEnable(commandBuffer_, raster_.depthWrite && depthAttached);
    if(all || raster_.depthCompare != last.depthCompare)
        vkCmdSetDepthCompareOp(commandBuffer_, raster_.depthCompare);
    if(all || raster_.depthBias != last.depthBias)
        vkCmdSetDepthBiasEnable(commandBuffer_, raster_.depthBias);
    if(all || raster_.depthBiasConstant != last.depthBiasConstant || raster_.depthBiasClamp != last.depthBiasClamp ||
        raster_.depthBiasSlope != last.depthBiasSlope)
        vkCmdSetDepthBias(commandBuffer_, raster_.depthBiasConstant, raster_.depthBiasClamp, raster_.depthBiasSlope);
    recorded_.viewport = viewport;
    recorded_.scissor = scissor;
    recorded_.raster = raster_;
    recorded_.depthAttached = depthAttached;
    recorded_.rasterizerDiscard = raster_.rasterizerDiscard;
    recorded_.dynamic = true;

    // Push only the bindings set since the last push; another layout takes them all.
    const bool layoutChanged = recorded_.layout != program_->Layout();
    std::array<VkWriteDescriptorSet, kMaxBindings> writes;
    std::array<std::array<VkDescriptorImageInfo, 8>, kMaxBindings> images;
    std::array<VkDescriptorBufferInfo, kMaxBindings> buffers;
    std::array<VkBufferView, kMaxBindings> texels;
    std::array<VkWriteDescriptorSetAccelerationStructureKHR, kMaxBindings> structures;
    std::uint32_t count = 0;
    for(std::size_t index = 0; index < program_->Bindings().size(); ++index)
    {
        const VkDescriptorSetLayoutBinding &binding = program_->Bindings()[index];
        if(!layoutChanged && !dirty_[binding.binding])
            continue;
        const BindingSlot &slot = slots_[binding.binding];
        VkWriteDescriptorSet &write = writes[count];
        write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstBinding = binding.binding;
        write.descriptorCount = binding.descriptorCount;
        write.descriptorType = binding.descriptorType;
        const bool bound = slot.type == binding.descriptorType;
        if(binding.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
            binding.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)
        {
            buffers[count] = bound ? slot.buffer : VkDescriptorBufferInfo{device_.EmptyBuffer(), 0, 256};
            write.pBufferInfo = &buffers[count];
        }
        else if(binding.descriptorType == VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR)
        {
            // A ray-query program draws only with its scene bound.
            if(!bound || !slot.accelerationStructure)
                return false;
            structures[count] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
            structures[count].accelerationStructureCount = 1;
            structures[count].pAccelerationStructures = &slot.accelerationStructure;
            write.pNext = &structures[count];
            write.descriptorCount = 1;
        }
        else if(binding.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER)
        {
            texels[count] = bound && slot.texelBuffer ? slot.texelBuffer : device_.EmptyTexelView();
            write.pTexelBufferView = &texels[count];
            write.descriptorCount = 1;
        }
        else
        {
            for(std::uint32_t element = 0; element < binding.descriptorCount && element < 8; ++element)
            {
                VkDescriptorImageInfo info = bound ? slot.images[element] : VkDescriptorImageInfo{};
                if(!info.imageView)
                    info = {device_.DefaultSampler(), device_.DefaultTexture(program_->Dimensions()[index]).View(),
                        VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL};
                images[count][element] = info;
            }
            write.pImageInfo = images[count].data();
        }
        ++count;
    }
    if(program_->UsesSceneTextures() && !sceneTextures_)
        return false;
    if(count)
        vkCmdPushDescriptorSetKHR(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, program_->Layout(), 0, count,
            writes.data());
    if(program_->UsesSceneTextures() && (layoutChanged || sceneTexturesDirty_))
    {
        vkCmdBindDescriptorSets(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, program_->Layout(), 1, 1,
            &sceneTextures_, 0, nullptr);
        sceneTexturesDirty_ = false;
    }
    recorded_.layout = program_->Layout();
    dirty_.fill(false);
    std::uint32_t streams = 0;
    for(const auto &binding : program_->vertexLayout_.bindings)
        streams = std::max(streams, binding.binding + 1);
    for(std::uint32_t stream = 0; stream < streams; ++stream)
        if(vertexBuffers_[stream] && (vertexBuffers_[stream] != recorded_.vertexBuffers[stream] ||
            vertexOffsets_[stream] != recorded_.vertexOffsets[stream]))
        {
            vkCmdBindVertexBuffers(commandBuffer_, stream, 1, &vertexBuffers_[stream], &vertexOffsets_[stream]);
            recorded_.vertexBuffers[stream] = vertexBuffers_[stream];
            recorded_.vertexOffsets[stream] = vertexOffsets_[stream];
        }
    return true;
}

void Context::QueryNextDraw(VkQueryPool pool, std::uint32_t query)
{
    queryPool_ = pool;
    query_ = query;
}

void Context::Draw(std::uint32_t vertexCount, std::uint32_t firstVertex, std::uint32_t instances)
{
    const VkQueryPool pool = queryPool_;
    queryPool_ = VK_NULL_HANDLE;
    if(!vertexCount || !PrepareDraw())
        return;
    if(pool)
        vkCmdBeginQuery(commandBuffer_, pool, query_,
            device_.Info().preciseOcclusion ? VK_QUERY_CONTROL_PRECISE_BIT : 0);
    vkCmdDraw(commandBuffer_, vertexCount, instances, firstVertex, 0);
    if(pool)
        vkCmdEndQuery(commandBuffer_, pool, query_);
}

void Context::DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex, std::int32_t vertexOffset)
{
    if(!indexCount || !indexBuffer_ || !PrepareDraw())
        return;
    if(indexBuffer_ != recorded_.indexBuffer || indexOffset_ != recorded_.indexOffset ||
        indexType_ != recorded_.indexType)
    {
        vkCmdBindIndexBuffer(commandBuffer_, indexBuffer_, indexOffset_, indexType_);
        recorded_.indexBuffer = indexBuffer_;
        recorded_.indexOffset = indexOffset_;
        recorded_.indexType = indexType_;
    }
    vkCmdDrawIndexed(commandBuffer_, indexCount, 1, firstIndex, vertexOffset, 0);
}

void Context::CopyImage(Image &source, std::uint32_t sourceMip, std::uint32_t sourceLayer, Image &destination,
    std::uint32_t destinationMip, std::uint32_t destinationLayer)
{
    Transition(source, sourceMip, sourceLayer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT,
        VK_ACCESS_2_TRANSFER_READ_BIT);
    Transition(destination, destinationMip, destinationLayer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    EndRendering();
    VkImageCopy region{};
    region.srcSubresource = {source.aspect_, sourceMip, sourceLayer, 1};
    region.dstSubresource = {destination.aspect_, destinationMip, destinationLayer, 1};
    region.extent = {std::max(1u, std::min(source.desc_.width >> sourceMip, destination.desc_.width >> destinationMip)),
        std::max(1u, std::min(source.desc_.height >> sourceMip, destination.desc_.height >> destinationMip)), 1};
    vkCmdCopyImage(commandBuffer_, source.image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.image_,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void Context::ResolveImage(Image &source, Image &destination)
{
    Transition(source, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_RESOLVE_BIT,
        VK_ACCESS_2_TRANSFER_READ_BIT);
    Transition(destination, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_RESOLVE_BIT,
        VK_ACCESS_2_TRANSFER_WRITE_BIT);
    EndRendering();
    VkImageResolve region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.extent = {destination.desc_.width, destination.desc_.height, 1};
    vkCmdResolveImage(commandBuffer_, source.image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination.image_,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

void Context::GenerateMips(Image &image)
{
    // Every layer of a mip in one blit.
    for(std::uint32_t mip = 1; mip < image.desc_.mipLevels; ++mip)
    {
        Transition(image, mip - 1, kAllSubresources, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT,
            VK_ACCESS_2_TRANSFER_READ_BIT);
        Transition(image, mip, kAllSubresources, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT);
        EndRendering();
        VkImageBlit blit{};
        blit.srcSubresource = {image.aspect_, mip - 1, 0, image.desc_.layers};
        blit.srcOffsets[1] = {static_cast<std::int32_t>(std::max(1u, image.desc_.width >> (mip - 1))),
            static_cast<std::int32_t>(std::max(1u, image.desc_.height >> (mip - 1))), 1};
        blit.dstSubresource = {image.aspect_, mip, 0, image.desc_.layers};
        blit.dstOffsets[1] = {static_cast<std::int32_t>(std::max(1u, image.desc_.width >> mip)),
            static_cast<std::int32_t>(std::max(1u, image.desc_.height >> mip)), 1};
        vkCmdBlitImage(commandBuffer_, image.image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.image_,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
    }
}

void Context::UploadImage(Image &image, std::uint32_t mip, std::uint32_t layer, const void *data, std::size_t size,
    std::uint32_t rowLengthTexels)
{
    if(!data || !size)
        return;
    const UploadRange range = AllocateUpload(size, 16);
    if(!range.data)
        return;
    std::memcpy(range.data, data, size);
    Transition(image, mip, layer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT,
        VK_ACCESS_2_TRANSFER_WRITE_BIT);
    EndRendering();
    VkBufferImageCopy region{};
    region.bufferOffset = range.offset;
    region.bufferRowLength = rowLengthTexels;
    region.imageSubresource = {image.aspect_ & ~VK_IMAGE_ASPECT_STENCIL_BIT, mip, layer, 1};
    region.imageExtent = {std::max(1u, image.desc_.width >> mip), std::max(1u, image.desc_.height >> mip),
        image.desc_.volume ? std::max(1u, image.desc_.depth >> mip) : 1u};
    vkCmdCopyBufferToImage(commandBuffer_, range.buffer, image.image_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
        &region);
}

void Context::UploadBuffer(VkBuffer buffer, VkDeviceSize offset, const void *data, std::size_t size)
{
    if(!buffer || !data || !size)
        return;
    const UploadRange range = AllocateUpload(size, 16);
    if(!range.data)
        return;
    std::memcpy(range.data, data, size);
    EndRendering();
    VkBufferCopy copy{range.offset, offset, size};
    vkCmdCopyBuffer(commandBuffer_, range.buffer, buffer, 1, &copy);
    // Later reads of the buffer (vertex, index, uniform, shader) see the copy.
    VkMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT;
    VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commandBuffer_, &dependency);
}

// ---------------------------------------------------------------- Device

Device::Device() = default;

Device::~Device()
{
    Shutdown();
}

void Device::SetName(VkObjectType type, std::uint64_t handle, const char *name)
{
    if(!name || !vkSetDebugUtilsObjectNameEXT || !handle)
        return;
    VkDebugUtilsObjectNameInfoEXT info{VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT};
    info.objectType = type;
    info.objectHandle = handle;
    info.pObjectName = name;
    vkSetDebugUtilsObjectNameEXT(device_, &info);
}

bool Device::CreateInstance(bool validation)
{
    if(volkInitialize() != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan loader is not installed");
        return false;
    }
    if(volkGetInstanceVersion() < VK_API_VERSION_1_3)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan 1.3 is required");
        return false;
    }
    std::uint32_t count = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());
    const auto has = [&](const char *name) {
        return std::any_of(available.begin(), available.end(),
            [&](const VkExtensionProperties &extension) { return std::strcmp(extension.extensionName, name) == 0; });
    };
    std::vector<const char *> extensions;
    if(window_)
    {
#ifdef VK_USE_PLATFORM_WIN32_KHR
        extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
        extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#else
        // The window system's surface extensions (Xlib, XCB or Wayland).
        unsigned int windowExtensionCount = 0;
        if(!SDL_Vulkan_GetInstanceExtensions(window_, &windowExtensionCount, nullptr))
        {
            Log::getInstance()->output(LOG_ERROR, "SDL Vulkan extensions unavailable: %s", SDL_GetError());
            return false;
        }
        extensions.resize(windowExtensionCount);
        if(!SDL_Vulkan_GetInstanceExtensions(window_, &windowExtensionCount, extensions.data()))
            return false;
        extensions.resize(windowExtensionCount);
#endif
    }
    const bool debugUtils = has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if(debugUtils)
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    std::vector<const char *> layers;
    if(validation)
    {
        std::uint32_t layerCount = 0;
        vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
        std::vector<VkLayerProperties> layerProperties(layerCount);
        vkEnumerateInstanceLayerProperties(&layerCount, layerProperties.data());
        for(const auto &layer : layerProperties)
            if(std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0)
                layers.push_back("VK_LAYER_KHRONOS_validation");
        if(layers.empty())
            Log::getInstance()->output(LOG_DEBUG, "Vulkan validation layer is not installed");
    }
    VkApplicationInfo application{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    application.pApplicationName = "Priston Tale";
    application.pEngineName = "Priston";
    application.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &application;
    info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    info.enabledLayerCount = static_cast<std::uint32_t>(layers.size());
    info.ppEnabledLayerNames = layers.data();
    const VkResult result = vkCreateInstance(&info, nullptr, &instance_);
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "vkCreateInstance failed: %s", ResultName(result));
        return false;
    }
    volkLoadInstanceOnly(instance_);
    if(debugUtils && !layers.empty())
    {
        VkDebugUtilsMessengerCreateInfoEXT messenger{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        messenger.pfnUserCallback = DebugMessage;
        messenger.pUserData = this;
        vkCreateDebugUtilsMessengerEXT(instance_, &messenger, nullptr, &messenger_);
    }
    info_.validation = !layers.empty();
    validationErrors_ = 0;
    return true;
}

bool Device::PickPhysicalDevice()
{
    std::uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance_, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance_, &count, devices.data());
    int bestScore = -1;
    for(VkPhysicalDevice candidate : devices)
    {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(candidate, &properties);
        if(properties.apiVersion < VK_API_VERSION_1_3)
            continue;
        std::uint32_t extensionCount = 0;
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr);
        std::vector<VkExtensionProperties> extensions(extensionCount);
        vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data());
        const auto has = [&](const char *name) {
            return std::any_of(extensions.begin(), extensions.end(),
                [&](const VkExtensionProperties &extension) { return std::strcmp(extension.extensionName, name) == 0; });
        };
        if(!has(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME) || (window_ && !has(VK_KHR_SWAPCHAIN_EXTENSION_NAME)))
            continue;
        std::uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
        int family = -1;
        for(std::uint32_t index = 0; index < familyCount && family < 0; ++index)
        {
            VkBool32 present = VK_TRUE;
            if(surface_)
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, index, surface_, &present);
            if((families[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present)
                family = static_cast<int>(index);
        }
        if(family < 0)
            continue;
        const int score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 :
            properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
        if(score > bestScore)
        {
            bestScore = score;
            physicalDevice_ = candidate;
            queueFamily_ = static_cast<std::uint32_t>(family);
        }
    }
    if(!physicalDevice_)
    {
        Log::getInstance()->output(LOG_ERROR, "No Vulkan 1.3 device with push descriptors and presentation");
        return false;
    }
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physicalDevice_, &properties);
    info_.renderer = properties.deviceName;
    char vendor[16];
    std::snprintf(vendor, sizeof(vendor), "0x%04X", properties.vendorID);
    info_.vendor = vendor;
    char version[64];
    std::snprintf(version, sizeof(version), "Vulkan %u.%u.%u, driver 0x%08X", VK_API_VERSION_MAJOR(properties.apiVersion),
        VK_API_VERSION_MINOR(properties.apiVersion), VK_API_VERSION_PATCH(properties.apiVersion),
        properties.driverVersion);
    info_.version = version;
    info_.limits = properties.limits;
    return true;
}

bool Device::CreateDevice()
{
    std::uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(physicalDevice_, nullptr, &extensionCount, nullptr);
    std::vector<VkExtensionProperties> available(extensionCount);
    vkEnumerateDeviceExtensionProperties(physicalDevice_, nullptr, &extensionCount, available.data());
    const auto has = [&](const char *name) {
        return std::any_of(available.begin(), available.end(),
            [&](const VkExtensionProperties &extension) { return std::strcmp(extension.extensionName, name) == 0; });
    };
    std::vector<const char *> extensions{VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};
    if(window_)
        extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    const bool memoryBudget = has(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    if(memoryBudget)
        extensions.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    shaderStatistics_ = shaderStatistics_ && has(VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
    if(shaderStatistics_)
        extensions.push_back(VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);

    VkPhysicalDeviceFeatures supported{};
    vkGetPhysicalDeviceFeatures(physicalDevice_, &supported);
    // Ray queries need their extensions, buffer addresses, a runtime texture
    // array and stores from the vertex stage (the scene's pose pass).
    VkPhysicalDeviceAccelerationStructureFeaturesKHR supportedStructures{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
    VkPhysicalDeviceRayQueryFeaturesKHR supportedRayQuery{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    supportedRayQuery.pNext = &supportedStructures;
    VkPhysicalDeviceVulkan12Features supported12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    supported12.pNext = &supportedRayQuery;
    VkPhysicalDeviceFeatures2 supportedChain{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    supportedChain.pNext = &supported12;
    vkGetPhysicalDeviceFeatures2(physicalDevice_, &supportedChain);
    const bool rayQuery = has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) && has(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
        has(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) && supportedStructures.accelerationStructure &&
        supportedRayQuery.rayQuery && supported12.bufferDeviceAddress && supported12.runtimeDescriptorArray &&
        supported12.shaderSampledImageArrayNonUniformIndexing && supported12.descriptorBindingPartiallyBound &&
        supported12.descriptorBindingVariableDescriptorCount && supported.vertexPipelineStoresAndAtomics;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR structureFeatures{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
    structureFeatures.accelerationStructure = VK_TRUE;
    VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    rayQueryFeatures.pNext = &structureFeatures;
    rayQueryFeatures.rayQuery = VK_TRUE;
    VkPhysicalDeviceVulkan13Features features13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    features13.dynamicRendering = VK_TRUE;
    features13.synchronization2 = VK_TRUE;
    features13.pNext = rayQuery ? &rayQueryFeatures : nullptr;
    VkPhysicalDeviceVulkan12Features features12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    features12.pNext = &features13;
    features12.hostQueryReset = VK_TRUE;
    if(rayQuery)
    {
        extensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        extensions.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
        extensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        features12.bufferDeviceAddress = VK_TRUE;
        features12.runtimeDescriptorArray = VK_TRUE;
        features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        features12.descriptorBindingPartiallyBound = VK_TRUE;
        features12.descriptorBindingVariableDescriptorCount = VK_TRUE;
    }
    VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executables{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR};
    executables.pipelineExecutableInfo = VK_TRUE;
    executables.pNext = &features12;
    VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    features.pNext = shaderStatistics_ ? static_cast<void *>(&executables) : static_cast<void *>(&features12);
    features.features.vertexPipelineStoresAndAtomics = rayQuery ? VK_TRUE : VK_FALSE;
    features.features.samplerAnisotropy = supported.samplerAnisotropy;
    features.features.textureCompressionBC = supported.textureCompressionBC;
    features.features.independentBlend = supported.independentBlend;
    features.features.depthClamp = supported.depthClamp;
    features.features.depthBiasClamp = supported.depthBiasClamp;
    features.features.fragmentStoresAndAtomics = supported.fragmentStoresAndAtomics;
    info_.fragmentStores = supported.fragmentStoresAndAtomics == VK_TRUE;
    features.features.sampleRateShading = supported.sampleRateShading;
    features.features.imageCubeArray = supported.imageCubeArray;
    features.features.occlusionQueryPrecise = supported.occlusionQueryPrecise;
    info_.preciseOcclusion = supported.occlusionQueryPrecise == VK_TRUE;

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue.queueFamilyIndex = queueFamily_;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    info.pNext = &features;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
    info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    const VkResult result = vkCreateDevice(physicalDevice_, &info, nullptr, &device_);
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "vkCreateDevice failed: %s", ResultName(result));
        return false;
    }
    volkLoadDevice(device_);
    vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);

    VmaVulkanFunctions functions{};
    functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo allocatorInfo{};
    allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_3;
    allocatorInfo.physicalDevice = physicalDevice_;
    allocatorInfo.device = device_;
    allocatorInfo.instance = instance_;
    allocatorInfo.pVulkanFunctions = &functions;
    allocatorInfo.flags = (memoryBudget ? VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT : 0) |
        (rayQuery ? VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT : 0);
    if(vmaCreateAllocator(&allocatorInfo, &allocator_) != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan memory allocator creation failed");
        return false;
    }
    VkPhysicalDeviceProperties deviceProperties{};
    vkGetPhysicalDeviceProperties(physicalDevice_, &deviceProperties);
    const std::vector<char> savedPipelines = LoadPipelineCache(deviceProperties);
    VkPipelineCacheCreateInfo cacheInfo{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    cacheInfo.initialDataSize = savedPipelines.size();
    cacheInfo.pInitialData = savedPipelines.empty() ? nullptr : savedPipelines.data();
    if(vkCreatePipelineCache(device_, &cacheInfo, nullptr, &pipelineCache_) != VK_SUCCESS && !savedPipelines.empty())
    {
        cacheInfo.initialDataSize = 0;
        cacheInfo.pInitialData = nullptr;
        vkCreatePipelineCache(device_, &cacheInfo, nullptr, &pipelineCache_);
    }
    pipelineCacheChanged_ = false;
    loadedPipelineCacheSize_ = savedPipelines.size();
    LoadPipelineRecipes();
    if(rayQuery)
    {
        VkPhysicalDeviceAccelerationStructurePropertiesKHR structureProperties{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
        VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        properties.pNext = &structureProperties;
        vkGetPhysicalDeviceProperties2(physicalDevice_, &properties);
        info_.accelerationScratchAlignment =
            std::max<VkDeviceSize>(1, structureProperties.minAccelerationStructureScratchOffsetAlignment);
        // The stage programs keep their own samplers below the limit.
        const std::uint32_t limit = std::min(info_.limits.maxPerStageDescriptorSampledImages,
            info_.limits.maxPerStageDescriptorSamplers);
        info_.sceneTextureCapacity = limit > 64 ? std::min<std::uint32_t>(4096, limit - 64) : 0;
        const VkDescriptorBindingFlags bindingFlags =
            VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
        VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO};
        flagsInfo.bindingCount = 1;
        flagsInfo.pBindingFlags = &bindingFlags;
        const VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            info_.sceneTextureCapacity, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layoutInfo.pNext = &flagsInfo;
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = &binding;
        info_.rayQuery = info_.sceneTextureCapacity > 0 &&
            vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &sceneTextureLayout_) == VK_SUCCESS;
    }
    return true;
}

bool Device::CreateSwapchain(int width, int height)
{
    if(!surface_)
        return true;
    VkSurfaceCapabilitiesKHR capabilities{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &capabilities);
    std::uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, formats.data());
    VkSurfaceFormatKHR chosen{};
    for(const auto &format : formats)
        if((format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM) &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            chosen = format;
            break;
        }
    if(chosen.format == VK_FORMAT_UNDEFINED)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan surface has no 8-bit UNORM format");
        return false;
    }
    std::uint32_t modeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &modeCount, nullptr);
    std::vector<VkPresentModeKHR> modes(modeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &modeCount, modes.data());
    info_.tearing = std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_IMMEDIATE_KHR) != modes.end();
    info_.mailbox = std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_MAILBOX_KHR) != modes.end();
    // VSync off presents immediately (tearing) like the Direct3D flip chain,
    // else in the mailbox.
    const VkPresentModeKHR mode = vsync_ ? VK_PRESENT_MODE_FIFO_KHR : info_.tearing ? VK_PRESENT_MODE_IMMEDIATE_KHR :
        info_.mailbox ? VK_PRESENT_MODE_MAILBOX_KHR : VK_PRESENT_MODE_FIFO_KHR;
    VkExtent2D extent = capabilities.currentExtent;
    if(extent.width == 0xFFFFFFFFu)
        extent = {static_cast<std::uint32_t>(std::max(width, 1)), static_cast<std::uint32_t>(std::max(height, 1))};
    if(!extent.width || !extent.height)
        return false;
    std::uint32_t imageCount = std::max(capabilities.minImageCount, 3u);
    if(capabilities.maxImageCount)
        imageCount = std::min(imageCount, capabilities.maxImageCount);
    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface_;
    info.minImageCount = imageCount;
    info.imageFormat = chosen.format;
    info.imageColorSpace = chosen.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
        VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    info.presentMode = mode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = swapchain_;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    const VkResult result = vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain);
    DestroySwapchain();
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "vkCreateSwapchainKHR failed: %s", ResultName(result));
        return false;
    }
    swapchain_ = swapchain;
    swapchainFormat_ = chosen.format;
    std::uint32_t count = 0;
    vkGetSwapchainImagesKHR(device_, swapchain_, &count, nullptr);
    std::vector<VkImage> images(count);
    vkGetSwapchainImagesKHR(device_, swapchain_, &count, images.data());
    for(VkImage handle : images)
    {
        auto image = std::make_unique<Image>();
        image->device_ = this;
        image->image_ = handle;
        image->owned_ = false;
        image->desc_.format = chosen.format;
        image->desc_.width = extent.width;
        image->desc_.height = extent.height;
        image->desc_.usage = info.imageUsage;
        image->states_.resize(1);
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = handle;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = chosen.format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCreateImageView(device_, &view, nullptr, &image->view_);
        swapchainImages_.push_back(std::move(image));
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore ready = VK_NULL_HANDLE;
        vkCreateSemaphore(device_, &semaphore, nullptr, &ready);
        presentReady_.push_back(ready);
    }
    width_ = static_cast<int>(extent.width);
    height_ = static_cast<int>(extent.height);
    swapchainStale_ = false;
    Log::getInstance()->output(LOG_DEBUG, "Vulkan swap chain %ux%u, %u images, present mode %d", extent.width,
        extent.height, count, static_cast<int>(mode));
    return true;
}

void Device::DestroySwapchain()
{
    if(!device_)
        return;
    if(!swapchainImages_.empty() || swapchain_)
        vkDeviceWaitIdle(device_);
    swapchainImages_.clear();
    for(VkSemaphore semaphore : presentReady_)
        vkDestroySemaphore(device_, semaphore, nullptr);
    presentReady_.clear();
    if(swapchain_)
        vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
}

bool Device::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
    bool validation, bool shaderStatistics)
{
    Shutdown();
    shaderStatistics_ = shaderStatistics;
    window_ = window;
    vsync_ = vsync;
    width_ = width;
    height_ = height;
    if(!CreateInstance(validation))
    {
        Shutdown();
        return false;
    }
    if(window_)
    {
#ifdef VK_USE_PLATFORM_WIN32_KHR
        VkWin32SurfaceCreateInfoKHR surface{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        surface.hinstance = GetModuleHandleW(nullptr);
        surface.hwnd = window_;
        if(vkCreateWin32SurfaceKHR(instance_, &surface, nullptr, &surface_) != VK_SUCCESS)
        {
            Log::getInstance()->output(LOG_ERROR, "Vulkan surface creation failed");
            Shutdown();
            return false;
        }
#else
        if(!SDL_Vulkan_CreateSurface(window_, instance_, &surface_))
        {
            Log::getInstance()->output(LOG_ERROR, "Vulkan surface creation failed: %s", SDL_GetError());
            Shutdown();
            return false;
        }
#endif
    }
    if(!PickPhysicalDevice() || !CreateDevice())
    {
        Shutdown();
        return false;
    }
    for(Frame &frame : frames_)
    {
        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool.queueFamilyIndex = queueFamily_;
        VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if(vkCreateCommandPool(device_, &pool, nullptr, &frame.pool) != VK_SUCCESS ||
            vkCreateFence(device_, &fence, nullptr, &frame.fence) != VK_SUCCESS ||
            vkCreateSemaphore(device_, &semaphore, nullptr, &frame.acquired) != VK_SUCCESS ||
            !CreateBuffer(frame.upload, kUploadChunk, kUploadUsage, true, "upload ring"))
        {
            Shutdown();
            return false;
        }
        VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocate.commandPool = frame.pool;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        vkAllocateCommandBuffers(device_, &allocate, &frame.commands);
    }
    context_ = std::make_unique<Context>(*this);
    if(!CreateBuffer(emptyBuffer_, 4096, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT |
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, true, "empty buffer"))
    {
        Shutdown();
        return false;
    }
    std::memset(emptyBuffer_.mapped, 0, 4096);
    emptyTexelView_ = CreateBufferView(emptyBuffer_.buffer, kEmptyTexelFormat, 0, 4096);
    defaultSampler_ = Sampler(SamplerDesc{});
    for(unsigned int index = 0; index < 4; ++index)
    {
        ImageDesc desc;
        desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        desc.layers = index == 1 ? 2 : index == 2 ? 6 : 1;
        desc.cube = index == 2;
        desc.volume = index == 3;
        defaultTextures_[index] = CreateImage(desc, "default texture");
        if(!defaultTextures_[index])
        {
            Shutdown();
            return false;
        }
        const float zero[4] = {};
        Immediate().ClearImage(*defaultTextures_[index], zero);
        Immediate().TransitionForSampling(*defaultTextures_[index]);
    }
    if(!CreateSwapchain(width, height))
    {
        Shutdown();
        return false;
    }
    Flush();
    Log::getInstance()->output(LOG_DEBUG, "Vulkan device: %s (%s)", info_.renderer.c_str(), info_.version.c_str());
    return true;
}

void Device::SavePipelineCache()
{
    std::size_t size = 0;
    if(!pipelineCache_ || !pipelineCacheChanged_ ||
        vkGetPipelineCacheData(device_, pipelineCache_, &size, nullptr) != VK_SUCCESS || size == 0 ||
        size == loadedPipelineCacheSize_)
        return;
    std::string bytes(size, '\0');
    if(vkGetPipelineCacheData(device_, pipelineCache_, &size, bytes.data()) != VK_SUCCESS)
        return;
    bytes.resize(size);
    const std::filesystem::path path = PipelineCachePath();
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
    std::string error;
    if(!Platform::WriteFileAtomically(path.string(), bytes, error))
        Log::getInstance()->output(LOG_ERROR, "Vulkan pipeline cache write failed: %s", error.c_str());
    pipelineCacheChanged_ = false;
}

void Device::Shutdown()
{
    if(device_)
    {
        vkDeviceWaitIdle(device_);
        if(recording_ && context_)
        {
            context_->Finish();
            vkEndCommandBuffer(frames_[frameIndex_].commands);
        }
        recording_ = frameActive_ = false;
    }
    parallelCount_ = 0;
    context_.reset();
    for(auto &context : parallel_)
        context.reset();
    for(auto &texture : defaultTextures_)
        texture.reset();
    DestroySwapchain();
    if(device_)
    {
        if(emptyTexelView_)
            vkDestroyBufferView(device_, emptyTexelView_, nullptr);
        emptyTexelView_ = VK_NULL_HANDLE;
        if(emptyBuffer_.buffer)
            vmaDestroyBuffer(allocator_, emptyBuffer_.buffer, emptyBuffer_.allocation);
        emptyBuffer_ = {};
        while(!retire_.empty())
        {
            auto destroy = std::move(retire_.front().second);
            retire_.pop_front();
            destroy();
        }
        for(Frame &frame : frames_)
        {
            for(Buffer &buffer : frame.overflow)
                vmaDestroyBuffer(allocator_, buffer.buffer, buffer.allocation);
            frame.overflow.clear();
            if(frame.upload.buffer)
                vmaDestroyBuffer(allocator_, frame.upload.buffer, frame.upload.allocation);
            if(frame.fence) vkDestroyFence(device_, frame.fence, nullptr);
            if(frame.acquired) vkDestroySemaphore(device_, frame.acquired, nullptr);
            if(frame.pool) vkDestroyCommandPool(device_, frame.pool, nullptr);
            for(Frame::ParallelPool &parallel : frame.parallelPools)
                if(parallel.pool) vkDestroyCommandPool(device_, parallel.pool, nullptr);
            frame = Frame{};
        }
        for(auto &pipeline : pipelines_)
            vkDestroyPipeline(device_, pipeline.second, nullptr);
        pipelines_.clear();
        for(auto &sampler : samplers_)
            vkDestroySampler(device_, sampler.second, nullptr);
        samplers_.clear();
        defaultSampler_ = VK_NULL_HANDLE;
        SavePipelineCache();
        SavePipelineRecipes();
        if(pipelineCache_)
            vkDestroyPipelineCache(device_, pipelineCache_, nullptr);
        pipelineCache_ = VK_NULL_HANDLE;
        if(sceneTextureLayout_)
            vkDestroyDescriptorSetLayout(device_, sceneTextureLayout_, nullptr);
        sceneTextureLayout_ = VK_NULL_HANDLE;
        if(allocator_)
            vmaDestroyAllocator(allocator_);
        allocator_ = nullptr;
        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
    }
    if(instance_)
    {
        if(surface_)
            vkDestroySurfaceKHR(instance_, surface_, nullptr);
        if(messenger_)
            vkDestroyDebugUtilsMessengerEXT(instance_, messenger_, nullptr);
        if(info_.validation)
            Log::getInstance()->output(validationErrors_ ? LOG_ERROR : LOG_DEBUG, "Vulkan validation: %u errors",
                validationErrors_.load());
        vkDestroyInstance(instance_, nullptr);
    }
    surface_ = VK_NULL_HANDLE;
    messenger_ = VK_NULL_HANDLE;
    instance_ = VK_NULL_HANDLE;
    physicalDevice_ = VK_NULL_HANDLE;
    frameIndex_ = 0;
    submittedSerial_ = completedSerial_ = 0;
}

bool Device::Resize(int width, int height)
{
    if(!device_)
        return false;
    width_ = width;
    height_ = height;
    if(!surface_)
        return true;
    return CreateSwapchain(width, height);
}

void Device::SetVSync(bool vsync)
{
    if(vsync == vsync_)
        return;
    vsync_ = vsync;
    swapchainStale_ = true;
}

void Device::WaitFrame(Frame &frame, bool resetUploads)
{
    if(frame.submitted)
    {
        const auto waitStart = std::chrono::steady_clock::now();
        vkWaitForFences(device_, 1, &frame.fence, VK_TRUE, UINT64_MAX);
        if(!frameActive_)
            pendingWaitMs_ +=
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waitStart).count();
        frame.submitted = false;
        completedSerial_ = std::max(completedSerial_, frame.serial);
    }
    RunRetired();
    if(!resetUploads)
        return;
    for(Buffer &buffer : frame.overflow)
        vmaDestroyBuffer(allocator_, buffer.buffer, buffer.allocation);
    frame.overflow.clear();
    frame.uploadUsed = frame.overflowUsed = 0;
    ++uploadEpoch_;
}

void Device::BeginCommands(Frame &frame, bool keepState)
{
    vkResetCommandPool(device_, frame.pool, 0);
    for(Frame::ParallelPool &parallel : frame.parallelPools)
        if(parallel.pool)
        {
            vkResetCommandPool(device_, parallel.pool, 0);
            parallel.used = 0;
        }
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(frame.commands, &begin);
    context_->Begin(frame.commands, keepState);
    recording_ = true;
}

Context &Device::Immediate()
{
    if(!recording_)
    {
        WaitFrame(frames_[frameIndex_], true);
        BeginCommands(frames_[frameIndex_], true);
    }
    return *context_;
}

bool Device::Submit(Frame &frame, bool present)
{
    context_->Finish();
    vkEndCommandBuffer(frame.commands);
    recording_ = false;
    vkResetFences(device_, 1, &frame.fence);
    VkCommandBufferSubmitInfo commands{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    commands.commandBuffer = frame.commands;
    VkSemaphoreSubmitInfo wait{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    wait.semaphore = frame.acquired;
    wait.stageMask = kSwapchainWriteStages;
    VkSemaphoreSubmitInfo signal{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commands;
    if(acquireWaitPending_)
    {
        submit.waitSemaphoreInfoCount = 1;
        submit.pWaitSemaphoreInfos = &wait;
        acquireWaitPending_ = false;
    }
    if(present)
    {
        signal.semaphore = presentReady_[swapchainIndex_];
        submit.signalSemaphoreInfoCount = 1;
        submit.pSignalSemaphoreInfos = &signal;
    }
    const VkResult result = vkQueueSubmit2(queue_, 1, &submit, frame.fence);
    frame.submitted = result == VK_SUCCESS;
    if(frame.submitted)
        frame.serial = ++submittedSerial_;
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "vkQueueSubmit2 failed: %s", ResultName(result));
        return false;
    }
    return true;
}

void Device::Flush()
{
    if(!device_ || !recording_)
        return;
    if(parallelCount_)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan flush during parallel recording ignored");
        return;
    }
    Frame &frame = frames_[frameIndex_];
    Submit(frame, false);
    WaitFrame(frame, !frameActive_);
    // An active frame keeps recording into its command buffer.
    if(frameActive_)
        BeginCommands(frame, true);
}

bool Device::BeginParallel(unsigned int count)
{
    if(!device_ || !frameActive_ || !recording_ || parallelCount_ || count > kMaxParallelContexts)
        return false;
    Frame &frame = frames_[frameIndex_];
    for(unsigned int index = 0; index <= count; ++index)
    {
        Frame::ParallelPool &parallel = frame.parallelPools[index];
        if(!parallel.pool)
        {
            VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
            poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            poolInfo.queueFamilyIndex = queueFamily_;
            if(vkCreateCommandPool(device_, &poolInfo, nullptr, &parallel.pool) != VK_SUCCESS)
            {
                parallel.pool = VK_NULL_HANDLE;
                return false;
            }
        }
        if(parallel.used == parallel.buffers.size())
        {
            VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
            allocate.commandPool = parallel.pool;
            allocate.level = VK_COMMAND_BUFFER_LEVEL_SECONDARY;
            allocate.commandBufferCount = 1;
            VkCommandBuffer buffer = VK_NULL_HANDLE;
            if(vkAllocateCommandBuffers(device_, &allocate, &buffer) != VK_SUCCESS)
                return false;
            parallel.buffers.push_back(buffer);
        }
        parallelCommands_[index] = parallel.buffers[parallel.used++];
        if(index > 0 && !parallel_[index - 1])
            parallel_[index - 1] = std::make_unique<Context>(*this, index);
    }
    VkCommandBufferInheritanceInfo inheritance{VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO};
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    begin.pInheritanceInfo = &inheritance;
    for(unsigned int index = 0; index <= count; ++index)
        vkBeginCommandBuffer(parallelCommands_[index], &begin);
    ++parallelSection_;
    context_->EndRendering();
    context_->Begin(parallelCommands_[0], true);
    context_->section_ = parallelSection_;
    for(unsigned int index = 0; index < count; ++index)
    {
        parallel_[index]->Begin(parallelCommands_[index + 1], false);
        parallel_[index]->section_ = parallelSection_;
    }
    parallelCount_ = count + 1;
    return true;
}

void Device::EndParallel()
{
    if(!parallelCount_)
        return;
    std::array<VkCommandBuffer, kMaxParallelContexts + 1> order{};
    const unsigned int count = parallelCount_ - 1;
    for(unsigned int index = 0; index < count; ++index)
    {
        parallel_[index]->Finish();
        parallel_[index]->section_ = 0;
        vkEndCommandBuffer(parallelCommands_[index + 1]);
        order[index] = parallelCommands_[index + 1];
    }
    context_->Finish();
    context_->section_ = 0;
    vkEndCommandBuffer(parallelCommands_[0]);
    order[count] = parallelCommands_[0];
    Frame &frame = frames_[frameIndex_];
    context_->Begin(frame.commands, true);
    vkCmdExecuteCommands(frame.commands, parallelCount_, order.data());
    parallelCount_ = 0;
}

bool Device::BeginFrame()
{
    if(!device_ || frameActive_)
        return device_ != VK_NULL_HANDLE;
    if(!recording_)
    {
        WaitFrame(frames_[frameIndex_], true);
        BeginCommands(frames_[frameIndex_], false);
    }
    const auto acquireStart = std::chrono::steady_clock::now();
    if(swapchain_ || surface_)
    {
        if(swapchainStale_ && !CreateSwapchain(width_, height_))
            return false;
        Frame &frame = frames_[frameIndex_];
        for(int attempt = 0; attempt < 2; ++attempt)
        {
            const VkResult result = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, frame.acquired,
                VK_NULL_HANDLE, &swapchainIndex_);
            if(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
            {
                acquireWaitPending_ = true;
                break;
            }
            if(result != VK_ERROR_OUT_OF_DATE_KHR || !CreateSwapchain(width_, height_))
            {
                Log::getInstance()->output(LOG_ERROR, "vkAcquireNextImageKHR failed: %s", ResultName(result));
                return false;
            }
        }
        if(!acquireWaitPending_)
            return false;
        // Every frame redraws the whole image.
        swapchainImages_[swapchainIndex_]->states_[0] = {VK_IMAGE_LAYOUT_UNDEFINED, kSwapchainWriteStages,
            VK_ACCESS_2_NONE};
        swapchainImages_[swapchainIndex_]->sampled_ = false;
    }
    frameWaitMs_ = pendingWaitMs_ +
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - acquireStart).count();
    pendingWaitMs_ = 0.0;
    frameActive_ = true;
    return true;
}

bool Device::EndFrame()
{
    if(!frameActive_)
        return false;
    Frame &frame = frames_[frameIndex_];
    bool presented = true;
    if(swapchain_)
    {
        Image &back = *swapchainImages_[swapchainIndex_];
        context_->EndRendering();
        // The presentation engine reads the image after the submit's signal.
        VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        barrier.srcStageMask = back.states_[0].stages ? back.states_[0].stages : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        barrier.srcAccessMask = back.states_[0].access & kWriteAccess;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        barrier.oldLayout = back.states_[0].layout;
        barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = back.image_;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dependency.imageMemoryBarrierCount = 1;
        dependency.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2(frame.commands, &dependency);
        back.states_[0] = {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE};
        back.sampled_ = false;
        presented = Submit(frame, true);
        if(presented)
        {
            VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
            present.waitSemaphoreCount = 1;
            present.pWaitSemaphores = &presentReady_[swapchainIndex_];
            present.swapchainCount = 1;
            present.pSwapchains = &swapchain_;
            present.pImageIndices = &swapchainIndex_;
            const VkResult result = vkQueuePresentKHR(queue_, &present);
            if(result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
                swapchainStale_ = true;
            else if(result != VK_SUCCESS)
            {
                Log::getInstance()->output(LOG_ERROR, "vkQueuePresentKHR failed: %s", ResultName(result));
                presented = false;
            }
        }
    }
    else
        presented = Submit(frame, false);
    frameActive_ = false;
    frameIndex_ = (frameIndex_ + 1) % kFramesInFlight;
    return presented;
}

std::unique_ptr<Image> Device::CreateImage(const ImageDesc &desc, const char *name)
{
    if(!device_ || !desc.width || !desc.height)
        return nullptr;
    auto image = std::make_unique<Image>();
    image->desc_ = desc;
    image->aspect_ = AspectOf(desc.format);
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.flags = desc.cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    info.imageType = desc.volume ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    info.format = desc.format;
    info.extent = {desc.width, desc.height, desc.volume ? std::max(1u, desc.depth) : 1u};
    info.mipLevels = desc.mipLevels;
    info.arrayLayers = desc.layers;
    info.samples = desc.samples;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = desc.usage;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo allocation{};
    allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    if(desc.usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))
        allocation.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
    VkResult result = vmaCreateImage(allocator_, &info, &allocation, &image->image_, &image->allocation_, nullptr);
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan image %s %ux%u creation failed: %s", name ? name : "",
            desc.width, desc.height, ResultName(result));
        return nullptr;
    }
    image->device_ = this;
    image->name_ = name ? name : "";
    image->states_.resize(static_cast<std::size_t>(desc.mipLevels) * desc.layers);
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = image->image_;
    view.viewType = desc.volume ? VK_IMAGE_VIEW_TYPE_3D : desc.cube ?
        (desc.layers > 6 ? VK_IMAGE_VIEW_TYPE_CUBE_ARRAY : VK_IMAGE_VIEW_TYPE_CUBE) :
        desc.layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    view.format = desc.format;
    view.subresourceRange = {ViewAspect(image->aspect_), 0, desc.mipLevels, 0, desc.layers};
    if(desc.usage & (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))
        result = vkCreateImageView(device_, &view, nullptr, &image->view_);
    if(result != VK_SUCCESS)
        return nullptr;
    SetName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<std::uint64_t>(image->image_), name);
    return image;
}

void Device::RetireImage(Image &image)
{
    if(!device_)
        return;
    VkDevice device = device_;
    VmaAllocator allocator = allocator_;
    const VkImage handle = image.owned_ ? image.image_ : VK_NULL_HANDLE;
    const VmaAllocation allocation = image.allocation_;
    std::vector<VkImageView> views;
    if(image.view_)
        views.push_back(image.view_);
    for(const auto &entry : image.subresourceViews_)
        if(entry.second != image.view_)
            views.push_back(entry.second);
    image.image_ = VK_NULL_HANDLE;
    image.view_ = VK_NULL_HANDLE;
    image.subresourceViews_.clear();
    image.device_ = nullptr;
    const auto destroy = [device, allocator, handle, allocation, views] {
        for(VkImageView view : views)
            vkDestroyImageView(device, view, nullptr);
        if(handle)
            vmaDestroyImage(allocator, handle, allocation);
    };
    // Swap-chain image views go with their swap chain, after a device wait.
    if(!handle)
        destroy();
    else
        DestroyLater(destroy);
}

bool Device::CreateBuffer(Buffer &buffer, VkDeviceSize size, VkBufferUsageFlags usage, bool hostVisible,
    const char *name)
{
    buffer = {};
    if(!allocator_ || !size)
        return false;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage | (hostVisible ? 0 : VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    VmaAllocationCreateInfo allocation{};
    allocation.usage = VMA_MEMORY_USAGE_AUTO;
    if(hostVisible)
        allocation.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo allocated{};
    if(vmaCreateBuffer(allocator_, &info, &allocation, &buffer.buffer, &buffer.allocation, &allocated) != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan buffer %s of %llu bytes creation failed", name ? name : "",
            static_cast<unsigned long long>(size));
        buffer = {};
        return false;
    }
    buffer.size = size;
    buffer.mapped = allocated.pMappedData;
    SetName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<std::uint64_t>(buffer.buffer), name);
    return true;
}

void Device::DestroyBuffer(Buffer &buffer)
{
    // After Shutdown the allocator released every block.
    if(!buffer.buffer || !allocator_)
    {
        buffer = {};
        return;
    }
    VmaAllocator allocator = allocator_;
    const VkBuffer handle = buffer.buffer;
    const VmaAllocation allocation = buffer.allocation;
    DestroyLater([allocator, handle, allocation] { vmaDestroyBuffer(allocator, handle, allocation); });
    buffer = {};
}

void Device::DestroyLater(std::function<void()> destroy)
{
    if(!device_)
    {
        destroy();
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    retire_.emplace_back(RecordingSerial(), std::move(destroy));
}

std::uint64_t Device::CompletedSerial()
{
    std::lock_guard<std::mutex> lock(mutex_);
    for(Frame &frame : frames_)
        if(frame.submitted && frame.serial > completedSerial_ && vkGetFenceStatus(device_, frame.fence) == VK_SUCCESS)
            completedSerial_ = frame.serial;
    return completedSerial_;
}

void Device::RunRetired()
{
    std::unique_lock<std::mutex> lock(mutex_);
    while(!retire_.empty() && retire_.front().first <= completedSerial_)
    {
        auto destroy = std::move(retire_.front().second);
        retire_.pop_front();
        lock.unlock();
        destroy();
        lock.lock();
    }
}

VkSampler Device::Sampler(const SamplerDesc &desc)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for(const auto &entry : samplers_)
        if(entry.first == desc)
            return entry.second;
    VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.magFilter = desc.filter;
    info.minFilter = desc.minFilter == VK_FILTER_MAX_ENUM ? desc.filter : desc.minFilter;
    info.mipmapMode = desc.mipmap;
    info.addressModeU = desc.addressU;
    info.addressModeV = desc.addressV;
    info.addressModeW = desc.addressW;
    info.anisotropyEnable = desc.anisotropy > 1.0f;
    info.maxAnisotropy = std::min(desc.anisotropy, info_.limits.maxSamplerAnisotropy);
    info.compareEnable = desc.compare;
    info.compareOp = desc.compareOp;
    info.maxLod = desc.maxLod;
    info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    VkSampler sampler = VK_NULL_HANDLE;
    if(vkCreateSampler(device_, &info, nullptr, &sampler) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    samplers_.emplace_back(desc, sampler);
    return sampler;
}

VkBufferView Device::CreateBufferView(VkBuffer buffer, VkFormat format, VkDeviceSize offset, VkDeviceSize range)
{
    VkBufferViewCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO};
    info.buffer = buffer;
    info.format = format;
    info.offset = offset;
    info.range = range;
    VkBufferView view = VK_NULL_HANDLE;
    vkCreateBufferView(device_, &info, nullptr, &view);
    return view;
}

UploadRange Device::AllocateUpload(VkDeviceSize size, VkDeviceSize alignment)
{
    if(!device_ || !size)
        return {};
    // Recording guarantees the frame's previous use has completed.
    if(!parallelCount_)
        Immediate();
    Frame &frame = frames_[frameIndex_];
    alignment = std::max<VkDeviceSize>(alignment, 16);
    const auto align = [alignment](VkDeviceSize value) { return (value + alignment - 1) / alignment * alignment; };
    std::unique_lock<std::mutex> lock(mutex_);
    if(frame.overflow.empty() && align(frame.uploadUsed) + size <= frame.upload.size)
    {
        const VkDeviceSize offset = align(frame.uploadUsed);
        frame.uploadUsed = offset + size;
        return {frame.upload.buffer, offset, static_cast<unsigned char *>(frame.upload.mapped) + offset};
    }
    if(frame.overflow.empty() || align(frame.overflowUsed) + size > frame.overflow.back().size)
    {
        // Loading outside frames submits instead of growing without bound.
        if(!frameActive_ && frame.overflow.size() * kUploadChunk >= kLoadingUploadLimit)
        {
            lock.unlock();
            Flush();
            return AllocateUpload(size, alignment);
        }
        Buffer chunk;
        if(!CreateBuffer(chunk, std::max(size, kUploadChunk), kUploadUsage, true, "upload overflow"))
            return {};
        frame.overflow.push_back(chunk);
        frame.overflowUsed = 0;
    }
    Buffer &chunk = frame.overflow.back();
    const VkDeviceSize offset = align(frame.overflowUsed);
    frame.overflowUsed = offset + size;
    return {chunk.buffer, offset, static_cast<unsigned char *>(chunk.mapped) + offset};
}

bool Device::ReadImage(Image &image, std::uint32_t mip, std::uint32_t layer, std::vector<unsigned char> &bytes)
{
    const std::uint32_t texel = TexelBytes(image.desc_.format), block = BlockBytes(image.desc_.format);
    if((!texel && !block) || image.desc_.samples != VK_SAMPLE_COUNT_1_BIT)
        return false;
    const std::uint32_t width = std::max(1u, image.desc_.width >> mip);
    const std::uint32_t height = std::max(1u, image.desc_.height >> mip);
    const VkDeviceSize size = block ? static_cast<VkDeviceSize>((width + 3) / 4) * ((height + 3) / 4) * block :
        static_cast<VkDeviceSize>(width) * height * texel;
    Buffer readback;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo allocation{};
    allocation.usage = VMA_MEMORY_USAGE_AUTO;
    allocation.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo allocated{};
    if(vmaCreateBuffer(allocator_, &info, &allocation, &readback.buffer, &readback.allocation, &allocated) != VK_SUCCESS)
        return false;
    Context &context = Immediate();
    context.Transition(image, mip, layer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT,
        VK_ACCESS_2_TRANSFER_READ_BIT);
    context.EndRendering();
    VkBufferImageCopy region{};
    region.imageSubresource = {ViewAspect(image.aspect_), mip, layer, 1};
    region.imageExtent = {width, height, 1};
    vkCmdCopyImageToBuffer(context.CommandBuffer(), image.image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        readback.buffer, 1, &region);
    Flush();
    vmaInvalidateAllocation(allocator_, readback.allocation, 0, size);
    const auto *data = static_cast<const unsigned char *>(allocated.pMappedData);
    bytes.assign(data, data + size);
    vmaDestroyBuffer(allocator_, readback.buffer, readback.allocation);
    return true;
}

bool Device::FormatSupports(VkFormat format, VkFormatFeatureFlags2 features) const
{
    VkFormatProperties3 properties3{VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
    VkFormatProperties2 properties{VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2};
    properties.pNext = &properties3;
    vkGetPhysicalDeviceFormatProperties2(physicalDevice_, format, &properties);
    return (properties3.optimalTilingFeatures & features) == features;
}

VkSampleCountFlagBits Device::MaxSamples(VkFormat color, VkFormat depth) const
{
    VkSampleCountFlags counts = info_.limits.framebufferColorSampleCounts & info_.limits.framebufferDepthSampleCounts;
    for(VkFormat format : {color, depth})
    {
        if(format == VK_FORMAT_UNDEFINED)
            continue;
        VkImageFormatProperties properties{};
        if(vkGetPhysicalDeviceImageFormatProperties(physicalDevice_, format, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL,
            DepthFormat(format) ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, 0,
            &properties) == VK_SUCCESS)
            counts &= properties.sampleCounts;
    }
    for(VkSampleCountFlagBits samples : {VK_SAMPLE_COUNT_8_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_2_BIT})
        if(counts & samples)
            return samples;
    return VK_SAMPLE_COUNT_1_BIT;
}

void Device::ReportShaderStatistics(const Program &program, VkPipeline pipeline)
{
    if(!reportedPrograms_.insert(program.Name()).second)
        return;
    VkPipelineInfoKHR pipelineInfo{VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR};
    pipelineInfo.pipeline = pipeline;
    std::uint32_t count = 0;
    if(vkGetPipelineExecutablePropertiesKHR(device_, &pipelineInfo, &count, nullptr) != VK_SUCCESS)
        return;
    std::vector<VkPipelineExecutablePropertiesKHR> executables(count,
        {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR});
    vkGetPipelineExecutablePropertiesKHR(device_, &pipelineInfo, &count, executables.data());
    for(std::uint32_t index = 0; index < count; ++index)
    {
        VkPipelineExecutableInfoKHR executable{VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR};
        executable.pipeline = pipeline;
        executable.executableIndex = index;
        std::uint32_t statisticCount = 0;
        vkGetPipelineExecutableStatisticsKHR(device_, &executable, &statisticCount, nullptr);
        std::vector<VkPipelineExecutableStatisticKHR> statistics(statisticCount,
            {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR});
        vkGetPipelineExecutableStatisticsKHR(device_, &executable, &statisticCount, statistics.data());
        std::string line;
        for(const auto &statistic : statistics)
        {
            char value[64] = {};
            switch(statistic.format)
            {
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR:
                std::snprintf(value, sizeof(value), "%s", statistic.value.b32 ? "true" : "false"); break;
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR:
                std::snprintf(value, sizeof(value), "%lld", static_cast<long long>(statistic.value.i64)); break;
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR:
                std::snprintf(value, sizeof(value), "%llu", static_cast<unsigned long long>(statistic.value.u64)); break;
            default:
                std::snprintf(value, sizeof(value), "%g", statistic.value.f64); break;
            }
            line += std::string(line.empty() ? "" : ", ") + statistic.name + "=" + value;
        }
        Log::getInstance()->output(LOG_DEBUG, "Shader statistics %s [%s]: %s", program.Name(),
            executables[index].name, line.c_str());
    }
}

std::uint64_t Device::PipelineKey(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
    const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
    bool alphaToCoverage)
{
    std::uint64_t key = Hash(program.id_, colorCount);
    for(unsigned int index = 0; index < colorCount; ++index)
    {
        const BlendState &state = blend[index];
        key = Hash(key, colors[index]);
        key = Hash(key, (state.enable ? 1u : 0u) | (state.sourceColor << 1) | (state.destinationColor << 6) |
            (state.colorOp << 11) | (static_cast<std::uint64_t>(state.sourceAlpha) << 16) |
            (static_cast<std::uint64_t>(state.destinationAlpha) << 21) |
            (static_cast<std::uint64_t>(state.alphaOp) << 26) | (static_cast<std::uint64_t>(state.writeMask) << 31));
    }
    key = Hash(Hash(Hash(key, depth), samples), alphaToCoverage ? 1u : 0u);
    return key;
}

VkPipeline Device::Pipeline(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
    const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
    bool alphaToCoverage, std::unordered_map<std::uint64_t, VkPipeline> *known)
{
    const std::uint64_t key = PipelineKey(program, blend, colors, colorCount, depth, samples, alphaToCoverage);
    if(known)
        if(const auto found = known->find(key); found != known->end())
            return found->second;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if(const auto found = pipelines_.find(key); found != pipelines_.end())
        {
            if(known)
                known->emplace(key, found->second);
            return found->second;
        }
    }
    return CreatePipeline(program, blend, colors, colorCount, depth, samples, alphaToCoverage, known, false, key);
}

VkPipeline Device::CreatePipeline(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
    const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
    bool alphaToCoverage, std::unordered_map<std::uint64_t, VkPipeline> *known, bool precompiled, std::uint64_t key)
{
    // Created without the device's lock: the driver compiles while the other contexts record.

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT,
        program.vertex_, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT,
        program.fragment_, "main", nullptr};
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = static_cast<std::uint32_t>(program.vertexLayout_.bindings.size());
    vertexInput.pVertexBindingDescriptions = program.vertexLayout_.bindings.data();
    vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(program.vertexLayout_.attributes.size());
    vertexInput.pVertexAttributeDescriptions = program.vertexLayout_.attributes.data();
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.lineWidth = 1.0f;
    raster.depthClampEnable = VK_FALSE;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = samples;
    multisample.alphaToCoverageEnable = alphaToCoverage;
    VkPipelineDepthStencilStateCreateInfo depthStencil{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    std::array<VkPipelineColorBlendAttachmentState, kMaxColorTargets> attachments{};
    for(unsigned int index = 0; index < colorCount; ++index)
    {
        const BlendState &state = blend[index];
        attachments[index] = {state.enable, state.sourceColor, state.destinationColor, state.colorOp, state.sourceAlpha,
            state.destinationAlpha, state.alphaOp, state.writeMask};
    }
    VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = colorCount;
    colorBlend.pAttachments = attachments.data();
    const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE,
        VK_DYNAMIC_STATE_FRONT_FACE, VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE, VK_DYNAMIC_STATE_DEPTH_COMPARE_OP, VK_DYNAMIC_STATE_DEPTH_BIAS_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_BOUNDS_TEST_ENABLE,
        VK_DYNAMIC_STATE_PRIMITIVE_RESTART_ENABLE, VK_DYNAMIC_STATE_RASTERIZER_DISCARD_ENABLE};
    VkPipelineDynamicStateCreateInfo dynamicState{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamicState.dynamicStateCount = static_cast<std::uint32_t>(sizeof(dynamic) / sizeof(dynamic[0]));
    dynamicState.pDynamicStates = dynamic;
    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = colorCount;
    rendering.pColorAttachmentFormats = colors;
    rendering.depthAttachmentFormat = depth;
    rendering.stencilAttachmentFormat = StencilFormat(depth) ? depth : VK_FORMAT_UNDEFINED;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = program.fragment_ ? 2u : 1u;
    info.pStages = stages.data();
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depthStencil;
    info.pColorBlendState = &colorBlend;
    info.pDynamicState = &dynamicState;
    info.layout = program.pipelineLayout_;
    if(shaderStatistics_)
        info.flags |= VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR;
    VkPipeline pipeline = VK_NULL_HANDLE;
    const VkResult result = vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &info, nullptr, &pipeline);
    if(result != VK_SUCCESS)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan pipeline for %s failed: %s", program.Name(), ResultName(result));
        return VK_NULL_HANDLE;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    // Another context or the precompile job made it meanwhile: keep the first.
    if(const auto found = pipelines_.find(key); found != pipelines_.end())
    {
        vkDestroyPipeline(device_, pipeline, nullptr);
        if(known)
            known->emplace(key, found->second);
        return found->second;
    }
    if(shaderStatistics_)
        ReportShaderStatistics(program, pipeline);
    pipelineCacheChanged_ = true;
    pipelines_[key] = pipeline;
    ++pipelinesCreated_;
    if(precompiled)
        ++pipelinesPrecompiled_;
    PipelineRecipe recipe;
    recipe.program = program.Name();
    recipe.colorCount = colorCount;
    for(unsigned int index = 0; index < colorCount; ++index)
    {
        recipe.colors[index] = colors[index];
        recipe.blend[index] = blend[index];
    }
    recipe.depth = depth;
    recipe.samples = samples;
    recipe.alphaToCoverage = alphaToCoverage;
    if(recipeLines_.insert(EncodePipelineRecipe(recipe)).second)
    {
        recipes_.push_back(std::move(recipe));
        recipesChanged_ = true;
    }
    if(known)
        known->emplace(key, pipeline);
    return pipeline;
}

void Device::LoadPipelineRecipes()
{
    recipes_.clear();
    recipeLines_.clear();
    recipesChanged_ = false;
    std::ifstream stream(PipelineRecipesPath());
    PipelineRecipe recipe;
    for(std::string line; std::getline(stream, line) && recipes_.size() < kMaxPipelineRecipes;)
    {
        if(!line.empty() && line.back() == '\r')
            line.pop_back();
        if(DecodePipelineRecipe(line, &recipe) && recipeLines_.insert(line).second)
            recipes_.push_back(recipe);
    }
}

void Device::SavePipelineRecipes()
{
    if(!recipesChanged_)
        return;
    std::string text;
    const std::size_t first = recipes_.size() > kMaxPipelineRecipes ? recipes_.size() - kMaxPipelineRecipes : 0;
    for(std::size_t index = first; index < recipes_.size(); ++index)
        text += EncodePipelineRecipe(recipes_[index]) + '\n';
    const std::filesystem::path path = PipelineRecipesPath();
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
    std::string error;
    if(!Platform::WriteFileAtomically(path.string(), text, error))
        Log::getInstance()->output(LOG_ERROR, "Vulkan pipeline recipes write failed: %s", error.c_str());
    recipesChanged_ = false;
}

void Device::Precompile(Program &program)
{
    std::vector<PipelineRecipe> recipes;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for(const PipelineRecipe &recipe : recipes_)
            if(recipe.program == program.Name())
                recipes.push_back(recipe);
    }
    if(recipes.empty())
        return;
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    program.precompileCancel_ = cancel;
    program.precompile_ = Jobs::JobSystem::Instance().Submit([this, &program, recipes = std::move(recipes), cancel] {
        for(const PipelineRecipe &recipe : recipes)
        {
            if(cancel->load())
                return;
            const std::uint64_t key = PipelineKey(program, recipe.blend, recipe.colors.data(), recipe.colorCount,
                recipe.depth, recipe.samples, recipe.alphaToCoverage);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if(pipelines_.count(key))
                    continue;
            }
            CreatePipeline(program, recipe.blend, recipe.colors.data(), recipe.colorCount, recipe.depth,
                recipe.samples, recipe.alphaToCoverage, nullptr, true, key);
        }
    }, Jobs::Priority::Background);
}

VkDeviceAddress Device::BufferAddress(VkBuffer buffer) const
{
    VkBufferDeviceAddressInfo info{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
    info.buffer = buffer;
    return buffer ? vkGetBufferDeviceAddress(device_, &info) : 0;
}

bool Device::CreateAccelerationStructure(AccelerationStructure &structure, VkAccelerationStructureTypeKHR type,
    VkDeviceSize size, const char *name)
{
    structure = {};
    if(!info_.rayQuery ||
        !CreateBuffer(structure.storage, size,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false,
            name))
        return false;
    VkAccelerationStructureCreateInfoKHR info{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
    info.buffer = structure.storage.buffer;
    info.size = size;
    info.type = type;
    if(vkCreateAccelerationStructureKHR(device_, &info, nullptr, &structure.handle) != VK_SUCCESS)
    {
        DestroyBuffer(structure.storage);
        structure = {};
        return false;
    }
    VkAccelerationStructureDeviceAddressInfoKHR addressInfo{
        VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
    addressInfo.accelerationStructure = structure.handle;
    structure.address = vkGetAccelerationStructureDeviceAddressKHR(device_, &addressInfo);
    SetName(VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR, reinterpret_cast<std::uint64_t>(structure.handle), name);
    return true;
}

void Device::DestroyAccelerationStructure(AccelerationStructure &structure)
{
    if(structure.handle && device_)
    {
        VkDevice device = device_;
        const VkAccelerationStructureKHR handle = structure.handle;
        DestroyLater([device, handle] { vkDestroyAccelerationStructureKHR(device, handle, nullptr); });
    }
    DestroyBuffer(structure.storage);
    structure = {};
}

VkQueryPool Device::CreateQueryPool(VkQueryType type, std::uint32_t count)
{
    VkQueryPoolCreateInfo info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
    info.queryType = type;
    info.queryCount = count;
    VkQueryPool pool = VK_NULL_HANDLE;
    if(!device_ || vkCreateQueryPool(device_, &info, nullptr, &pool) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    vkResetQueryPool(device_, pool, 0, count);
    return pool;
}

void Device::DestroyQueryPool(VkQueryPool pool)
{
    if(!pool || !device_)
        return;
    VkDevice device = device_;
    DestroyLater([device, pool] { vkDestroyQueryPool(device, pool, nullptr); });
}

void Device::ResetQuery(VkQueryPool pool, std::uint32_t query)
{
    vkResetQueryPool(device_, pool, query, 1);
}

bool Device::QueryResult(VkQueryPool pool, std::uint32_t query, std::uint64_t &value)
{
    return vkGetQueryPoolResults(device_, pool, query, 1, sizeof(value), &value, sizeof(value),
        VK_QUERY_RESULT_64_BIT) == VK_SUCCESS;
}

std::uint64_t Device::VideoMemoryBudget(std::uint64_t *usage) const
{
    if(usage)
        *usage = 0;
    if(!allocator_)
        return 0;
    const VkPhysicalDeviceMemoryProperties *memory = nullptr;
    vmaGetMemoryProperties(allocator_, &memory);
    std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
    vmaGetHeapBudgets(allocator_, budgets.data());
    std::uint64_t budget = 0;
    for(std::uint32_t heap = 0; memory && heap < memory->memoryHeapCount; ++heap)
        if(memory->memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
        {
            budget += budgets[heap].budget;
            if(usage)
                *usage += budgets[heap].usage;
        }
    return budget;
}
} // namespace Priston::Render::Vulkan
