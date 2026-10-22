#pragma once

#include <array>
#include <tuple>
#include <unordered_map>

#include <d3d11.h>
#include <vector>

#include "render/resources/ConstantBufferCache.h"
#include "render/shared/ShadowPassBindings.h"
#include "render/shared/SkinningPaletteCache.h"
#include "render/shared/LightClusters.h"
#include "render/scene/ClipVolume.h"

#include "render/backends/d3d11/D3D11EnvironmentProbe.h"
#include "render/backends/d3d11/D3D11Mesh.h"
#include "render/backends/d3d11/D3D11SkinnedGeometry.h"
#include "render/scene/ShadowBatchState.h"
#include "render/scene/WorldBatchState.h"

namespace Priston
{
namespace Render
{
	using D3D11BatchTextureSet = BatchTextureSet<ID3D11ShaderResourceView *>;

	class D3D11StageRenderer
	{
	public:
		D3D11StageRenderer();
		~D3D11StageRenderer();

		bool Initialize(ID3D11Device *device);
		void Shutdown();
		// Start after retiring the previous frame's submissions, before replay.
		void BeginFrame() noexcept { paletteCache_.BeginFrame(); }

		void Draw(
			ID3D11DeviceContext *context,
			const D3D11Mesh &mesh,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const std::vector<WorldBatchState> &batches,
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0);

		// Native GPU deformation blends up to four palette entries per vertex.
		// Palette bytes are the transpose of the native column-vector matrices
		// under HLSL row-major compilation; normalMatrices stores inverse-transpose rows.
		void DrawSkinned(
			ID3D11DeviceContext *context,
			ID3D11Buffer *vertexBuffer,
			ID3D11Buffer *indexBuffer,
			const std::vector<WorldBatchState> &batches,
			const float *palette,
			const ActorNormalMatrix *normalMatrices,
			int boneCount,
			const StageShaderConstants &constants,
			const FramePointLights &frameLights,
			const float worldAnchor[3],
			bool depthWriteEnabled,
			const std::vector<D3D11BatchTextureSet> *batchTextures = 0,
			std::uint64_t poseRevision = 0);

		void SetShadowTextures(ID3D11ShaderResourceView *const *views);
		void DrawSkinnedShadow(ID3D11DeviceContext* context, const D3D11SkinnedGeometry& geometry,
			const std::vector<ShadowBatchState>& batches, const float* palette, int boneCount,
			const StageShaderConstants& constants, const std::vector<D3D11BatchTextureSet>* textures = nullptr,
			std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup>* groups = nullptr,
			const ShadowCascadeReplay* cascadeReplay = nullptr, const float* previousPalette = nullptr)
		{ DrawSkinnedShadow(context, geometry.vertexBuffer, geometry.indexBuffer,
			batches, palette, boneCount, constants, textures, poseRevision, groups, cascadeReplay, previousPalette); }
		void DrawSkinned(ID3D11DeviceContext* context, const D3D11SkinnedGeometry& geometry,
			const std::vector<WorldBatchState>& batches, const float* palette,
			const ActorNormalMatrix* lighting, int boneCount, const StageShaderConstants& constants,
			const FramePointLights& lights, const float anchor[3], bool depthWrite,
			const std::vector<D3D11BatchTextureSet>* textures = nullptr, std::uint64_t poseRevision = 0)
		{ DrawSkinned(context, geometry.vertexBuffer, geometry.indexBuffer, batches,
			palette, lighting, boneCount, constants, lights, anchor, depthWrite, textures, poseRevision); }
		void SetPointShadowTexture(ID3D11ShaderResourceView *view) { pointShadowView_ = view; }
		// Screen-space occlusion of the frame's camera depth (t16, read without a sampler).
		void SetSceneOcclusionTexture(ID3D11ShaderResourceView *view) { occlusionView_ = view; }
		// Screen-space reflections: the previous resolved scene (t17) and this
		// frame's camera depth (t18), both read without samplers.
		// The local reflection probe's specular cube (t15, sampler s15).
		void SetLocalProbe(const D3D11EnvironmentProbe *probe) { localProbeView_ = probe ? probe->Specular() : nullptr; }
		void SetScreenReflectionTextures(ID3D11ShaderResourceView *previousScene, ID3D11ShaderResourceView *depth)
		{
			reflectionViews_[0] = previousScene;
			reflectionViews_[1] = depth;
		}
		// Environment specular, irradiance and BRDF views (t12..t14, samplers s12..s14).
		void SetEnvironmentProbe(const D3D11EnvironmentProbe *probe)
		{
			environmentViews_[0] = probe ? probe->Specular() : nullptr;
			environmentViews_[1] = probe ? probe->Irradiance() : nullptr;
			environmentViews_[2] = probe ? probe->Brdf() : nullptr;
			environmentSampler_ = probe ? probe->Sampler() : nullptr;
		}
		// Culls as if front faces were clockwise, for targets rendered upside down.
		void SetMirroredWinding(bool mirrored) { mirroredWinding_ = mirrored; }
		// Until EndShadowPass only shadow-map target/viewport calls may use the context.
		// motion selects the camera depth programs, which also write each
		// surface's screen motion (render target 0); see MotionVertex.
		// cameraView culls each range as the color pass does, without the caster
		// depth bias, for the frame camera's depth.
		void BeginShadowPass(bool motion = false, bool cameraView = false) noexcept
		{
			shadowBindings_.BeginPass();
			motionPass_ = motion;
			cameraViewPass_ = cameraView;
		}
		void EndShadowPass(ID3D11DeviceContext *context);
		void DrawShadow(ID3D11DeviceContext *context, const D3D11Mesh &mesh,
			const StageShaderConstants &constants,
			const std::vector<ShadowBatchState> &shadowBatches,
			const std::vector<D3D11BatchTextureSet> *batchTextures = nullptr,
			const std::vector<ShadowBatchGroup>* groups = nullptr,
			ShadowBatchFilter filter = ShadowBatchFilter::All,
			const ShadowCascadeReplay* cascadeReplay = nullptr);
		void DrawSkinnedShadow(ID3D11DeviceContext *context,
			ID3D11Buffer *vertexBuffer, ID3D11Buffer *indexBuffer,
			const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
			int boneCount, const StageShaderConstants &constants,
			const std::vector<D3D11BatchTextureSet> *batchTextures = nullptr,
			std::uint64_t poseRevision = 0, const std::vector<ShadowBatchGroup>* groups = nullptr,
			const ShadowCascadeReplay* cascadeReplay = nullptr, const float *previousPalette = nullptr);

