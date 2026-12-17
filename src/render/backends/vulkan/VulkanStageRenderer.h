#pragma once

#include <array>
#include <mutex>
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

namespace Priston::Render
{
using VulkanBatchTextureSet = BatchTextureSet<Vulkan::Image *>;

// Draws stage and actor meshes. Contexts recording in parallel
// (Vulkan::Device::BeginParallel) may draw at once: pass state and statistics
// are kept per context slot, and the uploads they share are guarded.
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

    // Native GPU deformation blends up to four palette entries per vertex. The palette holds kSkinningPaletteFloats
    // a bone (the rows of its affine matrix); the shaders derive the normals' transform from it.
    void DrawSkinned(Vulkan::Context *context, VkBuffer vertexBuffer, VkBuffer indexBuffer,
        const std::vector<WorldBatchState> &batches, const float *palette, int boneCount, const StageShaderConstants &constants, const FramePointLights &frameLights,
        const float worldAnchor[3], bool depthWriteEnabled,
        const std::vector<VulkanBatchTextureSet> *batchTextures = nullptr, std::uint64_t poseRevision = 0);

    // A pose of the frame: its revision (nonzero, its palette bytes are immutable) and its palette.
    struct PaletteSource
    {
        std::uint64_t revision = 0;
        const float *palette = nullptr;
        int boneCount = 0;
    };
    // Uploads the frame's palettes once, in one allocation, before contexts record in parallel: every pass of every
    // context binds the pose's range from it without a lock (the table is read-only until the next call in another
    // upload epoch). Poses drawn later upload through their context.
    void UploadFramePalettes(Vulkan::Context &context, const std::vector<PaletteSource> &sources);

