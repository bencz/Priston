#pragma once

// The platform window header brings windows.h before volk declares its own
// minimal Win32 types.
#include "platform/Window.h"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/jobs/JobSystem.h"
#include "render/shared/CompiledShader.h"

#include <filesystem>

namespace Priston::Render::Vulkan
{
class Device;
class Context;

inline constexpr unsigned int kFramesInFlight = 2;
inline constexpr unsigned int kMaxColorTargets = 4;
inline constexpr unsigned int kMaxBindings = 40;
inline constexpr unsigned int kMaxVertexStreams = 4;
// Contexts recording beside the immediate context (Device::BeginParallel).
inline constexpr unsigned int kMaxParallelContexts = 8;
// Selects every mip or every layer of an image.
inline constexpr std::uint32_t kAllSubresources = ~0u;

struct Buffer
{
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = nullptr;
    VkDeviceSize size = 0;
    void *mapped = nullptr;
};

// An acceleration structure and the buffer that stores it.
struct AccelerationStructure
{
    VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
    Buffer storage;
    VkDeviceAddress address = 0;
};

struct ImageDesc
{
    VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    std::uint32_t width = 1, height = 1;
    std::uint32_t mipLevels = 1, layers = 1;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT;
    // Six layers per cube; the default view is a cube (array).
    bool cube = false;
    // A 3D image of depth slices (one layer).
    bool volume = false;
    std::uint32_t depth = 1;
};

// One image with its default view (every mip and layer) and, per mip and
// layer, the state the context last left it in; transitions are recorded from
// that state.
class Image
{
public:
    Image() = default;
    Image(const Image &) = delete;
    Image &operator=(const Image &) = delete;
    ~Image();

    const ImageDesc &Desc() const { return desc_; }
    VkImage Handle() const { return image_; }
    VkImageView View() const { return view_; }
    VkImageAspectFlags Aspect() const { return aspect_; }
    // A single-mip, single-layer view for rendering or sampling one slice.
    VkImageView SubresourceView(std::uint32_t mip, std::uint32_t layer);
    bool Valid() const { return image_ != VK_NULL_HANDLE; }

private:
    struct State
    {
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkPipelineStageFlags2 stages = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 access = VK_ACCESS_2_NONE;
        // Made an attachment by TransitionForRendering and not used since: its
        // first rendering needs no further barrier.
        bool prepared = false;
    };
    State &StateOf(std::uint32_t mip, std::uint32_t layer) { return states_[layer * desc_.mipLevels + mip]; }

    friend class Device;
    friend class Context;
    Device *device_ = nullptr;
    VkImage image_ = VK_NULL_HANDLE;
    VmaAllocation allocation_ = nullptr;
    VkImageView view_ = VK_NULL_HANDLE;
    std::unordered_map<std::uint32_t, VkImageView> subresourceViews_;
    ImageDesc desc_;
    VkImageAspectFlags aspect_ = VK_IMAGE_ASPECT_COLOR_BIT;
    bool owned_ = true;
    std::vector<State> states_;
    // Every subresource is ready for shader sampling (read-only, sampled by vertex and fragment shaders, no write
    // pending): sampling any of them needs no check. Follows states_.
    bool sampled_ = false;
    std::string name_;
    // Parallel recording: the section in which a context took over the
    // image's state (and that context), and the contexts that sample it as an
    // earlier context of the section leaves it.
    std::uint64_t claimSection_ = 0;
    unsigned int claimSlot_ = 0;
    std::uint64_t sampledSection_ = 0;
    std::uint32_t sampledSlots_ = 0;
};

struct SamplerDesc
{
    VkFilter filter = VK_FILTER_LINEAR;
    // VK_FILTER_MAX_ENUM minifies with filter.
    VkFilter minFilter = VK_FILTER_MAX_ENUM;
    VkSamplerMipmapMode mipmap = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    VkSamplerAddressMode addressU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VkSamplerAddressMode addressV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VkSamplerAddressMode addressW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    float anisotropy = 1.0f;
    float maxLod = VK_LOD_CLAMP_NONE;
    bool compare = false;
    VkCompareOp compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    bool operator==(const SamplerDesc &other) const;
};

struct VertexLayout
{
    std::vector<VkVertexInputBindingDescription> bindings;
    std::vector<VkVertexInputAttributeDescription> attributes;
};

// A vertex and fragment shader pair with its push-descriptor set layout.
class Program
{
public:
    Program() = default;
    Program(const Program &) = delete;
    Program &operator=(const Program &) = delete;
    ~Program();

