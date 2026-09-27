#pragma once
#include <optional>

#include <array>
#include <chrono>
#include <vector>
#include <unordered_map>

#include "render/scene/RenderMath.h"
#include "presentation/ui/UiDrawList.h"
#include "render/profiling/RenderFrameMetrics.h"
#include "render/profiling/RenderDiagnostics.h"

#include "render/backends/BackendTypes.h"
#include "render/scene/ShadowFrameResources.h"
#include "render/scene/WorldFrameResources.h"
#include "render/scene/SceneCommands.h"
#include "render/scene/PointShadow.h"
#include "render/shared/PointShadowCache.h"

namespace Priston
{
namespace Render
{
	class ModernRenderSystem
	{
	public:
		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
			unsigned int multisampleLimit = 8);

		void Shutdown();

		bool Resize(int width, int height);
		ModernRenderBackend &Backend() { return backend_; }

		const DrawStatistics &Statistics() const
		{
			return stageRenderer_.Statistics();
		}
		const RenderDiagnostics &Diagnostics() const { return diagnostics_.Snapshot(); }
		// Opaque world depth is laid before shading unless disabled (A/B measurement).
		void SetDiagnosticsEnabled(bool enabled) { frameMetrics_.SetDiagnosticsEnabled(enabled); }
		size_t ResidentTextureBytes() const
		{
			return textureCache_.ResidentBytes();
		}

		bool BeginFrame(int width, int height, const float clearColor[4]);

		void DrawMesh(const ModernStageResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, DWORD renderTime, bool depthWriteEnabled,
			const LodView *lod = nullptr);

		void DrawMesh(const ModernActorResources &resource, const StageShaderConstants &constants,
			const FramePointLights &frameLights, const float worldAnchor[3],
			DWORD renderTime, bool depthWriteEnabled, bool backdrop = false,
			const ActorMaterialOverlay& overlay = {}, std::optional<BlendMode> blend = {},
			const LodView *lod = nullptr);

		void SetDirectionalShadowFrame(const DirectionalShadowFrame *frame);
		void SetEnvironmentLightingFrame(const EnvironmentLightingFrame *frame)
		{
			environmentLighting_ = frame ? *frame : EnvironmentLightingFrame{};
		}
		void SetPointShadowFocus(const POINT3D *focus);

		void CaptureActorShadow(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef);

		bool DirectionalShadowsReady() const;
		// Allocated texel count, not driver VRAM: depth formats/padding differ.
		std::uint64_t ShadowTargetTexels() const
		{
			std::uint64_t directional = 0;
			for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			{
				const auto resolution = static_cast<std::uint64_t>(shadowMap_.Resolution(cascade));
				directional += resolution * resolution;
			}
			const auto point = static_cast<std::uint64_t>(pointShadowAtlas_.Resolution());
			// Point faces are stored twice: static stage depth and composed maps.
			return directional + point * point * kPointShadowLightCount * kPointShadowFaceCount * 2;
		}

		bool DirectionalShadowsActive() const
		{
			// This is the frame's presentation policy, independent of whether every
			// cascade has completed its first update. The legacy character decal must
			// never be mixed with the directional system: doing so leaves the fixed
			// bshadow.bmp circle below actors and can also double-darken the CSM result.
			return shadowFrameActive_;
		}

		bool UploadStageResources(ModernStageResources &resource, const StageMesh &mesh);
		// Publishes a mesh whose index data gained LOD levels; vertices and textures stay.
		bool UpdateStageIndices(ModernStageResources &resource, const StageMesh &mesh);

		bool UpdateDynamicResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime);
		bool UpdateDeformedResources(ModernActorResources &resource, const ActorFrameMesh &mesh, DWORD renderTime,
            bool deformationChanged = true);

		bool UpdateStageTextures(ModernStageResources &resource, DWORD renderTime, bool loadAllPending = false);

		bool UpdateActorResources(
			ModernActorResources &resource,
			ActorFrameMesh &source,
			const smLib3d::Pose &pose,
			const POINT3D &lightDirection,
			double presentationScale,
			DWORD renderTime);
		bool UpdateActorTextures(ModernActorResources &resource, DWORD renderTime);


		bool EndFrame(int width, int height);
		bool RenderingFailed() const { return renderingFailed_; }
		// Effective swap interval: 0 unsynchronized, 1 synchronized, -1 adaptive.
		int SwapInterval() const { return backend_.SwapInterval(); }

		// Ends world/caster collection. With an unexecuted scene, update shadows
		// before color replay; otherwise retain the previous-map path for this frame.
		// Then disable world shadow capture/receivers for effects and UI portraits.
		void CompleteWorld();

		// Execute the ordered scene (world, effects, depth clears and scissor state)
		// before an immediate rendering/readback barrier.
		void FlushWorld();