		const DrawStatistics &Statistics() const
		{
			return statistics_;
		}
		// Depth draws since the given shadow counters belong to the camera depth pass.
		void AttributeDepthPrepass(std::uint64_t firstShadowDraw, std::uint64_t firstShadowTriangle)
		{
			statistics_.depthPrepassDraws += statistics_.shadowDraws - firstShadowDraw;
			statistics_.depthPrepassTriangles += statistics_.shadowTriangles - firstShadowTriangle;
			statistics_.shadowDraws = firstShadowDraw;
			statistics_.shadowTriangles = firstShadowTriangle;
		}
		void ResetStatistics()
		{
			statistics_ = DrawStatistics();
		}
		void RecordShadowCascadeUpdate() { ++statistics_.shadowCascadesUpdated; }

	private:
	  DrawStatistics statistics_;
	  ConstantBufferCache<StageShaderConstants> constantCache_;
	  SkinningPaletteCache paletteCache_;
	  std::array<ID3D11Buffer*, SkinningPaletteCache::Capacity> framePaletteBuffers_{};
	  ID3D11Buffer* PrepareSkinningPalette(ID3D11DeviceContext* context, const float* palette,
		  int boneCount, std::uint64_t poseRevision);
	  std::unordered_map<unsigned, ID3D11SamplerState *> assetSamplers_;
	  // Stage samplers s0-s7: the shared anisotropic sampler for classic materials,
	  // the authored sampling of each native texture otherwise.
	  bool ResolveMaterialSamplers(ID3D11DeviceContext *, const MaterialDescriptor &,
		  ID3D11SamplerState *(&samplers)[kMaxMaterialTextureStages]);
	  bool BindShadowMaterialSampler(ID3D11DeviceContext *, const MaterialDescriptor &);
	  // Shadow maps and atlas (s8-s11) and environment probe (s12-s14).
	  void BindFixedSamplers(ID3D11DeviceContext *context);
	  bool UpdateStageConstants(ID3D11DeviceContext *context, const StageShaderConstants &data);
	  // Binds the view's clustered light list (t15) and records it in constants;
	  // false in vertex-lamp mode, which keeps per-batch light selection.
	  bool BindLightClusters(ID3D11DeviceContext *context, const FramePointLights &lights, StageShaderConstants &constants);
	  LightClusterCache lightClusters_;
	  std::array<ID3D11Buffer *, LightClusterCache::kSlots> lightClusterBuffers_{};
	  std::array<ID3D11ShaderResourceView *, LightClusterCache::kSlots> lightClusterViews_{};
	  // The same buffers as RGBA32_UINT texels (t20).
	  std::array<ID3D11ShaderResourceView *, LightClusterCache::kSlots> lightClusterTexelViews_{};
	  std::array<std::uint64_t, LightClusterCache::kSlots> lightClusterGenerations_{};
	  ShadowPassBindings<ID3D11VertexShader *, std::tuple<ID3D11Buffer *, UINT, ID3D11Buffer *>,
		  ID3D11Buffer *, ID3D11ShaderResourceView *> shadowBindings_;
	  void BindShadowPipeline(ID3D11DeviceContext *context, ID3D11InputLayout *layout,
		  ID3D11VertexShader *vertexShader, ID3D11Buffer *vertexBuffer, UINT stride,
		  ID3D11Buffer *indexBuffer, ID3D11Buffer *palette);
	  bool DrawShadowRange(ID3D11DeviceContext *context, unsigned int first, unsigned int count,
		  const StageShaderConstants &state, ID3D11ShaderResourceView *alpha, CullMode cull);
	  void ReleaseShadowAlpha(ID3D11DeviceContext *context);
	  bool VisibleBatch(const MeshBatch &batch, const ClipVolume &clipVolume)
	  {
		  ++statistics_.testedBatches;
		  if (!clipVolume.Intersects(batch))
		  {
			  ++statistics_.rejectedBatches;
			  return false;
		  }
		  return true;
	  }

