#pragma once
#include <optional>

#include <array>
#include <chrono>
#include <memory>
#include <vector>
#include <unordered_map>

#include "render/shared/InstancePoseHistory.h"
#include "render/shared/StageLightField.h"
#include "render/scene/RenderMath.h"
#include "render/ui/UiDrawList.h"
#include "render/profiling/RenderFrameMetrics.h"
#include "render/profiling/RenderDiagnostics.h"

#include "render/backends/BackendTypes.h"
#include "render/scene/ShadowFrameResources.h"
#include "render/scene/WorldFrameResources.h"
#include "render/scene/SceneCommands.h"
#include "render/scene/ParallelPasses.h"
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
		// Effects and visibility probes drawn this frame.
		const StreamDrawStatistics &ProjectedStatistics() const { return projectedPrimitiveRenderer_.Statistics(); }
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
			const LodView *lod = nullptr, const void *instance = nullptr);

		// The game's world view asks for this frame's temporal effects (temporal
		// antialiasing and motion blur); fixtures and interface frames never jitter.
		void RequestWorldViewEffects();

		void SetDirectionalShadowFrame(const DirectionalShadowFrame *frame);
		void SetEnvironmentLightingFrame(const EnvironmentLightingFrame *frame)
		{
			environmentLighting_ = frame ? *frame : EnvironmentLightingFrame{};
			if(frame)
				viewLighting_ = *frame;
		}
		void SetPointShadowFocus(const POINT3D *focus);
		// The player's position in the coming or current frame's world view:
		// depth of field keeps it in focus. EndFrame consumes it; a frame
		// without a focus has no depth of field.
		void SetViewFocus(const POINT3D *focus);

		void CaptureActorShadow(const ModernActorResources &resource,
			const float worldAnchor[3], DWORD renderTime, float alphaRef);

		// The far cascade spans four times the middle radius and only receives
		// distant, small on-screen geometry, so it uses half the linear density; the
		// middle/far crossfade hides the change. Low's maps are the fallback when a
		// larger size cannot be allocated.
		static constexpr std::array<int, kDirectionalShadowCascadeCount> DirectionalShadowResolution(
			Render::ShadowQuality quality)
		{
			return quality == Render::ShadowQuality::Ultra ? std::array<int, kDirectionalShadowCascadeCount>{3072, 3072, 1536} :
				quality == Render::ShadowQuality::High ? std::array<int, kDirectionalShadowCascadeCount>{2048, 2048, 1024} :
				std::array<int, kDirectionalShadowCascadeCount>{1536, 1536, 1024};
		}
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

		bool UpdateStageTextures(ModernStageResources &resource, DWORD renderTime);

		bool UpdateActorResources(
			ModernActorResources &resource,
			ActorFrameMesh &source,
			const smLib3d::Pose &pose,
			const POINT3D &lightDirection,
			double presentationScale,
			DWORD renderTime,
			ActorInstancePalette *instance = nullptr);
		bool UpdateActorTextures(ModernActorResources &resource, DWORD renderTime);


		bool EndFrame(int width, int height);
		bool RenderingFailed() const { return renderingFailed_; }
		// Effective swap interval: 0 unsynchronized, 1 synchronized, -1 adaptive.
		int SwapInterval() const { return backend_.SwapInterval(); }

		// Ends world/caster collection. With an unexecuted scene, update shadows
		// before color replay; otherwise retain the previous-map path for this frame.
		// Then disable world shadow capture/receivers for effects and UI portraits.
		void CompleteWorld();
		// Queues the frame's rain into the scene: the world camera's view-projection and eye, the drop boxes'
		// centre, the focal length per pixel of the target's height and the screen size.
		void DrawRain(const RainFrame &rain, const float viewProjection[16], const float eye[3], const float centre[3],
			float focalPerHeight, int width, int height);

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
		// Replays pending commands and copies the resolved scene color as RGBA rows,
		// top row first. Stalls the GPU; tests and render evidence only.
		bool ReadSceneColor(std::vector<unsigned char> &rgba, int &width, int &height);
		// Copies a directional shadow cascade's depth (square, rows as stored).
		// Stalls the GPU; tests and render evidence only.
		bool ReadDirectionalShadowDepth(unsigned int cascade, std::vector<float> &depth, int &size)
		{
			return shadowMap_.ReadDepth(backend_.Context(), cascade, depth, size);
		}
		// This frame's world traced its sun shadows (RayTracing).
		bool RayTracedShadowsBuilt() const { return rayScene_.Built(); }
		// Cloud marches since the renderer started (a new sky counts its four phases).
		std::uint64_t CloudMarches() const { return cloudMarches_; }
		// Captures the next EndFrame's composed image (after post-processing,
		// before the pending UI, or with it when withUi) as RGBA rows, top row
		// first. Stalls the GPU; screenshots, tests and render evidence.
		void CaptureNextComposition(bool withUi = false)
		{
			compositionCaptureRequested_ = true;
			compositionCaptureWithUi_ = withUi;
		}
		bool CapturedComposition(std::vector<unsigned char> &rgba, int &width, int &height) const
		{
			if(!compositionCaptured_) return false;
			rgba = composition_;
			width = compositionWidth_;
			height = compositionHeight_;
			return true;
		}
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
		// Texels a receiver's filter reads beyond its own position (the Ultra
		// disk's nine and the normal offset's 2.4), plus one.
		static constexpr float kShadowCascadeFilterReach = 13.0f;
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
			// The same instance's palette and origin in the previous frame, for the
			// camera depth's motion; absent for new or ambiguous instances.
			std::size_t previousPaletteOffset = 0;
			std::uint64_t previousPoseRevision = 0;
			float previousOrigin[4] = {};
			bool hasPreviousPalette = false;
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
			const BatchLodState *lod = nullptr, const void *instance = nullptr);

		// Each shadow and camera pass is planned (its decisions and the state
		// later passes read, on the calling thread) and then recorded with any
		// context: CompleteWorld records them in parallel (ParallelPasses), the
		// Update functions plan and record one pass on the immediate context.
		void UpdateDirectionalShadows();
		// The cascade matrices of the pending shadow frame and the ray scene's
		// capture; false when no cascade is due.
		bool PlanDirectionalShadows();
		void RecordShadowCascade(ModernContext &context, unsigned int cascade);
		// The casters into the ray scene, then its build (rayCapturePlanned_).
		void RecordRayScene(ModernContext &context);
		// Ends the frame's caster collection, once every pass replayed it.
		void FinishDirectionalShadows();
		// Brings VSync, the scene MSAA limit and the screen-space effect programs
		// in line with Render::CurrentGraphicsSettings when they changed;
		// called before anything of a frame is recorded.
		void ApplyGraphicsSettings();
		// Camera depth, motion and screen-space occlusion (CameraDepthPass.cpp): the
		// first world draw names the frame's camera; the pass replays the shadow
		// casters through it, before the color replay when no barrier came first.
		void TagFrameView(StageShaderConstants &constants);
		// beforeReplay: in CompleteWorld, so that occlusion and reflections serve
		// the color replay; at EndFrame only the motion remains to be drawn.
		void UpdateCameraDepth(bool beforeReplay);
		bool PlanCameraDepth(bool beforeReplay);
		void RecordCameraDepth(ModernContext &context);
		// Resolves the occlusion UpdateCameraDepth prepared, after the shadow
		// pass built the frame's ray scene.
		void ResolveAmbientOcclusion();
		bool PlanAmbientOcclusion();
		void RecordAmbientOcclusion(ModernContext &context);
		void PopulateAmbientOcclusion(StageShaderConstants &constants) const;
		// Notes whether the last captured world draw receives the screen-space
		// indirect light (a tagged physically based batch).
		void NoteIndirectReceiver(const StageShaderConstants &constants);
		// Temporal antialiasing and motion blur (TemporalPass.cpp).
		void ResolveTemporalFrame();
		void RecordInstancePose(const ModernActorResources &resource, const void *instance,
			ActorShadowSubmission &submission);
		// The world with its screen-space effects (null: the resolved scene as
		// is); overlays receives what was drawn into the scene after the world.
		ModernTextureHandle ResolveTemporalEffects(ModernTextureHandle &overlays);
		void PrepareVolumetricLight();
		void CollectVolumetricLamps(const FramePointLights &lights);
		void UpdateSurfaceClock(DWORD renderTime);
		bool DepthOfFieldFrame() const;
		// Closes the world layer that screen-space effects apply to, at the first
		// overlay drawn into the scene after the world.
		void CaptureWorldLayer();
		// Output pixels to pixels of the target drawn now: the scene, or the
		// output-sized overlay target.
		void SceneScale(float *x, float *y) const;
		// Local reflection probe (LocalProbePass.cpp): captured around the player
		// from the world's snapshots, one face per frame.
		void BeginLocalProbeFrame();
		void PopulateLocalProbe(StageShaderConstants &constants) const;
		void UpdateLocalProbe();
		void DrawShadowCasters(ModernContext &context, const float* matrix,
			const ShadowCascadeReplay* cascadeReplay = nullptr, bool motion = false);
		void DrawStageShadowCasters(ModernContext &context, const float* matrix,
			ShadowBatchFilter filter = ShadowBatchFilter::All, const ShadowCascadeReplay* cascadeReplay = nullptr,
			bool motion = false);
		void DrawActorShadowCasters(ModernContext &context, const float* matrix,
			const std::vector<std::size_t>* candidates, const ShadowCascadeReplay* cascadeReplay = nullptr,
			bool motion = false);
		void CollectPointShadowLights(const FramePointLights& lights, const StageShaderConstants& view);
		void PreparePointShadowCasters();
		void UpdatePointShadows();
		// Selects the lamps, their casters and the faces to rebuild; false when
		// no face is due.
		bool PlanPointShadows();
		void RecordPointShadows(ModernContext &context);
		void PopulatePointShadowConstants(StageShaderConstants* constants, bool receive = true) const;

		// linearOutput: the interface is drawn into the linear HDR scene.
		void DrawPendingUi(int width, int height, bool linearOutput = false);
		void ReplayWorldSnapshot(std::size_t index);
		// Draws the projected commands entries[first, end) (one adding or multiplying blend, no depth write) once
		// per state; scale maps the commands' screen to the scene's pixels.
		void DrawCommutativeRun(const std::vector<SceneCommands::Entry> &entries, std::size_t first, std::size_t end,
			float scaleX, float scaleY);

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
		// Ray-traced sun shadows (RayTracing), rebuilt with the cascades each frame.
		ModernRayScene rayScene_;
		bool directionalShadowsPlanned_ = false, rayCapturePlanned_ = false;
		ParallelPasses parallelPasses_;
		ModernPointShadowAtlas pointShadowAtlas_;
		// Backdrop draws of this frame are redrawn into the environment probe at
		// EndFrame; physically based materials use it from the next frame. One
		// probe is sampled while the other recaptures a face per frame; a new
		// backdrop is captured whole at once.
		ModernEnvironmentProbe environmentProbes_[2];
		// The progressive refresh's step: the six faces, then the filter's steps.
		unsigned int environmentCurrent_ = 0, environmentFace_ = 0;
		bool environmentCapturing_ = false;
		std::uint64_t environmentSignature_ = 0;
		std::uint64_t EnvironmentSignature() const;
		void CaptureEnvironmentFace(ModernEnvironmentProbe &probe, unsigned face, const float clearColor[4]);
		ModernEnvironmentProbe localProbes_[2];
		WorldFrameResources localResources_;
		unsigned int localCurrent_ = 0, localFace_ = 0;
		bool localValid_ = false, localCapturing_ = false, localCaptureFrame_ = false, localTargetValid_ = false;
		float localCenter_[3] = {}, localCaptureCenter_[3] = {}, localTarget_[3] = {};
		std::chrono::steady_clock::time_point localCaptured_{};
		bool shadowFocusSeen_ = false;
		float shadowFocusWorld_[3] = {};
		ModernCameraDepth cameraDepth_;
		bool cameraDepthMotion_ = false;
		ModernAmbientOcclusion ambientOcclusion_;
		ModernTemporalAntialiasing temporal_;
		ModernMotionBlur motionBlur_;
		ModernVolumetricLight volumetric_;
		bool volumetricFrame_ = false;
		VolumetricShaderConstants volumetricConstants_{};
		// Render clock of this and the previous frame for displaced surfaces
		// (seconds, wrapped to kSurfaceClockPeriodMilliseconds); set by the frame's first draw.
		float surfaceClock_[2] = {};
		bool surfaceClockSet_ = false, surfaceClockValid_ = false;
		// Authored lamps of this frame's world draws, for their volumetric halos.
		FramePointLights volumetricLamps_{};
		const FramePointLights *volumetricLampSource_ = nullptr;
		unsigned int volumetricLampSourceCount_ = 0;
		std::uint64_t volumetricLampSourceRevision_ = 0;
		ModernDepthOfField depthOfField_;
		// The world has been replayed (CompleteWorld); later draws may be overlays.
		bool worldReplayed_ = false;
		// The world layer holds the scene as it was before the first overlay.
		bool worldLayerCaptured_ = false;
		bool viewFocusValid_ = false;
		float viewFocus_[3] = {};
		// The scene renders at sceneWidth_ x sceneHeight_; the temporal resolve
		// reconstructs the output size (RenderScale).
		int sceneWidth_ = 0, sceneHeight_ = 0;
		int outputWidth_ = 0, outputHeight_ = 0;
		// Screen-pixel commands replayed into the scene, scaled to its pixels.
		std::vector<UiSpriteVertex> scaledScreenVertices_;
		std::vector<ProjectedPrimitiveVertex> scaledProjectedVertices_;
		// DrawCommutativeRun: the run's distinct states, each command's state, where each state's triangles start and
		// are written, and the run's triangles grouped by state.
		std::vector<const SceneCommands::Projected *> commutativeStates_;
		std::vector<std::uint32_t> commutativeGroupOf_;
		std::vector<std::size_t> commutativeFirstVertex_, commutativeCursor_;
		std::vector<ProjectedPrimitiveVertex> commutativeVertices_;
		// A frame whose world may take screen-space occlusion and temporal
		// antialiasing: captured casters, a frame camera, the camera depth.
		bool screenSpaceFrameActive_ = false;
		bool frameCameraValid_ = false;
		bool cameraDepthDone_ = false;
		// A world draw of this frame's camera shades a physically based material:
		// only those take the indirect light.
		bool frameIndirectReceivers_ = false;
		bool cameraMotionValid_ = false;
		bool cameraDepthRendered_ = false;
		bool screenReflectionFrame_ = false;
		float frameCamera_[16] = {};
		float frameCameraPosition_[3] = {};
		bool worldViewRequested_ = false;
		bool temporalFrameResolved_ = false;
		bool temporalFrameActive_ = false;
		bool motionFrameActive_ = false;
		bool temporalHistoryValid_ = false;
		unsigned int temporalPhase_ = 0;
		float temporalJitter_[2] = {};
		bool previousCameraValid_ = false;
		float previousCamera_[16] = {};
		float previousCameraPosition_[3] = {};
		// Advances with each temporal resolve.
		InstancePoseHistory poseHistory_;
		bool currentAmbientOcclusion_ = false;
		// The occlusion texture's content: valid for resolvedOcclusionCamera_.
		bool resolvedAmbientOcclusion_ = false;
		bool resolvedContactShadows_ = false, resolvedIndirectLight_ = false;
		float resolvedOcclusionCamera_[16] = {};
		// Occlusion of this frame's camera depth awaiting ResolveAmbientOcclusion.
		bool pendingAmbientOcclusion_ = false, pendingContactShadows_ = false;
		AmbientOcclusionShaderConstants pendingOcclusionConstants_{};
		bool compositionCaptureRequested_ = false, compositionCaptured_ = false, compositionCaptureWithUi_ = false;
		std::vector<unsigned char> composition_;
		int compositionWidth_ = 0, compositionHeight_ = 0;
		// Scene MSAA follows the video memory budget, sampled twice a second.
		SceneSampleGovernor sampleGovernor_;
		VideoMemoryStatus videoMemory_{};
		unsigned int sceneSampleCap_ = 0;
		unsigned int appliedSettingsRevision_ = ~0u;
		double frameWaitMs_ = 0.0;
		// The device's image barrier count at the end of the previous frame.
		std::uint64_t imageBarriersBefore_ = 0;
		// Floor light of the stages drawn this frame and the previous one, which
		// actors drawn before their stage still sample.
		std::vector<std::shared_ptr<const StageLightField>> frameStageFields_, previousStageFields_;
		float FloorAmbientShare(const float worldAnchor[3]) const;
		// Scene MSAA upper bound: Initialize's argument, then the graphics settings.
		unsigned int sceneSampleLimit_ = 1;
		std::chrono::steady_clock::time_point videoMemoryChecked_{}, governorEpoch_{};
		void UpdateSceneSampleCap(int width, int height);
		WorldFrameResources environmentResources_;
		bool environmentProbeValid_ = false;
		void UpdateEnvironmentProbe();
		void PopulateEnvironmentProbe(StageShaderConstants &constants) const;
		// Physical sky: the lookup tables follow this frame's sky lights; a
		// backdrop captured as the atmosphere takes the latest tables' constants.
		ModernAtmosphere atmosphere_;
		// The frame's rain (DrawRain), replayed in the scene after the world.
		ModernRain rain_;
		AtmosphereShaderConstants atmosphereConstants_{};
		// The sky composite's inputs (PopulateAtmosphere): the sun's light at the viewer, the air's optical depth
		// straight up, the stars', the turn's and the aurora's levels (atmosphereNight yzw), the effects, the drift
		// (atmosphereDrift) and the lightning's glow (atmosphereFlash).
		float atmosphereSunColor_[3] = {};
		float atmosphereAir_[3] = {};
		float atmosphereNight_[3] = {};
		float atmosphereEffects_[4] = {};
		float atmosphereDrift_[4] = {};
		float atmosphereFlash_[4] = {};
		float atmosphereTurbidity_ = 0.0f;
		bool atmosphereValid_ = false;
		// The clouds' shadow constants of this frame (StageShaderConstants::cloudShadow).
		float cloudShadow_[4] = {};
		// The cloud field's offset (km) at the last march, the clouds' quality and whether their images hold clouds.
		float cloudOffset_[2] = {};
		CloudQuality cloudQuality_ = CloudQuality::Off;
		bool cloudsShown_ = false;
		// The last frame with the sky: a gap restarts the clouds' history.
		std::uint64_t cloudFrame_ = 0;
		// The last march, the marches so far (the texels' phase and jitter) and the camera (km) the clouds' shadow map
		// was last rendered around, while it serves the sun.
		std::chrono::steady_clock::time_point cloudMarchTime_{};
		std::uint64_t cloudMarches_ = 0;
		double cloudShadowCamera_[2] = {};
		bool cloudShadowValid_ = false;
		std::chrono::steady_clock::time_point cloudEpoch_ = std::chrono::steady_clock::now();
		void UpdateAtmosphere(ModernContext &context);
		void PopulateAtmosphere(StageShaderConstants &constants) const;
		void PopulateCloudShadow(StageShaderConstants &constants) const;
		bool directionalShadowAllocationAttempted_ = false;
		// The shadow quality the maps were sized for.
		Render::ShadowQuality directionalShadowQuality_ = Render::ShadowQuality::Low;
		bool pointShadowAllocationAttempted_ = false;
		FramePointLights pointShadowCandidates_{};
		// Clip matrices of this frame's point-shadow receivers. A composed face whose
		// receiver box lies outside all of them is not sampled; its update waits.
		static constexpr std::size_t kMaxPointShadowViews = 8;
		std::vector<std::array<float, 16>> pointShadowViews_;
		bool pointShadowViewsUnbounded_ = false;
		// Animated models (the only lamp-shadow casters) and those reaching each face.
		std::vector<PointShadowCaster> pointShadowActors_;
		std::array<std::array<std::vector<std::size_t>, kPointShadowFaceCount>, kPointShadowLightCount>
			pointShadowFaceCasters_;
		// What RecordPointShadows renders, as PlanPointShadows chose it.
		struct PointShadowPlan
		{
			float matrices[kPointShadowLightCount][kPointShadowFaceCount][16]{};
			bool projected[kPointShadowLightCount][kPointShadowFaceCount]{};
			// Per lamp: the faces redrawn this frame.
			unsigned faces[kPointShadowLightCount]{};
			bool dynamicDraws = false;
		};
		PointShadowPlan pointShadowPlan_;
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
		// The averaged interval between frames, which sizes the frame's texture upload time (FrameUploadBudget).
		std::chrono::steady_clock::time_point lastFrameStart_{};
		std::chrono::microseconds frameInterval_{16667};
		EnvironmentLightingFrame environmentLighting_{};
		// The frame's last light, kept for its composition after the replay
		// releases it.
		EnvironmentLightingFrame viewLighting_{};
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
