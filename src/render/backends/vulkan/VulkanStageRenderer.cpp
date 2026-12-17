#include "render/backends/vulkan/VulkanStageRenderer.h"

#include "core/diagnostics/Log.h"
#include "render/settings/GraphicsSettings.h"
#include "render/CompiledShaders.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/shared/WorldBatchOrder.h"
#include "render/shared/WorldMaterialStages.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>

namespace Priston::Render
{
namespace
{
constexpr std::uint32_t kTextures = kVulkanTextureBindingBase;
// The skinned shaders read a palette through a uniform block of kMaxSkinningBones bones at the palette's offset, so
// every upload holding palettes has this window after its last palette's start.
constexpr VkDeviceSize kPaletteWindowBytes = kMaxSkinningBones * kSkinningPaletteFloats * sizeof(float);
// After the stage textures (Vulkan bindings 8 .. 35).
constexpr std::uint32_t kLightClusterTableBinding = 36;
// The uniform blocks of stage_constants.glsl and their regions of StageShaderConstants.
struct StageConstantRegion
{
    std::uint32_t binding;
    std::size_t offset, size;
};
constexpr StageConstantRegion kStageConstantRegions[] = {
    {0, 0, kStageLightsOffset},
    {38, kStageLightsOffset, kStageViewOffset - kStageLightsOffset},
    {37, kStageViewOffset, sizeof(StageShaderConstants) - kStageViewOffset}};
constexpr std::uint32_t kStageLightsRegion = 1u << 1, kStageViewRegion = 1u << 2;
// The fields a batch or a caster range sets lie in the per-draw block: within one draw call the lights (without
// light clusters, set per batch) and the view stay the call's.
#define PRISTON_PER_DRAW(field) \
    static_assert(offsetof(StageShaderConstants, field) + sizeof(StageShaderConstants::field) <= kStageLightsOffset, \
        #field " is set per batch outside the per-draw block")
PRISTON_PER_DRAW(colorAdjustment);
PRISTON_PER_DRAW(fogColor);
PRISTON_PER_DRAW(alphaRef);
PRISTON_PER_DRAW(textureStages);
PRISTON_PER_DRAW(shadowParameters);
PRISTON_PER_DRAW(pointShadowParameters);
PRISTON_PER_DRAW(environmentAmbient);
PRISTON_PER_DRAW(environmentToSun);
PRISTON_PER_DRAW(ambientOcclusion);
PRISTON_PER_DRAW(actorMaterialParameters);
PRISTON_PER_DRAW(materialBaseColor);
PRISTON_PER_DRAW(materialEmissiveRoughness);
PRISTON_PER_DRAW(materialParameters);
PRISTON_PER_DRAW(materialAlpha);
PRISTON_PER_DRAW(materialChannels);
PRISTON_PER_DRAW(materialHeight);
PRISTON_PER_DRAW(materialCoat);
PRISTON_PER_DRAW(materialSheen);
PRISTON_PER_DRAW(materialTransmission);
PRISTON_PER_DRAW(materialSubsurface);
PRISTON_PER_DRAW(materialLayerStages);
PRISTON_PER_DRAW(lodParameters);
PRISTON_PER_DRAW(surfaceMotion);
#undef PRISTON_PER_DRAW
constexpr VkDeviceSize kLightClusterTableBytes = kLightClusterTableWords * sizeof(std::uint32_t);
constexpr VkDeviceSize kLightClusterBytes = kLightClusterBufferWords * sizeof(std::uint32_t);
// The masks' texel view starts after the table at an offset every device accepts.
static_assert(kLightClusterTableBytes % 256 == 0, "light cluster masks start on a texel buffer alignment");
// Caster depth offset, in units of the shadow map's depth precision.
constexpr float kShadowCasterBias = 30.0f;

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

// Legacy D3D and glBlendFunc apply the selected color factor component-wise,
// so color factors map to their alpha equivalents to keep target alpha identical.
Vulkan::BlendState MaterialBlend(BlendMode mode)
{
    VkBlendFactor source = VK_BLEND_FACTOR_ONE, destination = VK_BLEND_FACTOR_ZERO;
    switch(mode)
    {
    case BlendMode::Alpha: source = VK_BLEND_FACTOR_SRC_ALPHA; destination = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
    case BlendMode::Color: source = VK_BLEND_FACTOR_SRC_COLOR; destination = VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; break;
    case BlendMode::Shadow: source = VK_BLEND_FACTOR_ZERO; destination = VK_BLEND_FACTOR_SRC_COLOR; break;
    case BlendMode::Additive: source = VK_BLEND_FACTOR_SRC_ALPHA; destination = VK_BLEND_FACTOR_ONE; break;
    case BlendMode::AdditiveColor: source = VK_BLEND_FACTOR_SRC_COLOR; destination = VK_BLEND_FACTOR_ONE; break;
    case BlendMode::InverseShadow: source = VK_BLEND_FACTOR_ZERO; destination = VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; break;
    default: break;
    }
    Vulkan::BlendState blend;
    blend.enable = mode != BlendMode::Opaque;
    blend.sourceColor = source;
    blend.destinationColor = destination;
    blend.sourceAlpha = AlphaFactor(source);
    blend.destinationAlpha = AlphaFactor(destination);
    return blend;
}

void AddUv(Vulkan::VertexLayout &layout, std::uint32_t firstLocation, std::uint32_t offset)
{
    for(std::uint32_t stage = 0; stage < kMaxMaterialTextureStages; ++stage)
        layout.attributes.push_back({firstLocation + stage, 0, VK_FORMAT_R32G32_SFLOAT,
            offset + stage * static_cast<std::uint32_t>(sizeof(float) * 2)});
}

// Locations of stage.vert.
Vulkan::VertexLayout StageLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(WorldVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(WorldVertex, x))},
        {1, 0, VK_FORMAT_R16G16B16A16_SINT, static_cast<std::uint32_t>(offsetof(WorldVertex, light))},
        {10, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(WorldVertex, nx))},
        {11, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(WorldVertex, tangent))}};
    AddUv(layout, 2, static_cast<std::uint32_t>(offsetof(WorldVertex, uv)));
    return layout;
}

