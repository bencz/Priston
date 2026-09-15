#include "Render/RenderMesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>

namespace
{
	float FixedToWorld(int value)
	{
		return (float)value / (float)fONE;
	}

	void SetObjectLight(Priston::Render::WorldVertex *vertex,
		const smVERTEX &source, DWORD objectHead, const POINT3D &lightDirection)
	{
		smEvaluateObjectVertexLight(&source, objectHead, &lightDirection,
			vertex->light);
	}

	void CopyStageLight(Priston::Render::WorldVertex *target, const smSTAGE_VERTEX &source)
	{
		target->light[0] = source.sDef_Color[SMC_R];
		target->light[1] = source.sDef_Color[SMC_G];
		target->light[2] = source.sDef_Color[SMC_B];
		target->light[3] = source.sDef_Color[SMC_A];
	}

	void CopyTextureCoordinates(Priston::Render::WorldVertex *vertex, const smTEXLINK *link,
		int corner, float fallbackU = 0.0f, float fallbackV = 0.0f)
	{
		for(unsigned int stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			if(link)
			{
				vertex->uv[stage][0] = link->u[corner];
				vertex->uv[stage][1] = link->v[corner];
				link = link->NextTex;
			}
			else
			{
				vertex->uv[stage][0] = stage == 0 ? fallbackU : 0.0f;
				vertex->uv[stage][1] = stage == 0 ? fallbackV : 0.0f;
			}
		}
	}

	// A texture handle whose Name has an EMPTY filename component (just a folder
	// path ending in a separator, e.g. "field\\forever-fal4\\") references no real
	// file. The original engine renders nothing for a no-texture material
	// (smRend3d.cpp:4087 RenderD3D returns FALSE when TextureCounter==0); mirror
	// that by treating an empty-filename handle as "no texture" so the batch is
	// skipped instead of drawn as an opaque untextured (grey/white) surface.
	bool TextureFilenameIsEmpty(const smTEXTUREHANDLE *texture)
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

	bool TextureUsesOpacity(const smTEXTUREHANDLE *texture)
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

	void FaceNormal(const smSTAGE_FACE &face, float *nx, float *ny, float *nz)
	{
		// Legacy stage shading pairs inward face normals with a light direction
		// pointing into the surface (smSTAGE3D::SetVertexShade). Modern shaders use
		// surface-to-light directions, so convert the normal at this boundary.
		// Keep the original face data and winding intact for legacy collision.
		float x = -static_cast<float>(face.VectNormal[0]);
		float y = -static_cast<float>(face.VectNormal[1]);
		float z = -static_cast<float>(face.VectNormal[2]);
		float length = sqrtf((x * x) + (y * y) + (z * z));
		if (length <= 0.0001f)
		{
			*nx = 0.0f;
			*ny = 1.0f;
			*nz = 0.0f;
			return;
		}

		*nx = x / length;
		*ny = y / length;
		*nz = z / length;
	}

	void TriangleNormal(const Priston::Render::WorldVertex &a, const Priston::Render::WorldVertex &b, const Priston::Render::WorldVertex &c, float *nx, float *ny, float *nz)
	{
		float ux = b.x - a.x;
		float uy = b.y - a.y;
		float uz = b.z - a.z;
		float vx = c.x - a.x;
		float vy = c.y - a.y;
		float vz = c.z - a.z;

		float x = (uy * vz) - (uz * vy);
		float y = (uz * vx) - (ux * vz);
		float z = (ux * vy) - (uy * vx);
		float length = sqrtf((x * x) + (y * y) + (z * z));
		if(length <= 0.0001f)
		{
			*nx = 0.0f;
			*ny = 1.0f;
			*nz = 0.0f;
			return;
		}

		*nx = x / length;
		*ny = y / length;
		*nz = z / length;
	}

