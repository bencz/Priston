#include "render/backends/vulkan/VulkanFilterEffect.h"

#include "core/diagnostics/Log.h"
#include "render/CompiledShaders.h"
#include "render/shared/PassConstants.h"

#include <algorithm>
#include <cstring>

namespace Priston::Render
{
namespace
{
constexpr VkFormat kSceneFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr VkImageUsageFlags kTargetUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
    VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
} // namespace

VulkanFilterEffect::~VulkanFilterEffect()
{
    Shutdown();
}

bool VulkanFilterEffect::Initialize(Vulkan::Device *device, unsigned int multisampleLimit)
{
    Shutdown();
    if(!device || !device->Ready())
        return false;
    multisampleLimit_ = std::min(std::max(multisampleLimit, 1u), 8u);
    sampleCap_ = multisampleLimit_;
    if(!program_.Create(*device, CompiledShaders::FullscreenVertex, &CompiledShaders::FilterFragment))
        return false;
    sampler_ = device->Sampler(Vulkan::SamplerDesc{});
    if(!sampler_)
    {
        Shutdown();
        return false;
    }
    device_ = device;
    ready_ = true;
    return true;
}

void VulkanFilterEffect::Shutdown()
{
    ReleaseSceneTarget();
    program_.Destroy();
    grading3d_.reset();
    sampler_ = VK_NULL_HANDLE;
    device_ = nullptr;
    ready_ = false;
}

bool VulkanFilterEffect::BeginScene(Vulkan::Device *device, Vulkan::Context *context, int width, int height,
    const float clearColor[4])
{
    if(!ready_ || !device || !context || width <= 0 || height <= 0)
        return false;
    if(!ResizeSceneTarget(*device, width, height))
        return false;
    sceneResolved_ = false;
    overlayActive_ = false;
    context->UnbindTextures(kVulkanTextureBindingBase, 2);
    const Vulkan::RenderTarget color{scene_.get()};
    const Vulkan::RenderTarget depth{depth_.get()};
    context->SetRenderTargets(&color, 1, &depth);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    // The clear color is display-referred, like every draw's result.
    float clear[4];
    DisplayToScene(clearColor, clear);
    context->ClearColor(0, clear);
    context->ClearDepth(1.0f);
    return true;
}

void VulkanFilterEffect::ClearDepth(Vulkan::Context *context)
{
    Vulkan::Image *depth = overlayActive_ ? overlayDepth_.get() : depth_.get();
    if(!context || !depth)
        return;
    if(context->DepthTarget().image == depth)
        context->ClearDepth(1.0f);
    else
        context->ClearDepthImage(*depth, 1.0f);
}

Vulkan::Image *VulkanFilterEffect::ResolveScene(Vulkan::Context *context)
{
    if(!ready_ || !context || !scene_)
        return nullptr;
    if(!sceneResolved_)
    {
        context->SetRenderTargets(nullptr, 0, nullptr);
        if(sampleCount_ > 1 && resolved_)
            context->ResolveImage(*scene_, *resolved_);
        sceneResolved_ = true;
    }
    return SceneView();
}

void VulkanFilterEffect::Apply(Vulkan::Context *context, Vulkan::Image *target, int width, int height,
    Vulkan::Image *basisOverride, Vulkan::Image *overlays)
{
    if(!ready_ || !context || !target || !scene_ || width <= 0 || height <= 0)
        return;
    EnsureEffectTargets(context->Owner(), width, height);
    ResolveScene(context);
    sceneResolved_ = false;
    context->SetRenderTargets(nullptr, 0, nullptr);
    blend_ = {};

    Vulkan::Image *basis = basisOverride ? basisOverride : SceneView();
    if(settings_.motionBlur && history_[1])
    {
        const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
        DrawPass(*context, history_[historyWrite].get(), width, height, basis, history_[historyRead_].get(),
            historyValid_ ? 1 : 0, width, height);
        historyRead_ = historyWrite;
        historyValid_ = true;
        basis = history_[historyRead_].get();
    }

    const bool brightContrast = settings_.brightContrast && quarter_;
    if(brightContrast)
        DrawPass(*context, quarter_.get(), quarterWidth_, quarterHeight_, basis, nullptr, 0, width, height);
    BeginSpan(GpuProfilePass::Bloom);
    DrawBloom(*context, basis);
    EndSpan(GpuProfilePass::Bloom);
    BeginSpan(GpuProfilePass::Adaptation);
    Vulkan::Image *adaptation = DrawAdaptation(*context, basis);
    EndSpan(GpuProfilePass::Adaptation);
    adaptParameters_[0] = adaptParameters_[1] = 0.0f;
    adaptParameters_[2] = adaptation ? hdr_.adaptationMinimum : 0.0f;
    adaptParameters_[3] = adaptation ? hdr_.adaptationMaximum : 0.0f;
    overlayView_ = overlays;
    BeginSpan(GpuProfilePass::Composition);
    DrawPass(*context, target, width, height, basis, brightContrast ? quarter_.get() : nullptr, 6, width, height,
        bloomLevels_ ? bloom_[0].get() : nullptr, adaptation);
    EndSpan(GpuProfilePass::Composition);
    overlayView_ = nullptr;
    std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);
    context->UnbindTextures(kVulkanTextureBindingBase, 6);
}

