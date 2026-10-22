#pragma once

#include <array>
#include <unordered_map>
#include <vector>

#include "render/backends/vulkan/VulkanEnvironmentProbe.h"
#include "render/backends/vulkan/VulkanMesh.h"
#include "render/backends/vulkan/VulkanRayScene.h"
#include "render/backends/vulkan/VulkanSkinnedGeometry.h"
#include "render/scene/ClipVolume.h"
#include "render/scene/ShadowBatchState.h"
#include "render/scene/WorldBatchState.h"
#include "render/shared/LightClusters.h"
#include "render/shared/SkinningPaletteCache.h"

namespace Priston::Render
{
using VulkanBatchTextureSet = BatchTextureSet<Vulkan::Image *>;

class VulkanStageRenderer
{
  public:
    VulkanStageRenderer() = default;
    ~VulkanStageRenderer();

    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    // Start after retiring the previous frame's submissions, before replay.
    void BeginFrame() noexcept;

    void Draw(Vulkan::Context *context, const VulkanMesh &mesh, const StageShaderConstants &constants,
        const FramePointLights &frameLights, const std::vector<WorldBatchState> &batches, bool depthWriteEnabled,
        const std::vector<VulkanBatchTextureSet> *batchTextures = nullptr);

    // Native GPU deformation blends up to four palette entries per vertex.
    // Palette bytes are the transpose of the native column-vector matrices
    // under row-major compilation; normalMatrices stores inverse-transpose rows.
    void DrawSkinned(Vulkan::Context *context, VkBuffer vertexBuffer, VkBuffer indexBuffer,
        const std::vector<WorldBatchState> &batches, const float *palette, const ActorNormalMatrix *normalMatrices,
        int boneCount, const StageShaderConstants &constants, const FramePointLights &frameLights,
        const float worldAnchor[3], bool depthWriteEnabled,
        const std::vector<VulkanBatchTextureSet> *batchTextures = nullptr, std::uint64_t poseRevision = 0);

    void SetShadowTextures(Vulkan::Image *const *views);
    void DrawSkinnedShadow(Vulkan::Context *context, const VulkanSkinnedGeometry &geometry,
        const std::vector<ShadowBatchState> &batches, const float *palette, int boneCount,
        const StageShaderConstants &constants, const std::vector<VulkanBatchTextureSet> *textures = nullptr,
        std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup> *groups = nullptr,
        const ShadowCascadeReplay *cascadeReplay = nullptr, const float *previousPalette = nullptr)
    {
        rayVertexCount_ = static_cast<std::uint32_t>(geometry.vertexStorage.size / sizeof(SkinnedVertex));
        DrawSkinnedShadow(context, geometry.vertexBuffer, geometry.indexBuffer, batches, palette, boneCount, constants,
            textures, poseRevision, groups, cascadeReplay, previousPalette);
        rayVertexCount_ = 0;
    }
    void DrawSkinned(Vulkan::Context *context, const VulkanSkinnedGeometry &geometry,
        const std::vector<WorldBatchState> &batches, const float *palette, const ActorNormalMatrix *lighting,
        int boneCount, const StageShaderConstants &constants, const FramePointLights &lights, const float anchor[3],
        bool depthWrite, const std::vector<VulkanBatchTextureSet> *textures = nullptr, std::uint64_t poseRevision = 0)
    {
        DrawSkinned(context, geometry.vertexBuffer, geometry.indexBuffer, batches, palette, lighting, boneCount,
            constants, lights, anchor, depthWrite, textures, poseRevision);
    }
    // Composed lamp shadow faces (binding 11) and their static stage depth (21).
    void SetPointShadowTextures(Vulkan::Image *composed, Vulkan::Image *staticStage)
    {
        pointShadowView_ = composed;
        pointShadowStaticView_ = staticStage;
    }
    // Screen-space occlusion of the frame's camera depth (binding 16, read without a sampler).
    void SetSceneOcclusionTexture(Vulkan::Image *view) { occlusionView_ = view; }
    // Screen-space reflections: the previous resolved scene (17) and this
    // frame's camera depth (18), both read without samplers.
    void SetScreenReflectionTextures(Vulkan::Image *previousScene, Vulkan::Image *depth)
    {
        reflectionViews_[0] = previousScene;
        reflectionViews_[1] = depth;
    }
    // The local reflection probe's specular cube (15).
    void SetLocalProbe(const VulkanEnvironmentProbe *probe) { localProbeView_ = probe ? probe->Specular() : nullptr; }
    // Environment specular, irradiance and BRDF (12..14).
    void SetEnvironmentProbe(const VulkanEnvironmentProbe *probe)
    {
        environmentViews_[0] = probe ? probe->Specular() : nullptr;
        environmentViews_[1] = probe ? probe->Irradiance() : nullptr;
        environmentViews_[2] = probe ? probe->Brdf() : nullptr;
        environmentSampler_ = probe ? probe->Sampler() : VK_NULL_HANDLE;
    }
    // Culls as if front faces were clockwise, for targets rendered upside down.
    // Until EndShadowPass only shadow-map target/viewport calls may use the context.
    // motion selects the camera depth programs, which also write each
    // surface's screen motion (render target 0); see MotionVertex.
    // cameraView culls each range as the color pass does, without the caster
    // depth bias, for the frame camera's depth.
    void BeginShadowPass(bool motion = false, bool cameraView = false) noexcept
    {
        inShadowPass_ = true;
        motionPass_ = motion;
        cameraViewPass_ = cameraView;
    }
    // The ray-traced scene: shadow passes begun while it captures write the
    // casters into it; once built, world draws trace their sun shadows in it.
    void SetRayScene(VulkanRayScene *scene) { rayScene_ = scene && stageRay_.Valid() ? scene : nullptr; }
    // Static lamp shadow faces: small pieces within reach of the lamp (its
    // fixture) cast nothing; null ends the lamp's casters.
    void SetCasterLight(const float *light) noexcept
    {
        casterLightActive_ = light != nullptr;
        for(unsigned int i = 0; i < 4; ++i)
            casterLight_[i] = light ? light[i] : 0.0f;
    }
    void BeginRayCapture() noexcept
    {
        BeginShadowPass();
        rayCapture_ = rayScene_ && rayScene_->Capturing();
    }
    void EndShadowPass(Vulkan::Context *context);
    void DrawShadow(Vulkan::Context *context, const VulkanMesh &mesh, const StageShaderConstants &constants,
        const std::vector<ShadowBatchState> &shadowBatches,
        const std::vector<VulkanBatchTextureSet> *batchTextures = nullptr,
        const std::vector<ShadowBatchGroup> *groups = nullptr, ShadowBatchFilter filter = ShadowBatchFilter::All,
        const ShadowCascadeReplay *cascadeReplay = nullptr);
    void DrawSkinnedShadow(Vulkan::Context *context, VkBuffer vertexBuffer, VkBuffer indexBuffer,
        const std::vector<ShadowBatchState> &shadowBatches, const float *palette, int boneCount,
        const StageShaderConstants &constants, const std::vector<VulkanBatchTextureSet> *batchTextures = nullptr,
        std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup> *groups = nullptr,
        const ShadowCascadeReplay *cascadeReplay = nullptr, const float *previousPalette = nullptr);