// Locations of stage_skinned.vert.
Vulkan::VertexLayout SkinnedLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(SkinnedVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, position))},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, normal))},
        {2, 0, VK_FORMAT_R16G16B16A16_SINT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, light))},
        {11, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, tangent))},
        {12, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, joints))},
        {13, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, weights))},
        {14, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, lightingVector))},
        {15, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, lightingMode))}};
    AddUv(layout, 3, static_cast<std::uint32_t>(offsetof(SkinnedVertex, uv)));
    return layout;
}

// Locations of shadow.vert and motion.vert.
Vulkan::VertexLayout ShadowLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(WorldVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(WorldVertex, x))},
        {1, 0, VK_FORMAT_R16G16B16A16_SINT, static_cast<std::uint32_t>(offsetof(WorldVertex, light))},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(WorldVertex, uv))}};
    return layout;
}

// Locations of shadow_skinned.vert and motion_skinned.vert.
Vulkan::VertexLayout SkinnedShadowLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(SkinnedVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, position))},
        {2, 0, VK_FORMAT_R16G16B16A16_SINT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, light))},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, uv))},
        {12, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, joints))},
        {13, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, weights))},
        {15, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(SkinnedVertex, lightingMode))}};
    return layout;
}
} // namespace

VulkanStageRenderer::~VulkanStageRenderer()
{
    Shutdown();
}

bool VulkanStageRenderer::Initialize(Vulkan::Device *device)
{
    if(!device || !device->Ready())
        return false;
    Shutdown();
    using namespace CompiledShaders;
    const bool programs = stage_.Create(*device, StageVertex, &StageFragment, StageLayout()) &&
        skinned_.Create(*device, StageSkinnedVertex, &StageFragment, SkinnedLayout()) &&
        stageClassic_.Create(*device, StageVertex, &StageClassicFragment, StageLayout()) &&
        stagePbr_.Create(*device, StageVertex, &StagePbrFragment, StageLayout()) &&
        stagePbrCore_.Create(*device, StageVertex, &StagePbrCoreFragment, StageLayout()) &&
        stageBackdrop_.Create(*device, StageVertex, &StageBackdropFragment, StageLayout()) &&
        skinnedClassic_.Create(*device, StageSkinnedVertex, &StageClassicFragment, SkinnedLayout()) &&
        skinnedPbr_.Create(*device, StageSkinnedVertex, &StagePbrFragment, SkinnedLayout()) &&
        skinnedPbrCore_.Create(*device, StageSkinnedVertex, &StagePbrCoreFragment, SkinnedLayout()) &&
        skinnedBackdrop_.Create(*device, StageSkinnedVertex, &StageBackdropFragment, SkinnedLayout()) &&
        stageOutdoor_[0].Create(*device, StageVertex, &StageOutdoorLowFragment, StageLayout()) &&
        stageOutdoor_[1].Create(*device, StageVertex, &StageOutdoorHighFragment, StageLayout()) &&
        stageOutdoor_[2].Create(*device, StageVertex, &StageOutdoorUltraFragment, StageLayout()) &&
        skinnedOutdoor_[0].Create(*device, StageSkinnedVertex, &StageOutdoorLowFragment, SkinnedLayout()) &&
        skinnedOutdoor_[1].Create(*device, StageSkinnedVertex, &StageOutdoorHighFragment, SkinnedLayout()) &&
        skinnedOutdoor_[2].Create(*device, StageSkinnedVertex, &StageOutdoorUltraFragment, SkinnedLayout()) &&
        stageClassicTwo_.Create(*device, StageVertex, &StageClassicTwoFragment, StageLayout()) &&
        skinnedClassicTwo_.Create(*device, StageSkinnedVertex, &StageClassicTwoFragment, SkinnedLayout()) &&
        stageOutdoorTwo_[0].Create(*device, StageVertex, &StageOutdoorLowTwoFragment, StageLayout()) &&
        stageOutdoorTwo_[1].Create(*device, StageVertex, &StageOutdoorHighTwoFragment, StageLayout()) &&
        stageOutdoorTwo_[2].Create(*device, StageVertex, &StageOutdoorUltraTwoFragment, StageLayout()) &&
        skinnedOutdoorTwo_[0].Create(*device, StageSkinnedVertex, &StageOutdoorLowTwoFragment, SkinnedLayout()) &&
        skinnedOutdoorTwo_[1].Create(*device, StageSkinnedVertex, &StageOutdoorHighTwoFragment, SkinnedLayout()) &&
        skinnedOutdoorTwo_[2].Create(*device, StageSkinnedVertex, &StageOutdoorUltraTwoFragment, SkinnedLayout()) &&
        shadowDepth_.Create(*device, ShadowVertex, nullptr, ShadowLayout()) &&
        shadowAlpha_.Create(*device, ShadowVertex, &ShadowFragment, ShadowLayout()) &&
        skinnedShadowDepth_.Create(*device, ShadowSkinnedVertex, nullptr, SkinnedShadowLayout()) &&
        skinnedShadowAlpha_.Create(*device, ShadowSkinnedVertex, &ShadowFragment, SkinnedShadowLayout()) &&
        motion_.Create(*device, MotionVertex, &MotionFragment, ShadowLayout()) &&
        motionSkinned_.Create(*device, MotionSkinnedVertex, &MotionFragment, SkinnedShadowLayout());
    if(programs && device->Info().rayQuery &&
        !(stageRay_.Create(*device, StageVertex, &StageFragmentRayQuery, StageLayout()) &&
            skinnedRay_.Create(*device, StageSkinnedVertex, &StageFragmentRayQuery, SkinnedLayout()) &&
            rayPose_.Create(*device, RayPoseVertex, nullptr, ShadowLayout()) &&
            rayPoseSkinned_.Create(*device, RayPoseSkinnedVertex, nullptr, SkinnedShadowLayout())))
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan ray-query programs failed; sun shadows stay rasterized");
        for(Vulkan::Program *program : {&stageRay_, &skinnedRay_, &rayPose_, &rayPoseSkinned_})
            program->Destroy();
    }

    Vulkan::SamplerDesc world;
    world.addressU = world.addressV = world.addressW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    world.anisotropy = 16.0f;
    sampler_ = device->Sampler(world);
    Vulkan::SamplerDesc alpha = world;
    alpha.anisotropy = 1.0f;
    shadowAlphaSampler_ = device->Sampler(alpha);
    Vulkan::SamplerDesc shadow;
    shadow.filter = VK_FILTER_NEAREST;
    shadow.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    shadowSampler_ = device->Sampler(shadow);
    // Wide sun penumbrae filter four depth comparisons bilinearly in the sampler.
    Vulkan::SamplerDesc compare = shadow;
    compare.filter = VK_FILTER_LINEAR;
    compare.compare = true;
    shadowCompareSampler_ = device->Sampler(compare);
    if(!programs || !sampler_ || !shadowAlphaSampler_ || !shadowSampler_ || !shadowCompareSampler_)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan stage renderer initialization failed");
        Shutdown();
        return false;
    }
    device_ = device;
    for(Recording &recording : recordings_)
        recording.shadowMaterialSampler = sampler_;
    return true;
}