	void FillBatchMaterial(Priston::Render::MeshBatch *batch, smMATERIAL_GROUP *materialGroup, int materialIndex)
	{
		if(!batch)
			return;

		batch->materialIndex = materialIndex;
		batch->material = 0;
		batch->texture = 0;
		batch->textureCount = 0;
		for(unsigned int stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			batch->textureFormState[stage] = 0;
			batch->textureStageOperation[stage] = D3DTOP_MODULATE;
		}
		batch->blendType = 0;
		batch->transparency = 0.0f;
		batch->mapOpacity = false;
		batch->animatedTexture = false;
		batch->twoSided = false;
		batch->renderLatter = false;

		if(!materialGroup || !materialGroup->smMaterial || materialIndex < 0 ||
			(unsigned int)materialIndex >= materialGroup->MaterialCount)
			return;

		const smMATERIAL *material = &materialGroup->smMaterial[materialIndex];
		batch->material = material;
		const smTEXTUREHANDLE *baseTexture = (material->TextureCounter > 0) ? material->smTexture[0] : 0;
		if(TextureFilenameIsEmpty(baseTexture))
			baseTexture = 0;
		batch->texture = baseTexture;
		batch->textureCount = std::min<unsigned int>(material->TextureCounter,
			Priston::Render::kMaxMaterialTextureStages);
		for(unsigned int stage = 0; stage < batch->textureCount; ++stage)
		{
			batch->textureFormState[stage] = material->TextureFormState[stage];
			batch->textureStageOperation[stage] = material->TextureStageState[stage]
				? material->TextureStageState[stage] : D3DTOP_MODULATE;
		}
		batch->blendType = material->BlendType;
		batch->transparency = material->Transparency;
		batch->mapOpacity = material->MapOpacity != 0;
		batch->animatedTexture = material->TextureType == SMTEX_TYPE_ANIMATION && material->AnimTexCounter > 0;
		batch->twoSided = material->TwoSide != 0;
		batch->renderLatter = (material->MeshState & sMATS_SCRIPT_RENDLATTER) != 0;
	}

	struct StageFaceBucket
	{
		int materialIndex;
		std::vector<int> faces;
	};

	struct StageBatchKey
	{
		int cellX = 0;
		int cellZ = 0;
		const smMATERIAL *material;
		unsigned int blendType;
		int transparency;
		int mapOpacity;
		int twoSided;
		int renderLatter;

		bool operator<(const StageBatchKey &other) const
		{
			if (cellX != other.cellX)
			{
				return cellX < other.cellX;
			}
			if (cellZ != other.cellZ)
			{
				return cellZ < other.cellZ;
			}

			if(material != other.material)
				return material < other.material;
			if(blendType != other.blendType)
				return blendType < other.blendType;
			if(transparency != other.transparency)
				return transparency < other.transparency;
			if(mapOpacity != other.mapOpacity)
				return mapOpacity < other.mapOpacity;
			if(twoSided != other.twoSided)
				return twoSided < other.twoSided;
			return renderLatter < other.renderLatter;
		}
	};

	StageBatchKey BuildStageBatchKey(smMATERIAL_GROUP *materialGroup, int materialIndex)
	{
		StageBatchKey key = {};
		if(!materialGroup || !materialGroup->smMaterial || materialIndex < 0 ||
			(unsigned int)materialIndex >= materialGroup->MaterialCount)
			return key;

		const smMATERIAL *material = &materialGroup->smMaterial[materialIndex];
		key.material = material;
		key.blendType = material->BlendType;
		key.transparency = (int)(material->Transparency * 10000.0f);
		key.mapOpacity = material->MapOpacity != 0;
		key.twoSided = material->TwoSide != 0;
		key.renderLatter = (material->MeshState & sMATS_SCRIPT_RENDLATTER) != 0;
		return key;
	}
}

namespace Priston
{
namespace Render
{
	void FillMeshBatchMaterial(MeshBatch *batch, smMATERIAL_GROUP *materialGroup, int materialIndex)
	{
		FillBatchMaterial(batch, materialGroup, materialIndex);
	}