    bool Create(Device &device, const CompiledShader &vertex, const CompiledShader *fragment,
        VertexLayout layout = {});
    void Destroy();
    bool Valid() const { return pipelineLayout_ != VK_NULL_HANDLE; }
    VkPipelineLayout Layout() const { return pipelineLayout_; }
    const std::vector<VkDescriptorSetLayoutBinding> &Bindings() const { return bindings_; }
    // The view type each binding samples, parallel to Bindings().
    const std::vector<ShaderImageDimension> &Dimensions() const { return dimensions_; }
    const char *Name() const { return name_.c_str(); }
    // Reads the scene texture array (descriptor set 1).
    bool UsesSceneTextures() const { return sceneTextures_; }

private:
    friend class Context;
    friend class Device;
    Device *device_ = nullptr;
    bool sceneTextures_ = false;
    VkShaderModule vertex_ = VK_NULL_HANDLE, fragment_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout setLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    std::vector<VkDescriptorSetLayoutBinding> bindings_;
    std::vector<ShaderImageDimension> dimensions_;
    VertexLayout vertexLayout_;
    std::string name_;
    std::uint64_t id_ = 0;
    // The job compiling the pipelines earlier runs drew with this program (Device::PipelineRecipe), stopped and
    // awaited before the program goes.
    Jobs::JobHandle precompile_;
    std::shared_ptr<std::atomic<bool>> precompileCancel_;
};

struct BlendState
{
    bool enable = false;
    VkBlendFactor sourceColor = VK_BLEND_FACTOR_ONE, destinationColor = VK_BLEND_FACTOR_ZERO;
    VkBlendOp colorOp = VK_BLEND_OP_ADD;
    VkBlendFactor sourceAlpha = VK_BLEND_FACTOR_ONE, destinationAlpha = VK_BLEND_FACTOR_ZERO;
    VkBlendOp alphaOp = VK_BLEND_OP_ADD;
    VkColorComponentFlags writeMask = 0xF;

    bool operator==(const BlendState &other) const
    {
        return enable == other.enable && sourceColor == other.sourceColor &&
            destinationColor == other.destinationColor && colorOp == other.colorOp &&
            sourceAlpha == other.sourceAlpha && destinationAlpha == other.destinationAlpha &&
            alphaOp == other.alphaOp && writeMask == other.writeMask;
    }
};

// State set per draw; everything except the blend is dynamic in Vulkan 1.3.
struct RasterState
{
    VkCullModeFlags cull = VK_CULL_MODE_NONE;
    VkFrontFace frontFace = VK_FRONT_FACE_CLOCKWISE;
    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    bool depthTest = false, depthWrite = false;
    VkCompareOp depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    bool depthBias = false;
    float depthBiasConstant = 0.0f, depthBiasSlope = 0.0f, depthBiasClamp = 0.0f;
    bool alphaToCoverage = false;
    // Clips to the context's scissor rectangle; otherwise draws cover the target.
    bool scissor = false;
    // Vertex work only (the draw writes storage buffers).
    bool rasterizerDiscard = false;
};

struct RenderTarget
{
    Image *image = nullptr;
    std::uint32_t mip = 0, layer = 0;
    // The whole image (every layer) rather than one slice.
    bool allLayers = false;
};

// A transient host-visible range of the frame's upload ring.
struct UploadRange
{
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    void *data = nullptr;
};

// The bound targets, viewport and scissor, saved around a pass that renders
// elsewhere.
struct TargetState
{
    std::array<RenderTarget, kMaxColorTargets> colors{};
    unsigned int colorCount = 0;
    RenderTarget depth{};
    VkViewport viewport{};
    VkRect2D scissor{};
};

// Records commands with the binding model of an immediate graphics context:
// targets, program, state and resources are set and stay bound; draws begin
// dynamic rendering as needed, and every image is transitioned from the state
// it was last used in before its next use.
class Context
{
public:
    explicit Context(Device &device, unsigned int slot = 0) : device_(device), slot_(slot) {}

    VkCommandBuffer CommandBuffer() const { return commandBuffer_; }
    Device &Owner() const { return device_; }
    // 0 for the device's immediate context, 1 + index for Device::Parallel(index).
    unsigned int Slot() const { return slot_; }
    // In a parallel section: an earlier context of the section leaves image
    // in its sampled state (TransitionForSampling), and this context samples
    // it without a barrier. Set before the section's recording starts.
    void AssumeSampled(Image &image);