    void SetShadowTextures(Vulkan::Image *const *views);
    void DrawSkinnedShadow(Vulkan::Context *context, const VulkanSkinnedGeometry &geometry,
        const std::vector<ShadowBatchState> &batches, const float *palette, int boneCount,
        const StageShaderConstants &constants, const std::vector<VulkanBatchTextureSet> *textures = nullptr,
        std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup> *groups = nullptr,
        const ShadowCascadeReplay *cascadeReplay = nullptr, const float *previousPalette = nullptr,
        std::uint64_t previousPoseRevision = 0)
    {
        if(!context)
            return;
        Recording &recording = RecordingOf(*context);
        recording.rayVertexCount = static_cast<std::uint32_t>(geometry.vertexStorage.size / sizeof(SkinnedVertex));
        DrawSkinnedShadow(context, geometry.vertexBuffer, geometry.indexBuffer, batches, palette, boneCount, constants,
            textures, poseRevision, groups, cascadeReplay, previousPalette, previousPoseRevision);
        recording.rayVertexCount = 0;
    }
    void DrawSkinned(Vulkan::Context *context, const VulkanSkinnedGeometry &geometry,
        const std::vector<WorldBatchState> &batches, const float *palette, int boneCount,
        const StageShaderConstants &constants, const FramePointLights &lights, const float anchor[3],
        bool depthWrite, const std::vector<VulkanBatchTextureSet> *textures = nullptr, std::uint64_t poseRevision = 0)
    {
        DrawSkinned(context, geometry.vertexBuffer, geometry.indexBuffer, batches, palette, boneCount,
            constants, lights, anchor, depthWrite, textures, poseRevision);
    }
    // Lamp shadow faces (binding 11).
    void SetPointShadowTexture(Vulkan::Image *faces)
    {
        pointShadowView_ = faces;
    }
    // Screen-space occlusion of the frame's camera depth (binding 16) and its
    // indirect light (22), read without samplers.
    void SetSceneOcclusionTextures(Vulkan::Image *occlusion, Vulkan::Image *indirect)
    {
        occlusionView_ = occlusion;
        indirectView_ = indirect;
    }
    // Screen-space reflections: the previous resolved scene (17) and this
    // frame's camera depth (18), both read without samplers.
    void SetScreenReflectionTextures(Vulkan::Image *previousScene, Vulkan::Image *depth)
    {
        reflectionViews_[0] = previousScene;
        reflectionViews_[1] = depth;
    }
    // The physical sky: its clouds (23), their noise volume (24, the moon's
    // maria), the sky view behind them (25) and the clouds' shadow map (26).
    void SetSkyTextures(Vulkan::Image *skyView, Vulkan::Image *clouds, VkSampler skySampler,
        Vulkan::Image *cloudNoise, VkSampler noiseSampler, Vulkan::Image *cloudShadow)
    {
        skyView_ = skyView;
        clouds_ = clouds;
        cloudShadow_ = cloudShadow;
        skyViewSampler_ = skySampler;
        cloudNoise_ = cloudNoise;
        cloudNoiseSampler_ = noiseSampler;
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
    // Shadow draws with context until EndShadowPass; meanwhile only shadow-map
    // target/viewport calls may use it.
    // motion selects the camera depth programs, which also write each
    // surface's screen motion (render target 0); see MotionVertex.
    // cameraView culls each range as the color pass does, without the caster
    // depth bias, for the frame camera's depth.
    void BeginShadowPass(const Vulkan::Context &context, bool motion = false, bool cameraView = false) noexcept
    {
        Recording &recording = RecordingOf(context);
        recording.inShadowPass = true;
        recording.motionPass = motion;
        recording.cameraViewPass = cameraView;
    }
    // The ray-traced scene: shadow passes begun while it captures write the
    // casters into it; once built, world draws trace their sun shadows in it.
    void SetRayScene(VulkanRayScene *scene) { rayScene_ = scene && stageRay_.Valid() ? scene : nullptr; }
    void BeginRayCapture(const Vulkan::Context &context) noexcept
    {
        BeginShadowPass(context);
        RecordingOf(context).rayCapture = rayScene_ && rayScene_->Capturing();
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
        const ShadowCascadeReplay *cascadeReplay = nullptr, const float *previousPalette = nullptr,
        std::uint64_t previousPoseRevision = 0);

    // The immediate context's statistics, with those of parallel contexts
    // once MergeStatistics ran.
    const DrawStatistics &Statistics() const { return recordings_[0].statistics; }
    const DrawStatistics &Statistics(const Vulkan::Context &context) const
    {
        return recordings_[context.Slot()].statistics;
    }
    // Adds the parallel contexts' statistics to the immediate context's.
    void MergeStatistics();
    // Depth draws of context since the given shadow counters belong to the camera depth pass.
    void AttributeDepthPrepass(const Vulkan::Context &context, std::uint64_t firstShadowDraw,
        std::uint64_t firstShadowTriangle)
    {
        DrawStatistics &statistics = RecordingOf(context).statistics;
        statistics.depthPrepassDraws += statistics.shadowDraws - firstShadowDraw;
        statistics.depthPrepassTriangles += statistics.shadowTriangles - firstShadowTriangle;
        statistics.shadowDraws = firstShadowDraw;
        statistics.shadowTriangles = firstShadowTriangle;
    }
    void ResetStatistics()
    {
        for(Recording &recording : recordings_)
            recording.statistics = DrawStatistics();
    }
    // Shadow draws of context since the given counters were not shadow-map draws.
    void ExcludeShadowStatistics(const Vulkan::Context &context, std::uint64_t firstShadowDraw,
        std::uint64_t firstShadowTriangle)
    {
        DrawStatistics &statistics = RecordingOf(context).statistics;
        statistics.shadowDraws = firstShadowDraw;
        statistics.shadowTriangles = firstShadowTriangle;
    }
    void RecordShadowCascadeUpdate(const Vulkan::Context &context)
    {
        ++RecordingOf(context).statistics.shadowCascadesUpdated;
    }

  private:
    struct UniformRange
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        std::uint64_t epoch = 0;
    };
    struct PaletteRange
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0, size = 0;
    };
    // One light cluster list; a rewrite renames to a copy no submission reads.
    struct ClusterCopy
    {
        Vulkan::Buffer buffer;
        VkBufferView masks = VK_NULL_HANDLE;
        std::uint64_t retireSerial = 0;
    };
    struct ClusterSlot
    {
        std::vector<ClusterCopy> copies;
        int current = -1;
        std::uint64_t generation = 0;
    };
    // What one recording context draws with and counts; a cache line of its
    // own, as contexts recording in parallel write it on every draw.
    struct alignas(64) Recording
    {
        DrawStatistics statistics;
        // Asset samplers this context resolved, read without the lock.
        std::unordered_map<unsigned, VkSampler> assetSamplers;
        StageShaderConstants lastConstants{};
        // The uploads of its StageDraw, StageLights and StageView regions.
        UniformRange lastConstantsRanges[3];
        bool rayCapture = false;
        // The capture draw's reserved pose vertices and index buffer.
        std::uint32_t rayBase = ~0u, rayVertexCount = 0;
        VkBuffer rayIndexBuffer = VK_NULL_HANDLE;
        bool inShadowPass = false, motionPass = false, cameraViewPass = false;
        bool shadowSkinned = false;
        VkSampler shadowMaterialSampler = VK_NULL_HANDLE;
        // The palettes this context uploaded in the current upload epoch that the frame's palettes did not hold, by
        // pose revision: a pose drawn by several passes of one context is uploaded once.
        std::unordered_map<std::uint64_t, PaletteRange> palettes;
        std::uint64_t paletteEpoch = 0;
    };
    Recording &RecordingOf(const Vulkan::Context &context) { return recordings_[context.Slot()]; }

    // Stage samplers 0-7: the shared anisotropic sampler for classic materials,
    // the authored sampling of each native texture otherwise.
    bool ResolveMaterialSamplers(Recording &recording, const MaterialDescriptor &material,
        VkSampler (&samplers)[kMaxMaterialTextureStages]);
    // Shadow maps, point shadows, probes, screen-space inputs (8-18).
    void BindFixedTextures(Vulkan::Context &context);
    void BindMaterialTextures(Vulkan::Context &context, Vulkan::Image *const *views, const VkSampler *samplers);
    // unchanged: regions (kStageLightsRegion, kStageViewRegion) the caller left as they were at its previous call in
    // this context; they are neither compared nor bound again while their upload stays valid.
    bool UpdateStageConstants(Vulkan::Context &context, Recording &recording, const StageShaderConstants &data,
        std::uint32_t unchanged = 0);
    // Uploads a palette (or reuses this context's upload of the same pose) and binds it as a storage buffer.
    bool PrepareSkinningPalette(Vulkan::Context &context, const float *palette, int boneCount,
        std::uint64_t poseRevision, std::uint32_t binding = 1);
    // Binds the view's clustered light list (19, 20) and records it in constants;
    // false in vertex-lamp mode, which keeps per-batch light selection.
    bool BindLightClusters(Vulkan::Context &context, const FramePointLights &lights, StageShaderConstants &constants);
    void DestroyClusters();
    Vulkan::RasterState ColorRaster(CullMode cull, bool depthWrite) const;
    void PrepareShadowPipeline(Vulkan::Context &context, Recording &recording, bool skinned, VkBuffer vertexBuffer,
        VkBuffer indexBuffer);
    // Capture mode: posed vertices of the caster range into the ray scene,
    // with its base image for reflections.
    bool CaptureRayRange(Vulkan::Context &context, Recording &recording, unsigned int first, unsigned int count,
        const StageShaderConstants &state, Vulkan::Image *alpha, Vulkan::Image *base, std::uint32_t unchanged);
    bool RayTraced() const { return rayScene_ && rayScene_->Built(); }
    bool DrawShadowRange(Vulkan::Context &context, Recording &recording, unsigned int first, unsigned int count,
        const StageShaderConstants &state, Vulkan::Image *alpha, CullMode cull, Vulkan::Image *base = nullptr,
        std::uint32_t unchanged = 0);
    void ReleaseShadowAlpha(Vulkan::Context &context);
    static bool VisibleBatch(DrawStatistics &statistics, const MeshBatch &batch, const ClipVolume &clipVolume)
    {
        ++statistics.testedBatches;
        if(!clipVolume.Intersects(batch))
        {
            ++statistics.rejectedBatches;
            return false;
        }
        return true;
    }
    template <class Batches, class Bind>
    void DrawBatches(Vulkan::Context &context, const Batches &batches, const StageShaderConstants &viewConstants,
        const FramePointLights &frameLights, bool clustered, const float *worldAnchor, bool depthWriteEnabled,
        const std::vector<VulkanBatchTextureSet> *batchTextures, bool skinned, Bind &&bind);

    std::array<Recording, Vulkan::kMaxParallelContexts + 1> recordings_;
    // The frame's palettes by pose revision, sorted; kept between frames for its storage.
    std::vector<std::pair<std::uint64_t, PaletteRange>> framePalettes_;
    const PaletteRange *FramePalette(std::uint64_t revision) const;
    std::uint64_t framePaletteEpoch_ = 0;
    // Guards the asset samplers that contexts share.
    std::mutex sharedMutex_;
    Vulkan::Device *device_ = nullptr;
    // The full surface programs (developer views) and their specialized
    // variants (stage.frag): classic, physically based and backdrop surfaces.
    Vulkan::Program stage_, skinned_;
    Vulkan::Program stageClassic_, stagePbr_, stageBackdrop_, skinnedClassic_, skinnedPbr_, skinnedBackdrop_;
    Vulkan::Program stagePbrCore_, skinnedPbrCore_;
    // Classic surfaces in the outdoor light, per sun-shadow filter (3x3 tent,
    // 5x5 tent, contact hardening).
    Vulkan::Program stageOutdoor_[3], skinnedOutdoor_[3];
    // The classic and outdoor programs for materials of at most two stages.
    Vulkan::Program stageClassicTwo_, skinnedClassicTwo_, stageOutdoorTwo_[3], skinnedOutdoorTwo_[3];
    const Vulkan::Program *SurfaceProgram(const StageShaderConstants &constants, bool skinned) const;
    Vulkan::Program shadowDepth_, shadowAlpha_, skinnedShadowDepth_, skinnedShadowAlpha_;
    Vulkan::Program motion_, motionSkinned_;
    // Ray-query variants (devices with ray queries only).
    Vulkan::Program stageRay_, skinnedRay_, rayPose_, rayPoseSkinned_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    // Legacy cutout casters test mip-filtered alpha without anisotropic taps.
    VkSampler shadowAlphaSampler_ = VK_NULL_HANDLE;
    VkSampler shadowSampler_ = VK_NULL_HANDLE;
    VkSampler shadowCompareSampler_ = VK_NULL_HANDLE;
    std::unordered_map<unsigned, VkSampler> assetSamplers_;
    LightClusterCache lightClusters_;
    std::array<ClusterSlot, LightClusterCache::kSlots> clusterSlots_;

    Vulkan::Image *environmentViews_[3] = {};
    VkSampler environmentSampler_ = VK_NULL_HANDLE;
    Vulkan::Image *localProbeView_ = nullptr;
    Vulkan::Image *shadowViews_[kDirectionalShadowCascadeCount] = {};
    Vulkan::Image *pointShadowView_ = nullptr;
    Vulkan::Image *occlusionView_ = nullptr, *indirectView_ = nullptr;
    Vulkan::Image *skyView_ = nullptr, *clouds_ = nullptr, *cloudNoise_ = nullptr, *cloudShadow_ = nullptr;
    VkSampler skyViewSampler_ = VK_NULL_HANDLE, cloudNoiseSampler_ = VK_NULL_HANDLE;
    Vulkan::Image *reflectionViews_[2] = {};

    VulkanRayScene *rayScene_ = nullptr;
};
} // namespace Priston::Render
