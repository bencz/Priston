#include "render/backends/vulkan/VulkanUiRenderer.h"

#include "render/CompiledShaders.h"
#include "render/shared/PrimitiveGeometry.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace Priston::Render
{
namespace
{
constexpr std::size_t kMaxBatchVertices = 2048 * 6;

static_assert(offsetof(UiSpriteVertex, position) == 0 && offsetof(UiSpriteVertex, uv) == 12 &&
        offsetof(UiSpriteVertex, color) == 20 && offsetof(UiSpriteVertex, specular) == 24 &&
        offsetof(UiSpriteVertex, fogColor) == 28 && offsetof(UiSpriteVertex, fogAmount) == 32 &&
        offsetof(UiSpriteVertex, rhw) == 36,
    "UiSpriteVertex no longer matches the Vulkan vertex layout");

// Locations of ui.vert.
Vulkan::VertexLayout UiLayout()
{
    Vulkan::VertexLayout layout;
    layout.bindings.push_back({0, sizeof(UiSpriteVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, position))},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, uv))},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, color))},
        {3, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, specular))},
        {4, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, fogColor))},
        {5, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, fogAmount))},
        {6, 0, VK_FORMAT_R32_SFLOAT, static_cast<std::uint32_t>(offsetof(UiSpriteVertex, rhw))}};
    return layout;
}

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

Vulkan::BlendState Blend(UiBlendMode mode)
{
    static constexpr VkBlendFactor kSources[7] = {VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_ALPHA,
        VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_SRC_COLOR,
        VK_BLEND_FACTOR_ZERO};
    static constexpr VkBlendFactor kDestinations[7] = {VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR, VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR};
    const int index = static_cast<int>(mode);
    Vulkan::BlendState blend;
    blend.enable = mode != UiBlendMode::Opaque;
    blend.sourceColor = kSources[index];
    blend.destinationColor = kDestinations[index];
    blend.sourceAlpha = AlphaFactor(kSources[index]);
    blend.destinationAlpha = AlphaFactor(kDestinations[index]);
    return blend;
}
} // namespace

VulkanUiRenderer::~VulkanUiRenderer()
{
    Shutdown();
}