    const DrawStatistics &Statistics() const { return statistics_; }
    // Depth draws since the given shadow counters belong to the camera depth pass.
    void AttributeDepthPrepass(std::uint64_t firstShadowDraw, std::uint64_t firstShadowTriangle)
    {
        statistics_.depthPrepassDraws += statistics_.shadowDraws - firstShadowDraw;
        statistics_.depthPrepassTriangles += statistics_.shadowTriangles - firstShadowTriangle;
        statistics_.shadowDraws = firstShadowDraw;
        statistics_.shadowTriangles = firstShadowTriangle;
    }
    void ResetStatistics() { statistics_ = DrawStatistics(); }
    // Shadow draws since the given counters were not shadow-map draws.
    void ExcludeShadowStatistics(std::uint64_t firstShadowDraw, std::uint64_t firstShadowTriangle)
    {
        statistics_.shadowDraws = firstShadowDraw;
        statistics_.shadowTriangles = firstShadowTriangle;
    }
    void RecordShadowCascadeUpdate() { ++statistics_.shadowCascadesUpdated; }

  private:
    struct UniformRange
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        std::uint64_t epoch = 0;
    };
    // One light cluster list; a rewrite renames to a copy no submission reads.
    struct ClusterCopy
    {
        Vulkan::Buffer buffer;
        VkBufferView words = VK_NULL_HANDLE, texels = VK_NULL_HANDLE;
        std::uint64_t retireSerial = 0;
    };
    struct ClusterSlot
    {
        std::vector<ClusterCopy> copies;
        int current = -1;
        std::uint64_t generation = 0;
    };

