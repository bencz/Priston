#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <filesystem>
#include <memory>
#include <smLib3d/Library.h>

#include "core/GameUnits.h"
#include "platform/Types.h"
#include "render/materials/EffectMaterials.h"
#include "render/materials/MaterialDescriptor.h"
#include "render/shared/LightClusterGrid.h"
#include "render/shared/Clouds.h"

namespace Priston
{
namespace Render
{
	constexpr unsigned int kMaxFramePointLights = PRISTON_MAX_FRAME_POINT_LIGHTS;
	constexpr unsigned int kMaxBatchPointLights = 8;
	constexpr unsigned int kPointShadowLightCount = 4;
	// A full matrix palette fits the 16 KiB uniform-block minimum of GL 3.3.
	// Larger selections retain every influence through CPU deformation.
	constexpr unsigned int kMaxSkinningBones = 256;
	constexpr unsigned int kMaxVertexInfluences = 4;
	constexpr unsigned int kDirectionalShadowCascadeCount = 3;
	// Simplified stage levels stored after a batch's base index range.
	constexpr unsigned int kMaxBatchLodLevels = 3;

	template<typename TextureHandle>
	struct BatchTextureSet
	{
		TextureHandle stages[kMaxMaterialTextureStages] = {};
	};

	using ResolvedBatchTextureSet = BatchTextureSet<const Priston::Render::TextureReference *>;

	// Borrowed only during submission; WorldFrameResources pins the native image.
	struct ActorMaterialOverlay
	{
		const Priston::Render::TextureReference* texture = nullptr;
		float uvOffset[2] = {};
	};

	struct WorldVertex
	{
		float x;
		float y;
		float z;
		float nx;
		float ny;
		float nz;
		// Logical R,G,B,A legacy light values. Values above 255 carry the
		// authored overflow-light contribution and must survive GPU upload intact.
		short light[4];
		float uv[kMaxMaterialTextureStages][2];
		float tangent[4] = {};
	};

	// Backend-neutral static vertex source for GPU-skinned actors.
	struct SkinnedVertex
	{
		float position[3] = {};
		float normal[3] = {};
		float tangent[4] = {};
		short light[4] = {};
		float uv[kMaxMaterialTextureStages][2] = {};
		float joints[kMaxVertexInfluences] = {};
		float weights[kMaxVertexInfluences] = {};
		float lightingVector[3] = {};
		// 0=vertex color, 1=Priston endpoint, 2=Priston root-space vector.
		float lightingMode = 0;
	};
	static_assert(sizeof(SkinnedVertex) == 160,
		"Skinned vertex layout must remain identical across backends");

	struct SkinningNode
	{
		smLib3d::Index node = smLib3d::NoIndex;
		// Rigid geometry uses World; skin influences use World * inverseBind.
		bool skin = false;
	};
	// A bone of a skinning palette: the first three rows of its affine matrix (row r: m[r][0..3]), as the skinned
	// shaders read it from their palette buffer (actor_interface.glsl); the normals take its cofactor there.
	inline constexpr unsigned int kSkinningPaletteFloats = 12;
	struct ActorSkinningParameters
	{
		float origin[4] = {};
		float light[4] = {};
	};
	void BuildSkinningPalette(const smLib3d::Pose &pose, const std::vector<SkinningNode> &nodes,
		std::vector<float> &palette, const POINT3D &lightDirection, double presentationScale,
		ActorSkinningParameters &parameters);

	// error bounds the level's deviation from the base range in world units,
	// including the weighted change of normals, baked light and UVs.
	struct BatchLod
	{
		unsigned int firstIndex = 0;
		unsigned int indexCount = 0;
		float error = 0.0f;
	};

	struct MeshBatch
	{
		float boundsMin[3] = {};
		float boundsMax[3] = {};
		bool hasBounds = false;
		bool hasSecondaryUv = false;
		int materialIndex;
		unsigned int firstIndex;
		unsigned int indexCount;
		// Temporary bridge for mutable legacy texture animation state. All render
		// state has already been translated into the backend-neutral descriptor.
		const Priston::Render::EffectMaterial *legacyMaterial = nullptr;
		MaterialDescriptor descriptor;
		// Immutable source is retained until every captured draw releases it.
		std::shared_ptr<const smLib3d::Model> asset;
		std::shared_ptr<const std::filesystem::path> assetDirectory;
		smLib3d::Index assetMaterial = smLib3d::NoIndex;
		// A classic character's vertex light, computed from the light direction
		// (smLib3d::VertexLighting::PristonEndpoint/PristonVector), not authored.
		bool computedLight = false;
		// Levels 1..lodCount, each coarser than the previous, with non-decreasing error.
		BatchLod lods[kMaxBatchLodLevels] = {};
		unsigned int lodCount = 0;
	};