    // The viewport and scissor rectangle persist across target
    // changes (a draw without a viewport covers its targets), the scissor
    // applies to draws whose raster state enables it, and binding an image as a
    // target unbinds it as a texture.
    void SetRenderTargets(const RenderTarget *colors, unsigned int colorCount, const RenderTarget *depth);
    void SetRenderTarget(Image *color, Image *depth = nullptr);
    void ClearColor(unsigned int target, const float color[4]);
    void ClearDepth(float depth);
    // Clears whole subresources of any image, bound or not (outside rendering).
    void ClearImage(Image &image, const float color[4], std::uint32_t mip = kAllSubresources,
        std::uint32_t layer = kAllSubresources);
    void ClearDepthImage(Image &image, float depth, std::uint32_t stencil = 0);
    // Clears a rectangle of the bound targets (top-left origin, pixels).
    void ClearRect(unsigned int target, const float color[4], int x, int y, int width, int height);
    void SetViewport(float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f);
    void SetScissor(int x, int y, int width, int height);
    float ViewportWidth() const { return viewport_.width; }
    float ViewportHeight() const { return -viewport_.height; }

    void SetProgram(const Program *program);
    void SetBlend(const BlendState &blend, unsigned int target = 0);
    // One state for every target (no independent blending).
    void SetBlendAll(const BlendState &blend);
    void SetRaster(const RasterState &raster);
    const RasterState &Raster() const { return raster_; }

    void SetVertexBuffer(unsigned int stream, VkBuffer buffer, VkDeviceSize offset);
    void SetIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType type);
    // A transient upload range: from the device's ring, or in a parallel
    // section from a block of it this context reserved, without the lock.
    UploadRange AllocateUpload(VkDeviceSize size, VkDeviceSize alignment = 256);
    void SetUniform(std::uint32_t binding, const void *data, std::size_t size);
    void SetUniformBuffer(std::uint32_t binding, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize size);
    // mip and layer select one subresource; kAllSubresources binds the default view.
    void SetTexture(std::uint32_t binding, Image *image, VkSampler sampler, std::uint32_t element = 0,
        std::uint32_t mip = kAllSubresources, std::uint32_t layer = kAllSubresources);
    // An image the program reads and writes (image2D/image3D) at binding;
    // a draw needs it bound.
    void SetStorageImage(std::uint32_t binding, Image *image);
    void SetTexelBuffer(std::uint32_t binding, VkBufferView view);
    void SetStorageBuffer(std::uint32_t binding, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize size);
    void SetAccelerationStructure(std::uint32_t binding, VkAccelerationStructureKHR structure);
    // The scene texture array of programs that read it (descriptor set 1).
    void SetSceneTextures(VkDescriptorSet set);
    // A global memory dependency outside rendering.
    void GlobalBarrier(VkPipelineStageFlags2 sourceStages, VkAccessFlags2 sourceAccess,
        VkPipelineStageFlags2 destinationStages, VkAccessFlags2 destinationAccess);
    void ClearBindings();
    void UnbindTextures(std::uint32_t firstBinding, std::uint32_t count);
    TargetState SaveTargets() const;
    void RestoreTargets(const TargetState &state);
    // Only the viewport and scissor of a saved state.
    void RestoreViewport(const TargetState &state)
    {
        viewport_ = state.viewport;
        scissor_ = state.scissor;
    }
    unsigned int ColorTargetCount() const { return colorCount_; }
    const RenderTarget &ColorTarget(unsigned int index) const { return colors_[index]; }
    const RenderTarget &DepthTarget() const { return depth_; }

    // The next draw counts its passing samples into the query (reset first).
    void QueryNextDraw(VkQueryPool pool, std::uint32_t query);
    void Draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0, std::uint32_t instances = 1);
    void DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0, std::int32_t vertexOffset = 0);

    // Transfers end any rendering and transition both images.
    void CopyImage(Image &source, std::uint32_t sourceMip, std::uint32_t sourceLayer, Image &destination,
        std::uint32_t destinationMip, std::uint32_t destinationLayer);
    void ResolveImage(Image &source, Image &destination);
    // Fills every mip from mip 0 with linear blits.
    void GenerateMips(Image &image);
    void UploadImage(Image &image, std::uint32_t mip, std::uint32_t layer, const void *data, std::size_t size,
        std::uint32_t rowLengthTexels = 0);
    void UploadBuffer(VkBuffer buffer, VkDeviceSize offset, const void *data, std::size_t size);
    void TransitionForSampling(Image &image);
    // Every subresource becomes an attachment in one barrier, ahead of passes
    // that render its mips and layers one by one.
    void TransitionForRendering(Image &image);
    void EndRendering();

    // Called by the device around each command buffer. keepState continues
    // the bound targets, program, state and resources (a flush inside a frame).
    void Begin(VkCommandBuffer commandBuffer, bool keepState);
    void Finish();

