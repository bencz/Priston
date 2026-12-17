#include "render/scene/RenderMesh.h"
#include "render/scene/RenderMath.h"
#include "render/shared/Photometry.h"
#include "render/shared/PointLightFalloff.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
	// A texture handle whose Name has an EMPTY filename component (just a folder
	// path ending in a separator, e.g. "field\\forever-fal4\\") references no real
	// file. The original engine renders nothing for a no-texture material
	// (smRend3d.cpp:4087 RenderD3D returns FALSE when TextureCounter==0); mirror
	// that by treating an empty-filename handle as "no texture" so the batch is
	// skipped instead of drawn as an opaque untextured (grey/white) surface.
	bool TextureFilenameIsEmpty(const Priston::Render::TextureReference *texture)
	{
		if(!texture || !texture->Name[0])
			return true;
		const char *name = texture->Name;
		const char *lastSep = name;
		for(const char *p = name; *p; ++p)
		{
			if(*p == '\\' || *p == '/')
				lastSep = p + 1;
		}
		return *lastSep == '\0';
	}

	bool TextureUsesOpacity(const Priston::Render::TextureReference *texture)
	{
		if(!texture)
			return false;

		// new_smCreateTexture enabled MapOpacity for every TGA. Many actor textures
		// (including Guide Ran's face/body) carry their cutout mask in the embedded
		// TGA alpha channel and therefore have no separate NameA opacity map. Keep
		// that authored legacy contract for both modern renderers; otherwise fully
		// transparent texels still write depth and hide later parts of the model.
		const char *extension = nullptr;
		for(const char *p = texture->Name; *p; ++p)
		{
			if(*p == '\\' || *p == '/')
				extension = nullptr;
			else if(*p == '.')
				extension = p;
		}
		const bool tga = extension && strlen(extension) == 4 &&
			(extension[1] == 't' || extension[1] == 'T') &&
			(extension[2] == 'g' || extension[2] == 'G') &&
			(extension[3] == 'a' || extension[3] == 'A') &&
			extension[4] == '\0';
		return texture->MapOpacity || (unsigned char)texture->NameA[0] > 1 || tga;
	}

	void FillMaterialDescriptor(Priston::Render::MeshBatch *batch, const Priston::Render::EffectMaterial *material)
	{
		batch->descriptor = Priston::Render::MaterialDescriptor{};
		for(unsigned int stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Modulate;
		}

		if(!material)
			return;
		batch->legacyMaterial = material;
		batch->descriptor.textureCount = std::min<unsigned int>(material->TextureCounter,
			Priston::Render::kMaxMaterialTextureStages);
		for(unsigned int stage = 0; stage < batch->descriptor.textureCount; ++stage)
		{
			batch->descriptor.textureFormState[stage] = material->TextureFormState[stage];
			batch->descriptor.textureOperation[stage] = Priston::Render::DecodeAssetTextureOperation(
				material->TextureStageState[stage]);
		}
		batch->descriptor.blendMode = Priston::Render::DecodeAssetBlendMode(material->BlendType);
		batch->descriptor.mapOpacity = material->MapOpacity != 0;
		batch->descriptor.animatedTexture = material->TextureType == SMTEX_TYPE_ANIMATION && material->AnimTexCounter > 0;
		batch->descriptor.cullMode = material->TwoSide ? Priston::Render::CullMode::None : Priston::Render::CullMode::Back;
		const bool occludes = Priston::Render::BlendOccludes(batch->descriptor.blendMode);
		batch->descriptor.latePass = batch->descriptor.mapOpacity || material->Transparency != 0.0f || !occludes;
		batch->descriptor.writesDepth = material->Transparency <= 0.2f && occludes;
		batch->descriptor.renderLatter = (material->MeshState & sMATS_SCRIPT_RENDLATTER) != 0;
		if((material->UseState & sMATS_SCRIPT_BLINK_COLOR) == 0)
			batch->descriptor.displacement = Priston::Render::MaterialDisplacement(material->WindMeshBottom);
	}

	void FillBatchMaterial(Priston::Render::MeshBatch *batch, Priston::Render::EffectMaterialGroup *materialGroup, int materialIndex)
	{
		if(!batch)
			return;
		batch->materialIndex = materialIndex;
		batch->legacyMaterial = nullptr;
		const Priston::Render::EffectMaterial *material = materialGroup && materialGroup->smMaterial && materialIndex >= 0 &&
			static_cast<unsigned>(materialIndex) < materialGroup->MaterialCount
			? &materialGroup->smMaterial[materialIndex] : nullptr;
		FillMaterialDescriptor(batch, material);
	}


}