		// Queues a depth-only clear in the scene. Used to draw a
		// pass on top of everything already rendered this frame (e.g. a focused
		// portrait that must not be occluded by the stage).
		void ClearDepth();
		bool ClearScene(int width, int height, const float clearColor[4]);
		void SetScissorRect(bool enabled, int left, int top, int right, int bottom);

		// Registers a UI texture by path (cached); returns a stable id or -1.
		int LoadUiTexture(const char *path);
		int LoadUiTextureWithOpacity(const char *path, const char *opacityPath);
		// Registers a UI texture from raw RGBA (the decoded font atlas); returns its id.
		int CreateUiTexture(const char *key, const unsigned char *rgba, int width, int height);
		bool UpdateUiTexture(int id, const unsigned char *rgba, int width, int height);
		bool UiTextureSize(int id, int *width, int *height) const;
		// Changes whenever registered UI texture ids are discarded; never zero.
		std::uint32_t UiTextureGeneration() const { return uiTextureGeneration_; }
		// Callers may submit independent legacy and retained-mode UI lists. Copying the
		// commands keeps their lifetime independent and preserves submission order.
		void SubmitUi(const UiDrawList *list);

		// Preserve legacy draw ordering when an immediate 3D pass is inserted
		// between two UI passes, as happens for character and NPC portraits.
		void FlushUi(int width, int height);
		// Replays pending commands and copies the resolved scene color as RGBA rows
		// in the API's native order. Stalls the GPU; tests and render evidence only.
		bool ReadSceneColor(std::vector<unsigned char> &rgba, int &width, int &height);
		// Presentation policy of the current frame's composition, chosen by the engine
		// per drawn world; EndFrame restores the legacy default for the next frame.
		void SetHdrComposition(const HdrCompositionSettings &settings) { filterEffect_.SetHdrSettings(settings); }

		// CPU-projected geometry belongs to the active scene whenever depth testing is
		// enabled. Drawing it here retains the scene depth buffer; deferring it with
		// the HUD would composite particles after post-processing and discard z.
		void DrawScreenTriangles(int textureId, const UiSpriteVertex* vertices, std::size_t count,
			UiBlendMode blendMode, UiDepthMode depthMode, UiSamplingMode samplingMode,
			UiAddressMode addressU, UiAddressMode addressV,
			float alphaRef, int width, int height);

		void DrawProjectedTriangles(const ProjectedPrimitiveVertex *vertices, std::size_t count,
			const int textureIds[kMaxMaterialTextureStages], const ProjectedPrimitiveState &state,
			UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height);

		// Returns filtered prior-frame coverage without flushing the scene. When due,
		// queues an occlusion probe at this point in the ordered scene; its GPU result
		// is consumed on a later frame, without waiting for pending work.
		float TestDepthVisibility(std::uint64_t key, float centerX, float centerY,
			float depth, int width, int height);

		bool PreloadTexture(const Priston::Render::TextureReference *texture, const void *owner = nullptr);
		// Images only; model geometry and poses are prepared on first submission.
		bool PreloadAssetTextures(const smLib3d::Model &model, const std::filesystem::path &directory, const void *owner);
		// Blocks until every requested asset texture is resident or failed.
		void FinishAssetTextures();
		void ReleaseTextureOwner(const void *owner);

		void ReloadTextures();

		void ConfigurePostEffects(bool motionBlur, unsigned int motionAlpha,
			bool brightContrast, unsigned int brightContrastAlpha);

	private:
		// The far cascade spans four times the middle radius and only receives
		// distant, small on-screen geometry, so it uses half the linear density; the
		// middle/far crossfade hides the change. The fallback keeps older GPUs working.
		inline static constexpr std::array<int, kDirectionalShadowCascadeCount> kDirectionalShadowResolution = {
			3072, 3072, 1536};
		inline static constexpr std::array<int, kDirectionalShadowCascadeCount> kDirectionalShadowFallbackResolution = {
			2048, 2048, 1024};
		// Receiver coverage follows the values validated by TestEngine against the
		// complete game maps. Each texture has a guard band so tall/off-centre
		// geometry continues casting while receivers cross cascade boundaries.
		inline static constexpr float kShadowReceiverRadius[kDirectionalShadowCascadeCount] = {
			350.0f, 1250.0f, 5200.0f};
		inline static constexpr float kShadowCaptureRadius[kDirectionalShadowCascadeCount] = {
			384.0f, 1344.0f, 5376.0f};
		inline static constexpr float kShadowCascadeDepth[kDirectionalShadowCascadeCount] = {
			1800.0f, 3200.0f, 7000.0f};
		// Normalized width over which a receiver crossfades into the next cascade.
		static constexpr float kShadowCascadeBlendWidth = 0.08f;
		// Texels a receiver's tent filter reads beyond its own position, plus one.
		static constexpr float kShadowCascadeFilterReach = 4.0f;
		struct StageShadowSubmission
		{
			std::size_t snapshotIndex = 0;
			float alphaRef = 0.0f;
			std::uint64_t stageRevision = 0;
		};
		struct ActorShadowSubmission
		{
			std::size_t snapshotIndex = 0;
			std::uint64_t poseRevision = 0;
			float worldAnchor[3] = {};
			float assetOrigin[4] = {};
			float alphaRef = 0.0f;
			// Offsets address one frame-owned flat palette arena. This retains each
			// actor transform without a heap allocation per visible MMO entity.
			std::size_t paletteOffset = 0;
			std::size_t paletteCount = 0;
		};
		// Per actor submission: key of everything its point-shadow depth depends
		// on, and the bounds of its casting batches (unbounded fails open).
		struct PointShadowCaster
		{
			std::uint64_t key = 0;
			float minimum[3] = {};
			float maximum[3] = {};
			bool casts = false;
			bool bounded = false;
		};