	// Coarsest level whose error does not exceed the limit; 0 is the base range.
	inline unsigned int SelectBatchLod(const MeshBatch &batch, float errorLimit)
	{
		unsigned int level = 0;
		while(level < batch.lodCount && batch.lods[level].error <= errorLimit)
			++level;
		return level;
	}

	inline void BatchLodRange(const MeshBatch &batch, unsigned int level,
		unsigned int *firstIndex, unsigned int *indexCount)
	{
		const bool base = level == 0 || level > batch.lodCount;
		*firstIndex = base ? batch.firstIndex : batch.lods[level - 1].firstIndex;
		*indexCount = base ? batch.indexCount : batch.lods[level - 1].indexCount;
	}

	// Backend-neutral light data captured from smRENDER3D after the game has
	// applied its existing map, effect and day/night rules. This is render input;
	// it neither owns nor advances gameplay environment state.
	struct RenderPointLight
	{
		// xyz in floating-point world units; w is the influence range.
		float positionRange[4] = {};
		// RGB remains in the legacy signed byte domain so the shader can preserve
		// the current light authoring while the material model is modernized.
		// Photometric lamps carry byte light times squared world units: their
		// attenuation is the inverse square of distance (PointLightFalloff.h).
		float color[4] = {};
		// Runtime provenance only: authored map lights may receive a shadow slot.
		bool castsShadow = false;
		bool photometric = false;
		// Radius of the emitting sphere in world units (area light); zero for a point.
		float sourceRadius = 0.0f;
	};

	struct FramePointLights
	{
		RenderPointLight lights[kMaxFramePointLights] = {};
		unsigned int count = 0;
		// Names the list's contents: two lists with one nonzero revision hold the
		// same lights (the bridge's light state revision, distinct for the list
		// with object lights); zero for one-off sets, compared by contents.
		std::uint64_t revision = 0;
	};

	// Immutable input captured from the real game state for one world frame. It
	// contains no clock, weather rules or mutable gameplay ownership: those remain
	// in playmain/HoSky and publish only the resolved directional-shadow values.
	struct DirectionalShadowFrame
	{
		float lightDirection[3] = {0.25f, 0.5f, -1.0f};
		float strength = 0.0f;
		POINT3D focus{};
		bool enabled = false;
	};

	// Resolved presentation input, never a second owner of game time/weather.
	// RGB multipliers modulate authored base light before local lights/materials.
	struct EnvironmentLightingFrame
	{
		float ambient[3] = {1.0f, 1.0f, 1.0f};
		// Dominant outdoor directional light: sun by day, moon by night. The
		// historical field names also match the shared shader constant slots.
		float sunlight[3] = {};
		float toSun[3] = {0.0f, 1.0f, 0.0f};
		// Reflectance of the ground that lights downward-facing surfaces.
		float groundAlbedo = 0.0f;
		// The field's share of the air's haze: scales the volumetric density
		// and the classic distance fog of world draws.
		float haze = 1.0f;
		// The morning mist (0..1, MorningMist): it thickens the distance fog and
		// the volumetric light's air and veils the sun.
		float mist = 0.0f;
		// Physical sky: the sun's and the moon's directions along their true
		// arcs (toSun above keeps shadows short) and their illuminance relative
		// to the sun at noon; turbidity scales the aerosols of a clear day.
		float skyToSun[3] = {0.0f, 1.0f, 0.0f};
		float skySunIlluminance = 0.0f;
		float skyToMoon[3] = {0.0f, 1.0f, 0.0f};
		float skyMoonIlluminance = 0.0f;
		float skyTurbidity = 1.0f;
		// The starry sky's turn with the hour (radians) and whether the field
		// shows the aurora at night (the Iron fields' night sky).
		float skyTurn = 0.0f;
		bool skyAurora = false;
		// The fair-weather sky's cloud cover and the weather's cloud and rain
		// blends (0..1), which gather the clouds.
		float skyCloudCover = kFairWeatherCloudCover;
		float skyCloud = 0.0f;
		float skyRain = 0.0f;
		// A break in the clouds passing the sun, the lightning's flash (0..1)
		// and its strike's compass heading (radians, 0 toward +z).
		float skySunBreak = 0.0f;
		float skyFlash = 0.0f;
		float skyFlashAzimuth = 0.0f;
		bool sky = false;
		bool enabled = false;
		// The outdoor light is photometric (PhotometricDaylight): ambient and
		// sunlight are linear pre-exposed radiance of a white Lambertian
		// surface. lampRadiance and effectRadiance: radiance per lamp level^1.4
		// of a stage lamp at its reference distance and of an effect light;
		// exposure: scene light per cd/m^2 at the incident reading ev100;
		// colorBase: the environment's share
		// of the colour adjustment (the classic night offset and sky tint),
		// which its receivers leave out.
		float lampRadiance = 0.0f;
		float effectRadiance = 0.0f;
		float exposure = 0.0f;
		float ev100 = 0.0f;
		float colorBase[3] = {};
		// Scene light per cd/m^2 of the presented frame, indoors too (the
		// classic day and night levels); zero when unknown. Mesopic vision
		// reads it.
		float sceneExposure = 0.0f;
	};