	void BuildBonePaletteMatrix(const smMATRIX &m, const POINT3D &position, float *p, float scale)
	{
		// Reproduces smOBJ3D::WorldForm exactly: rotation coefficients are scaled by
		// 1/(1<<FLOATNS); the WorldForm output swaps Y and Z (column Y uses
		// _13/_23/_33/_43, column Z uses _12/_22/_32/_42); translation folds in the
		// actor position and converts fixed->world. The resulting 16-float row-major
		// array yields the same world position under D3D11 mul(float4(pos,1),M) and
		// OpenGL M*vec4(pos,1) (GL_FALSE), so both backends share this code.
		// 'scale' scales the model about the actor's world position (its anchor): the
		// rotation/bone columns are scaled, and the bone-local translation (m._4x,
		// WITHOUT the actor position) is scaled too, then the actor position is added
		// back. scale=1 reproduces the original transform exactly.
		const float rotScale = (1.0f / (float)(1 << FLOATNS)) * scale;
		p[0] = (float)m._11 * rotScale; p[1] = (float)m._13 * rotScale; p[2] = (float)m._12 * rotScale; p[3] = 0.0f;
		p[4] = (float)m._21 * rotScale; p[5] = (float)m._23 * rotScale; p[6] = (float)m._22 * rotScale; p[7] = 0.0f;
		p[8] = (float)m._31 * rotScale; p[9] = (float)m._33 * rotScale; p[10] = (float)m._32 * rotScale; p[11] = 0.0f;
		p[12] = ((float)m._41 * scale + (float)position.x) / (float)fONE;
		p[13] = ((float)m._43 * scale + (float)position.y) / (float)fONE;
		p[14] = ((float)m._42 * scale + (float)position.z) / (float)fONE;
		p[15] = 1.0f;
	}