void VulkanStageRenderer::Shutdown()
{
    DestroyClusters();
    lightClusters_.Clear();
    for(Vulkan::Program *program : {&stage_, &skinned_, &stageClassic_, &stagePbr_, &stagePbrCore_, &stageBackdrop_,
        &skinnedClassic_, &skinnedPbr_, &skinnedPbrCore_, &skinnedBackdrop_, &stageOutdoor_[0], &stageOutdoor_[1],
        &stageOutdoor_[2], &skinnedOutdoor_[0], &skinnedOutdoor_[1], &skinnedOutdoor_[2], &stageClassicTwo_, &skinnedClassicTwo_, &stageOutdoorTwo_[0],
        &stageOutdoorTwo_[1], &stageOutdoorTwo_[2], &skinnedOutdoorTwo_[0], &skinnedOutdoorTwo_[1],
        &skinnedOutdoorTwo_[2], &shadowDepth_, &shadowAlpha_, &skinnedShadowDepth_,
        &skinnedShadowAlpha_, &motion_, &motionSkinned_, &stageRay_, &skinnedRay_, &rayPose_, &rayPoseSkinned_})
        program->Destroy();
    rayScene_ = nullptr;
    assetSamplers_.clear();
    sampler_ = shadowAlphaSampler_ = shadowSampler_ = shadowCompareSampler_ = VK_NULL_HANDLE;
    for(Recording &recording : recordings_)
        recording = Recording{};
    std::fill(std::begin(shadowViews_), std::end(shadowViews_), nullptr);
    pointShadowView_ = nullptr;
    device_ = nullptr;
}

void VulkanStageRenderer::MergeStatistics()
{
    for(std::size_t slot = 1; slot < recordings_.size(); ++slot)
    {
        recordings_[0].statistics += recordings_[slot].statistics;
        recordings_[slot].statistics = DrawStatistics();
    }
}

void VulkanStageRenderer::BeginFrame() noexcept
{
}

void VulkanStageRenderer::DestroyClusters()
{
    for(ClusterSlot &slot : clusterSlots_)
    {
        for(ClusterCopy &copy : slot.copies)
        {
            if(device_)
            {
                VkDevice handle = device_->Handle();
                const VkBufferView masks = copy.masks;
                device_->DestroyLater([handle, masks] {
                    if(masks) vkDestroyBufferView(handle, masks, nullptr);
                });
                device_->DestroyBuffer(copy.buffer);
            }
        }
        slot = {};
    }
}

bool VulkanStageRenderer::ResolveMaterialSamplers(Recording &recording, const MaterialDescriptor &material,
    VkSampler (&samplers)[kMaxMaterialTextureStages])
{
    if(material.shadingModel == ShadingModel::Priston)
    {
        std::fill(std::begin(samplers), std::end(samplers), sampler_);
        return true;
    }
    for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    {
        const auto &source = material.textureSampling[stage];
        if(const auto known = recording.assetSamplers.find(source.Key()); known != recording.assetSamplers.end())
        {
            samplers[stage] = known->second;
            continue;
        }
        std::lock_guard<std::mutex> lock(sharedMutex_);
        auto found = assetSamplers_.find(source.Key());
        if(found == assetSamplers_.end())
        {
            static constexpr VkSamplerAddressMode kAddresses[] = {VK_SAMPLER_ADDRESS_MODE_REPEAT,
                VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT};
            Vulkan::SamplerDesc desc;
            desc.addressU = kAddresses[static_cast<unsigned>(source.u)];
            desc.addressV = kAddresses[static_cast<unsigned>(source.v)];
            desc.addressW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
            desc.filter = source.magLinear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
            desc.minFilter = source.minLinear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
            desc.mipmap = source.mip == MipFilter::Linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
            // Trilinear world textures keep their detail at grazing angles.
            if(source.minLinear && source.magLinear && source.mip == MipFilter::Linear)
                desc.anisotropy = 16.0f;
            desc.maxLod = source.mip == MipFilter::None ? 0.0f : VK_LOD_CLAMP_NONE;
            const VkSampler sampler = device_->Sampler(desc);
            if(!sampler)
            {
                Log::getInstance()->output(LOG_ERROR, "Asset sampler creation failed");
                return false;
            }
            found = assetSamplers_.emplace(source.Key(), sampler).first;
        }
        samplers[stage] = found->second;
        recording.assetSamplers.emplace(source.Key(), found->second);
    }
    return true;
}

void VulkanStageRenderer::BindFixedTextures(Vulkan::Context &context)
{
    for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
    {
        context.SetTexture(kTextures + 8, shadowViews_[cascade], shadowCompareSampler_, cascade);
        context.SetTexture(kTextures + 27, shadowViews_[cascade], shadowSampler_, cascade);
    }
    context.SetTexture(kTextures + 11, pointShadowView_, shadowSampler_);
    for(unsigned int index = 0; index < 3; ++index)
        context.SetTexture(kTextures + 12 + index, environmentViews_[index], environmentSampler_);
    context.SetTexture(kTextures + 15, localProbeView_, environmentSampler_);
    context.SetTexture(kTextures + 16, occlusionView_, shadowSampler_);
    context.SetTexture(kTextures + 22, indirectView_, shadowSampler_);
    context.SetTexture(kTextures + 23, clouds_, skyViewSampler_ ? skyViewSampler_ : shadowSampler_);
    context.SetTexture(kTextures + 24, cloudNoise_, cloudNoiseSampler_ ? cloudNoiseSampler_ : shadowSampler_);
    context.SetTexture(kTextures + 25, skyView_, skyViewSampler_ ? skyViewSampler_ : shadowSampler_);
    context.SetTexture(kTextures + 26, cloudShadow_, skyViewSampler_ ? skyViewSampler_ : shadowSampler_);
    context.SetTexture(kTextures + 17, reflectionViews_[0], shadowSampler_);
    context.SetTexture(kTextures + 18, reflectionViews_[1], shadowSampler_);
    if(RayTraced())
        rayScene_->Bind(context);
}