	// Displaced surfaces read the render clock in seconds wrapped to this
	// period (65.536 s), which every displacement frequency divides.
	inline constexpr unsigned int kSurfaceClockPeriodMilliseconds = 65536;

	// Shared by the stage/actor shaders. Keep every member on a 16-byte boundary
	// so each region uploads directly to its std140 uniform block.
	struct StageShaderConstants
	{
		// Per draw (StageDraw, binding 0): the material, its pass switches and the
		// instance.
		float colorAdjustment[4] = {};
		float fogColor[4] = {};
		float colorClipParameters[4] = {};
		float alphaRef = {};
		// Camera-local origin for stable receiver-plane derivatives, in
		// alphaRef's 16-byte slot.
		float shadowReceiverOrigin[3] = {};
		float textureStages[kMaxMaterialTextureStages][4] = {};
		// x=strength, y=receiver depth bias, z=tangent of the light's angular
		// diameter (soft shadows; zero keeps the fixed filter),
		// w=number of valid cascades.
		float shadowParameters[4] = {};
		// x=exclusive valid slot bound, y=1/face resolution, z=near plane, w=reserved.
		float pointShadowParameters[4] = {};
		// RGB sky/base multiplier; w enables world-only environmental lighting.
		float environmentAmbient[4] = {};
		float environmentToSun[4] = {};
		// x=1 when the draw reads the frame's screen-space occlusion, y=ambient
		// occlusion and z=contact shadow strength, w=relative distance tolerance
		// of its upsample. Captured draws carry x=1 as a request; replay resolves it.
		float ambientOcclusion[4] = {};
		// Selection underlay: xy clip displacement per W, z clip-depth offset,
		// w enabled. RGB tint multiplies vertex diffuse; alpha uses base texture.
		float actorOutlineOffset[4] = {};
		float actorOutlineColor[4] = {};
		// x selects UV0 for an equipment overlay without authored UV1; y the
		// share of the open sky's ambient the floor under an actor shows (zero:
		// no floor data, full ambient); z one for an animated model, which takes
		// lamp shadows from the static stage alone and the lamps' light the
		// ground reflects (point_shadow.glsl); w one when the batch's vertex
		// light is computed (MeshBatch::computedLight).
		float actorMaterialParameters[4] = {};
		// Native skinning adds model origin after all weighted transforms.
		float actorOrigin[4] = {};
		// xyz=resolved Q8 game light direction, w=256/presentationScale.
		float actorSkinLight[4] = {};
		float previousActorOrigin[4] = {};
		float materialBaseColor[4] = {};
		float materialEmissiveRoughness[4] = {};
		float materialParameters[4] = {};
		float materialAlpha[4] = {};
		float materialChannels[4] = {};
		// Parallax: x=height map depth (0 disables), y=its channel, z=bit mask of the
		// stages read through its coordinates; w zero.
		float materialHeight[4] = {};
		// Physically based layers: x clearcoat, y its roughness, z its normal
		// map's scale, w sheen roughness.
		float materialCoat[4] = {};
		// rgb sheen colour, w diffuse transmission.
		float materialSheen[4] = {};
		// rgb diffuse transmission colour.
		float materialTransmission[4] = {};
		// rgb subsurface scattering around the terminator.
		float materialSubsurface[4] = {};
		// Stage plus eight times the channel of each layer map
		// (MaterialDescriptor::layerStages order), -1 for none; the last
		// element is the mask of the stages they take.
		float materialLayerStages[2][4] = {};
		// x=LOD cross-fade dither: 0 draws every pixel, t>0 keeps pixels whose
		// ordered-dither rank is below t, -t keeps the rest; yzw zero.
		float lodParameters[4] = {};
		// x classic displacement script (MaterialDescriptor::displacement), y
		// share of the directional light a backlit cut-out leaf transmits, z
		// and w the render clock of this and the previous frame in seconds,
		// wrapped to kSurfaceClockPeriodMilliseconds.
		float surfaceMotion[4] = {};
		// A backdrop drawn as the physical sky: x one, or two for painted
		// distant scenery seen through the air; y classic light per sky-view
		// radiance, z unused, w the scenery's
		// share of the sky's colour.
		float atmosphere[4] = {};
		// The batch's selected point lights (StageLights, binding 38).
		// xyz=world position, w=1/range^2 (unlike RenderPointLight's raw range).
		float pointLightPositionRange[kMaxBatchPointLights][4] = {};
		float pointLightColor[kMaxBatchPointLights][4] = {};
		// Per selected point light: x one for photometric falloff, y radius of
		// the emitting sphere in world units.
		float pointLightShape[8][4] = {};
		// x=count, y=pixel quality, z=authored-lamp mask, w=reserved (zero).
		float pointLightParameters[4] = {};
		// Two packed float4s: -1 for unshadowed, otherwise atlas light index.
		float pointLightShadowSlots[8] = {};
		// Per selected point light: its colour as photometric receivers take it (Photometry::PointLightLevel).
		float pointLightLevel[kMaxBatchPointLights][4] = {};
		// Per view (StageView, binding 37): camera, sun, probes and screen inputs.
		float worldViewProjection[16] = {};
		// Camera depth with motion only: the previous frame's world-to-clip
		// matrix and, for skinned casters, the instance's previous origin.
		float previousViewProjection[16] = {};
		float lightViewProjection[kDirectionalShadowCascadeCount][16] = {};
		float fogParameters[4] = {};
		float colorClipTarget[4] = {};
		float cameraPosition[4] = {};
		// RGB directional light at normal incidence; w ground albedo.
		float environmentSunlight[4] = {};
		// Outdoor receivers: x a stage lamp's radiance per level^1.4 at
		// kLampReferenceDistance, y an effect light's; rgb of the second the
		// environment's share of colorAdjustment.
		float photometricLight[4] = {};
		float environmentColorBase[4] = {};
		// xyz are the receiver coverage limits inside the larger near/middle/far
		// caster captures; w is the normalized transition width.
		float shadowCascadeCoverage[4] = {};
		// xyz=texel size of the near/middle/far cascade maps; w=noise phase.
		float shadowCascadeTexel[4] = {};
		// Sun shadow sampling: x the longest traced shadow ray in world units,
		// y one for the cascades' 5x5 tent filter (zero: the 3x3 tent).
		float rayTracing[4] = {};
		float pointShadowPositionRange[kPointShadowLightCount][4] = {};
		float pointShadowStrength[kPointShadowLightCount] = {};
		// x=1 when the environment probe holds a captured backdrop, y=its highest
		// specular mip; zw zero.
		float environmentProbe[4] = {};
		// Local reflection probe: xyz capture position and w=1 when valid; the
		// parallax box's minimum (w=highest specular mip) and maximum corners.
		float localProbeCenter[4] = {};
		float localProbeMin[4] = {};
		float localProbeMax[4] = {};
		// Clustered point lights: x viewport width (0 selects per-batch lights),
		// y viewport height, zw distance-slice scale and bias. See LightClusters.h.
		float lightClusterParameters[4] = {};
		// x=1 when the draw writes the linear HDR scene (display-referred results
		// are decoded to linear light), 0 when it writes display-encoded color
		// directly; y zero; zw=temporal jitter in normalized device coordinates,
		// set at replay for world draws of a temporal antialiasing frame.
		float outputParameters[4] = {};
		// Screen-space reflections, set at replay: x strength (0 disables), y
		// longest ray and z thickness in world units, w roughness where they end.
		// Color draws then also carry the previous camera in previousViewProjection.
		float screenReflection[4] = {};
		// x, y: view depth w = y / (z - x) of the camera depth; z 1 for
		// perspective; w noise phase.
		float screenDepth[4] = {};
		// x one when the screen-space indirect light serves this draw.
		float indirectLight[4] = {};
		// xyz unit direction toward the sun along its true arc.
		float atmosphereSun[4] = {};
		// rgb the sun's light at the viewer through the air (sky-view units).
		float atmosphereSunColor[4] = {};
		// The physical sky's moon: xyz unit direction, w radiance of its lit
		// disc (zero: none).
		float atmosphereMoon[4] = {};
		// x cosine of the moon's angular radius, y the stars' brightness, z the
		// starry sky's turn (radians), w the aurora's brightness.
		float atmosphereNight[4] = {};
		// The clouds' shadow map on outdoor surfaces: x its extent (zero: none)
		// and yz its centre in world units, w the shadow's strength.
		float cloudShadow[4] = {};
		// x the rainbow (0..1), y how far the cloud deck closes the low sky,
		// z the grey of an overcast sky without drawn clouds, w the cirrus cover.
		float atmosphereEffects[4] = {};
		// rgb the air's optical depth straight up, w the morning mist (0..1)
		// veiling the sun.
		float atmosphereAir[4] = {};
		// xy the cirrus's drift (km, wrapping every kCirrusTile), z the sky's
		// clock (seconds, wrapping every kSkyClockPeriod), w one while the
		// clouds' image holds clouds.
		float atmosphereDrift[4] = {};
		// A lightning strike lighting the clouds from inside: xyz the unit
		// direction of its glow, w its radiance (sky-view units, zero: none).
		float atmosphereFlash[4] = {};
	};
	static_assert(sizeof(StageShaderConstants) == 2000,
		"Stage shader constant layout must remain 16-byte packed");
	// Each region uploads to its own uniform block; replay compares and uploads
	// them separately, so the view and the batch lights are written once per change.
	inline constexpr std::size_t kStageLightsOffset = offsetof(StageShaderConstants, pointLightPositionRange);
	inline constexpr std::size_t kStageViewOffset = offsetof(StageShaderConstants, worldViewProjection);
	static_assert(offsetof(StageShaderConstants, alphaRef) == 48 &&
		offsetof(StageShaderConstants, shadowReceiverOrigin) == 52 &&
		offsetof(StageShaderConstants, textureStages) == 64 &&
		offsetof(StageShaderConstants, shadowParameters) == 192 &&
		offsetof(StageShaderConstants, actorOutlineOffset) == 272 &&
		offsetof(StageShaderConstants, materialBaseColor) == 368 &&
		offsetof(StageShaderConstants, materialLayerStages) == 528 &&
		offsetof(StageShaderConstants, atmosphere) == 592 &&
		kStageLightsOffset == 608 &&
		offsetof(StageShaderConstants, pointLightParameters) == 992 &&
		offsetof(StageShaderConstants, pointLightShadowSlots) == 1008 &&
		offsetof(StageShaderConstants, pointLightLevel) == 1040 &&
		kStageViewOffset == 1168 &&
		offsetof(StageShaderConstants, lightViewProjection) == 1296 &&
		offsetof(StageShaderConstants, fogParameters) == 1488 &&
		offsetof(StageShaderConstants, pointShadowPositionRange) == 1632 &&
		offsetof(StageShaderConstants, environmentProbe) == 1712 &&
		offsetof(StageShaderConstants, lightClusterParameters) == 1776 &&
		offsetof(StageShaderConstants, atmosphereSun) == 1856 &&
		offsetof(StageShaderConstants, cloudShadow) == 1920 &&
		offsetof(StageShaderConstants, atmosphereDrift) == 1968 &&
		offsetof(StageShaderConstants, atmosphereFlash) == 1984,
		"Stage shader constant offsets no longer match stage_constants.glsl");

