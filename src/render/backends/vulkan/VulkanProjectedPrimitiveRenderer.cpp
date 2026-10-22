#include "render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h"

#include "render/CompiledShaders.h"
#include "render/shared/PrimitiveGeometry.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace Priston::Render
{
namespace
{
constexpr std::size_t kMaxDrawVertices = 65535;

VkSamplerAddressMode AddressMode(UiAddressMode mode)
{
    switch(mode)
    {
    case UiAddressMode::Wrap: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case UiAddressMode::Mirror: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case UiAddressMode::Clamp:
    default: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    }
}

VkBlendFactor AlphaFactor(VkBlendFactor factor)
{
    switch(factor)
    {
    case VK_BLEND_FACTOR_SRC_COLOR: return VK_BLEND_FACTOR_SRC_ALPHA;
    case VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case VK_BLEND_FACTOR_DST_COLOR: return VK_BLEND_FACTOR_DST_ALPHA;
    case VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    default: return factor;
    }
}

Vulkan::BlendState Blend(UiBlendMode mode, bool colorWrite)
{
    static constexpr VkBlendFactor kSources[7] = {VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_ALPHA,
        VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_SRC_COLOR,
        VK_BLEND_FACTOR_ZERO};
    static constexpr VkBlendFactor kDestinations[7] = {VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR, VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR};
    Vulkan::BlendState blend;
    if(!colorWrite)
    {
        blend.writeMask = 0;
        return blend;
    }
    const int index = static_cast<int>(mode);
    blend.enable = mode != UiBlendMode::Opaque;
    blend.sourceColor = kSources[index];
    blend.destinationColor = kDestinations[index];
    blend.sourceAlpha = AlphaFactor(kSources[index]);
    blend.destinationAlpha = AlphaFactor(kDestinations[index]);
    return blend;
}

// Locations of projected.vert.
Vulkan::VertexLayout ProjectedLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(ProjectedPrimitiveVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, position))},
        {1, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, rhw))},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, diffuse))},
        {3, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, specular))},
        {4, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, fogColor))},
        {5, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, fogAmount))}};
    for(std::uint32_t stage = 0; stage < kMaxMaterialTextureStages; ++stage)
        layout.attributes.push_back({6 + stage, 0, VK_FORMAT_R32G32_SFLOAT,
            static_cast<std::uint32_t>(offsetof(ProjectedPrimitiveVertex, uv) + stage * sizeof(float) * 2)});
    return layout;
}
} // namespace

VulkanProjectedPrimitiveRenderer::~VulkanProjectedPrimitiveRenderer()
{
    Shutdown();
}

bool VulkanProjectedPrimitiveRenderer::Initialize(Vulkan::Device *device)
{
    if(!device || !device->Ready())
        return false;
    Shutdown();
    if(!program_.Create(*device, CompiledShaders::ProjectedVertex, &CompiledShaders::ProjectedFragment,
           ProjectedLayout()))
        return false;
    for(int filter = 0; filter < 2; ++filter)
        for(int addressU = 0; addressU < 3; ++addressU)
            for(int addressV = 0; addressV < 3; ++addressV)
            {
                Vulkan::SamplerDesc desc;
                desc.filter = filter == static_cast<int>(UiSamplingMode::Linear) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
                desc.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
                desc.addressU = AddressMode(static_cast<UiAddressMode>(addressU));
                desc.addressV = AddressMode(static_cast<UiAddressMode>(addressV));
                samplers_[filter][addressU][addressV] = device->Sampler(desc);
                if(!samplers_[filter][addressU][addressV])
                {
                    Shutdown();
                    return false;
                }
            }
    device_ = device;
    return true;
}

void VulkanProjectedPrimitiveRenderer::Shutdown()
{
    if(device_)
        for(VkQueryPool pool : queryPools_)
            device_->DestroyQueryPool(pool);
    queryPools_.clear();
    freeQueries_.clear();
    visibilityQueries_.clear();
    frameIndex_ = 0;
    issuedVisibilityQueries_ = 0;
    inPass_ = false;
    program_.Destroy();
    std::memset(samplers_, 0, sizeof(samplers_));
    device_ = nullptr;
}

std::uint32_t VulkanProjectedPrimitiveRenderer::AcquireQuery()
{
    if(freeQueries_.empty())
    {
        const VkQueryPool pool = device_->CreateQueryPool(VK_QUERY_TYPE_OCCLUSION, kPoolQueries);
        if(!pool)
            return 0;
        const std::uint32_t base = static_cast<std::uint32_t>(queryPools_.size()) * kPoolQueries;
        queryPools_.push_back(pool);
        for(std::uint32_t index = kPoolQueries; index > 0; --index)
            freeQueries_.push_back(base + index);
    }
    const std::uint32_t handle = freeQueries_.back();
    freeQueries_.pop_back();
    return handle;
}

void VulkanProjectedPrimitiveRenderer::ReleaseQuery(std::uint32_t &handle)
{
    if(handle)
        freeQueries_.push_back(handle);
    handle = 0;
}

void VulkanProjectedPrimitiveRenderer::BeginFrame(std::uint64_t frameIndex)
{
    frameIndex_ = frameIndex;
    issuedVisibilityQueries_ = 0;
    AdvanceVisibilityQueries(visibilityQueries_, frameIndex_, [this](std::uint32_t &object) { ReleaseQuery(object); });
}