Vulkan::Image *VulkanFilterEffect::DrawAdaptation(Vulkan::Context &context, Vulkan::Image *basis)
{
    if(!hdr_.eyeAdaptation || !adaptation_[1])
    {
        adaptationValid_ = false;
        return nullptr;
    }
    std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);
    adaptParameters_[2] = hdr_.adaptationLowPercentile;
    adaptParameters_[3] = hdr_.adaptationHighPercentile;
    for(unsigned int level = 0; level < kAdaptationLevels; ++level)
    {
        const auto &step = kAdaptationLevelChain[level];
        // The trimmed mean reads the histogram and the level it counts.
        DrawPass(context, adaptationLevels_[level].get(), step.width, step.height,
            level ? adaptationLevels_[level - 1].get() : basis, step.pass == 11 ? adaptationLevels_[1].get() : nullptr,
            step.pass, level ? kAdaptationLevelChain[level - 1].width : width_,
            level ? kAdaptationLevelChain[level - 1].height : height_);
    }
    const int write = 1 - adaptationRead_;
    adaptParameters_[0] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationShortSeconds) : 1.0f;
    adaptParameters_[1] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationLongSeconds) : 1.0f;
    // A reset reads the current mean as its own history.
    Vulkan::Image *mean = adaptationLevels_[kAdaptationLevels - 1].get();
    DrawPass(context, adaptation_[write].get(), 1, 1, mean, adaptationValid_ ? adaptation_[adaptationRead_].get() : mean,
        9, 1, 1);
    adaptationRead_ = write;
    adaptationValid_ = true;
    return adaptation_[adaptationRead_].get();
}

void VulkanFilterEffect::ReleaseAdaptation()
{
    for(auto &level : adaptationLevels_)
        level.reset();
    for(auto &image : adaptation_)
        image.reset();
    adaptationRead_ = 0;
    adaptationValid_ = false;
    adaptationAllocationAttempted_ = false;
}

void VulkanFilterEffect::DrawBloom(Vulkan::Context &context, Vulkan::Image *basis)
{
    if(!bloomLevels_)
        return;
    int levelWidth[kMaxBloomLevels] = {}, levelHeight[kMaxBloomLevels] = {};
    for(unsigned int level = 0; level < bloomLevels_; ++level)
        BloomLevelSize(width_, height_, level, &levelWidth[level], &levelHeight[level]);
    DrawPass(context, bloom_[0].get(), levelWidth[0], levelHeight[0], basis, nullptr, 3, width_, height_);
    for(unsigned int level = 1; level < bloomLevels_; ++level)
        DrawPass(context, bloom_[level].get(), levelWidth[level], levelHeight[level], bloom_[level - 1].get(), nullptr,
            4, levelWidth[level - 1], levelHeight[level - 1]);
    blend_.enable = true;
    blend_.sourceColor = blend_.destinationColor = blend_.sourceAlpha = blend_.destinationAlpha = VK_BLEND_FACTOR_ONE;
    for(unsigned int level = bloomLevels_ - 1; level > 0; --level)
        DrawPass(context, bloom_[level - 1].get(), levelWidth[level - 1], levelHeight[level - 1], bloom_[level].get(),
            nullptr, 5, levelWidth[level], levelHeight[level]);
    blend_ = {};
}