void VulkanStageRenderer::BindMaterialTextures(Vulkan::Context &context, Vulkan::Image *const *views,
    const VkSampler *samplers)
{
    // The stages are the elements of one array binding.
    for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
        context.SetTexture(kTextures, views ? views[stage] : nullptr, samplers ? samplers[stage] : sampler_, stage);
}

bool VulkanStageRenderer::UpdateStageConstants(Vulkan::Context &context, Recording &recording,
    const StageShaderConstants &data, std::uint32_t unchanged)
{
    const auto *source = reinterpret_cast<const unsigned char *>(&data);
    auto *last = reinterpret_cast<unsigned char *>(&recording.lastConstants);
    bool uploaded = false;
    for(std::size_t index = 0; index < std::size(kStageConstantRegions); ++index)
    {
        const StageConstantRegion &region = kStageConstantRegions[index];
        UniformRange &current = recording.lastConstantsRanges[index];
        if((unchanged >> index & 1u) && current.buffer && current.epoch == device_->UploadEpoch())
            continue;
        // A range stays valid until its upload ring is reused.
        if(!current.buffer || current.epoch != device_->UploadEpoch() ||
            std::memcmp(last + region.offset, source + region.offset, region.size) != 0)
        {
            const Vulkan::UploadRange range =
                context.AllocateUpload(region.size, device_->Info().limits.minUniformBufferOffsetAlignment);
            if(!range.data)
                return false;
            std::memcpy(range.data, source + region.offset, region.size);
            std::memcpy(last + region.offset, source + region.offset, region.size);
            current = {range.buffer, range.offset, device_->UploadEpoch()};
            recording.statistics.constantBufferBytes += region.size;
            uploaded = true;
        }
        context.SetUniformBuffer(region.binding, current.buffer, current.offset, region.size);
    }
    if(uploaded)
        ++recording.statistics.constantBufferUpdates;
    return true;
}

void VulkanStageRenderer::UploadFramePalettes(Vulkan::Context &context, const std::vector<PaletteSource> &sources)
{
    framePalettes_.clear();
    framePaletteEpoch_ = device_ ? device_->UploadEpoch() : 0;
    if(!device_ || sources.empty())
        return;
    const VkDeviceSize alignment = std::max<VkDeviceSize>(device_->Info().limits.minUniformBufferOffsetAlignment, 16);
    const auto aligned = [alignment](VkDeviceSize size) { return (size + alignment - 1) / alignment * alignment; };
    for(const PaletteSource &source : sources)
        if(source.revision && source.palette && source.boneCount > 0)
            framePalettes_.push_back({source.revision, {VK_NULL_HANDLE, 0,
                static_cast<VkDeviceSize>(std::min(source.boneCount, static_cast<int>(kMaxSkinningBones))) *
                    kSkinningPaletteFloats * sizeof(float)}});
    // One range per revision: the first source of each.
    std::stable_sort(framePalettes_.begin(), framePalettes_.end(),
        [](const auto &a, const auto &b) { return a.first < b.first; });
    framePalettes_.erase(std::unique(framePalettes_.begin(), framePalettes_.end(),
        [](const auto &a, const auto &b) { return a.first == b.first; }), framePalettes_.end());
    VkDeviceSize total = 0;
    for(auto &entry : framePalettes_)
    {
        entry.second.offset = total;
        total += aligned(entry.second.size);
    }
    if(!total)
        return;
    const Vulkan::UploadRange range = context.AllocateUpload(total + kPaletteWindowBytes, alignment);
    if(!range.data)
    {
        framePalettes_.clear();
        return;
    }
    Recording &recording = RecordingOf(context);
    for(const PaletteSource &source : sources)
    {
        const auto found = std::lower_bound(framePalettes_.begin(), framePalettes_.end(), source.revision,
            [](const auto &entry, std::uint64_t revision) { return entry.first < revision; });
        if(found == framePalettes_.end() || found->first != source.revision || found->second.buffer)
            continue;
        std::memcpy(static_cast<unsigned char *>(range.data) + found->second.offset, source.palette,
            static_cast<std::size_t>(found->second.size));
        found->second.buffer = range.buffer;
        found->second.offset += range.offset;
        ++recording.statistics.actorPaletteUpdates;
        recording.statistics.actorPaletteBytes += found->second.size;
    }
}

const VulkanStageRenderer::PaletteRange *VulkanStageRenderer::FramePalette(std::uint64_t revision) const
{
    const auto found = std::lower_bound(framePalettes_.begin(), framePalettes_.end(), revision,
        [](const auto &entry, std::uint64_t key) { return entry.first < key; });
    return found != framePalettes_.end() && found->first == revision && found->second.buffer ? &found->second : nullptr;
}

bool VulkanStageRenderer::PrepareSkinningPalette(Vulkan::Context &context, const float *palette, int boneCount,
    std::uint64_t poseRevision, std::uint32_t binding)
{
    Recording &recording = RecordingOf(context);
    if(recording.paletteEpoch != device_->UploadEpoch())
    {
        recording.palettes.clear();
        recording.paletteEpoch = device_->UploadEpoch();
    }
    const auto bytes = static_cast<VkDeviceSize>(boneCount) * kSkinningPaletteFloats * sizeof(float);
    if(poseRevision && framePaletteEpoch_ == device_->UploadEpoch())
    {
        const PaletteRange *found = FramePalette(poseRevision);
        if(found && found->size == bytes)
        {
            context.SetUniformBuffer(binding, found->buffer, found->offset, kPaletteWindowBytes);
            return true;
        }
    }
    if(poseRevision)
    {
        const auto found = recording.palettes.find(poseRevision);
        if(found != recording.palettes.end() && found->second.size == bytes)
        {
            context.SetUniformBuffer(binding, found->second.buffer, found->second.offset, kPaletteWindowBytes);
            return true;
        }
    }
    const Vulkan::UploadRange range =
        context.AllocateUpload(kPaletteWindowBytes, device_->Info().limits.minUniformBufferOffsetAlignment);
    if(!range.data)
        return false;
    std::memcpy(range.data, palette, static_cast<std::size_t>(bytes));
    context.SetUniformBuffer(binding, range.buffer, range.offset, kPaletteWindowBytes);
    if(poseRevision)
        recording.palettes[poseRevision] = {range.buffer, range.offset, bytes};
    ++recording.statistics.actorPaletteUpdates;
    recording.statistics.actorPaletteBytes += bytes;
    return true;
}