		bool ActorPassCastsShadow(const StageShaderConstants &constants) const;

		void PopulateDirectionalShadowConstants(StageShaderConstants *constants,
			bool receiveShadow = true) const;

		void CaptureActorShadowSubmission(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef, std::optional<BlendMode> blend = {},
			const BatchLodState *lod = nullptr);

		void UpdateDirectionalShadows();
		void DrawShadowCasters(const float* matrix, const ShadowCascadeReplay* cascadeReplay = nullptr);
		void DrawStageShadowCasters(const float* matrix, ShadowBatchFilter filter = ShadowBatchFilter::All,
			const ShadowCascadeReplay* cascadeReplay = nullptr);
		void DrawActorShadowCasters(const float* matrix, const std::vector<std::size_t>* candidates,
			const ShadowCascadeReplay* cascadeReplay = nullptr);
		void CollectPointShadowLights(const FramePointLights& lights, const StageShaderConstants& view);
		std::uint64_t PointShadowStaticKey(const float light[4]) const;
		void PreparePointShadowCasters();
		void UpdatePointShadows();
		void PopulatePointShadowConstants(StageShaderConstants* constants, bool receive = true) const;

		void DrawPendingUi(int width, int height);
		void ReplayWorldSnapshot(std::size_t index);

		Profiling::RenderFrameMetrics frameMetrics_;
		RenderDiagnosticsWindow diagnostics_;
		std::chrono::steady_clock::time_point diagnosticsPresentEnd_{};
		ModernRenderBackend backend_;
		bool renderingFailed_ = false;
		ModernFilterEffect filterEffect_;
		// Presentation clock of composition, for eye adaptation only.
		std::chrono::steady_clock::time_point lastComposition_{};
		ModernStageRenderer stageRenderer_;
		ModernShadowMap shadowMap_;
		ModernPointShadowAtlas pointShadowAtlas_;
		// Backdrop draws of this frame are redrawn into the environment probe at
		// EndFrame; physically based materials use it from the next frame.
		ModernEnvironmentProbe environmentProbe_;
		// Scene MSAA follows the video memory budget, sampled twice a second.
		SceneSampleGovernor sampleGovernor_;
		VideoMemoryStatus videoMemory_{};
		unsigned int sceneSampleCap_ = 0;
		std::chrono::steady_clock::time_point videoMemoryChecked_{}, governorEpoch_{};
		void UpdateSceneSampleCap(int width, int height);
		WorldFrameResources environmentResources_;
		bool environmentProbeValid_ = false;
		void UpdateEnvironmentProbe();
		void PopulateEnvironmentProbe(StageShaderConstants &constants) const;
		bool directionalShadowAllocationAttempted_ = false;
		bool pointShadowAllocationAttempted_ = false;
		FramePointLights pointShadowCandidates_{};
		// Clip matrices of this frame's point-shadow receivers. A composed face whose
		// receiver box lies outside all of them is not sampled; its update waits.
		static constexpr std::size_t kMaxPointShadowViews = 8;
		std::vector<std::array<float, 16>> pointShadowViews_;
		bool pointShadowViewsUnbounded_ = false;
		std::vector<PointShadowCaster> pointShadowActors_;
		std::vector<PointShadowCaster> pointShadowStageCasters_;
		std::array<std::array<std::vector<std::size_t>, kPointShadowFaceCount>, kPointShadowLightCount>
			pointShadowFaceCasters_;
		// Dynamic caster footprints: this frame's, and those present in the composed face.
		std::array<std::array<PointShadowRect, kPointShadowFaceCount>, kPointShadowLightCount>
			pointShadowFaceRects_{}, pointShadowComposedRects_{};
		unsigned pointShadowUpdates_ = 0;
		std::uint64_t pointShadowDraws_ = 0;
		double pointShadowCpuMs_ = 0;
		PointShadowCache pointShadowCache_;
		std::chrono::steady_clock::time_point pointShadowUpdateTime_{};
		float pointShadowFocus_[3]{};
		bool pointShadowFrameActive_ = false;
		bool pendingPointShadows_ = false;
		bool currentPointShadows_ = false;
		ModernProjectedPrimitiveRenderer projectedPrimitiveRenderer_;
		ModernTextureCache textureCache_;
		struct VisibilityFade
		{
			float opacity = 0.0f;
			std::uint64_t lastUsedFrame = 0;
			std::chrono::steady_clock::time_point lastUpdate{};
		};
		std::unordered_map<std::uint64_t, VisibilityFade> visibilityFades_;
		std::uint64_t renderFrameIndex_ = 0;
		unsigned int statisticsFrames_ = 0;
		std::uint64_t stageSubmissions_ = 0;
		double actorPrepareMs_ = 0, actorCaptureMs_ = 0;
		std::uint64_t actorSubmissions_ = 0;
		std::uint64_t stageShadowCasters_ = 0;
		std::uint64_t actorShadowCasters_ = 0;
		std::uint64_t statisticsTestedBatches_ = 0;
		std::uint64_t statisticsRejectedBatches_ = 0;
		std::uint64_t statisticsSubmittedDraws_ = 0;
		std::uint64_t statisticsSubmittedTriangles_ = 0;
		std::uint64_t statisticsPointLightsTested_ = 0;
		std::uint64_t statisticsPointLightsSelected_ = 0;
		std::uint64_t statisticsConstantBufferUpdates_ = 0;
		std::uint64_t statisticsConstantBufferBytes_ = 0;
		std::uint64_t statisticsActorPaletteUpdates_ = 0;
		std::uint64_t statisticsActorPaletteBytes_ = 0;
		std::uint64_t statisticsTextureBindings_ = 0;
		std::uint64_t statisticsPipelineStateChanges_ = 0;
		std::uint64_t statisticsShadowCascadesUpdated_ = 0;
		std::uint64_t statisticsStageShadowCasters_ = 0;
		std::uint64_t statisticsActorShadowCasters_ = 0;
		std::uint64_t statisticsShadowDraws_ = 0;
		std::uint64_t statisticsShadowTriangles_ = 0;
		std::uint64_t statisticsStageSubmissions_ = 0;
		std::uint64_t statisticsActorSubmissions_ = 0;
		std::uint64_t statisticsDepthVisibilityQueries_ = 0;
		std::uint64_t statisticsUiCommands_ = 0;
		std::uint64_t statisticsSceneCommands_ = 0;
		std::uint64_t statisticsSceneSegments_ = 0;
		std::uint64_t statisticsSceneVertexBytes_ = 0;
		double statisticsRenderMs_ = 0.0;
		double statisticsMaxRenderMs_ = 0.0;
		std::chrono::steady_clock::time_point statisticsFrameStart_{};
		ModernUiRenderer uiRenderer_;
		ModernUiTextureCache uiTextureCache_;
		std::vector<const UiTexture *> uiTextures_;
		std::unordered_map<const UiTexture *, int> uiTextureIds_;
		std::uint32_t uiTextureGeneration_ = 1;
		UiDrawList pendingUi_;
		std::vector<StageShadowSubmission> stageShadowSubmissions_;
		std::vector<ActorShadowSubmission> actorShadowSubmissions_;
		std::vector<float> shadowPaletteData_;
		ShadowFrameResources shadowFrameResources_;
		WorldFrameResources worldFrameResources_;
		// UI cache nodes remain stable until shutdown; texture updates flush this
		// queue before mutating their GPU contents. Commands never outlive the cache.
		SceneCommands sceneCommands_;
		bool sceneCaptureActive_ = false;
		bool worldCompleted_ = false;
		EnvironmentLightingFrame environmentLighting_{};
		bool currentWorldShadows_ = false;
		std::uint64_t statisticsEarlyShadowFrames_ = 0;
		std::uint64_t statisticsFallbackShadowFrames_ = 0;
		std::uint64_t sceneReplayedCommands_ = 0;
		std::uint64_t sceneReplaySegments_ = 0;
		std::uint64_t sceneCapturedVertexBytes_ = 0;
		DirectionalShadowFrame activeShadowFrame_{};
		DirectionalShadowFrame pendingShadowFrame_{};
		DirectionalShadowSnapState shadowSnapStates_[kDirectionalShadowCascadeCount]{};
		float shadowMatrices_[kDirectionalShadowCascadeCount][16] = {};
		bool shadowCascadeValid_[kDirectionalShadowCascadeCount] = {};
		bool shadowFrameActive_ = false;
		bool pendingShadowFrameValid_ = false;
	};
}
}