bool VulkanFilterEffect::ReadScene(Vulkan::Device *device, Vulkan::Context *context, std::vector<unsigned char> &rgba,
    int &width, int &height)
{
    if(!device || !context || !scene_ || (sampleCount_ > 1 && !resolved_))
        return false;
    Vulkan::Image *source = scene_.get();
    if(sampleCount_ > 1)
    {
        context->ResolveImage(*scene_, *resolved_);
        source = resolved_.get();
    }
    std::vector<unsigned char> halves;
    if(!device->ReadImage(*source, 0, 0, halves))
        return false;
    width = static_cast<int>(source->Desc().width);
    height = static_cast<int>(source->Desc().height);
    rgba.resize(static_cast<std::size_t>(width) * height * 4);
    const auto *texels = reinterpret_cast<const std::uint16_t *>(halves.data());
    for(std::size_t texel = 0; texel < static_cast<std::size_t>(width) * height; ++texel)
    {
        const float color[4] = {HalfToFloat(texels[texel * 4]), HalfToFloat(texels[texel * 4 + 1]),
            HalfToFloat(texels[texel * 4 + 2]), HalfToFloat(texels[texel * 4 + 3])};
        PresentedSceneByteColor(color, true, hdr_, grading_, &rgba[texel * 4]);
    }
    return true;
}

bool VulkanFilterEffect::EnsureLayerTargets(Vulkan::Device &device)
{
    if(layers_[1] || layerAllocationAttempted_)
        return layers_[1] != nullptr;
    layerAllocationAttempted_ = true;
    for(auto &layer : layers_)
        layer = CreateColorTarget(device, width_, height_, "world layer");
    if(!layers_[0] || !layers_[1])
    {
        Log::getInstance()->output(LOG_ERROR, "Create world layer targets failed");
        for(auto &layer : layers_)
            layer.reset();
        return false;
    }
    return true;
}

bool VulkanFilterEffect::EnsureOverlayTargets(Vulkan::Device &device, int width, int height)
{
    if(overlays_[2] && overlayWidth_ == width && overlayHeight_ == height)
        return true;
    ReleaseOverlayTargets();
    for(auto &overlay : overlays_)
        overlay = CreateColorTarget(device, width, height, "overlay target");
    Vulkan::ImageDesc depthDesc;
    depthDesc.format = depth_->Desc().format;
    depthDesc.width = static_cast<std::uint32_t>(width);
    depthDesc.height = static_cast<std::uint32_t>(height);
    depthDesc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    overlayDepth_ = device.CreateImage(depthDesc, "overlay depth");
    if(!overlays_[0] || !overlays_[1] || !overlays_[2] || !overlayDepth_)
    {
        Log::getInstance()->output(LOG_ERROR, "Create overlay targets %dx%d failed", width, height);
        ReleaseOverlayTargets();
        return false;
    }
    overlayWidth_ = width;
    overlayHeight_ = height;
    return true;
}

void VulkanFilterEffect::ReleaseOverlayTargets()
{
    for(auto &overlay : overlays_)
        overlay.reset();
    overlayDepth_.reset();
    overlayWidth_ = overlayHeight_ = 0;
    overlayActive_ = false;
}

bool VulkanFilterEffect::CaptureWorldLayer(Vulkan::Context *context, int outputWidth, int outputHeight)
{
    if(!ready_ || !context || !scene_ || !EnsureLayerTargets(context->Owner()))
        return false;
    if(sampleCount_ > 1)
        context->ResolveImage(*scene_, *layers_[0]);
    else
        context->CopyImage(*scene_, 0, 0, *layers_[0], 0, 0);
    if((outputWidth <= width_ && outputHeight <= height_) ||
        !EnsureOverlayTargets(context->Owner(), outputWidth, outputHeight))
        return true;
    blend_ = {};
    DrawPass(*context, overlays_[0].get(), outputWidth, outputHeight, layers_[0].get(), nullptr, 0, width_, height_);
    context->UnbindTextures(kVulkanTextureBindingBase, 6);
    context->CopyImage(*overlays_[0], 0, 0, *overlays_[1], 0, 0);
    const Vulkan::RenderTarget color{overlays_[0].get()};
    const Vulkan::RenderTarget depth{overlayDepth_.get()};
    context->SetRenderTargets(&color, 1, &depth);
    context->SetViewport(0.0f, 0.0f, static_cast<float>(outputWidth), static_cast<float>(outputHeight));
    context->ClearDepth(1.0f);
    overlayActive_ = true;
    return true;
}