		ID3D11VertexShader *vertexShader_;
		ID3D11PixelShader *pixelShader_;
		ID3D11InputLayout *inputLayout_;
		ID3D11Buffer *constantBuffer_;
		ID3D11SamplerState *sampler_;
		ID3D11RasterizerState *singleSidedRasterizerState_;
		ID3D11RasterizerState *mirroredRasterizerState_ = nullptr;
		ID3D11RasterizerState *twoSidedRasterizerState_;
		ID3D11ShaderResourceView *environmentViews_[3] = {};
		ID3D11SamplerState *environmentSampler_ = nullptr;
		bool mirroredWinding_ = false;
		ID3D11RasterizerState *SingleSided() const
		{
			return mirroredWinding_ ? mirroredRasterizerState_ : singleSidedRasterizerState_;
		}
		ID3D11BlendState *blendStates_[static_cast<int>(BlendMode::Count)];
		ID3D11DepthStencilState *depthWriteState_;
		ID3D11DepthStencilState *depthReadState_;
		ID3D11VertexShader *skinnedVertexShader_;
		ID3D11InputLayout *skinnedInputLayout_;
		ID3D11Buffer *paletteBuffer_;
		ID3D11Buffer *actorNormalsBuffer_;
		ID3D11ShaderResourceView *shadowViews_[kDirectionalShadowCascadeCount] = {};
		ID3D11ShaderResourceView *pointShadowView_ = nullptr;
		ID3D11ShaderResourceView *occlusionView_ = nullptr;
		ID3D11ShaderResourceView *reflectionViews_[2] = {};
		ID3D11ShaderResourceView *localProbeView_ = nullptr;
		ID3D11SamplerState *shadowSampler_;
		// Legacy cutout casters test mip-filtered alpha without anisotropic taps.
		ID3D11SamplerState *shadowAlphaSampler_ = nullptr;
		ID3D11VertexShader *shadowVertexShader_;
		ID3D11VertexShader *skinnedShadowVertexShader_;
		ID3D11PixelShader *shadowPixelShader_;
		ID3D11InputLayout *shadowInputLayout_;
		ID3D11InputLayout *skinnedShadowInputLayout_;
		ID3D11VertexShader *motionVertexShader_ = nullptr;
		ID3D11VertexShader *motionSkinnedVertexShader_ = nullptr;
		ID3D11PixelShader *motionPixelShader_ = nullptr;
		// PreviousBonePalette (b3) of motion casters, rewritten per draw.
		ID3D11Buffer *previousPaletteBuffer_ = nullptr;
		ID3D11BlendState *motionBlendState_ = nullptr;
		bool motionPass_ = false;
		bool cameraViewPass_ = false;
		ID3D11RasterizerState *shadowRasterizerState_;
		// Camera-view depth: back-face culled and two-sided, without bias.
		ID3D11RasterizerState *cameraViewRasterizerStates_[2] = {};
		ID3D11RasterizerState *boundShadowRasterizer_ = nullptr;
		ID3D11BlendState *shadowBlendState_;
	};
}
}