    // Stage samplers 0-7: the shared anisotropic sampler for classic materials,
    // the authored sampling of each native texture otherwise.
    bool ResolveMaterialSamplers(const MaterialDescriptor &material, VkSampler (&samplers)[kMaxMaterialTextureStages]);
    // Shadow maps, point shadows, probes, screen-space inputs (8-18).
    void BindFixedTextures(Vulkan::Context &context);
    void BindMaterialTextures(Vulkan::Context &context, Vulkan::Image *const *views, const VkSampler *samplers);
    bool UpdateStageConstants(Vulkan::Context &context, const StageShaderConstants &data);
    bool PrepareSkinningPalette(Vulkan::Context &context, const float *palette, int boneCount,
        std::uint64_t poseRevision);
    // Binds the view's clustered light list (19, 20) and records it in constants;
    // false in vertex-lamp mode, which keeps per-batch light selection.
    bool BindLightClusters(Vulkan::Context &context, const FramePointLights &lights, StageShaderConstants &constants);
    void DestroyClusters();
    Vulkan::RasterState ColorRaster(CullMode cull, bool depthWrite) const;
    void PrepareShadowPipeline(Vulkan::Context &context, bool skinned, VkBuffer vertexBuffer, VkBuffer indexBuffer);
    // Capture mode: posed vertices of the caster range into the ray scene,
    // with its base image for reflections.
    bool CaptureRayRange(Vulkan::Context &context, unsigned int first, unsigned int count,
        const StageShaderConstants &state, Vulkan::Image *alpha, Vulkan::Image *base);
    bool RayTraced() const { return rayScene_ && rayScene_->Built(); }
    bool DrawShadowRange(Vulkan::Context &context, unsigned int first, unsigned int count,
        const StageShaderConstants &state, Vulkan::Image *alpha, CullMode cull, Vulkan::Image *base = nullptr);
    void ReleaseShadowAlpha(Vulkan::Context &context);
    bool VisibleBatch(const MeshBatch &batch, const ClipVolume &clipVolume)
    {
        ++statistics_.testedBatches;
        if(!clipVolume.Intersects(batch))
        {
            ++statistics_.rejectedBatches;
            return false;
        }
        return true;
    }
    template <class Batches, class Bind>
    void DrawBatches(Vulkan::Context &context, const Batches &batches, const StageShaderConstants &viewConstants,
        const FramePointLights &frameLights, bool clustered, const float *worldAnchor, bool depthWriteEnabled,
        const std::vector<VulkanBatchTextureSet> *batchTextures, bool skinned, Bind &&bind);

    DrawStatistics statistics_;
    Vulkan::Device *device_ = nullptr;
    Vulkan::Program stage_, skinned_;
    Vulkan::Program shadowDepth_, shadowAlpha_, skinnedShadowDepth_, skinnedShadowAlpha_;
    Vulkan::Program motion_, motionSkinned_;
    // Ray-query variants (devices with ray queries only).
    Vulkan::Program stageRay_, skinnedRay_, rayPose_, rayPoseSkinned_;
    Vulkan::Program fixtureDepth_, fixtureAlpha_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    // Legacy cutout casters test mip-filtered alpha without anisotropic taps.
    VkSampler shadowAlphaSampler_ = VK_NULL_HANDLE;
    VkSampler shadowSampler_ = VK_NULL_HANDLE;
    std::unordered_map<unsigned, VkSampler> assetSamplers_;
    StageShaderConstants lastConstants_{};
    UniformRange lastConstantsRange_;
    SkinningPaletteCache paletteCache_;
    std::array<UniformRange, SkinningPaletteCache::Capacity> framePalettes_{};
    LightClusterCache lightClusters_;
    std::array<ClusterSlot, LightClusterCache::kSlots> clusterSlots_;

    Vulkan::Image *environmentViews_[3] = {};
    VkSampler environmentSampler_ = VK_NULL_HANDLE;
    Vulkan::Image *localProbeView_ = nullptr;
    Vulkan::Image *shadowViews_[kDirectionalShadowCascadeCount] = {};
    Vulkan::Image *pointShadowView_ = nullptr, *pointShadowStaticView_ = nullptr;
    Vulkan::Image *occlusionView_ = nullptr;
    Vulkan::Image *reflectionViews_[2] = {};

    VulkanRayScene *rayScene_ = nullptr;
    float casterLight_[4] = {};
    bool casterLightActive_ = false;
    // The shadow draw's mesh has fixture spheres bound at stream 1.
    bool fixtureBound_ = false;
    bool rayCapture_ = false;
    // The capture draw's reserved pose vertices and index buffer.
    std::uint32_t rayBase_ = ~0u, rayVertexCount_ = 0;
    VkBuffer rayIndexBuffer_ = VK_NULL_HANDLE;
    bool inShadowPass_ = false;
    bool motionPass_ = false;
    bool cameraViewPass_ = false;
    bool shadowSkinned_ = false;
    VkSampler shadowMaterialSampler_ = VK_NULL_HANDLE;
};
} // namespace Priston::Render