private:
    friend class Device;
    struct BindingSlot
    {
        VkDescriptorType type = VK_DESCRIPTOR_TYPE_MAX_ENUM;
        VkDescriptorBufferInfo buffer{};
        std::array<VkDescriptorImageInfo, 8> images{};
        std::array<Image *, 8> imageObjects{};
        std::array<std::uint32_t, 8> mips{}, layers{};
        VkBufferView texelBuffer = VK_NULL_HANDLE;
        VkAccelerationStructureKHR accelerationStructure = VK_NULL_HANDLE;
    };

    void Transition(Image &image, std::uint32_t mip, std::uint32_t layer, VkImageLayout layout,
        VkPipelineStageFlags2 stages, VkAccessFlags2 access);
    // In a parallel section, before this context changes image's state: one
    // context per section may (a second one is reported).
    void Claim(Image &image);
    bool BeginRendering();
    bool PrepareDraw();
    VkPipeline Pipeline();

    Device &device_;
    unsigned int slot_ = 0;
    // The parallel section being recorded, zero outside one.
    std::uint64_t section_ = 0;
    VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
    std::array<RenderTarget, kMaxColorTargets> colors_{};
    unsigned int colorCount_ = 0;
    RenderTarget depth_{};
    bool rendering_ = false;
    VkExtent2D renderExtent_{};
    VkViewport viewport_{};
    VkRect2D scissor_{};
    const Program *program_ = nullptr;
    std::array<BlendState, kMaxColorTargets> blend_{};
    RasterState raster_{};
    std::array<VkBuffer, kMaxVertexStreams> vertexBuffers_{};
    std::array<VkDeviceSize, kMaxVertexStreams> vertexOffsets_{};
    VkBuffer indexBuffer_ = VK_NULL_HANDLE;
    VkDeviceSize indexOffset_ = 0;
    VkIndexType indexType_ = VK_INDEX_TYPE_UINT16;
    std::array<BindingSlot, kMaxBindings> slots_{};
    VkDescriptorSet sceneTextures_ = VK_NULL_HANDLE;
    bool sceneTexturesDirty_ = true;
    // Command-buffer state already recorded: draws re-record only what changed.
    struct RecordedState
    {
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkViewport viewport{};
        VkRect2D scissor{};
        RasterState raster{};
        bool depthAttached = false;
        bool dynamic = false;
        std::array<VkBuffer, kMaxVertexStreams> vertexBuffers{};
        std::array<VkDeviceSize, kMaxVertexStreams> vertexOffsets{};
        VkBuffer indexBuffer = VK_NULL_HANDLE;
        VkDeviceSize indexOffset = 0;
        VkIndexType indexType = VK_INDEX_TYPE_UINT16;
        bool rasterizerDiscard = false;
    };
    RecordedState recorded_{};
    // Transition's barriers, kept for their storage.
    std::vector<VkImageMemoryBarrier2> transitionBarriers_;
    // Bindings set since their last push; the push descriptor set keeps the rest.
    std::array<bool, kMaxBindings> dirty_{};
    bool pipelineDirty_ = true;
    void MarkAllDirty() { dirty_.fill(true); }
    VkQueryPool queryPool_ = VK_NULL_HANDLE;
    std::uint32_t query_ = 0;
    // The parallel section's upload block (AllocateUpload).
    UploadRange block_{};
    VkDeviceSize blockSize_ = 0, blockUsed_ = 0;
    std::uint64_t blockSection_ = 0;
    // Pipelines this context used, read without the device's lock.
    std::unordered_map<std::uint64_t, VkPipeline> pipelines_;
};