	const smTEXTUREHANDLE *ResolveBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned int stage)
	{
		const smMATERIAL *material = batch.material;
		if(stage >= batch.textureCount || stage >= kMaxMaterialTextureStages)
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
		unsigned int count = std::min(batch.textureCount, kMaxMaterialTextureStages);
		for(unsigned int stage = 1; stage < count; ++stage)
		{
			const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, 0, stage);
			if(!texture || TextureUsesOpacity(texture))
				return stage;
		}
		return count;
	}

	int BatchSecondaryOpacityStage(const MeshBatch &batch)
	{
		const unsigned int count = std::min(batch.textureCount, kMaxMaterialTextureStages);
		for(unsigned int stage = 1; stage < count; ++stage)
		{
			const smTEXTUREHANDLE *texture = ResolveBatchTexture(batch, 0, stage);
			if(!texture)
				return -1;
			if(TextureUsesOpacity(texture))
				return static_cast<int>(stage);
		}
		return -1;
	}

	bool BatchUsesAlphaTest(const MeshBatch &batch, const smTEXTUREHANDLE *texture)
	{
		return batch.mapOpacity || TextureUsesOpacity(texture);
	}

	bool BatchUsesLatePass(const MeshBatch &batch)
	{
		// Exact AddRendMaterialList contract: only material opacity and non-zero
		// material transparency select the rear list. Blend mode does not reorder.
		return batch.mapOpacity || batch.transparency != 0.0f;
	}

	bool BatchUsesRenderLatter(const MeshBatch &batch)
	{
		return batch.renderLatter;
	}

	int BatchBlendType(const MeshBatch &batch)
	{
		// SetD3DRendState selects the authored blend mode independently from alpha
		// testing and transparency. Invalid file data falls back to normal alpha.
		if (batch.blendType > SMMAT_BLEND_INVSHADOW)
			return SMMAT_BLEND_ALPHA;
		return static_cast<int>(batch.blendType);
	}

	bool BatchWritesDepth(const MeshBatch &batch)
	{
		// Original rule: Z-write stays ON for everything except materials whose
		// Transparency exceeds 0.2 (smRend3d.cpp ZWriteAuto). Alpha-tested cutouts
		// (Transparency == 0) keep writing depth so they self-occlude correctly even
		// though they are drawn in the late pass; only genuinely translucent surfaces
		// (Transparency > 0.2) skip the depth write to avoid order-dependent Z-fighting.
		return batch.transparency <= 0.2f;
	}

	void BatchTextureOffset(const MeshBatch &batch, unsigned int stage, DWORD renderTime, float *uOffset, float *vOffset)
	{
		if(uOffset)
			*uOffset = 0.0f;
		if(vOffset)
			*vOffset = 0.0f;

		unsigned int state = stage < kMaxMaterialTextureStages ? batch.textureFormState[stage] : 0;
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
		}
	}

	bool BatchIntersectsClip(const MeshBatch &batch, const float *matrix, bool zeroToOneDepth)
	{
		if (!batch.hasBounds)
		{
			return true;
		}
		for (int plane = 0; plane < 6; ++plane)
		{
			const int axis = plane / 2;
			const float sign = (plane & 1) ? -1.0f : 1.0f;
			const bool nearZero = zeroToOneDepth && plane == 4;
			float distance = nearZero ? matrix[14] : matrix[15] + sign * matrix[12 + axis];
			for (int component = 0; component < 3; ++component)
			{
				const float coefficient = nearZero ? matrix[component * 4 + 2] : matrix[component * 4 + 3] + sign * matrix[component * 4 + axis];
				distance += coefficient * (coefficient >= 0 ? batch.boundsMax[component] : batch.boundsMin[component]);
			}
			if (distance < -0.01f)
			{
				return false;
			}
		}
		return true;
	}

	void SelectBatchPointLights(const FramePointLights &frameLights,
		const MeshBatch *batch, const float *worldAnchor,
		StageShaderConstants *constants)
	{
		if(!constants)
			return;

		std::memset(constants->pointLightPositionRange, 0,
			sizeof(constants->pointLightPositionRange));
		std::memset(constants->pointLightColor, 0,
			sizeof(constants->pointLightColor));
		std::memset(constants->pointLightParameters, 0,
			sizeof(constants->pointLightParameters));
		if((!batch || !batch->hasBounds) && !worldAnchor)
			return;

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
			if(range <= 0.0f)
				continue;

			float distanceSquared = 0.0f;
			for(int axis = 0; axis < 3; ++axis)
			{
				float distance = 0.0f;
				if(worldAnchor)
					distance = worldAnchor[axis] - light.positionRange[axis];
				else if(light.positionRange[axis] < batch->boundsMin[axis])
					distance = batch->boundsMin[axis] - light.positionRange[axis];
				else if(light.positionRange[axis] > batch->boundsMax[axis])
					distance = light.positionRange[axis] - batch->boundsMax[axis];
				distanceSquared += distance * distance;
			}

			const float rangeSquared = range * range;
			if(distanceSquared >= rangeSquared)
				continue;
			const float strength = std::max(std::fabs(light.color[0]),
				std::max(std::fabs(light.color[1]), std::fabs(light.color[2])));
			const float score = strength * (1.0f - distanceSquared / rangeSquared);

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
			std::memcpy(constants->pointLightColor[output],
				light.color, sizeof(light.color));
		}
		constants->pointLightParameters[0] = static_cast<float>(selectedCount);
	}

	bool DecodeLegacyVertexNormal(const smVERTEX &vertex, bool endpoint, float *normal)
	{
		const double x = static_cast<double>(vertex.nx) - (endpoint ? vertex.x : 0);
		const double y = static_cast<double>(vertex.ny) - (endpoint ? vertex.y : 0);
		const double z = static_cast<double>(vertex.nz) - (endpoint ? vertex.z : 0);
		const double length = sqrt(x * x + y * y + z * z);
		if (length <= 0.0001)
		{
			normal[0] = 0.0f;
			normal[1] = 1.0f;
			normal[2] = 0.0f;
			return false;
		}
		normal[0] = static_cast<float>(x / length);
		normal[1] = static_cast<float>(y / length);
		normal[2] = static_cast<float>(z / length);
		return true;
	}

	void BuildActorVertexNormal(const smVERTEX &vertex, bool endpoint, float output[4])
	{
		const float scale = 1.0f / static_cast<float>(fONE);
		output[0] = (static_cast<float>(vertex.nx) -
			(endpoint ? static_cast<float>(vertex.x) : 0.0f)) * scale;
		output[1] = (static_cast<float>(vertex.ny) -
			(endpoint ? static_cast<float>(vertex.y) : 0.0f)) * scale;
		output[2] = (static_cast<float>(vertex.nz) -
			(endpoint ? static_cast<float>(vertex.z) : 0.0f)) * scale;
		output[3] = endpoint ? 1.0f : 0.0f;
	}

	void BuildActorBoneLighting(const smMATRIX &world, const smMATRIX &local,
		const POINT3D &lightDirection, ActorBoneLighting *output)
	{
		if(!output)
			return;

		const float fixedScale = 1.0f / static_cast<float>(fONE);
		const float lightX = static_cast<float>(lightDirection.x) * fixedScale;
		const float lightY = static_cast<float>(lightDirection.y) * fixedScale;
		const float lightZ = static_cast<float>(lightDirection.z) * fixedScale;
		const auto build = [fixedScale, lightX, lightY, lightZ](
			const smMATRIX &matrix, bool includeTranslation, float result[4])
		{
			result[0] = (static_cast<float>(matrix._11) * lightX +
				static_cast<float>(matrix._13) * lightY +
				static_cast<float>(matrix._12) * lightZ) * fixedScale;
			result[1] = (static_cast<float>(matrix._21) * lightX +
				static_cast<float>(matrix._23) * lightY +
				static_cast<float>(matrix._22) * lightZ) * fixedScale;
			result[2] = (static_cast<float>(matrix._31) * lightX +
				static_cast<float>(matrix._33) * lightY +
				static_cast<float>(matrix._32) * lightZ) * fixedScale;
			result[3] = includeTranslation
				? (static_cast<float>(matrix._41) * lightX +
					static_cast<float>(matrix._43) * lightY +
					static_cast<float>(matrix._42) * lightZ) * fixedScale
				: 0.0f;
		};

		build(world, false, output->endpointNormal);
		build(local, true, output->legacyNormal);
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

	bool StageMesh::BuildFromStage(const smSTAGE3D &stage)
	{
		Clear();

		if(!stage.Vertex || !stage.Face || stage.nVertex <= 0 || stage.nFace <= 0)
			return false;

		vertices_.reserve((size_t)stage.nFace * 3);
		indices_.reserve((size_t)stage.nFace * 3);

		std::vector<StageFaceBucket> faceBuckets;
		std::map<StageBatchKey, size_t> bucketByMaterial;
		for(int faceIndex = 0; faceIndex < stage.nFace; ++faceIndex)
		{
			const smSTAGE_FACE &face = stage.Face[faceIndex];
			bool validFace = true;
			for(int corner = 0; corner < 3; ++corner)
			{
				if(face.Vertex[corner] >= stage.nVertex)
				{
					validFace = false;
					break;
				}
			}
			if(!validFace)
				continue;

			int materialIndex = face.Vertex[3];
			StageBatchKey batchKey = BuildStageBatchKey(stage.smMaterialGroup, materialIndex);
			if (batchKey.blendType == SMMAT_BLEND_NONE && batchKey.transparency == 0)
			{
				std::int64_t x = 0;
				std::int64_t z = 0;
				for (int corner = 0; corner < 3; ++corner)
				{
					x += stage.Vertex[face.Vertex[corner]].x;
					z += stage.Vertex[face.Vertex[corner]].z;
				}
				const std::int64_t cellSize = 3LL * 512 * fONE;
				batchKey.cellX = static_cast<int>(x / cellSize);
				batchKey.cellZ = static_cast<int>(z / cellSize);
			}
			std::map<StageBatchKey, size_t>::iterator bucketIt = bucketByMaterial.find(batchKey);
			if(bucketIt == bucketByMaterial.end())
			{
				StageFaceBucket bucket;
				bucket.materialIndex = materialIndex;
				faceBuckets.push_back(bucket);
				bucketIt = bucketByMaterial.insert(std::make_pair(batchKey, faceBuckets.size() - 1)).first;
			}
			faceBuckets[bucketIt->second].faces.push_back(faceIndex);
		}

		for(size_t bucketIndex = 0; bucketIndex < faceBuckets.size(); ++bucketIndex)
		{
			const StageFaceBucket &bucket = faceBuckets[bucketIndex];
			MeshBatch batch;
			batch.firstIndex = (unsigned int)indices_.size();
			batch.indexCount = 0;
			FillBatchMaterial(&batch, stage.smMaterialGroup, bucket.materialIndex);

			for(size_t bucketFace = 0; bucketFace < bucket.faces.size(); ++bucketFace)
			{
				const smSTAGE_FACE &face = stage.Face[bucket.faces[bucketFace]];
				float nx;
				float ny;
				float nz;
				FaceNormal(face, &nx, &ny, &nz);

				unsigned int baseVertex = (unsigned int)vertices_.size();
				for(int corner = 0; corner < 3; ++corner)
				{
					const smSTAGE_VERTEX &source = stage.Vertex[face.Vertex[corner]];
					WorldVertex vertex;
					vertex.x = FixedToWorld(source.x);
					vertex.y = FixedToWorld(source.y);
					vertex.z = FixedToWorld(source.z);
					vertex.nx = nx;
					vertex.ny = ny;
					vertex.nz = nz;
					CopyStageLight(&vertex, source);
					CopyTextureCoordinates(&vertex, face.lpTexLink, corner);
					vertices_.push_back(vertex);
					indices_.push_back(baseVertex + (unsigned int)corner);
				}

				batch.indexCount += 3;
			}

			if(batch.indexCount)
				batches_.push_back(batch);
		}

		return !vertices_.empty() && !indices_.empty();
	}

	void ActorFrameMesh::Clear()
	{
		vertices_.clear();
		indices_.clear();
		batches_.clear();
	}

	bool ActorFrameMesh::BuildFromPattern(smPAT3D &pattern, const POINT3D &position, const POINT3D &angle,
		const POINT3D &lightDirection, SMotionStEndInfo *frameInfo, smPAT3D *talkPattern)
	{
		Clear();

		if(pattern.nObj3d <= 0)
			return false;

		POINT3D modelPosition = position;
		POINT3D modelAngle = angle;
		pattern.SetPosi(&modelPosition, &modelAngle);
		if(pattern.TmParent)
			pattern.TmParent->TmLastFrame = -1;
		else
			pattern.TmLastFrame = -1;

		if(talkPattern)
			pattern.SetFrame(pattern.Frame, talkPattern, frameInfo);
		else if(frameInfo)
			pattern.SetFrame(pattern.Frame, frameInfo);
		else
			pattern.SetFrame(pattern.Frame);

		int currentMaterial = -1;
		for(int objectIndex = 0; objectIndex < pattern.nObj3d; ++objectIndex)
		{
			if (!pattern.IsObjectSelected(objectIndex))
			{
				continue;
			}
			smOBJ3D *object = pattern.obj3d[objectIndex];
			if(!object || !object->Vertex || !object->Face || object->nVertex <= 0 || object->nFace <= 0)
				continue;
			worldVertexScratch_.resize((size_t)object->nVertex);
			if(!object->WorldForm(&worldVertexScratch_[0], (int)worldVertexScratch_.size()))
				continue;

			for(int faceIndex = 0; faceIndex < object->nFace; ++faceIndex)
			{
				const smFACE &face = object->Face[faceIndex];
				bool validFace = true;
				for(int corner = 0; corner < 3; ++corner)
				{
					if(face.v[corner] >= object->nVertex)
					{
						validFace = false;
						break;
					}
				}
				if(!validFace)
					continue;

				int materialIndex = face.v[3];
				if(materialIndex != currentMaterial)
				{
					MeshBatch batch;
					batch.firstIndex = (unsigned int)indices_.size();
					batch.indexCount = 0;
					FillBatchMaterial(&batch, pattern.smMaterialGroup, materialIndex);
					batches_.push_back(batch);
					currentMaterial = materialIndex;
				}

				unsigned int baseVertex = (unsigned int)vertices_.size();
				for(int corner = 0; corner < 3; ++corner)
				{
					const smVERTEX &source = worldVertexScratch_[face.v[corner]];
					WorldVertex vertex;
					vertex.x = FixedToWorld(source.x + position.x);
					vertex.y = FixedToWorld(source.y + position.y);
					vertex.z = FixedToWorld(source.z + position.z);
					vertex.nx = 0.0f;
					vertex.ny = 1.0f;
					vertex.nz = 0.0f;
					SetObjectLight(&vertex, source,
						object->HasNormalEndpoints() ? OBJ_HEAD_TYPE_NEW_NORMAL : 0,
						lightDirection);
					CopyTextureCoordinates(&vertex, face.lpTexLink, corner,
						face.t[corner].u, face.t[corner].v);
					vertices_.push_back(vertex);
					indices_.push_back(baseVertex + (unsigned int)corner);
				}

				float nx;
				float ny;
				float nz;
				TriangleNormal(vertices_[baseVertex], vertices_[baseVertex + 1], vertices_[baseVertex + 2], &nx, &ny, &nz);
				for (int corner = 0; corner < 3; ++corner)
				{
					float normal[3] = {nx, ny, nz};
					if (object->HasNormalEndpoints())
					{
						float authored[3];
						if (DecodeLegacyVertexNormal(worldVertexScratch_[face.v[corner]], true, authored))
						{
							normal[0] = authored[0];
							normal[1] = authored[1];
							normal[2] = authored[2];
						}
					}
					WorldVertex &vertex = vertices_[baseVertex + corner];
					vertex.nx = normal[0];
					vertex.ny = normal[1];
					vertex.nz = normal[2];
				}

				batches_.back().indexCount += 3;
			}
		}

		return !vertices_.empty() && !indices_.empty();
	}

	bool ActorFrameMesh::BuildFromFixedPattern(smPAT3D &pattern,
			const POINT3D &lightDirection)
		{
			Clear();

		if(pattern.nObj3d <= 0)
			return false;

		pattern.SetFixPosi();
		if(pattern.TmParent)
			pattern.TmParent->TmLastFrame = -1;
		else
			pattern.TmLastFrame = -1;
		pattern.SetFrame(pattern.Frame);

		int currentMaterial = -1;
		for(int objectIndex = 0; objectIndex < pattern.nObj3d; ++objectIndex)
		{
			if (!pattern.IsObjectSelected(objectIndex))
			{
				continue;
			}
			smOBJ3D *object = pattern.obj3d[objectIndex];
			if(!object || !object->Vertex || !object->Face || object->nVertex <= 0 || object->nFace <= 0)
				continue;
			worldVertexScratch_.resize((size_t)object->nVertex);
			if(!object->WorldForm(&worldVertexScratch_[0], (int)worldVertexScratch_.size()))
				continue;

			for(int faceIndex = 0; faceIndex < object->nFace; ++faceIndex)
			{
				const smFACE &face = object->Face[faceIndex];
				bool validFace = true;
				for(int corner = 0; corner < 3; ++corner)
				{
					if(face.v[corner] >= object->nVertex)
					{
						validFace = false;
						break;
					}
				}
				if(!validFace)
					continue;

				int materialIndex = face.v[3];
				if(materialIndex != currentMaterial)
				{
					MeshBatch batch;
					batch.firstIndex = (unsigned int)indices_.size();
					batch.indexCount = 0;
					FillBatchMaterial(&batch, pattern.smMaterialGroup, materialIndex);
					batches_.push_back(batch);
					currentMaterial = materialIndex;
				}

				unsigned int baseVertex = (unsigned int)vertices_.size();
				for(int corner = 0; corner < 3; ++corner)
				{
					const smVERTEX &source = worldVertexScratch_[face.v[corner]];
					WorldVertex vertex;
					vertex.x = FixedToWorld(source.x);
					vertex.y = FixedToWorld(source.y);
					vertex.z = FixedToWorld(source.z);
					vertex.nx = 0.0f;
					vertex.ny = 1.0f;
					vertex.nz = 0.0f;
					SetObjectLight(&vertex, source,
						object->HasNormalEndpoints() ? OBJ_HEAD_TYPE_NEW_NORMAL : 0,
						lightDirection);
					CopyTextureCoordinates(&vertex, face.lpTexLink, corner,
						face.t[corner].u, face.t[corner].v);
					vertices_.push_back(vertex);
					indices_.push_back(baseVertex + (unsigned int)corner);
				}

				float nx;
				float ny;
				float nz;
				TriangleNormal(vertices_[baseVertex], vertices_[baseVertex + 1], vertices_[baseVertex + 2], &nx, &ny, &nz);
				for (int corner = 0; corner < 3; ++corner)
				{
					float normal[3] = {nx, ny, nz};
					if (object->HasNormalEndpoints())
					{
						float authored[3];
						if (DecodeLegacyVertexNormal(worldVertexScratch_[face.v[corner]], true, authored))
						{
							normal[0] = authored[0];
							normal[1] = authored[1];
							normal[2] = authored[2];
						}
					}
					WorldVertex &vertex = vertices_[baseVertex + corner];
					vertex.nx = normal[0];
					vertex.ny = normal[1];
					vertex.nz = normal[2];
				}

				batches_.back().indexCount += 3;
			}
		}

		return !vertices_.empty() && !indices_.empty();
		}

	bool ActorFrameMesh::BuildFromStageObject(smSTAGE_OBJ3D &stageObject,
			const POINT3D &lightDirection)
		{
			Clear();

			smPAT3D *pattern = stageObject.Pattern;
			if(!pattern || pattern->nObj3d <= 0)
				return false;

			pattern->SetPosi(&stageObject.Posi, &stageObject.Angle);
			pattern->SetFixPosi();
			if(pattern->TmParent)
				pattern->TmParent->TmLastFrame = -1;
			else
				pattern->TmLastFrame = -1;
			pattern->SetFrame(pattern->Frame);

			int currentMaterial = -1;
			for(int objectIndex = 0; objectIndex < pattern->nObj3d; ++objectIndex)
			{
				smOBJ3D *object = pattern->obj3d[objectIndex];
				if(!object || !object->Vertex || !object->Face || object->nVertex <= 0 || object->nFace <= 0)
					continue;
				worldVertexScratch_.resize((size_t)object->nVertex);
				if(!object->WorldForm(&worldVertexScratch_[0], (int)worldVertexScratch_.size()))
					continue;

				for(int faceIndex = 0; faceIndex < object->nFace; ++faceIndex)
				{
					const smFACE &face = object->Face[faceIndex];
					bool validFace = true;
					for(int corner = 0; corner < 3; ++corner)
					{
						if(face.v[corner] >= object->nVertex)
						{
							validFace = false;
							break;
						}
					}
					if(!validFace)
						continue;

					int materialIndex = face.v[3];
					if(materialIndex != currentMaterial)
					{
						MeshBatch batch;
						batch.firstIndex = (unsigned int)indices_.size();
						batch.indexCount = 0;
						FillBatchMaterial(&batch, pattern->smMaterialGroup, materialIndex);
						batches_.push_back(batch);
						currentMaterial = materialIndex;
					}

					unsigned int baseVertex = (unsigned int)vertices_.size();
					for(int corner = 0; corner < 3; ++corner)
					{
						const smVERTEX &source = worldVertexScratch_[face.v[corner]];
						WorldVertex vertex;
						vertex.x = FixedToWorld(source.x);
						vertex.y = FixedToWorld(source.y);
						vertex.z = FixedToWorld(source.z);
						vertex.nx = 0.0f;
						vertex.ny = 1.0f;
						vertex.nz = 0.0f;
						SetObjectLight(&vertex, source,
							object->HasNormalEndpoints() ? OBJ_HEAD_TYPE_NEW_NORMAL : 0,
							lightDirection);
						CopyTextureCoordinates(&vertex, face.lpTexLink, corner,
							face.t[corner].u, face.t[corner].v);
						vertices_.push_back(vertex);
						indices_.push_back(baseVertex + (unsigned int)corner);
					}

					float nx;
					float ny;
					float nz;
					TriangleNormal(vertices_[baseVertex], vertices_[baseVertex + 1], vertices_[baseVertex + 2], &nx, &ny, &nz);
					for (int corner = 0; corner < 3; ++corner)
					{
						float normal[3] = {nx, ny, nz};
						if (object->HasNormalEndpoints())
						{
							float authored[3];
							if (DecodeLegacyVertexNormal(worldVertexScratch_[face.v[corner]], true, authored))
							{
								normal[0] = authored[0];
								normal[1] = authored[1];
								normal[2] = authored[2];
							}
						}
						WorldVertex &vertex = vertices_[baseVertex + corner];
						vertex.nx = normal[0];
						vertex.ny = normal[1];
						vertex.nz = normal[2];
					}

					batches_.back().indexCount += 3;
				}
			}

			return !vertices_.empty() && !indices_.empty();
		}
	}
}