namespace Priston
{
namespace Render
{
	void FillMeshBatchMaterial(MeshBatch *batch, Priston::Render::EffectMaterialGroup *materialGroup, int materialIndex)
	{
		FillBatchMaterial(batch, materialGroup, materialIndex);
	}

	const Priston::Render::TextureReference *ResolveBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned int stage)
	{
		const Priston::Render::EffectMaterial *material = batch.legacyMaterial;
		if(stage >= batch.descriptor.textureCount || stage >= kMaxMaterialTextureStages)
			return nullptr;
		if(stage == 0 && material && material->TextureType == SMTEX_TYPE_ANIMATION && material->AnimTexCounter > 0)
		{
			DWORD frame = 0;
			if(material->AnimationFrame == SMTEX_AUTOANIMATION)
			{
				DWORD shift = material->Shift_FrameSpeed;
				if(shift > 30)
					shift = 30;
				frame = (renderTime >> shift) & material->FrameMask;
			}
			else
			{
				frame = material->AnimationFrame;
			}

			if(frame >= material->AnimTexCounter)
				frame %= material->AnimTexCounter;
			return material->smAnimTexture[frame];
		}

		if(!material || TextureFilenameIsEmpty(material->smTexture[stage]))
			return nullptr;
		return material->smTexture[stage];
	}

	unsigned int BatchBaseTextureStageCount(const MeshBatch &batch)
	{
		if (batch.asset && batch.descriptor.shadingModel != ShadingModel::Priston)
			return batch.descriptor.textureCount;
		unsigned int count = std::min(batch.descriptor.textureCount, kMaxMaterialTextureStages);
		for(unsigned int stage = 1; stage < count; ++stage)
		{
			const Priston::Render::TextureReference *texture = ResolveBatchTexture(batch, 0, stage);
			const auto *assetTexture = ResolveAssetBatchTexture(batch, 0, stage);
			if(batch.asset ? !assetTexture || assetTexture->alphaCoverage : !texture || TextureUsesOpacity(texture))
				return stage;
		}
		return count;
	}

	int BatchSecondaryOpacityStage(const MeshBatch &batch)
	{
		if (batch.asset && batch.descriptor.shadingModel != ShadingModel::Priston)
			return -1;
		const unsigned int count = std::min(batch.descriptor.textureCount, kMaxMaterialTextureStages);
		for(unsigned int stage = 1; stage < count; ++stage)
		{
			const Priston::Render::TextureReference *texture = ResolveBatchTexture(batch, 0, stage);
			const auto *assetTexture = ResolveAssetBatchTexture(batch, 0, stage);
			if(batch.asset ? !assetTexture : !texture)
				return -1;
			if(batch.asset ? assetTexture->alphaCoverage : TextureUsesOpacity(texture))
				return static_cast<int>(stage);
		}
		return -1;
	}

	bool BatchUsesAlphaTest(const MeshBatch &batch, const Priston::Render::TextureReference *texture, DWORD renderTime)
	{
		if (batch.asset && batch.descriptor.shadingModel == ShadingModel::Priston)
		{
			const auto *base = ResolveAssetBatchTexture(batch, renderTime, 0);
			return batch.descriptor.mapOpacity || (base && base->alphaCoverage);
		}
		return batch.descriptor.mapOpacity || TextureUsesOpacity(texture);
	}

