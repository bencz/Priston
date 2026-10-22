#pragma once
#include "render/shared/VisibilityQueries.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "render/backends/vulkan/VulkanUiTextureCache.h"
#include "render/scene/DepthVisibility.h"
#include "render/scene/ProjectedPrimitive.h"
#include "render/shared/ProjectedMaterial.h"
#include "render/shared/StreamDrawStatistics.h"

namespace Priston::Render
{
class VulkanProjectedPrimitiveRenderer
{
  public:
    VulkanProjectedPrimitiveRenderer() = default;
    ~VulkanProjectedPrimitiveRenderer();

    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    void ResetStatistics() { statistics_ = {}; }
    const StreamDrawStatistics &Statistics() const { return statistics_; }
    void BeginFrame(std::uint64_t frameIndex);
    std::uint32_t IssuedVisibilityQueries() const { return issuedVisibilityQueries_; }
    DepthVisibilityRequest PrepareDepthVisibility(Vulkan::Context *context, std::uint64_t key);
    void IssueDepthVisibility(Vulkan::Context *context, const DepthVisibilityProbe &probe);
    // Until EndPass the material textures stay bound between draws.
    void BeginPass() noexcept { inPass_ = true; }
    // True while the scene target stores linear light (HDR composition).
    void SetSceneLinear(bool linear) { sceneLinear_ = linear; }
    void EndPass(Vulkan::Context *context);
    void Draw(Vulkan::Context *context, const ProjectedPrimitiveVertex *vertices, std::size_t count,
        const UiTexture *const *textures, const ProjectedPrimitiveState &state, UiBlendMode blendMode,
        UiDepthMode depthMode, float alphaRef, int width, int height, bool colorWriteEnabled = true);

  private:
    // Occlusion queries live in fixed pools; a handle is pool * kPoolQueries + index + 1.
    static constexpr std::uint32_t kPoolQueries = 256;
    std::uint32_t AcquireQuery();
    void ReleaseQuery(std::uint32_t &handle);

    StreamDrawStatistics statistics_{};
    bool sceneLinear_ = false;
    bool inPass_ = false;
    Vulkan::Device *device_ = nullptr;
    Vulkan::Program program_;
    VkSampler samplers_[2][3][3]{};
    struct VisibilityQuery : VisibilityQueryState
    {
        std::uint32_t object = 0;
    };
    std::unordered_map<std::uint64_t, VisibilityQuery> visibilityQueries_;
    std::vector<VkQueryPool> queryPools_;
    std::vector<std::uint32_t> freeQueries_;
    std::uint64_t frameIndex_ = 0;
    std::uint32_t issuedVisibilityQueries_ = 0;
};
} // namespace Priston::Render