DepthVisibilityRequest VulkanProjectedPrimitiveRenderer::PrepareDepthVisibility(Vulkan::Context *context,
    std::uint64_t key)
{
    DepthVisibilityRequest request;
    if(!device_ || !context)
        return request;
    VisibilityQuery &query = visibilityQueries_[key];
    query.lastUsedFrame = frameIndex_;
    if(!query.object && !(query.object = AcquireQuery()))
        return request;
    if(query.pending && query.lastIssuedFrame != frameIndex_)
    {
        const std::uint32_t index = query.object - 1;
        std::uint64_t samplesPassed = 0;
        if(device_->QueryResult(queryPools_[index / kPoolQueries], index % kPoolQueries, samplesPassed))
        {
            query.coverage = std::clamp(static_cast<float>(samplesPassed) / query.normalizationSamples, 0.0f, 1.0f);
            query.pending = false;
        }
    }
    return query.Schedule(key, frameIndex_);
}

void VulkanProjectedPrimitiveRenderer::IssueDepthVisibility(Vulkan::Context *context,
    const DepthVisibilityProbe &probe)
{
    auto found = visibilityQueries_.find(probe.key);
    if(found == visibilityQueries_.end())
        return;
    VisibilityQuery &query = found->second;
    if(!query.scheduled || query.pending)
        return;
    query.scheduled = false;
    if(!device_ || !context || !probe.Valid() || !query.object)
        return;
    const std::uint32_t index = query.object - 1;
    const VkQueryPool pool = queryPools_[index / kPoolQueries];
    device_->ResetQuery(pool, index % kPoolQueries);
    const std::array<ProjectedPrimitiveVertex, 6> vertices = probe.Vertices();
    ProjectedPrimitiveState state = {};
    state.cullMode = CullMode::None;
    context->QueryNextDraw(pool, index % kPoolQueries);
    Draw(context, vertices.data(), vertices.size(), nullptr, state, UiBlendMode::Opaque, UiDepthMode::Read, 0.0f,
        probe.width, probe.height, false);
    query.Issued(frameIndex_, probe.expectedSamples);
    ++issuedVisibilityQueries_;
}

void VulkanProjectedPrimitiveRenderer::EndPass(Vulkan::Context *context)
{
    if(inPass_ && context)
        context->UnbindTextures(kVulkanTextureBindingBase, 1);
    inPass_ = false;
}

void VulkanProjectedPrimitiveRenderer::Draw(Vulkan::Context *context, const ProjectedPrimitiveVertex *vertices,
    std::size_t count, const UiTexture *const *textures, const ProjectedPrimitiveState &state,
    UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height, bool colorWriteEnabled)
{
    if(!context || !device_ || !vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0 ||
        !program_.Valid())
        return;

    Vulkan::RasterState raster;
    raster.cull = state.cullMode == CullMode::None ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.depthTest = depthMode != UiDepthMode::Off;
    raster.depthWrite = depthMode == UiDepthMode::ReadWrite;
    raster.depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    // Like every scene draw, within the game's scissor rectangle (the whole
    // target while it is off).
    raster.scissor = true;
    context->SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    context->SetProgram(&program_);
    context->SetRaster(raster);
    context->SetBlendAll(Blend(blendMode, colorWriteEnabled));

    ProjectedShaderConstants constants = {};
    constants.ortho[0] = 2.0f / static_cast<float>(width);
    constants.ortho[5] = -2.0f / static_cast<float>(height);
    constants.ortho[10] = 1.0f;
    constants.ortho[12] = -1.0f;
    constants.ortho[13] = 1.0f;
    constants.ortho[15] = 1.0f;
    bool hasTexture[kMaxMaterialTextureStages] = {};
    for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    {
        const ProjectedTextureStage &stageState = state.textureStages[stage];
        Vulkan::Image *image = textures && textures[stage] ? textures[stage]->image.get() : nullptr;
        hasTexture[stage] = image != nullptr;
        // The stages are the elements of one array binding.
        context->SetTexture(kVulkanTextureBindingBase, image,
            samplers_[static_cast<int>(stageState.sampling)][static_cast<int>(stageState.addressU)]
                     [static_cast<int>(stageState.addressV)], stage);
    }
    constants.material = BuildProjectedMaterialConstants(state, hasTexture, alphaRef);
    constants.material.outputLinear = sceneLinear_ ? 1.0f : 0.0f;
    context->SetUniform(0, &constants, sizeof(constants));

    for(std::size_t first = 0; first < count;)
    {
        const std::size_t chunk = std::min(kMaxDrawVertices - kMaxDrawVertices % 3, count - first);
        const std::size_t bytes = chunk * sizeof(ProjectedPrimitiveVertex);
        const Vulkan::UploadRange range = device_->AllocateUpload(bytes, 16);
        if(!range.data)
            break;
        std::memcpy(range.data, vertices + first, bytes);
        context->SetVertexBuffer(0, range.buffer, range.offset);
        context->Draw(static_cast<std::uint32_t>(chunk));
        statistics_.Upload(chunk, sizeof(ProjectedPrimitiveVertex));
        statistics_.Draw(chunk);
        first += chunk;
    }
    if(!inPass_)
        context->UnbindTextures(kVulkanTextureBindingBase, 1);
}
} // namespace Priston::Render