Vulkan::Image *VulkanFilterEffect::SeparateOverlays(Vulkan::Context *context)
{
    if(overlayActive_ && ready_ && context)
    {
        context->SetRenderTargets(nullptr, 0, nullptr);
        blend_ = {};
        DrawPass(*context, overlays_[2].get(), overlayWidth_, overlayHeight_, overlays_[0].get(), overlays_[1].get(), 12,
            overlayWidth_, overlayHeight_);
        context->UnbindTextures(kVulkanTextureBindingBase, 6);
        context->SetRenderTargets(nullptr, 0, nullptr);
        return overlays_[2].get();
    }
    if(!ready_ || !context || !layers_[1] || !ResolveScene(context))
        return nullptr;
    blend_ = {};
    DrawPass(*context, layers_[1].get(), width_, height_, SceneView(), layers_[0].get(), 12, width_, height_);
    context->UnbindTextures(kVulkanTextureBindingBase, 6);
    context->SetRenderTargets(nullptr, 0, nullptr);
    return layers_[1].get();
}

void VulkanFilterEffect::DrawPass(Vulkan::Context &context, Vulkan::Image *target, int width, int height,
    Vulkan::Image *primary, Vulkan::Image *secondary, int mode, int sourceWidth, int sourceHeight,
    Vulkan::Image *bloom, Vulkan::Image *adaptation)
{
    const Vulkan::RenderTarget color{target};
    context.SetRenderTargets(&color, 1, nullptr);
    context.SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));

    FilterShaderConstants constants = {};
    constants.controls[0] = settings_.motionAlpha;
    constants.controls[1] = settings_.brightContrastAlpha;
    constants.controls[2] = 1.0f / static_cast<float>(width_);
    constants.controls[3] = 1.0f / static_cast<float>(height_);
    constants.passMode = mode;
    constants.sourceTexel[0] = 1.0f / static_cast<float>(std::max(sourceWidth, 1));
    constants.sourceTexel[1] = 1.0f / static_cast<float>(std::max(sourceHeight, 1));
    constants.sourceTexel[2] = 1.0f / static_cast<float>(std::max(width, 1));
    constants.sourceTexel[3] = 1.0f / static_cast<float>(std::max(height, 1));
    std::copy(std::begin(adaptParameters_), std::end(adaptParameters_), constants.adaptParameters);
    constants.toneParameters[0] = hdr_.exposure;
    constants.toneParameters[1] = hdr_.neutralToe ? 1.0f : 0.0f;
    constants.toneParameters[2] = bloom && bloomLevels_ ? hdr_.bloomIntensity / static_cast<float>(bloomLevels_) : 0.0f;
    constants.toneParameters[3] = secondary ? 1.0f : 0.0f;
    constants.bloomParameters[0] = hdr_.bloomThreshold;
    constants.bloomParameters[1] = hdr_.bloomKnee;
    constants.bloomParameters[2] = kAdaptationHistogramMinLog;
    constants.bloomParameters[3] = kAdaptationHistogramMaxLog;
    if(hdr_.colorGrading && grading3d_ && grading_.Valid())
    {
        constants.gradeParameters[0] = grading_.strength;
        constants.gradeParameters[1] = static_cast<float>(grading_.size);
    }
    constants.gradeParameters[2] = mode == 6 ? sharpening_ : 0.0f;
    Vulkan::Image *overlays = mode == 6 ? overlayView_ : nullptr;
    constants.gradeParameters[3] = overlays ? 1.0f : 0.0f;
    PopulateOutputParameters(hdr_, mode, bloom != nullptr, bloomLevels_, constants.outputParameters);
    PopulateMesopicParameters(hdr_, mode, constants.mesopicParameters);
    PopulateLensParameters(hdr_, mode, constants.lensParameters);

    context.SetProgram(&program_);
    context.SetRaster(Vulkan::RasterState{});
    context.SetBlendAll(blend_);
    context.SetUniform(0, &constants, sizeof(constants));
    Vulkan::Image *views[6] = {primary, secondary, bloom, adaptation, grading3d_.get(), overlays};
    for(std::uint32_t index = 0; index < 6; ++index)
        context.SetTexture(kVulkanTextureBindingBase + index, views[index], sampler_);
    context.Draw(3);
}