bool VulkanUiRenderer::Initialize(Vulkan::Device *device)
{
    if(!device || !device->Ready())
        return false;
    Shutdown();
    if(!program_.Create(*device, CompiledShaders::UiVertex, &CompiledShaders::UiFragment, UiLayout()))
        return false;
    // Filtering and U/V address modes are independent. Projected smRender
    // geometry defaults to WRAP, while retained HUD sprites use CLAMP.
    for(int filter = 0; filter < 2; ++filter)
        for(int addressU = 0; addressU < 3; ++addressU)
            for(int addressV = 0; addressV < 3; ++addressV)
            {
                Vulkan::SamplerDesc desc;
                desc.filter = filter == 0 ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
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
    vertices_.reserve(kMaxBatchVertices);
    return true;
}

void VulkanUiRenderer::Shutdown()
{
    program_.Destroy();
    std::memset(samplers_, 0, sizeof(samplers_));
    device_ = nullptr;
    activeContext_ = nullptr;
    batchImage_ = nullptr;
    vertices_.clear();
}

void VulkanUiRenderer::Begin(Vulkan::Context *context, int width, int height, bool linearOutput)
{
    if(!context || !device_ || width <= 0 || height <= 0)
        return;
    activeContext_ = context;
    width_ = width;
    height_ = height;
    linearOutput_ = linearOutput;
    vertices_.clear();
    batchImage_ = nullptr;
    blendMode_ = UiBlendMode::Alpha;
    depthMode_ = UiDepthMode::Off;
    alphaRef_ = 0.0f;
    samplingMode_ = UiSamplingMode::Point;
    addressU_ = UiAddressMode::Clamp;
    addressV_ = UiAddressMode::Clamp;
}

void VulkanUiRenderer::SetDepthMode(UiDepthMode mode)
{
    if(!activeContext_ || mode == depthMode_)
        return;
    Flush();
    depthMode_ = mode;
}

void VulkanUiRenderer::SetAlphaRef(float alphaRef)
{
    if(!activeContext_)
        return;
    alphaRef = std::max(0.0f, std::min(1.0f, alphaRef));
    if(alphaRef == alphaRef_)
        return;
    Flush();
    alphaRef_ = alphaRef;
}

void VulkanUiRenderer::SetSamplingMode(UiSamplingMode mode)
{
    if(!activeContext_ || mode == samplingMode_)
        return;
    Flush();
    samplingMode_ = mode;
}

void VulkanUiRenderer::SetAddressMode(UiAddressMode addressU, UiAddressMode addressV)
{
    if(!activeContext_ || (addressU == addressU_ && addressV == addressV_))
        return;
    Flush();
    addressU_ = addressU;
    addressV_ = addressV;
}

void VulkanUiRenderer::SetBlendMode(UiBlendMode mode)
{
    if(!activeContext_ || mode == blendMode_)
        return;
    Flush();
    blendMode_ = mode;
}

void VulkanUiRenderer::Flush()
{
    if(vertices_.empty() || !activeContext_)
        return;
    Vulkan::Context &context = *activeContext_;
    const std::size_t bytes = vertices_.size() * sizeof(UiSpriteVertex);
    const Vulkan::UploadRange range = device_->AllocateUpload(bytes, sizeof(UiSpriteVertex) * 4);
    if(!range.data)
    {
        vertices_.clear();
        return;
    }
    std::memcpy(range.data, vertices_.data(), bytes);
    statistics_.Upload(vertices_.size(), sizeof(UiSpriteVertex));

    // Pixel->NDC ortho (row-major; matches PACK_MATRIX_ROW_MAJOR): top-left origin.
    UiShaderConstants constants = {};
    constants.ortho[0] = 2.0f / static_cast<float>(width_);
    constants.ortho[5] = -2.0f / static_cast<float>(height_);
    constants.ortho[10] = 1.0f;
    constants.ortho[12] = -1.0f;
    constants.ortho[13] = 1.0f;
    constants.ortho[15] = 1.0f;
    constants.useTexture = batchImage_ ? 1.0f : 0.0f;
    constants.alphaRef = alphaRef_;
    constants.outputLinear = linearOutput_ ? 1.0f : 0.0f;

    Vulkan::RasterState raster;
    raster.depthTest = depthMode_ != UiDepthMode::Off;
    raster.depthWrite = depthMode_ == UiDepthMode::ReadWrite;
    raster.depthCompare = VK_COMPARE_OP_LESS_OR_EQUAL;
    raster.scissor = true;
    context.SetViewport(0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    context.SetProgram(&program_);
    context.SetBlendAll(Blend(blendMode_));
    context.SetRaster(raster);
    context.SetUniform(0, &constants, sizeof(constants));
    context.SetTexture(kVulkanTextureBindingBase + 0, batchImage_,
        samplers_[static_cast<int>(samplingMode_)][static_cast<int>(addressU_)][static_cast<int>(addressV_)]);
    context.SetVertexBuffer(0, range.buffer, range.offset);
    context.Draw(static_cast<std::uint32_t>(vertices_.size()));
    statistics_.Draw(vertices_.size());
    vertices_.clear();
}

void VulkanUiRenderer::Batch(Vulkan::Image *image)
{
    if(!vertices_.empty() && image != batchImage_)
        Flush();
    if(vertices_.empty())
        batchImage_ = image;
}

void VulkanUiRenderer::DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba,
    const UiTexture *texture, float additive)
{
    if(!activeContext_)
        return;
    Vulkan::Image *image = texture && texture->image ? texture->image.get() : nullptr;
    Batch(image);
    if(vertices_.size() + 6 > kMaxBatchVertices)
    {
        Flush();
        batchImage_ = image;
    }
    AppendUiQuad(vertices_, dst, u0, v0, u1, v1, rgba, additive);
}

void VulkanUiRenderer::DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture)
{
    if(!activeContext_ || !vertices || count == 0 || count % 3 != 0)
        return;
    Vulkan::Image *image = texture && texture->image ? texture->image.get() : nullptr;
    Batch(image);
    for(size_t offset = 0; offset < count;)
    {
        if(vertices_.size() >= kMaxBatchVertices)
        {
            Flush();
            batchImage_ = image;
        }
        const size_t chunk = std::min(kMaxBatchVertices - vertices_.size(), count - offset);
        vertices_.insert(vertices_.end(), vertices + offset, vertices + offset + chunk);
        offset += chunk;
    }
}

void VulkanUiRenderer::End(Vulkan::Context *context)
{
    if(context)
        activeContext_ = context;
    Flush();
    activeContext_ = nullptr;
}
} // namespace Priston::Render
