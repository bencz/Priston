#include "render/scene/RenderMesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <unordered_map>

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
		batch->legacyMaterial = 0;
		batch->descriptor = Priston::Render::MaterialDescriptor{};
		for(unsigned int stage = 0; stage < Priston::Render::kMaxMaterialTextureStages; ++stage)
		{
			batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Modulate;
		}

		if(!materialGroup || !materialGroup->smMaterial || materialIndex < 0 ||
			(unsigned int)materialIndex >= materialGroup->MaterialCount)
			return;

		const smMATERIAL *material = &materialGroup->smMaterial[materialIndex];
		batch->legacyMaterial = material;
		batch->descriptor.textureCount = std::min<unsigned int>(material->TextureCounter,
			Priston::Render::kMaxMaterialTextureStages);
		for(unsigned int stage = 0; stage < batch->descriptor.textureCount; ++stage)
		{
			batch->descriptor.textureFormState[stage] = material->TextureFormState[stage];
			const auto legacyOperation = Priston::Render::DecodeAssetTextureOperation(
				material->TextureStageState[stage]);
			switch(legacyOperation)
			{
			case Priston::Render::ProjectedTextureOperation::SelectArgument1: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::SelectTexture; break;
			case Priston::Render::ProjectedTextureOperation::SelectArgument2: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::SelectCurrent; break;
			case Priston::Render::ProjectedTextureOperation::Modulate2X: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Modulate2X; break;
			case Priston::Render::ProjectedTextureOperation::Modulate4X: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Modulate4X; break;
			case Priston::Render::ProjectedTextureOperation::Add: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Add; break;
			case Priston::Render::ProjectedTextureOperation::AddSigned: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::AddSigned; break;
			case Priston::Render::ProjectedTextureOperation::AddSigned2X: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::AddSigned2X; break;
			case Priston::Render::ProjectedTextureOperation::Subtract: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Subtract; break;
			case Priston::Render::ProjectedTextureOperation::Modulate:
			default: batch->descriptor.textureOperation[stage] = Priston::Render::TextureOperation::Modulate; break;
			}
		}
		switch(material->BlendType)
		{
		case SMMAT_BLEND_ALPHA: batch->descriptor.blendMode = Priston::Render::BlendMode::Alpha; break;
		case SMMAT_BLEND_COLOR: batch->descriptor.blendMode = Priston::Render::BlendMode::Color; break;
		case SMMAT_BLEND_SHADOW: batch->descriptor.blendMode = Priston::Render::BlendMode::Shadow; break;
		case SMMAT_BLEND_LAMP: batch->descriptor.blendMode = Priston::Render::BlendMode::Additive; break;
		case SMMAT_BLEND_ADDCOLOR: batch->descriptor.blendMode = Priston::Render::BlendMode::AdditiveColor; break;
		case SMMAT_BLEND_INVSHADOW: batch->descriptor.blendMode = Priston::Render::BlendMode::InverseShadow; break;
		case SMMAT_BLEND_NONE:
		default: batch->descriptor.blendMode = Priston::Render::BlendMode::Opaque; break;
		}
		batch->descriptor.mapOpacity = material->MapOpacity != 0;
		batch->descriptor.animatedTexture = material->TextureType == SMTEX_TYPE_ANIMATION && material->AnimTexCounter > 0;
		batch->descriptor.cullMode = material->TwoSide ? Priston::Render::CullMode::None : Priston::Render::CullMode::Back;
		batch->descriptor.latePass = batch->descriptor.mapOpacity || material->Transparency != 0.0f;
		batch->descriptor.writesDepth = material->Transparency <= 0.2f;
		batch->descriptor.renderLatter = (material->MeshState & sMATS_SCRIPT_RENDLATTER) != 0;
	}

	struct StageFaceBucket
	{
		int materialIndex;
		std::vector<int> faces;
	};

	struct SkinnedVertexHash
	{
		std::size_t operator()(const Priston::Render::SkinnedVertex &vertex) const
		{
			const unsigned char *bytes = reinterpret_cast<const unsigned char *>(&vertex);
			std::size_t hash = sizeof(std::size_t) == 8
				? static_cast<std::size_t>(1469598103934665603ull)
				: static_cast<std::size_t>(2166136261u);
			const std::size_t prime = sizeof(std::size_t) == 8
				? static_cast<std::size_t>(1099511628211ull)
				: static_cast<std::size_t>(16777619u);
			for(std::size_t index = 0; index < sizeof(vertex); ++index)
				hash = (hash ^ bytes[index]) * prime;
			return hash;
		}
	};

	struct SkinnedVertexEqual
	{
		bool operator()(const Priston::Render::SkinnedVertex &left,
			const Priston::Render::SkinnedVertex &right) const
		{
			return std::memcmp(&left, &right, sizeof(left)) == 0;
		}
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
	PatternObjectSelection SelectAllPatternObjects(const smPAT3D &pattern)
	{
		PatternObjectSelection selection;
		const int count = std::max(0, std::min(pattern.nObj3d, 128));
		for(int objectIndex = 0; objectIndex < count; ++objectIndex)
			selection.Add(objectIndex);
		return selection;
	}

	void FillMeshBatchMaterial(MeshBatch *batch, smMATERIAL_GROUP *materialGroup, int materialIndex)
	{
		FillBatchMaterial(batch, materialGroup, materialIndex);
	}

	bool BuildSkinnedMeshSource(smPAT3D &pattern,
		const PatternObjectSelection &selection,
		std::vector<SkinnedVertex> *vertices,
		std::vector<unsigned int> *indices,
		std::vector<MeshBatch> *batches,
		std::vector<smOBJ3D *> *bones,
		bool *paletteOverflow)
	{
		if(!vertices || !indices || !batches || !bones || !paletteOverflow)
			return false;

		vertices->clear();
		indices->clear();
		batches->clear();
		bones->clear();
		*paletteOverflow = false;
		if(pattern.nObj3d <= 0)
			return false;

		std::size_t cornerCapacity = 0;
		for(int objectIndex = 0; objectIndex < pattern.nObj3d; ++objectIndex)
		{
			if(!selection.Contains(objectIndex))
				continue;
			const smOBJ3D *object = pattern.obj3d[objectIndex];
			if(object && object->nFace > 0)
				cornerCapacity += static_cast<std::size_t>(object->nFace) * 3;
		}
		vertices->reserve(cornerCapacity);
		indices->reserve(cornerCapacity);

		std::map<smOBJ3D *, int> boneSlots;
		std::unordered_map<SkinnedVertex, unsigned int,
			SkinnedVertexHash, SkinnedVertexEqual> uniqueVertices;
		uniqueVertices.reserve(cornerCapacity);
		int currentMaterial = -1;

		for(int objectIndex = 0; objectIndex < pattern.nObj3d; ++objectIndex)
		{
			if(!selection.Contains(objectIndex))
				continue;
			smOBJ3D *object = pattern.obj3d[objectIndex];
			if(!object || !object->Vertex || !object->Face ||
				object->nVertex <= 0 || object->nFace <= 0)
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

				const int materialIndex = face.v[3];
				if(materialIndex != currentMaterial)
				{
					MeshBatch batch{};
					batch.firstIndex = static_cast<unsigned int>(indices->size());
					FillMeshBatchMaterial(&batch, pattern.smMaterialGroup, materialIndex);
					batches->push_back(batch);
					currentMaterial = materialIndex;
				}

				for(int corner = 0; corner < 3; ++corner)
				{
					const int sourceIndex = face.v[corner];
					smOBJ3D *bone = object->Physique && object->Physique[sourceIndex]
						? object->Physique[sourceIndex] : object;
					auto boneIt = boneSlots.find(bone);
					int boneIndex = 0;
					if(boneIt == boneSlots.end())
					{
						boneIndex = static_cast<int>(bones->size());
						if(boneIndex >= static_cast<int>(kMaxSkinningBones))
						{
							*paletteOverflow = true;
							vertices->clear();
							indices->clear();
							batches->clear();
							bones->clear();
							return false;
						}
						boneSlots.emplace(bone, boneIndex);
						bones->push_back(bone);
					}
					else
					{
						boneIndex = boneIt->second;
					}

					SkinnedVertex vertex{};
					vertex.position[0] = FixedToWorld(object->Vertex[sourceIndex].x);
					vertex.position[1] = FixedToWorld(object->Vertex[sourceIndex].y);
					vertex.position[2] = FixedToWorld(object->Vertex[sourceIndex].z);
					BuildActorVertexNormal(object->Vertex[sourceIndex],
						object->HasNormalEndpoints(), vertex.normal);
					vertex.boneIndex = static_cast<float>(boneIndex);
					const smTEXLINK *textureLink = face.lpTexLink;
					for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
					{
						vertex.uv[stage][0] = textureLink ? textureLink->u[corner]
							: (stage == 0 ? face.t[corner].u : 0.0f);
						vertex.uv[stage][1] = textureLink ? textureLink->v[corner]
							: (stage == 0 ? face.t[corner].v : 0.0f);
						if(textureLink)
							textureLink = textureLink->NextTex;
					}

					const unsigned int nextIndex = static_cast<unsigned int>(vertices->size());
					const auto inserted = uniqueVertices.emplace(vertex, nextIndex);
					if(inserted.second)
						vertices->push_back(vertex);
					indices->push_back(inserted.first->second);
				}
				batches->back().indexCount += 3;
			}
		}

		return !vertices->empty() && !indices->empty();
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
		const smMATERIAL *material = batch.legacyMaterial;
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
		unsigned int count = std::min(batch.descriptor.textureCount, kMaxMaterialTextureStages);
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
		const unsigned int count = std::min(batch.descriptor.textureCount, kMaxMaterialTextureStages);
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
		// Original rule: Z-write stays ON for everything except materials whose
		// Transparency exceeds 0.2 (smRend3d.cpp ZWriteAuto). Alpha-tested cutouts
		// (Transparency == 0) keep writing depth so they self-occlude correctly even
		// though they are drawn in the late pass; only genuinely translucent surfaces
		// (Transparency > 0.2) skip the depth write to avoid order-dependent Z-fighting.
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
			constants->pointLightPositionRange[output][3] =
				1.0f / (light.positionRange[3] * light.positionRange[3]);
			std::memcpy(constants->pointLightColor[output],
				light.color, sizeof(light.color));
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

	bool StageMesh::BuildFromStage(const smSTAGE3D &stage, DWORD hiddenMaterialMask)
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
			// Invisible collision surfaces remain in smSTAGE3D for movement. They
			// must not enter color OR shadow geometry; texture names are irrelevant.
			if(stage.smMaterialGroup && stage.smMaterialGroup->smMaterial &&
				static_cast<unsigned>(materialIndex) < stage.smMaterialGroup->MaterialCount &&
				(stage.smMaterialGroup->smMaterial[materialIndex].UseState & hiddenMaterialMask))
				continue;
			StageBatchKey batchKey = BuildStageBatchKey(stage.smMaterialGroup, materialIndex);
			// SMMAT_BLEND_ALPHA is also the default for solid authored terrain.
			// Keeping all its faces in one map-wide batch selects the same eight
			// lamps everywhere, even when individual floor cells are far apart.
			if ((batchKey.blendType == SMMAT_BLEND_NONE || batchKey.blendType == SMMAT_BLEND_ALPHA) &&
				batchKey.transparency == 0 && !batchKey.renderLatter)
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

	bool ActorFrameMesh::BuildFromPattern(smPAT3D &pattern, const PatternObjectSelection &selection,
		const POINT3D &position, const POINT3D &angle,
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
			if (!selection.Contains(objectIndex))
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