struct DeviceInfo
{
    std::string renderer, vendor, version;
    VkPhysicalDeviceLimits limits{};
    bool tearing = false, mailbox = false;
    bool preciseOcclusion = false;
    // Fragment shaders may write storage images.
    bool fragmentStores = false;
    // The Khronos validation layer was requested and found.
    bool validation = false;
    // Acceleration structures and ray queries in shaders (with buffer device
    // addresses, descriptor indexing and vertex-stage stores).
    bool rayQuery = false;
    VkDeviceSize accelerationScratchAlignment = 1;
    // Textures the scene texture array can hold.
    std::uint32_t sceneTextureCapacity = 0;
};

// Instance, device, queue, memory, frames in flight and the window's swap
// chain. Outside BeginFrame/EndFrame, commands record into a transient command
// buffer that Flush submits and waits for.
// The state a pipeline was created for, by its program's name: the device writes the recipes of the pipelines a run
// created beside its pipeline cache, and the next run compiles them in a job as each program is created.
struct PipelineRecipe
{
    std::string program;
    std::uint32_t colorCount = 0;
    std::array<VkFormat, kMaxColorTargets> colors{};
    std::array<BlendState, kMaxColorTargets> blend{};
    VkFormat depth = VK_FORMAT_UNDEFINED;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    bool alphaToCoverage = false;
};
// One line of the recipes file, and back (false for a malformed line).
std::string EncodePipelineRecipe(const PipelineRecipe &recipe);
bool DecodePipelineRecipe(const std::string &line, PipelineRecipe *recipe);
// Where devices keep their pipeline cache and recipes (default: cache/ under the working directory); set before
// Initialize.
void SetPipelineCacheDirectory(const std::filesystem::path &directory);

class Device
{
public:
    Device();
    ~Device();
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;