bool VulkanStageRenderer::BindLightClusters(Vulkan::Context &context, const FramePointLights &lights,
    StageShaderConstants &constants)
{
    std::fill(std::begin(constants.lightClusterParameters), std::end(constants.lightClusterParameters), 0.0f);
    const auto unbind = [&] {
        context.SetTexelBuffer(kTextures + 19, VK_NULL_HANDLE);
        context.SetUniformBuffer(kLightClusterTableBinding, VK_NULL_HANDLE, 0, 0);
        return false;
    };
    if(constants.pointLightParameters[1] <= 0.5f || lights.count == 0)
        return unbind();
    // Contexts recording in parallel share the cache and its buffer slots.
    std::lock_guard<std::mutex> lock(sharedMutex_);
    const auto resolved = lightClusters_.Resolve(lights, constants, context.ViewportWidth(), context.ViewportHeight());
    ClusterSlot &slot = clusterSlots_[resolved.slot];
    if(slot.current < 0 || slot.generation != resolved.generation)
    {
        const std::uint64_t completed = device_->CompletedSerial();
        int chosen = -1;
        for(int index = 0; index < static_cast<int>(slot.copies.size()) && chosen < 0; ++index)
            if(index != slot.current && slot.copies[index].retireSerial <= completed)
                chosen = index;
        if(chosen < 0)
        {
            ClusterCopy copy;
            if(!device_->CreateBuffer(copy.buffer, kLightClusterBytes,
                   VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT, true, "light clusters"))
                return unbind();
            copy.masks = device_->CreateBufferView(copy.buffer.buffer, VK_FORMAT_R32G32B32A32_UINT,
                kLightClusterTableBytes, kLightClusterBytes - kLightClusterTableBytes);
            if(!copy.masks)
            {
                Log::getInstance()->output(LOG_ERROR, "Vulkan light cluster buffer creation failed");
                slot.copies.push_back(copy);
                return unbind();
            }
            slot.copies.push_back(copy);
            chosen = static_cast<int>(slot.copies.size()) - 1;
        }
        if(slot.current >= 0)
            slot.copies[slot.current].retireSerial = device_->RecordingSerial();
        ClusterCopy &target = slot.copies[chosen];
        const std::size_t bytes = std::min<std::size_t>(resolved.data->words.size(), kLightClusterBufferWords) *
            sizeof(std::uint32_t);
        std::memcpy(target.buffer.mapped, resolved.data->words.data(), bytes);
        vmaFlushAllocation(device_->Allocator(), target.buffer.allocation, 0, bytes);
        slot.current = chosen;
        slot.generation = resolved.generation;
    }
    const ClusterCopy &copy = slot.copies[slot.current];
    if(!copy.masks)
        return unbind();
    context.SetTexelBuffer(kTextures + 19, copy.masks);
    context.SetUniformBuffer(kLightClusterTableBinding, copy.buffer.buffer, 0, kLightClusterTableBytes);
    std::copy(std::begin(resolved.data->parameters), std::end(resolved.data->parameters),
        constants.lightClusterParameters);
    return constants.lightClusterParameters[0] > 0.0f;
}

Vulkan::RasterState VulkanStageRenderer::ColorRaster(CullMode cull, bool depthWrite) const
{
    Vulkan::RasterState raster;
    raster.cull = cull == CullMode::None ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
    // Back-face culling preserves the authored counter-clockwise faces.
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.depthTest = true;
    raster.depthWrite = depthWrite;
    raster.depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    raster.scissor = true;
    return raster;
}

const Vulkan::Program *VulkanStageRenderer::SurfaceProgram(const StageShaderConstants &constants, bool skinned) const
{
    if(RayTraced())
        return skinned ? &skinnedRay_ : &stageRay_;
    const bool backdrop = constants.atmosphere[0] > 0.5f, pbr = constants.materialParameters[0] > 0.5f;
    if(Render::CurrentDeveloperSettings().renderDebugView != Render::RenderDebugView::Off ||
        (backdrop && pbr))
        return skinned ? &skinned_ : &stage_;
    if(backdrop)
        return skinned ? &skinnedBackdrop_ : &stageBackdrop_;
    if(pbr && PbrCoreShadingSuffices(constants))
        return skinned ? &skinnedPbrCore_ : &stagePbrCore_;
    if(pbr)
        return skinned ? &skinnedPbr_ : &stagePbr_;
    bool twoStages = true;
    for(unsigned int stage = 2; stage < kMaxMaterialTextureStages; ++stage)
        twoStages = twoStages && constants.textureStages[stage][2] <= 0.5f;
    if(constants.environmentAmbient[3] > 0.5f)
    {
        const int filter = constants.rayTracing[1] < 0.5f ? 0 : constants.shadowParameters[2] > 0.0f ? 2 : 1;
        if(twoStages)
            return skinned ? &skinnedOutdoorTwo_[filter] : &stageOutdoorTwo_[filter];
        return skinned ? &skinnedOutdoor_[filter] : &stageOutdoor_[filter];
    }
    if(twoStages)
        return skinned ? &skinnedClassicTwo_ : &stageClassicTwo_;
    return skinned ? &skinnedClassic_ : &stageClassic_;
}