	bool BatchUsesLatePass(const MeshBatch &batch)
	{
		// Exact AddRendMaterialList contract: only material opacity and non-zero
		// material transparency select the rear list. Blend mode does not reorder.
		return batch.descriptor.latePass;
	}

	bool BatchUsesRenderLatter(const MeshBatch &batch)
	{
		return batch.descriptor.renderLatter;
	}

	BlendMode BatchBlendMode(const MeshBatch &batch)
	{
		return batch.descriptor.blendMode;
	}

	bool BatchWritesDepth(const MeshBatch &batch)
	{
		// Occluding blends follow the original rule: Z-write stays ON unless
		// Transparency exceeds 0.2 (smRend3d.cpp ZWriteAuto). Alpha-tested cutouts
		// (Transparency == 0) keep writing depth so they self-occlude correctly even
		// though they are drawn in the late pass. Glow and mask blends never write it.
		return batch.descriptor.writesDepth;
	}

	void BatchTextureOffset(const MeshBatch &batch, unsigned int stage, DWORD renderTime, float *uOffset, float *vOffset)
	{
		if(uOffset)
			*uOffset = 0.0f;
		if(vOffset)
			*vOffset = 0.0f;

		unsigned int state = stage < kMaxMaterialTextureStages ? batch.descriptor.textureFormState[stage] : 0;
		if(!uOffset || !vOffset || !state)
			return;

		int wtime = (renderTime >> 6) & 0xFF;
		float fwtime = (float)wtime / 256.0f;

		if(state == smTEXSTATE_FS_SCROLL)
		{
			*uOffset = fwtime;
			return;
		}

		if(state >= smTEXSTATE_FS_SCROLL2 && state <= smTEXSTATE_FS_SCROLL10)
		{
			*uOffset = fwtime * (float)(state - (smTEXSTATE_FS_SCROLL2 - 2));
			return;
		}

		if(state >= smTEXSTATE_FS_SCROLLSLOW1 && state <= smTEXSTATE_FS_SCROLLSLOW4)
		{
			int factor = smTEXSTATE_FS_SCROLLSLOW4 - state + 4;
			int mask = 0xFFFF >> factor;
			if(mask > 0)
			{
				wtime = (renderTime >> 6) & mask;
				*uOffset = (float)wtime / (float)mask;
			}
		}
	}

	bool BatchAlphaVariesWithTime(const MeshBatch &batch, unsigned int stage)
	{
		if(stage >= kMaxMaterialTextureStages)
			return false;
		if(batch.descriptor.textureFormState[stage])
			return true;
		if(stage != 0)
			return false;
		if(batch.asset)
			return batch.descriptor.animatedTexture;
		const Priston::Render::EffectMaterial *material = batch.legacyMaterial;
		return material && material->TextureType == SMTEX_TYPE_ANIMATION && material->AnimTexCounter > 1 &&
			material->AnimationFrame == SMTEX_AUTOANIMATION;
	}

	void UpdateBatchBounds(std::vector<MeshBatch> &batches, const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices)
	{
		for (MeshBatch &batch : batches)
		{
			batch.hasBounds = false;
			if (batch.firstIndex > indices.size() || batch.indexCount > indices.size() - batch.firstIndex)
			{
				continue;
			}
			for (unsigned int offset = 0; offset < batch.indexCount; ++offset)
			{
				const unsigned int index = indices[batch.firstIndex + offset];
				if (index >= vertices.size())
				{
					batch.hasBounds = false;
					break;
				}
				const WorldVertex &vertex = vertices[index];
				const float position[3] = {vertex.x, vertex.y, vertex.z};
				for (int axis = 0; axis < 3; ++axis)
				{
					batch.boundsMin[axis] = batch.hasBounds ? std::min(batch.boundsMin[axis], position[axis]) : position[axis];
					batch.boundsMax[axis] = batch.hasBounds ? std::max(batch.boundsMax[axis], position[axis]) : position[axis];
				}
				batch.hasBounds = true;
			}
			const float reach = MaterialDisplacementReach(batch.descriptor.displacement);
			for (int axis = 0; batch.hasBounds && axis < 3; ++axis)
			{
				batch.boundsMin[axis] -= reach;
				batch.boundsMax[axis] += reach;
			}
		}
	}