	struct DrawStatistics
	{
		std::uint64_t testedBatches = 0;
		std::uint64_t rejectedBatches = 0;
		std::uint64_t submittedDraws = 0;
		std::uint64_t submittedTriangles = 0;
		std::uint64_t pointLightsTested = 0;
		std::uint64_t pointLightsSelected = 0;
		std::uint64_t constantBufferUpdates = 0;
		std::uint64_t constantBufferBytes = 0;
		std::uint64_t actorPaletteUpdates = 0;
		std::uint64_t actorPaletteBytes = 0;
		std::uint64_t skinnedDraws = 0;
		std::uint64_t skinnedShadowTested = 0, skinnedShadowRejected = 0;
		std::uint64_t textureBindings = 0;
		std::uint64_t pipelineStateChanges = 0;
		std::uint64_t shadowCascadesUpdated = 0;
		std::uint64_t shadowDraws = 0;
		std::uint64_t shadowTriangles = 0;
		// Camera depth for screen-space occlusion, drawn through the shadow path.
		std::uint64_t depthPrepassDraws = 0;
		std::uint64_t depthPrepassTriangles = 0;

		DrawStatistics &operator+=(const DrawStatistics &other)
		{
			testedBatches += other.testedBatches;
			rejectedBatches += other.rejectedBatches;
			submittedDraws += other.submittedDraws;
			submittedTriangles += other.submittedTriangles;
			pointLightsTested += other.pointLightsTested;
			pointLightsSelected += other.pointLightsSelected;
			constantBufferUpdates += other.constantBufferUpdates;
			constantBufferBytes += other.constantBufferBytes;
			actorPaletteUpdates += other.actorPaletteUpdates;
			actorPaletteBytes += other.actorPaletteBytes;
			skinnedDraws += other.skinnedDraws;
			skinnedShadowTested += other.skinnedShadowTested;
			skinnedShadowRejected += other.skinnedShadowRejected;
			textureBindings += other.textureBindings;
			pipelineStateChanges += other.pipelineStateChanges;
			shadowCascadesUpdated += other.shadowCascadesUpdated;
			shadowDraws += other.shadowDraws;
			shadowTriangles += other.shadowTriangles;
			depthPrepassDraws += other.depthPrepassDraws;
			depthPrepassTriangles += other.depthPrepassTriangles;
			return *this;
		}
	};