template <class Batches, class Bind>
void VulkanStageRenderer::DrawBatches(Vulkan::Context &context, const Batches &batches,
    const StageShaderConstants &constants, const FramePointLights &frameLights, bool clustered,
    const float *worldAnchor, bool depthWriteEnabled, const std::vector<VulkanBatchTextureSet> *batchTextures,
    bool skinned, Bind &&bind)
{
    Recording &recording = RecordingOf(context);
    bool prepared = false;
    bool lastDepthWrite = false;
    BlendMode lastBlend = BlendMode::Count;
    CullMode lastCull = CullMode::None;
    Vulkan::Image *lastViews[kMaxMaterialTextureStages] = {};
    bool stateBound = false;
    // Match smRENDER3D's material-list order exactly: normal front, normal
    // rear (reverse registration), render_latter front, render_latter rear.
    const ClipVolume clipVolume(constants.worldViewProjection, true);
    thread_local std::vector<std::uint8_t> visible;
    clipVolume.IntersectsAll(batches, [](const auto &state) -> const MeshBatch & { return state.geometry; }, visible);
    // Each batch starts from the call's per-draw block; the lights change per batch only without light clusters.
    StageShaderConstants drawConstants = constants;
    std::uint32_t unchanged = 0;
    for(const std::size_t i : WorldBatchOrder(batches, constants.cameraPosition))
    {
        const WorldBatchState &batchState = batches[i];
        const MeshBatch &batch = batchState.geometry;
        const VulkanBatchTextureSet *textures =
            batchTextures && i < batchTextures->size() ? &(*batchTextures)[i] : nullptr;
        // Missing authored or resident base textures must not become opaque
        // vertex-colored surfaces, including when image decoding failed.
        if(batch.descriptor.shadingModel == ShadingModel::Priston &&
            (!batchState.texturePresent[0] || !textures || !textures->stages[0]))
            continue;
        const bool alphaTest = batchState.alphaTest;
        if(!VisibleBatch(recording.statistics, visible[i]))
            continue;
        if(!prepared)
        {
            if(!bind())
                return;
            prepared = true;
        }
        const BlendMode blendMode = BatchBlendMode(batch);
        std::memcpy(&drawConstants, &constants, kStageLightsOffset);
        if(!clustered)
        {
            recording.statistics.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
            recording.statistics.pointLightsSelected += SelectBatchPointLights(frameLights, &batch, worldAnchor, &drawConstants);
        }
        drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
        ConfigureShadowReceiver(blendMode, constants, drawConstants, BatchSelfIlluminated(batch));
        ConfigureSurfaceMotion(batch, alphaTest, drawConstants);
        Vulkan::Image *views[kMaxMaterialTextureStages] = {};
        if(!ConfigureTextureStages(batchState, textures, &drawConstants, views))
            continue;
        VkSampler samplers[kMaxMaterialTextureStages];
        if(!ResolveMaterialSamplers(recording, batch.descriptor, samplers))
            return;
        const bool depthWrite = depthWriteEnabled && BatchWritesDepth(batch);
        const CullMode cull = batch.descriptor.cullMode == CullMode::None ? CullMode::None : CullMode::Back;
        if(!stateBound || depthWrite != lastDepthWrite)
            ++recording.statistics.pipelineStateChanges;
        if(!stateBound || blendMode != lastBlend)
            ++recording.statistics.pipelineStateChanges;
        if(!stateBound || cull != lastCull)
            ++recording.statistics.pipelineStateChanges;
        if(!stateBound || std::memcmp(views, lastViews, sizeof(views)) != 0)
            ++recording.statistics.textureBindings;
        lastDepthWrite = depthWrite;
        lastBlend = blendMode;
        lastCull = cull;
        std::memcpy(lastViews, views, sizeof(views));
        stateBound = true;
        context.SetProgram(SurfaceProgram(drawConstants, skinned));
        context.SetRaster(ColorRaster(batch.descriptor.cullMode, depthWrite));
        context.SetBlendAll(MaterialBlend(blendMode));
        BindMaterialTextures(context, views, samplers);

        LodDraw draws[2];
        const unsigned int drawCount = WorldBatchDraws(batchState, draws);
        const auto submit = [&] {
            for(unsigned int draw = 0; draw < drawCount; ++draw)
            {
                drawConstants.lodParameters[0] = draws[draw].dither;
                if(!UpdateStageConstants(context, recording, drawConstants, unchanged))
                    return false;
                unchanged = kStageViewRegion | (clustered ? kStageLightsRegion : 0u);
                ++recording.statistics.submittedDraws;
                if(skinned)
                    ++recording.statistics.skinnedDraws;
                recording.statistics.submittedTriangles += draws[draw].indexCount / 3;
                context.DrawIndexed(draws[draw].indexCount, draws[draw].firstIndex, 0);
            }
            return true;
        };
        if(!submit())
            return;

        const int opacityStage = batchState.opacityStage;
        if(opacityStage >= 0 && ConfigureTextureStages(batchState, textures, &drawConstants, views, opacityStage))
        {
            context.SetBlendAll(MaterialBlend(BlendMode::Alpha));
            lastBlend = BlendMode::Alpha;
            ++recording.statistics.pipelineStateChanges;
            BindMaterialTextures(context, views, samplers);
            std::memcpy(lastViews, views, sizeof(views));
            ++recording.statistics.textureBindings;
            ConfigureShadowReceiver(BlendMode::Alpha, constants, drawConstants);
            if(!submit())
                return;
        }
    }
}

void VulkanStageRenderer::Draw(Vulkan::Context *context, const VulkanMesh &mesh,
    const StageShaderConstants &viewConstants, const FramePointLights &frameLights,
    const std::vector<WorldBatchState> &batches, bool depthWriteEnabled,
    const std::vector<VulkanBatchTextureSet> *batchTextures)
{
    if(!context || !device_ || mesh.Empty() || !stage_.Valid())
        return;
    Recording &recording = RecordingOf(*context);
    StageShaderConstants constants = viewConstants;
    const bool clustered = BindLightClusters(*context, frameLights, constants);
    const auto bind = [&] {
        context->SetProgram(RayTraced() ? &stageRay_ : &stage_);
        context->SetVertexBuffer(0, mesh.VertexBuffer(), 0);
        context->SetIndexBuffer(mesh.IndexBuffer(), 0, VK_INDEX_TYPE_UINT32);
        BindFixedTextures(*context);
        return true;
    };
    if(batches.empty())
    {
        bind();
        StageShaderConstants drawConstants = constants;
        if(!clustered)
            recording.statistics.pointLightsSelected += SelectBatchPointLights(frameLights, nullptr, nullptr, &drawConstants);
        drawConstants.alphaRef = 0.0f;
        std::memset(drawConstants.textureStages, 0, sizeof(drawConstants.textureStages));
        context->SetProgram(SurfaceProgram(drawConstants, false));
        context->SetRaster(ColorRaster(CullMode::Back, depthWriteEnabled));
        context->SetBlendAll(MaterialBlend(BlendMode::Opaque));
        BindMaterialTextures(*context, nullptr, nullptr);
        if(!UpdateStageConstants(*context, recording, drawConstants))
            return;
        ++recording.statistics.submittedDraws;
        recording.statistics.submittedTriangles += mesh.IndexCount() / 3;
        context->DrawIndexed(mesh.IndexCount(), 0, 0);
        return;
    }
    DrawBatches(*context, batches, constants, frameLights, clustered, nullptr, depthWriteEnabled, batchTextures, false,
        bind);
}