	unsigned int SelectBatchPointLights(const FramePointLights &frameLights,
		const MeshBatch *batch, const float *worldAnchor,
		StageShaderConstants *constants)
	{
		if(!constants)
			return 0;

		std::memset(constants->pointLightPositionRange, 0,
			sizeof(constants->pointLightPositionRange));
		std::memset(constants->pointLightColor, 0,
			sizeof(constants->pointLightColor));
		std::memset(constants->pointLightShape, 0,
			sizeof(constants->pointLightShape));
		constants->pointLightParameters[0] = 0.0f;
		constants->pointLightParameters[2] = 0.0f;
		constants->pointLightParameters[3] = 0.0f;
		std::fill(constants->pointLightShadowSlots, constants->pointLightShadowSlots + 8, -1.0f);
		if((!batch || !batch->hasBounds) && !worldAnchor)
			return 0;

		struct Candidate
		{
			float score;
			unsigned int index;
		};
		Candidate selected[kMaxBatchPointLights] = {};
		unsigned int selectedCount = 0;
		const unsigned int frameCount = std::min(
			frameLights.count, kMaxFramePointLights);

		for(unsigned int lightIndex = 0; lightIndex < frameCount; ++lightIndex)
		{
			const RenderPointLight &light = frameLights.lights[lightIndex];
			const float range = light.positionRange[3];
			const float rangeSquared = range * range;
			if(!(range > 0.0f) || !std::isfinite(rangeSquared) ||
				!std::isfinite(1.0f / rangeSquared))
				continue;
			bool finite = true;
			for(int component = 0; component < 4; ++component)
				finite = finite && std::isfinite(light.positionRange[component]) &&
					std::isfinite(light.color[component]);
			if(!finite)
				continue;

			float distanceSquared = 0.0f;
			for(int axis = 0; axis < 3; ++axis)
			{
				float distance = 0.0f;
				if((!batch || !batch->hasBounds) && worldAnchor)
					distance = worldAnchor[axis] - light.positionRange[axis];
				else if(light.positionRange[axis] < batch->boundsMin[axis])
					distance = batch->boundsMin[axis] - light.positionRange[axis];
				else if(light.positionRange[axis] > batch->boundsMax[axis])
					distance = light.positionRange[axis] - batch->boundsMax[axis];
				distanceSquared += distance * distance;
			}

			if(distanceSquared >= rangeSquared)
				continue;
			const float score = PointLightStrength(light, distanceSquared);

			unsigned int insertion = selectedCount;
			while(insertion > 0 && score > selected[insertion - 1].score)
				--insertion;
			if(insertion >= kMaxBatchPointLights)
				continue;
			const unsigned int moveEnd = std::min(selectedCount, kMaxBatchPointLights - 1);
			for(unsigned int move = moveEnd; move > insertion; --move)
				selected[move] = selected[move - 1];
			selected[insertion] = {score, lightIndex};
			if(selectedCount < kMaxBatchPointLights)
				++selectedCount;
		}

		for(unsigned int output = 0; output < selectedCount; ++output)
		{
			const RenderPointLight &light = frameLights.lights[selected[output].index];
			std::memcpy(constants->pointLightPositionRange[output],
				light.positionRange, sizeof(light.positionRange));
			constants->pointLightPositionRange[output][3] =
				1.0f / (light.positionRange[3] * light.positionRange[3]);
			std::memcpy(constants->pointLightColor[output],
				light.color, sizeof(light.color));
			Photometry::PointLightLevel(light.color, constants->pointLightLevel[output]);
			constants->pointLightShape[output][0] = light.photometric ? 1.0f : 0.0f;
			constants->pointLightShape[output][1] = light.sourceRadius;
			if(light.castsShadow)
			{
				// Provenance is independent of atlas residency. A lamp must not
				// illuminate the back of a surface when its map is out of budget.
				constants->pointLightParameters[2] += static_cast<float>(1u << output);
				for(unsigned int slot = 0; slot < kPointShadowLightCount && slot < constants->pointShadowParameters[0]; ++slot)
					if(std::equal(light.positionRange, light.positionRange + 4,
						constants->pointShadowPositionRange[slot]))
						constants->pointLightShadowSlots[output] = static_cast<float>(slot);
			}
		}
		constants->pointLightParameters[0] = static_cast<float>(selectedCount);
		return selectedCount;
	}