void VulkanFilterEffect::SetColorGrading(Vulkan::Device *device, const ColorGradingTable &table)
{
    grading3d_.reset();
    grading_ = table;
    if(!device || !grading_.Valid())
        return;
    Vulkan::ImageDesc desc;
    desc.width = desc.height = desc.depth = static_cast<std::uint32_t>(grading_.size);
    desc.volume = true;
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    grading3d_ = device->CreateImage(desc, "colour grading");
    if(!grading3d_)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan colour grading table creation failed; grading disabled");
        grading_ = {};
        return;
    }
    Vulkan::Context &context = device->Immediate();
    context.UploadImage(*grading3d_, 0, 0, grading_.rgba.data(), grading_.rgba.size());
    context.TransitionForSampling(*grading3d_);
}

void VulkanFilterEffect::SetSettings(const FilterEffectSettings &settings)
{
    ApplyFilterSettings(settings, settings_, historyValid_);
}

void VulkanFilterEffect::SetBrightContrastAlpha(unsigned int alpha)
{
    settings_.brightContrastAlpha = static_cast<float>(std::min(alpha, 255u)) / 255.0f;
}

VulkanFilterEffect::ImagePointer VulkanFilterEffect::CreateColorTarget(Vulkan::Device &device, int width, int height,
    const char *name)
{
    Vulkan::ImageDesc desc;
    desc.format = kSceneFormat;
    desc.width = static_cast<std::uint32_t>(std::max(width, 1));
    desc.height = static_cast<std::uint32_t>(std::max(height, 1));
    desc.usage = kTargetUsage;
    return device.CreateImage(desc, name);
}