    // window may be null for offscreen rendering (tests).
    // validation enables the Khronos validation layer when it is installed;
    // shaderStatistics logs each program's compiled statistics (registers,
    // instructions) once, when the driver reports them.
    bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
        bool validation = false, bool shaderStatistics = false);
    void Shutdown();
    bool Ready() const { return device_ != VK_NULL_HANDLE; }
    bool Resize(int width, int height);
    void SetVSync(bool vsync);
    bool VSync() const { return vsync_; }

    bool BeginFrame();
    bool EndFrame();
    // Submits the commands recorded so far and waits for them. Inside a frame
    // the bound state and the frame's uploads stay valid; outside one, upload
    // ranges (uniforms included) are reused afterwards. Not during a parallel
    // section.
    void Flush();

    // Inside a frame, records on several threads at once: the immediate
    // context (keeping its bound state) and count contexts Parallel(0..count-1)
    // (starting unbound) each record into their own secondary command buffer,
    // which EndParallel runs in the frame in order, Parallel(0) first and the
    // immediate context last. Until then each context is used by one thread at
    // a time, an image's state is changed by one context only (others sample
    // it as AssumeSampled declares), and nothing submits. False (nothing
    // changes) outside a frame or with more than kMaxParallelContexts.
    bool BeginParallel(unsigned int count);
    Context &Parallel(unsigned int index) { return *parallel_[index]; }
    void EndParallel();
    bool InParallel() const { return parallelCount_ != 0; }
    // Time spent between the previous frame and the last BeginFrame waiting for
    // an earlier frame's submission (also when commands start before BeginFrame)
    // or for the swap chain's image.
    double FrameWaitMilliseconds() const { return frameWaitMs_; }

    Context &Immediate();
    Image *BackBuffer() { return frameActive_ && swapchain_ ? swapchainImages_[swapchainIndex_].get() : nullptr; }
    int Width() const { return width_; }
    int Height() const { return height_; }
    const DeviceInfo &Info() const { return info_; }
    // Error messages the validation layer reported since Initialize.
    unsigned int ValidationErrors() const { return validationErrors_.load(); }
    // Image layout and access barriers the contexts recorded since initialization.
    std::uint64_t ImageBarriers() const { return imageBarriers_.load(std::memory_order_relaxed); }
    void CountValidationError() { ++validationErrors_; }
    VkDevice Handle() const { return device_; }
    VkPhysicalDevice PhysicalDevice() const { return physicalDevice_; }
    VmaAllocator Allocator() const { return allocator_; }
    bool FormatSupports(VkFormat format, VkFormatFeatureFlags2 features) const;
    VkSampleCountFlagBits MaxSamples(VkFormat color, VkFormat depth) const;

    std::unique_ptr<Image> CreateImage(const ImageDesc &desc, const char *name = nullptr);
    bool CreateBuffer(Buffer &buffer, VkDeviceSize size, VkBufferUsageFlags usage, bool hostVisible,
        const char *name = nullptr);
    // Releases after the GPU finishes every submission that may use it.
    void DestroyBuffer(Buffer &buffer);
    void DestroyLater(std::function<void()> destroy);
    // The submission being recorded and the newest one the GPU has finished;
    // submissions complete in order.
    std::uint64_t RecordingSerial() const { return submittedSerial_ + 1; }
    std::uint64_t CompletedSerial();
    // Changes whenever an upload ring is reused; ranges allocated in the same
    // epoch stay valid.
    std::uint64_t UploadEpoch() const { return uploadEpoch_; }
    VkSampler Sampler(const SamplerDesc &desc);
    VkBufferView CreateBufferView(VkBuffer buffer, VkFormat format, VkDeviceSize offset, VkDeviceSize range);
    UploadRange AllocateUpload(VkDeviceSize size, VkDeviceSize alignment = 256);
    // Tightly packed bytes (texels, or 4x4 blocks) of one subresource; submits and waits.
    bool ReadImage(Image &image, std::uint32_t mip, std::uint32_t layer, std::vector<unsigned char> &bytes);
    // Zeroed 1x1 textures of each view type, bound where a program samples
    // nothing (an empty slot reads zero).
    Image &DefaultTexture(ShaderImageDimension dimension);
    // A zeroed buffer and texel view bound where a program reads nothing.
    VkBuffer EmptyBuffer() const { return emptyBuffer_.buffer; }
    VkBufferView EmptyTexelView() const { return emptyTexelView_; }
    VkSampler DefaultSampler() { return defaultSampler_; }
    std::uint64_t NextProgramId() { return ++programIds_; }
    // known: a context's cache of pipelines it used, searched first.
    VkPipeline Pipeline(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
        const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
        bool alphaToCoverage, std::unordered_map<std::uint64_t, VkPipeline> *known = nullptr);
    std::uint64_t VideoMemoryBudget(std::uint64_t *usage) const;
    VkDeviceAddress BufferAddress(VkBuffer buffer) const;
    // Storage for an acceleration structure of size bytes (ray-query devices).
    bool CreateAccelerationStructure(AccelerationStructure &structure, VkAccelerationStructureTypeKHR type,
        VkDeviceSize size, const char *name = nullptr);
    // Releases after the GPU finishes every submission that may use it.
    void DestroyAccelerationStructure(AccelerationStructure &structure);
    // Layout of the scene texture array (descriptor set 1); null without ray queries.
    VkDescriptorSetLayout SceneTextureLayout() const { return sceneTextureLayout_; }
    // Pipelines created since initialization, and those of them a program's precompile job created.
    std::uint64_t PipelinesCreated() const { return pipelinesCreated_.load(); }
    std::uint64_t PipelinesPrecompiled() const { return pipelinesPrecompiled_.load(); }
    VkQueryPool CreateQueryPool(VkQueryType type, std::uint32_t count);
    void DestroyQueryPool(VkQueryPool pool);
    // Host reset; the query must not be in use by a pending submission.
    void ResetQuery(VkQueryPool pool, std::uint32_t query);
    // False until the GPU has written the query.
    bool QueryResult(VkQueryPool pool, std::uint32_t query, std::uint64_t &value);