void VulkanStageRenderer::DrawSkinned(Vulkan::Context *context, VkBuffer vertexBuffer, VkBuffer indexBuffer,
    const std::vector<WorldBatchState> &batches, const float *palette, int boneCount,
    const StageShaderConstants &constants, const FramePointLights &frameLights,
    const float worldAnchor[3], bool depthWriteEnabled, const std::vector<VulkanBatchTextureSet> *batchTextures,
    std::uint64_t poseRevision)
{
    if(!context || !device_ || !vertexBuffer || !indexBuffer || !palette || !skinned_.Valid() ||
        batches.empty() || boneCount <= 0)
        return;
    boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));
    Recording &recording = RecordingOf(*context);
    StageShaderConstants actorConstants = constants;
    const bool clustered = BindLightClusters(*context, frameLights, actorConstants);
    // The first accepted batch prepares the palette; later passes reuse it.
    const auto bind = [&]() -> bool {
        if(!PrepareSkinningPalette(*context, palette, boneCount, poseRevision))
            return false;
        context->SetProgram(RayTraced() ? &skinnedRay_ : &skinned_);
        context->SetVertexBuffer(0, vertexBuffer, 0);
        context->SetIndexBuffer(indexBuffer, 0, VK_INDEX_TYPE_UINT32);
        BindFixedTextures(*context);
        return true;
    };
    DrawBatches(*context, batches, actorConstants, frameLights, clustered, worldAnchor, depthWriteEnabled,
        batchTextures, true, bind);
}

void VulkanStageRenderer::SetShadowTextures(Vulkan::Image *const *views)
{
    for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
        shadowViews_[cascade] = views ? views[cascade] : nullptr;
}

void VulkanStageRenderer::EndShadowPass(Vulkan::Context *context)
{
    if(!context)
        return;
    Recording &recording = RecordingOf(*context);
    const bool active = recording.inShadowPass;
    recording.inShadowPass = recording.motionPass = recording.cameraViewPass = recording.rayCapture = false;
    if(active)
        ReleaseShadowAlpha(*context);
}

void VulkanStageRenderer::ReleaseShadowAlpha(Vulkan::Context &context)
{
    context.UnbindTextures(kTextures + 0, 1);
}

void VulkanStageRenderer::PrepareShadowPipeline(Vulkan::Context &context, Recording &recording, bool skinned,
    VkBuffer vertexBuffer, VkBuffer indexBuffer)
{
    recording.shadowSkinned = skinned;
    recording.rayIndexBuffer = indexBuffer;
    context.SetVertexBuffer(0, vertexBuffer, 0);
    context.SetIndexBuffer(indexBuffer, 0, VK_INDEX_TYPE_UINT32);
    // The camera depth with motion writes each surface's motion; casters write depth only.
    Vulkan::BlendState blend;
    blend.writeMask = recording.motionPass ? (VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT) : 0;
    context.SetBlendAll(blend);
}

bool VulkanStageRenderer::CaptureRayRange(Vulkan::Context &context, Recording &recording, unsigned int first,
    unsigned int count, const StageShaderConstants &state, Vulkan::Image *alpha, Vulkan::Image *base,
    std::uint32_t unchanged)
{
    if(recording.rayBase == ~0u)
        return true;
    if(!UpdateStageConstants(context, recording, state, unchanged))
        return false;
    struct RayPoseConstants
    {
        std::uint32_t base[4];
        float origin[4];
    } pose{{recording.rayBase, 0, 0, 0},
        {rayScene_->Origin()[0], rayScene_->Origin()[1], rayScene_->Origin()[2], 0.0f}};
    context.SetUniform(3, &pose, sizeof(pose));
    context.SetStorageBuffer(4, rayScene_->PoseBuffer(), 0, VK_WHOLE_SIZE);
    Vulkan::RasterState raster;
    raster.rasterizerDiscard = true;
    context.SetRaster(raster);
    context.SetProgram(recording.shadowSkinned ? &rayPoseSkinned_ : &rayPose_);
    context.DrawIndexed(count, first, 0);
    const bool native = state.materialParameters[0] > 0.5f;
    const float white[3] = {1.0f, 1.0f, 1.0f};
    rayScene_->AddGeometry(recording.rayBase, recording.rayVertexCount, recording.rayIndexBuffer, first, count, alpha,
        native ? recording.shadowMaterialSampler : shadowAlphaSampler_, state.alphaRef, native,
        state.textureStages[0][2] > 0.5f, state.materialBaseColor[3], base, native ? state.materialBaseColor : white,
        state.materialParameters[0] > 1.5f);
    return true;
}