bool VulkanFilterEffect::ResizeSceneTarget(Vulkan::Device &device, int width, int height)
{
    const unsigned int cap = std::min(multisampleLimit_, sampleCap_);
    if(scene_ && width_ == width && height_ == height && allocatedCap_ == cap)
        return true;
    ReleaseSceneTarget();
    width_ = width;
    height_ = height;
    allocatedCap_ = cap;
    quarterWidth_ = std::max(1, width / 4);
    quarterHeight_ = std::max(1, height / 4);

    // The scene (all 3D geometry) is rasterized into this offscreen target, so
    // this is where MSAA antialiases edges; the largest count both formats
    // support up to the cap. The swap chain, shadow targets and UI stay single-sampled.
    const VkFormat depthFormat = device.FormatSupports(VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_FORMAT_D24_UNORM_S8_UINT : VK_FORMAT_D32_SFLOAT_S8_UINT;
    const VkSampleCountFlagBits maximum = device.MaxSamples(kSceneFormat, depthFormat);
    sampleCount_ = 1;
    for(unsigned int samples = std::min(cap, 8u); samples >= 2; samples >>= 1)
        if(samples <= static_cast<unsigned int>(maximum))
        {
            sampleCount_ = samples;
            break;
        }

    Vulkan::ImageDesc sceneDesc;
    sceneDesc.format = kSceneFormat;
    sceneDesc.width = static_cast<std::uint32_t>(width);
    sceneDesc.height = static_cast<std::uint32_t>(height);
    sceneDesc.samples = static_cast<VkSampleCountFlagBits>(sampleCount_);
    // Multisampled images are resolved before they are sampled.
    sceneDesc.usage = sampleCount_ > 1 ? (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
        VK_IMAGE_USAGE_TRANSFER_DST_BIT) : kTargetUsage;
    scene_ = device.CreateImage(sceneDesc, "scene");
    if(scene_ && sampleCount_ > 1)
        resolved_ = CreateColorTarget(device, width, height, "scene resolve");
    Vulkan::ImageDesc depthDesc;
    depthDesc.format = depthFormat;
    depthDesc.width = sceneDesc.width;
    depthDesc.height = sceneDesc.height;
    depthDesc.samples = sceneDesc.samples;
    depthDesc.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if(scene_ && (sampleCount_ == 1 || resolved_))
        depth_ = device.CreateImage(depthDesc, "scene depth");
    if(!depth_)
    {
        Log::getInstance()->output(LOG_ERROR, "Vulkan scene targets %dx%d (%u samples) failed", width, height,
            sampleCount_);
        ReleaseSceneTarget();
        return false;
    }
    Log::getInstance()->output(LOG_DEBUG, "Vulkan scene multisampling: samples=%u size=%dx%d", sampleCount_, width_,
        height_);
    return true;
}

void VulkanFilterEffect::EnsureEffectTargets(Vulkan::Device &device, int width, int height)
{
    if(history_[1] && (historyWidth_ != width || historyHeight_ != height))
    {
        for(auto &history : history_)
            history.reset();
        historyAllocationAttempted_ = historyValid_ = false;
    }
    if(settings_.motionBlur && !historyAllocationAttempted_)
    {
        historyAllocationAttempted_ = true;
        historyWidth_ = width;
        historyHeight_ = height;
        for(auto &history : history_)
            history = CreateColorTarget(device, width, height, "filter history");
        if(!history_[0] || !history_[1])
        {
            Log::getInstance()->output(LOG_ERROR, "Create filter history targets failed; motion accumulation unavailable");
            for(auto &history : history_)
                history.reset();
        }
    }
    if(settings_.brightContrast && !quarterAllocationAttempted_)
    {
        quarterAllocationAttempted_ = true;
        quarter_ = CreateColorTarget(device, quarterWidth_, quarterHeight_, "filter quarter");
        if(!quarter_)
            Log::getInstance()->output(LOG_ERROR, "Create filter quarter-size target failed; glow unavailable");
    }
    if(hdr_.bloomIntensity > 0.0f && !bloomAllocationAttempted_)
    {
        bloomAllocationAttempted_ = true;
        const unsigned int levels = BloomLevelCount(width_, height_);
        for(unsigned int level = 0; level < levels; ++level)
        {
            int levelWidth = 0, levelHeight = 0;
            BloomLevelSize(width_, height_, level, &levelWidth, &levelHeight);
            bloom_[level] = CreateColorTarget(device, levelWidth, levelHeight, "bloom");
            if(!bloom_[level])
            {
                Log::getInstance()->output(LOG_ERROR, "Create bloom level %u failed; bloom unavailable", level);
                ReleaseBloom();
                break;
            }
            bloomLevels_ = level + 1;
        }
    }
    if(hdr_.eyeAdaptation && !adaptationAllocationAttempted_)
    {
        adaptationAllocationAttempted_ = true;
        bool created = true;
        for(unsigned int level = 0; level < kAdaptationLevels && created; ++level)
            created = (adaptationLevels_[level] = CreateColorTarget(device, kAdaptationLevelChain[level].width,
                kAdaptationLevelChain[level].height, "adaptation level")) != nullptr;
        for(int index = 0; index < 2 && created; ++index)
            created = (adaptation_[index] = CreateColorTarget(device, 1, 1, "adaptation")) != nullptr;
        if(!created)
        {
            Log::getInstance()->output(LOG_ERROR, "Create eye adaptation targets failed; adaptation unavailable");
            ReleaseAdaptation();
            adaptationAllocationAttempted_ = true;
        }
    }
}

void VulkanFilterEffect::ReleaseBloom()
{
    for(auto &level : bloom_)
        level.reset();
    bloomLevels_ = 0;
}

void VulkanFilterEffect::ReleaseSceneTarget()
{
    historyAllocationAttempted_ = quarterAllocationAttempted_ = bloomAllocationAttempted_ = false;
    layerAllocationAttempted_ = false;
    for(auto &layer : layers_)
        layer.reset();
    ReleaseOverlayTargets();
    ReleaseBloom();
    ReleaseAdaptation();
    quarter_.reset();
    for(auto &history : history_)
        history.reset();
    depth_.reset();
    resolved_.reset();
    scene_.reset();
    width_ = height_ = 0;
    quarterWidth_ = quarterHeight_ = 0;
    sampleCount_ = 1;
    historyRead_ = 0;
    historyValid_ = false;
}
} // namespace Priston::Render