	void UpdateBatchBounds(std::vector<MeshBatch> &batches, const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices);
	bool BatchIntersectsClip(const MeshBatch &batch, const float *matrix, bool zeroToOneDepth);
	unsigned int SelectBatchPointLights(const FramePointLights &frameLights,
		const MeshBatch *batch, const float *worldAnchor,
		StageShaderConstants *constants);

	const Priston::Render::TextureReference *ResolveBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned int stage = 0);
	const smLib3d::Texture *ResolveAssetBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned int stage = 0);
	// How the physically based and unlit bindings of one asset read each texture:
	// the channels of scalar semantics, and whether any other semantic reads it.
	struct AssetTextureReads
	{
		std::uint8_t scalarChannels = 0;
		bool other = false;
	};
	std::vector<AssetTextureReads> ClassifyAssetTextureReads(const smLib3d::Asset &asset);
	// A texture read only through one channel by scalar semantics is stored as that
	// channel alone; any other combination keeps all channels in one texture.
	AssetTextureUsage ResolveAssetTextureUsage(const smLib3d::Material &material, smLib3d::TextureSemantic semantic,
		std::uint32_t channel, smLib3d::Index texture, const std::vector<AssetTextureReads> &reads);
	inline AssetTextureUsage ResolveAssetTextureUsage(const MeshBatch &batch, unsigned stage)
	{
		return batch.descriptor.textureUsage[stage];
	}
	unsigned int BatchBaseTextureStageCount(const MeshBatch &batch);
	int BatchSecondaryOpacityStage(const MeshBatch &batch);
	bool BatchUsesAlphaTest(const MeshBatch &batch, const Priston::Render::TextureReference *texture, DWORD renderTime = 0);
	bool BatchUsesLatePass(const MeshBatch &batch);
	bool BatchUsesRenderLatter(const MeshBatch &batch);
	BlendMode BatchBlendMode(const MeshBatch &batch);
	bool BatchWritesDepth(const MeshBatch &batch);
	void BatchTextureOffset(const MeshBatch &batch, unsigned int stage, DWORD renderTime, float *uOffset, float *vOffset);
	// Whether the image or UV transform of this stage depends on the render time.
	bool BatchAlphaVariesWithTime(const MeshBatch &batch, unsigned int stage);
	void FillMeshBatchMaterial(MeshBatch *batch, Priston::Render::EffectMaterialGroup *materialGroup, int materialIndex);
	struct MeshLodInput;
	struct MeshLodLevels;
	// Classic terrain shades with its collision planes: one flat normal per
	// triangle, which the sun's incidence turns into visible facets. Each
	// eligible vertex takes the corner-angle weighted mean of the eligible
	// triangle normals at its position that lie within creaseDegrees of its own;
	// sharper edges (walls, cliffs) stay crisp. Only shading changes.
	constexpr float kTerrainCreaseDegrees = 60.0f;
	void SmoothFacetedNormals(std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
		const std::vector<bool> &eligible, float creaseDegrees = kTerrainCreaseDegrees);

	class StageMesh
	{
	public:
		bool BuildFromAsset(std::shared_ptr<const smLib3d::Model> model,
			const std::filesystem::path &directory, DWORD hiddenMaterialMask = sMATS_SCRIPT_NOTVIEW);
		bool SetData(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches);
		void Clear();

		bool Empty() const { return vertices_.empty() || indices_.empty(); }
		const std::vector<WorldVertex> &Vertices() const { return vertices_; }
		const std::vector<unsigned int> &Indices() const { return indices_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }
		MeshLodInput LodInput() const;
		// Appends generated levels once; the mesh must be uploaded again afterwards.
		bool ApplyLods(const MeshLodLevels &levels);

	private:
		std::vector<WorldVertex> vertices_;
		std::vector<unsigned int> indices_;
		std::vector<MeshBatch> batches_;
	};

	class ActorFrameMesh
	{
	public:
		// Accept validated topology once; deformation may subsequently change only
		// vertex attributes. Callers must recreate GPU resources after SetData.
		bool SetData(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches);
		// Builds immutable topology once. Pose updates reuse vertex and scratch storage.
		void InitializeAsset(std::shared_ptr<const smLib3d::Model> model,
			const std::filesystem::path &directory, const std::vector<smLib3d::Index> *meshes = nullptr,
			DWORD hiddenMaterialMask = sMATS_SCRIPT_NOTVIEW);
		void UpdateAssetPose(const smLib3d::Pose &pose, const POINT3D *lightDirection = nullptr,
			double presentationScale = 1);
		// Uses the already selected topology and material UVs. False means GPU
		// limits require CPU skinning; no influence or mesh is discarded.
		bool BuildSkinningSource(std::vector<SkinnedVertex> &vertices, std::vector<SkinningNode> &nodes) const;
		const std::shared_ptr<const smLib3d::Model> &AssetSource() const { return asset_; }
		std::uint64_t AssetTopologyRevision() const { return assetTopologyRevision_; }
		// Rest-pose input with joint-band locks; call before any pose update.
		// Empty for meshes without an asset source.
		MeshLodInput LodInput() const;
		// Appends generated levels once and starts a new topology revision.
		bool ApplyLods(const MeshLodLevels &levels);
		// Copy submitted topology into reusable storage and transform its vertices.
		// Source must be a different mesh; invalid/singular transforms return false.
		bool UpdateTransformed(const ActorFrameMesh &source, const smLib3d::Matrix &transform);
		WorldVertex *DeformedVertices()
		{
			return vertices_.data();
		}
		void Clear();

		bool Empty() const { return vertices_.empty() || indices_.empty(); }
		const std::vector<WorldVertex> &Vertices() const { return vertices_; }
		const std::vector<unsigned int> &Indices() const { return indices_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

	private:
		// Terrain regroups a rest-pose build and takes over its vertices.
		friend class StageMesh;
		std::vector<WorldVertex> vertices_;
		std::vector<unsigned int> indices_;
		std::vector<MeshBatch> batches_;
		struct AssetVertex { smLib3d::Index mesh, vertex; bool authoredLighting; };
		std::shared_ptr<const smLib3d::Model> asset_;
		std::uint64_t assetTopologyRevision_ = 0;
		std::vector<AssetVertex> assetVertices_;
		std::vector<smLib3d::Vec3> assetPositions_, assetNormals_, assetLighting_;
		std::vector<smLib3d::Vec4> assetTangents_;
	};
}
}