private:
    friend class Image;
    friend class Context;
    friend class Program;
    struct Frame
    {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer commands = VK_NULL_HANDLE;
        VkFence fence = VK_NULL_HANDLE;
        VkSemaphore acquired = VK_NULL_HANDLE;
        Buffer upload;
        VkDeviceSize uploadUsed = 0;
        // Chunks added when the ring is full; allocations continue in the last.
        std::vector<Buffer> overflow;
        VkDeviceSize overflowUsed = 0;
        // Secondary command buffers of parallel sections, one pool per context;
        // buffers are allocated once and reused after each pool reset.
        struct ParallelPool
        {
            VkCommandPool pool = VK_NULL_HANDLE;
            std::vector<VkCommandBuffer> buffers;
            std::size_t used = 0;
        };
        std::array<ParallelPool, kMaxParallelContexts + 1> parallelPools{};
        std::uint64_t serial = 0;
        bool submitted = false;
    };

    bool CreateInstance(bool validation);
    bool PickPhysicalDevice();
    void SetName(VkObjectType type, std::uint64_t handle, const char *name);
    bool CreateDevice();
    bool CreateSwapchain(int width, int height);
    void DestroySwapchain();
    void WaitFrame(Frame &frame, bool resetUploads);
    void BeginCommands(Frame &frame, bool keepState);
    bool Submit(Frame &frame, bool present);
    void RetireImage(Image &image);
    void RunRetired();

    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    std::atomic<unsigned int> validationErrors_{0};
    std::atomic<std::uint64_t> imageBarriers_{0};
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    std::uint32_t queueFamily_ = 0;
    VmaAllocator allocator_ = nullptr;
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    std::vector<std::unique_ptr<Image>> swapchainImages_;
    std::vector<VkSemaphore> presentReady_;
    VkFormat swapchainFormat_ = VK_FORMAT_B8G8R8A8_UNORM;
    std::uint32_t swapchainIndex_ = 0;
    std::array<Frame, kFramesInFlight> frames_{};
    unsigned int frameIndex_ = 0;
    std::uint64_t submittedSerial_ = 0, completedSerial_ = 0;
    std::uint64_t uploadEpoch_ = 1;
    std::deque<std::pair<std::uint64_t, std::function<void()>>> retire_;
    bool frameActive_ = false;
    bool recording_ = false;
    // The acquired swap-chain image's semaphore still has to be waited on.
    bool acquireWaitPending_ = false;
    Buffer emptyBuffer_;
    VkBufferView emptyTexelView_ = VK_NULL_HANDLE;
    std::unique_ptr<Context> context_;
    std::array<std::unique_ptr<Context>, kMaxParallelContexts> parallel_;
    // Secondary command buffers of the section: the immediate context's, then
    // Parallel(0..).
    std::array<VkCommandBuffer, kMaxParallelContexts + 1> parallelCommands_{};
    unsigned int parallelCount_ = 0;
    std::uint64_t parallelSection_ = 0;
    // Guards what contexts recording in parallel share: uploads, samplers,
    // pipelines, image views, deferred destruction and image claims.
    std::mutex mutex_;
    std::unique_ptr<Image> defaultTextures_[4];
    VkSampler defaultSampler_ = VK_NULL_HANDLE;
    std::vector<std::pair<SamplerDesc, VkSampler>> samplers_;
    std::unordered_map<std::uint64_t, VkPipeline> pipelines_;
    VkPipelineCache pipelineCache_ = VK_NULL_HANDLE;
    // The recipes read at initialization and those of the pipelines created since (encoded, without repeats).
    std::vector<PipelineRecipe> recipes_;
    std::unordered_set<std::string> recipeLines_;
    bool recipesChanged_ = false;
    std::atomic<std::uint64_t> pipelinesCreated_{0}, pipelinesPrecompiled_{0};
    void LoadPipelineRecipes();
    void SavePipelineRecipes();
    // Starts the job compiling the program's recipes.
    void Precompile(Program &program);
    static std::uint64_t PipelineKey(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
        const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
        bool alphaToCoverage);
    VkPipeline CreatePipeline(const Program &program, const std::array<BlendState, kMaxColorTargets> &blend,
        const VkFormat *colors, unsigned int colorCount, VkFormat depth, VkSampleCountFlagBits samples,
        bool alphaToCoverage, std::unordered_map<std::uint64_t, VkPipeline> *known, bool precompiled,
        std::uint64_t key);
    // Shutdown saves the cache when a pipeline was created since it was loaded
    // and the driver's data grew past the loaded size (a compiled pipeline).
    bool pipelineCacheChanged_ = false;
    std::size_t loadedPipelineCacheSize_ = 0;
    void SavePipelineCache();
    bool shaderStatistics_ = false;
    std::unordered_set<std::string> reportedPrograms_;
    void ReportShaderStatistics(const Program &program, VkPipeline pipeline);
    VkDescriptorSetLayout sceneTextureLayout_ = VK_NULL_HANDLE;
    DeviceInfo info_;
    Priston::Platform::NativeWindowHandle window_{};
    int width_ = 0, height_ = 0;
    bool vsync_ = true;
    bool swapchainStale_ = false;
    double frameWaitMs_ = 0.0, pendingWaitMs_ = 0.0;
    std::uint64_t programIds_ = 0;
};

// Vulkan result codes as text for the log.
const char *ResultName(VkResult result);
} // namespace Priston::Render::Vulkan