	void StageMesh::Clear()
	{
		std::vector<WorldVertex>().swap(vertices_);
		std::vector<unsigned int>().swap(indices_);
		std::vector<MeshBatch>().swap(batches_);
	}

	bool StageMesh::SetData(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches)
	{
		Clear();
		vertices_.swap(vertices);
		indices_.swap(indices);
		batches_.swap(batches);
		return !Empty();
	}

	bool ActorFrameMesh::SetData(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches)
	{
		Clear();
		vertices_.swap(vertices);
		indices_.swap(indices);
		batches_.swap(batches);
		return !Empty();
	}

	bool ActorFrameMesh::UpdateTransformed(const ActorFrameMesh &source, const smLib3d::Matrix &transform)
	{
		if(this == &source || source.Empty())
			return false;
		const auto inverse = smLib3d::Inverse(transform);
		if(!inverse)
			return false;
		vertices_ = source.vertices_;
		indices_ = source.indices_;
		batches_ = source.batches_;
		asset_.reset();
		assetTopologyRevision_ = 0;
		assetVertices_.clear();
		assetPositions_.clear();
		assetNormals_.clear();
		assetLighting_.clear();
		assetTangents_.clear();
		const double determinant =
			transform(0, 0) * (transform(1, 1) * transform(2, 2) - transform(1, 2) * transform(2, 1)) -
			transform(0, 1) * (transform(1, 0) * transform(2, 2) - transform(1, 2) * transform(2, 0)) +
			transform(0, 2) * (transform(1, 0) * transform(2, 1) - transform(1, 1) * transform(2, 0));
		for(auto &vertex : vertices_)
		{
			const auto position = smLib3d::TransformPoint(transform, {vertex.x, vertex.y, vertex.z});
			const auto normal = smLib3d::TransformNormal(*inverse, {vertex.nx, vertex.ny, vertex.nz});
			auto tangent = smLib3d::TransformVector(transform,
				{vertex.tangent[0], vertex.tangent[1], vertex.tangent[2]});
			tangent = smLib3d::Normalize(tangent - normal * smLib3d::Dot(normal, tangent));
			vertex.x = static_cast<float>(position.x);
			vertex.y = static_cast<float>(position.y);
			vertex.z = static_cast<float>(position.z);
			vertex.nx = static_cast<float>(normal.x);
			vertex.ny = static_cast<float>(normal.y);
			vertex.nz = static_cast<float>(normal.z);
			vertex.tangent[0] = static_cast<float>(tangent.x);
			vertex.tangent[1] = static_cast<float>(tangent.y);
			vertex.tangent[2] = static_cast<float>(tangent.z);
			if(determinant < 0) vertex.tangent[3] = -vertex.tangent[3];
			if(!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z))
				return false;
		}
		for(auto &batch : batches_)
		{
			batch.hasBounds = false;
			if(batch.legacyMaterial)
				FillMaterialDescriptor(&batch, batch.legacyMaterial);
		}
		return true;
	}

	void ActorFrameMesh::Clear()
	{
		asset_.reset();
		assetTopologyRevision_ = 0;
		assetVertices_.clear();
		assetPositions_.clear();
		assetNormals_.clear();
		assetLighting_.clear();
		assetTangents_.clear();
		vertices_.clear();
		indices_.clear();
		batches_.clear();
	}


	}
}