bool VulkanStageRenderer::DrawShadowRange(Vulkan::Context &context, Recording &recording, unsigned int first,
    unsigned int count, const StageShaderConstants &state, Vulkan::Image *alpha, CullMode cull, Vulkan::Image *base,
    std::uint32_t unchanged)
{
    if(recording.rayCapture)
        return CaptureRayRange(context, recording, first, count, state, alpha, base, unchanged);
    if(!UpdateStageConstants(context, recording, state, unchanged))
        return false;
    Vulkan::RasterState raster;
    raster.depthTest = raster.depthWrite = true;
    raster.depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    if(recording.cameraViewPass)
    {
        // Camera-view depth: culled like the color pass, without bias.
        raster.cull = cull == CullMode::None ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    }
    else
    {
        // Receiver-plane comparisons already account for slope at each texel;
        // a slope-sized caster offset detaches nearby shadows at grazing angles.
        raster.depthBias = true;
        raster.depthBiasConstant = kShadowCasterBias;
    }
    context.SetRaster(raster);
    // The shadow program only discards alpha-tested fragments; opaque depth
    // draws have no fragment work.
    const bool alphaTest = state.alphaRef > 0.0f;
    const bool skinned = recording.shadowSkinned;
    const Vulkan::Program *program = recording.motionPass ? (skinned ? &motionSkinned_ : &motion_) :
        alphaTest ? (skinned ? &skinnedShadowAlpha_ : &shadowAlpha_) :
        (skinned ? &skinnedShadowDepth_ : &shadowDepth_);
    context.SetProgram(program);
    if(alphaTest)
        context.SetTexture(kTextures + 0, alpha,
            state.materialParameters[0] < 0.5f ? shadowAlphaSampler_ : recording.shadowMaterialSampler);
    context.DrawIndexed(count, first, 0);
    return true;
}

void VulkanStageRenderer::DrawShadow(Vulkan::Context *context, const VulkanMesh &mesh,
    const StageShaderConstants &constants, const std::vector<ShadowBatchState> &shadowBatches,
    const std::vector<VulkanBatchTextureSet> *batchTextures, const std::vector<ShadowBatchGroup> *groups,
    ShadowBatchFilter filter, const ShadowCascadeReplay *cascadeReplay)
{
    if(!context || !device_ || mesh.Empty() || !shadowDepth_.Valid())
        return;
    if(shadowBatches.empty() && filter == ShadowBatchFilter::TimeVariant)
        return;
    Recording &recording = RecordingOf(*context);
    const auto prepare = [&] {
        PrepareShadowPipeline(*context, recording, false, mesh.VertexBuffer(), mesh.IndexBuffer());
        if(recording.rayCapture)
        {
            recording.rayVertexCount = mesh.VertexCount();
            recording.rayBase = rayScene_->ReserveVertices(recording.rayVertexCount);
        }
        return true;
    };
    if(shadowBatches.empty())
    {
        StageShaderConstants drawConstants = constants;
        drawConstants.alphaRef = 0.0f;
        prepare();
        if(DrawShadowRange(*context, recording, 0, mesh.IndexCount(), drawConstants, nullptr, CullMode::None))
        {
            ++recording.statistics.shadowDraws;
            recording.statistics.shadowTriangles += mesh.IndexCount() / 3;
            if(!recording.inShadowPass)
                ReleaseShadowAlpha(*context);
        }
        return;
    }
    if(!ReplayShadowBatches(shadowBatches, batchTextures, constants, recording.statistics, false, prepare,
           [&, unchanged = std::uint32_t{0}](unsigned int first, unsigned int count, const StageShaderConstants &state,
               Vulkan::Image *alpha, CullMode cull, Vulkan::Image *base) mutable {
               // A caster range sets only the per-draw block of the call's constants.
               const bool drawn = DrawShadowRange(*context, recording, first, count, state, alpha, cull, base, unchanged);
               unchanged = kStageLightsRegion | kStageViewRegion;
               return drawn;
           },
           [&](const MaterialDescriptor &material, const VulkanBatchTextureSet *) {
               VkSampler samplers[kMaxMaterialTextureStages];
               if(!ResolveMaterialSamplers(recording, material, samplers))
                   return false;
               recording.shadowMaterialSampler = samplers[0];
               return true;
           },
           groups, filter, cascadeReplay))
        return;
    if(!recording.inShadowPass)
        ReleaseShadowAlpha(*context);
}

void VulkanStageRenderer::DrawSkinnedShadow(Vulkan::Context *context, VkBuffer vertexBuffer, VkBuffer indexBuffer,
    const std::vector<ShadowBatchState> &shadowBatches, const float *palette, int boneCount,
    const StageShaderConstants &constants, const std::vector<VulkanBatchTextureSet> *batchTextures,
    std::uint64_t poseRevision, const std::vector<ShadowBatchGroup> *groups, const ShadowCascadeReplay *cascadeReplay,
    const float *previousPalette, std::uint64_t previousPoseRevision)
{
    if(!context || !device_ || !vertexBuffer || !indexBuffer || !palette || boneCount <= 0 || shadowBatches.empty() ||
        !skinnedShadowDepth_.Valid())
        return;
    boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));
    Recording &recording = RecordingOf(*context);
    bool prepared = false;
    const auto prepare = [&]() -> bool {
        if(!PrepareSkinningPalette(*context, palette, boneCount, poseRevision))
            return false;
        // The previous frame's pose (its own upload; the current pose when the instance is new).
        if(recording.motionPass &&
            !PrepareSkinningPalette(*context, previousPalette ? previousPalette : palette, boneCount,
                previousPalette ? previousPoseRevision : poseRevision, 3))
            return false;
        PrepareShadowPipeline(*context, recording, true, vertexBuffer, indexBuffer);
        if(recording.rayCapture)
            recording.rayBase = rayScene_->ReserveVertices(recording.rayVertexCount);
        prepared = true;
        return true;
    };
    if(!ReplayShadowBatches(shadowBatches, batchTextures, constants, recording.statistics, true, prepare,
           [&, unchanged = std::uint32_t{0}](unsigned int first, unsigned int count, const StageShaderConstants &state,
               Vulkan::Image *alpha, CullMode cull, Vulkan::Image *base) mutable {
               // A caster range sets only the per-draw block of the call's constants.
               const bool drawn = DrawShadowRange(*context, recording, first, count, state, alpha, cull, base, unchanged);
               unchanged = kStageLightsRegion | kStageViewRegion;
               return drawn;
           },
           [&](const MaterialDescriptor &material, const VulkanBatchTextureSet *) {
               VkSampler samplers[kMaxMaterialTextureStages];
               if(!ResolveMaterialSamplers(recording, material, samplers))
                   return false;
               recording.shadowMaterialSampler = samplers[0];
               return true;
           },
           groups, ShadowBatchFilter::All, cascadeReplay))
        return;
    if(prepared && !recording.inShadowPass)
        ReleaseShadowAlpha(*context);
}
} // namespace Priston::Render
