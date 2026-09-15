#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
	constexpr unsigned int kMaxMaterialTextureStages = 8;
	constexpr unsigned int kMaxFramePointLights = 128;
	constexpr unsigned int kMaxBatchPointLights = 8;
	// smPAT3D caps a pattern at 128 objects. Both GPU backends use the same
	// palette contract so actor eligibility cannot change with the selected API.
	constexpr unsigned int kMaxSkinningBones = 128;
	constexpr unsigned int kDirectionalShadowCascadeCount = 3;

	// Immutable object selection used by actor LODs. Model-index files select up
	// to four named objects for their high/default/low representation; carrying
	// that choice with the render resource avoids mutating a shared smPAT3D and
	// keeps the static GPU mesh valid for the lifetime of its cache entry.
	struct PatternObjectSelection
	{
		std::uint64_t words[2] = {};

		bool Contains(int objectIndex) const
		{
			return objectIndex >= 0 && objectIndex < 128 &&
				(words[static_cast<unsigned int>(objectIndex) >> 6u] &
				 (std::uint64_t{1} << (static_cast<unsigned int>(objectIndex) & 63u))) != 0;
		}
		void Add(int objectIndex)
		{
			if(objectIndex >= 0 && objectIndex < 128)
				words[static_cast<unsigned int>(objectIndex) >> 6u] |=
					std::uint64_t{1} << (static_cast<unsigned int>(objectIndex) & 63u);
		}
		bool Empty() const { return words[0] == 0 && words[1] == 0; }
		bool operator==(const PatternObjectSelection &other) const
		{
			return words[0] == other.words[0] && words[1] == other.words[1];
		}
		bool operator!=(const PatternObjectSelection &other) const { return !(*this == other); }
	};

	PatternObjectSelection SelectAllPatternObjects(const smPAT3D &pattern);

	// Backend-neutral material state consumed by the modern renderer. Legacy
	// smMATERIAL values are translated once while a mesh is built; OpenGL and
	// D3D11 never interpret Direct3D 7/8 blend or texture-operation constants in
	// the draw loop.
	enum class BlendMode : std::uint8_t
	{
		Opaque,
		Alpha,
		Color,
		Shadow,
		Additive,
		AdditiveColor,
		InverseShadow,
		Count
	};

	enum class TextureOperation : std::uint8_t
	{
		Modulate,
		SelectTexture,
		SelectCurrent,
		Modulate2X,
		Modulate4X,
		Add,
		AddSigned,
		AddSigned2X,
		Subtract
	};

	enum class CullMode : std::uint8_t
	{
		Back,
		None
	};

	template<typename TextureHandle>
	struct BatchTextureSet
	{
		TextureHandle stages[kMaxMaterialTextureStages] = {};
	};

	using ResolvedBatchTextureSet = BatchTextureSet<const smTEXTUREHANDLE *>;

	struct WorldVertex
	{
		float x;
		float y;
		float z;
		float nx;
		float ny;
		float nz;
		// Logical R,G,B,A legacy light values. Values above 255 carry the
		// fixed-function specular term and must survive GPU upload intact.
		short light[4];
		float uv[kMaxMaterialTextureStages][2];
	};

	// Backend-neutral static vertex source for GPU-skinned actors. A floating
	// palette index keeps the same input contract on OpenGL 3.3 and D3D11.
	struct SkinnedVertex
	{
		float position[3];
		float normal[4];
		float boneIndex;
		float uv[kMaxMaterialTextureStages][2];
	};
	static_assert(sizeof(SkinnedVertex) == 96,
		"Skinned vertex layout must remain identical across backends");

	struct MaterialDescriptor
	{
		unsigned int textureCount = 0;
		unsigned int textureFormState[kMaxMaterialTextureStages] = {};
		TextureOperation textureOperation[kMaxMaterialTextureStages] = {};
		BlendMode blendMode = BlendMode::Opaque;
		CullMode cullMode = CullMode::Back;
		bool mapOpacity = false;
		bool animatedTexture = false;
		bool latePass = false;
		bool writesDepth = true;
		bool renderLatter = false;
	};

	struct MeshBatch
	{
		float boundsMin[3] = {};
		float boundsMax[3] = {};
		bool hasBounds = false;
		int materialIndex;
		unsigned int firstIndex;
		unsigned int indexCount;
		// Temporary bridge for mutable legacy texture animation state. All render
		// state has already been translated into the backend-neutral descriptor.
		const smMATERIAL *legacyMaterial;
		MaterialDescriptor descriptor;
	};

	bool BuildSkinnedMeshSource(smPAT3D &pattern,
		const PatternObjectSelection &selection,
		std::vector<SkinnedVertex> *vertices,
		std::vector<unsigned int> *indices,
		std::vector<MeshBatch> *batches,
		std::vector<smOBJ3D *> *bones,
		bool *paletteOverflow);

	// Backend-neutral light data captured from smRENDER3D after the game has
	// applied its existing map, effect and day/night rules. This is render input;
	// it neither owns nor advances gameplay environment state.
	struct RenderPointLight
	{
		// xyz in floating-point world units; w is the influence range.
		float positionRange[4] = {};
		// RGB remains in the legacy signed byte domain so the shader can preserve
		// the current light authoring while the material model is modernized.
		float color[4] = {};
	};

	struct FramePointLights
	{
		RenderPointLight lights[kMaxFramePointLights] = {};
		unsigned int count = 0;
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

	// Per-bone coefficients for the two normal representations accepted by the
	// current SMD/SMB loader. The vertex shader evaluates one dot product instead
	// of receiving a second matrix palette; this keeps animated actor submissions
	// small while reproducing mWorld (endpoint) and mLocal (legacy) lighting.
	struct ActorBoneLighting
	{
		float endpointNormal[4] = {};
		float legacyNormal[4] = {};
	};
	static_assert(sizeof(ActorBoneLighting) == 32,
		"Actor bone lighting must remain two packed float4 values");

	// Shared by the OpenGL and D3D11 stage/actor shaders. Keep every member on a
	// 16-byte boundary so this structure can be uploaded directly to a D3D11
	// constant buffer and the equivalent OpenGL std140 uniform block.
	struct StageShaderConstants
	{
		float worldViewProjection[16];
		float colorAdjustment[4];
		float fogColor[4];
		float fogParameters[4];
		float colorClipParameters[4];
		float colorClipTarget[4];
		float alphaRef;
		float padding[3];
		float textureStages[kMaxMaterialTextureStages][4];
		float pointLightPositionRange[kMaxBatchPointLights][4];
		float pointLightColor[kMaxBatchPointLights][4];
		// x=selected point-light count; remaining components are reserved.
		float pointLightParameters[4];
		float lightViewProjection[kDirectionalShadowCascadeCount][16];
		// x=strength, y=receiver depth bias, z=shadow texel size,
		// w=number of valid cascades.
		float shadowParameters[4];
		// xyz are the receiver coverage limits inside the larger near/middle/far
		// caster captures; w is the normalized transition width.
		float shadowCascadeCoverage[4];
	};
	static_assert(sizeof(StageShaderConstants) == 784,
		"Stage shader constant layout must remain 16-byte packed");
	static_assert(offsetof(StageShaderConstants, textureStages) == 160 &&
		offsetof(StageShaderConstants, pointLightPositionRange) == 288 &&
		offsetof(StageShaderConstants, pointLightColor) == 416 &&
		offsetof(StageShaderConstants, pointLightParameters) == 544 &&
		offsetof(StageShaderConstants, lightViewProjection) == 560 &&
		offsetof(StageShaderConstants, shadowParameters) == 752 &&
		offsetof(StageShaderConstants, shadowCascadeCoverage) == 768,
		"Stage shader constant offsets no longer match the backend contract");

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
		std::uint64_t textureBindings = 0;
		std::uint64_t pipelineStateChanges = 0;
		std::uint64_t shadowCascadesUpdated = 0;
		std::uint64_t shadowDraws = 0;
		std::uint64_t shadowTriangles = 0;
	};

	void UpdateBatchBounds(std::vector<MeshBatch> &batches, const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices);
	bool BatchIntersectsClip(const MeshBatch &batch, const float *matrix, bool zeroToOneDepth);
	unsigned int SelectBatchPointLights(const FramePointLights &frameLights,
		const MeshBatch *batch, const float *worldAnchor,
		StageShaderConstants *constants);

	const smTEXTUREHANDLE *ResolveBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned int stage = 0);
	unsigned int BatchBaseTextureStageCount(const MeshBatch &batch);
	int BatchSecondaryOpacityStage(const MeshBatch &batch);
	bool BatchUsesAlphaTest(const MeshBatch &batch, const smTEXTUREHANDLE *texture);
	bool BatchUsesLatePass(const MeshBatch &batch);
	bool BatchUsesRenderLatter(const MeshBatch &batch);
	BlendMode BatchBlendMode(const MeshBatch &batch);
	bool BatchWritesDepth(const MeshBatch &batch);
	void BatchTextureOffset(const MeshBatch &batch, unsigned int stage, DWORD renderTime, float *uOffset, float *vOffset);
	void FillMeshBatchMaterial(MeshBatch *batch, smMATERIAL_GROUP *materialGroup, int materialIndex);
	// NEW_NORMAL stores a point (position + normal); older objects store a vector.
	// Returns false for a zero normal, allowing the caller to use a geometric fallback.
	bool DecodeLegacyVertexNormal(const smVERTEX &vertex, bool endpoint, float *normal);
	void BuildActorVertexNormal(const smVERTEX &vertex, bool endpoint, float output[4]);
	void BuildActorBoneLighting(const smMATRIX &world, const smMATRIX &local,
		const POINT3D &lightDirection, ActorBoneLighting *output);

	// Builds one bone-palette matrix (16 floats) for GPU skinning that reproduces
	// smOBJ3D::WorldForm's per-vertex transform for the given bone world matrix and
	// actor position. The layout works for both D3D11 (mul(float4(pos,1), M)) and
	// OpenGL (M * vec4(pos,1)) with the same array. Shared so both backends stay
	// numerically identical.
	void BuildBonePaletteMatrix(const smMATRIX &boneWorld, const POINT3D &position, float *outMatrix16, float scale = 1.0f);

	class StageMesh
	{
	public:
		bool BuildFromStage(const smSTAGE3D &stage);
		bool SetData(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches);
		void Clear();

		bool Empty() const { return vertices_.empty() || indices_.empty(); }
		const std::vector<WorldVertex> &Vertices() const { return vertices_; }
		const std::vector<unsigned int> &Indices() const { return indices_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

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
		WorldVertex *DeformedVertices()
		{
			return vertices_.data();
		}
		bool BuildFromPattern(smPAT3D &pattern, const PatternObjectSelection &selection,
			const POINT3D &position, const POINT3D &angle,
			const POINT3D &lightDirection, SMotionStEndInfo *frameInfo,
			smPAT3D *talkPattern = nullptr);
		bool BuildFromFixedPattern(smPAT3D &pattern, const POINT3D &lightDirection);
		bool BuildFromStageObject(smSTAGE_OBJ3D &stageObject, const POINT3D &lightDirection);
		void Clear();

		bool Empty() const { return vertices_.empty() || indices_.empty(); }
		const std::vector<WorldVertex> &Vertices() const { return vertices_; }
		const std::vector<unsigned int> &Indices() const { return indices_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

	private:
		std::vector<WorldVertex> vertices_;
		std::vector<unsigned int> indices_;
		std::vector<MeshBatch> batches_;
		std::vector<smVERTEX> worldVertexScratch_;
	};
}
}
