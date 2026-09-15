#include "Render/d3d/D3D11ActorResources.h"

#include <map>

#include "smLib3d/smType.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		bool SamePoint(const POINT3D &a, const POINT3D &b)
		{
			return a.x == b.x && a.y == b.y && a.z == b.z;
		}

		DWORD FrameInfoStart(SMotionStEndInfo *frameInfo)
		{
			return frameInfo ? frameInfo->StartFrame : 0;
		}

		DWORD FrameInfoEnd(SMotionStEndInfo *frameInfo)
		{
			return frameInfo ? frameInfo->EndFrame : 0;
		}

		float FixedToWorldF(int value)
		{
			return (float)value / (float)fONE;
		}

		template <typename T>
		void ReleaseCom(T **value)
		{
			if(value && *value)
			{
				(*value)->Release();
				*value = 0;
			}
		}
	}

	D3D11ActorResources::D3D11ActorResources() :
		lastPattern_(0),
		lastFrame_(-1),
		lastPosition_({ 0, 0, 0 }),
		lastAngle_({ 0, 0, 0 }),
		lastLightDirection_({ 0, 0, 0 }),
		lastFrameInfoStart_(0),
		lastFrameInfoEnd_(0),
		skinned_(false),
		skinnedVertexBuffer_(0),
		skinnedIndexBuffer_(0),
		skinnedIndexCount_(0),
		skinnedPattern_(0)
	{
	}

	void D3D11ActorResources::Shutdown()
	{
		if (textureOwner_)
		{
			textureOwner_->ReleaseOwner(this);
			textureOwner_ = nullptr;
		}

		mesh_.Shutdown();
		frameMesh_.Clear();
		batchTextures_.clear();
		resolvedTextures_.clear();
		animatedBatchIndices_.clear();
		ReleaseCom(&skinnedVertexBuffer_);
		ReleaseCom(&skinnedIndexBuffer_);
		skinnedBatches_.clear();
		bones_.clear();
		paletteData_.clear();
		boneLighting_.clear();
		skinnedIndexCount_ = 0;
		skinned_ = false;
		skinnedPattern_ = 0;
		cpuPattern_ = nullptr;
		paletteOverflow_ = false;
		MarkDirty();
	}

	bool D3D11ActorResources::UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context,
		const ActorFrameMesh &mesh, DWORD renderTime, D3D11TextureCache *textureCache)
	{
		const bool initializeTextures = mesh_.Empty();
		skinned_ = false;
		if (!mesh_.UpdateDeformed(device, context, mesh))
		{
			return false;
		}
		return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, initializeTextures);
	}

	bool D3D11ActorResources::BuildSkinnedStatic(ID3D11Device *device, smPAT3D &pattern)
	{
		paletteOverflow_ = false;
		ReleaseCom(&skinnedVertexBuffer_);
		ReleaseCom(&skinnedIndexBuffer_);
		skinnedBatches_.clear();
		bones_.clear();
		paletteData_.clear();
		boneLighting_.clear();
		skinnedIndexCount_ = 0;

		if(pattern.nObj3d <= 0)
			return false;

		std::vector<SkinnedVertex> vertices;
		std::vector<unsigned int> indices;
		std::map<smOBJ3D *, int> boneSlot;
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
					batch.firstIndex = (unsigned int)indices.size();
					batch.indexCount = 0;
					FillMeshBatchMaterial(&batch, pattern.smMaterialGroup, materialIndex);
					skinnedBatches_.push_back(batch);
					currentMaterial = materialIndex;
				}

				unsigned int baseVertex = (unsigned int)vertices.size();
				for(int corner = 0; corner < 3; ++corner)
				{
					int origVertex = face.v[corner];

					// Which bone transforms this vertex: the per-vertex physique bone
					// for skinned objects, else the object itself (rigid). This mirrors
					// the matrix selection in smOBJ3D::WorldForm (position uses mWorld).
					smOBJ3D *bone = (object->Physique && object->Physique[origVertex]) ? object->Physique[origVertex] : object;

					int boneIndex;
					std::map<smOBJ3D *, int>::iterator it = boneSlot.find(bone);
					if(it == boneSlot.end())
					{
						boneIndex = (int)bones_.size();
						if(boneIndex < static_cast<int>(kMaxSkinningBones))
						{
							boneSlot.insert(std::make_pair(bone, boneIndex));
							bones_.push_back(bone);
						}
						else
						{
							paletteOverflow_ = true;
							skinnedBatches_.clear();
							bones_.clear();
							return false;
						}
					}
					else
					{
						boneIndex = it->second;
					}

					SkinnedVertex vertex;
					vertex.position[0] = FixedToWorldF(object->Vertex[origVertex].x);
					vertex.position[1] = FixedToWorldF(object->Vertex[origVertex].y);
					vertex.position[2] = FixedToWorldF(object->Vertex[origVertex].z);
					BuildActorVertexNormal(object->Vertex[origVertex],
						object->HasNormalEndpoints(), vertex.normal);
					vertex.boneIndex = (unsigned int)boneIndex;
					const smTEXLINK *textureLink = face.lpTexLink;
					for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
					{
						vertex.uv[stage][0] = textureLink ? textureLink->u[corner]
							: (stage == 0 ? face.t[corner].u : 0.0f);
						vertex.uv[stage][1] = textureLink ? textureLink->v[corner]
							: (stage == 0 ? face.t[corner].v : 0.0f);
						if(textureLink) textureLink = textureLink->NextTex;
					}

					vertices.push_back(vertex);
					indices.push_back(baseVertex + (unsigned int)corner);
				}

				skinnedBatches_.back().indexCount += 3;
			}
		}

		if(vertices.empty() || indices.empty())
			return false;

		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		vertexDesc.ByteWidth = (UINT)(vertices.size() * sizeof(SkinnedVertex));
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA vertexData = {};
		vertexData.pSysMem = &vertices[0];
		if(FAILED(device->CreateBuffer(&vertexDesc, &vertexData, &skinnedVertexBuffer_)))
			return false;

		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		indexDesc.ByteWidth = (UINT)(indices.size() * sizeof(unsigned int));
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA indexData = {};
		indexData.pSysMem = &indices[0];
		if(FAILED(device->CreateBuffer(&indexDesc, &indexData, &skinnedIndexBuffer_)))
		{
			ReleaseCom(&skinnedVertexBuffer_);
			return false;
		}

		skinnedIndexCount_ = (unsigned int)indices.size();
		paletteData_.assign(bones_.size() * 16, 0.0f);
		boneLighting_.assign(bones_.size(), ActorBoneLighting{});
		return true;
	}

	void D3D11ActorResources::GatherPalette(smPAT3D &pattern, const POINT3D &position, const POINT3D &angle,
		const POINT3D &lightDirection, SMotionStEndInfo *frameInfo, smPAT3D *talkPattern)
	{
		// Run the same animation evaluation the CPU path (ActorFrameMesh::
		// BuildFromPattern) performed, so every bone's mWorld is current.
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

		if(paletteData_.size() != bones_.size() * 16)
			paletteData_.assign(bones_.size() * 16, 0.0f);
		if(boneLighting_.size() != bones_.size())
			boneLighting_.assign(bones_.size(), ActorBoneLighting{});

		for(size_t b = 0; b < bones_.size(); ++b)
		{
			BuildBonePaletteMatrix(bones_[b]->mWorld, position, &paletteData_[b * 16], renderScale_);
			BuildActorBoneLighting(bones_[b]->mWorld, bones_[b]->mLocal,
				lightDirection, &boneLighting_[b]);
		}
	}

	bool D3D11ActorResources::Update(
		ID3D11Device *device,
		ID3D11DeviceContext *context,
		smPAT3D &pattern,
		const POINT3D &position,
		const POINT3D &angle,
		const POINT3D &lightDirection,
		SMotionStEndInfo *frameInfo,
		smPAT3D *talkPattern,
		DWORD renderTime,
		D3D11TextureCache *textureCache)
	{
		if(!device || !context)
			return false;

		DWORD frameInfoStart = FrameInfoStart(frameInfo);
		DWORD frameInfoEnd = FrameInfoEnd(frameInfo);

		if (cpuPattern_ != &pattern && (!skinned_ || skinnedPattern_ != &pattern || !skinnedVertexBuffer_))
		{
			if (!BuildSkinnedStatic(device, pattern))
			{
				skinned_ = false;
				if (!paletteOverflow_)
				{
					return false;
				}
				cpuPattern_ = &pattern;
			}
			else
			{
				skinned_ = true;
				skinnedPattern_ = &pattern;
				cpuPattern_ = nullptr;
			}
			MarkDirty();
		}
		if (cpuPattern_ == &pattern)
		{
			const bool initialize = lastPattern_ != &pattern || mesh_.Empty();
			const bool changed = initialize || lastFrame_ != pattern.Frame || !SamePoint(lastPosition_, position)
				|| !SamePoint(lastAngle_, angle) || lastFrameInfoStart_ != frameInfoStart || lastFrameInfoEnd_ != frameInfoEnd
				|| !SamePoint(lastLightDirection_, lightDirection) || lastRenderScale_ != renderScale_ || talkPattern != nullptr;
			if (changed)
			{
				if (!frameMesh_.BuildFromPattern(pattern, position, angle,
					lightDirection, frameInfo, talkPattern))
				{
					return false;
				}
				WorldVertex *vertices = frameMesh_.DeformedVertices();
				for (std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
				{
					WorldVertex &vertex = vertices[index];
					vertex.x = FixedToWorldF(position.x) + (vertex.x - FixedToWorldF(position.x)) * renderScale_;
					vertex.y = FixedToWorldF(position.y) + (vertex.y - FixedToWorldF(position.y)) * renderScale_;
					vertex.z = FixedToWorldF(position.z) + (vertex.z - FixedToWorldF(position.z)) * renderScale_;
				}
				if (!mesh_.UpdateDynamic(device, context, frameMesh_))
				{
					return false;
				}
				lastPattern_ = &pattern;
				lastFrame_ = pattern.Frame;
				lastPosition_ = position;
				lastAngle_ = angle;
				lastLightDirection_ = lightDirection;
				lastFrameInfoStart_ = frameInfoStart;
				lastFrameInfoEnd_ = frameInfoEnd;
				lastRenderScale_ = renderScale_;
			}
			return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, initialize);
		}
		if (lastPattern_ != &pattern)
		{
			GatherPalette(pattern, position, angle, lightDirection, frameInfo, talkPattern);
			lastPattern_ = &pattern;
			lastFrame_ = pattern.Frame;
			lastPosition_ = position;
			lastAngle_ = angle;
			lastLightDirection_ = lightDirection;
			lastFrameInfoStart_ = frameInfoStart;
			lastFrameInfoEnd_ = frameInfoEnd;
			lastRenderScale_ = renderScale_;
			return UpdateTextures(device, context, skinnedBatches_, renderTime, textureCache, true);
		}

		bool poseChanged =
			lastFrame_ != pattern.Frame ||
			!SamePoint(lastPosition_, position) ||
			!SamePoint(lastAngle_, angle) ||
			!SamePoint(lastLightDirection_, lightDirection) ||
			lastFrameInfoStart_ != frameInfoStart ||
			lastFrameInfoEnd_ != frameInfoEnd ||
			lastRenderScale_ != renderScale_ ||
			talkPattern != nullptr;

		if(poseChanged)
		{
			GatherPalette(pattern, position, angle, lightDirection, frameInfo, talkPattern);
			lastFrame_ = pattern.Frame;
			lastPosition_ = position;
			lastAngle_ = angle;
			lastLightDirection_ = lightDirection;
			lastFrameInfoStart_ = frameInfoStart;
			lastFrameInfoEnd_ = frameInfoEnd;
			lastRenderScale_ = renderScale_;
		}

		return UpdateTextures(device, context, skinnedBatches_, renderTime, textureCache, false);
	}

	bool D3D11ActorResources::UpdateFixedPattern(
			ID3D11Device *device,
			ID3D11DeviceContext *context,
			smPAT3D &pattern,
			const POINT3D &lightDirection,
			DWORD renderTime,
			D3D11TextureCache *textureCache)
	{
		if(!device || !context)
			return false;

		skinned_ = false;
		if(lastPattern_ == &pattern &&
			lastFrame_ == pattern.Frame &&
			SamePoint(lastLightDirection_, lightDirection) &&
			lastRenderScale_ == renderScale_ &&
			!mesh_.Empty())
		{
			return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, false);
		}

		if(!frameMesh_.BuildFromFixedPattern(pattern, lightDirection))
			return false;
		WorldVertex *fixedVertices = frameMesh_.DeformedVertices();
		for(std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
		{
			WorldVertex &vertex = fixedVertices[index];
			vertex.x *= renderScale_;
			vertex.y *= renderScale_;
			vertex.z *= renderScale_;
		}

		if(!mesh_.UpdateDynamic(device, context, frameMesh_))
			return false;

		lastPattern_ = &pattern;
		lastFrame_ = pattern.Frame;
		lastPosition_ = { 0, 0, 0 };
		lastAngle_ = { 0, 0, 0 };
		lastLightDirection_ = lightDirection;
		lastRenderScale_ = renderScale_;
		lastFrameInfoStart_ = 0;
		lastFrameInfoEnd_ = 0;
		return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, true);
	}

	bool D3D11ActorResources::UpdateStageObject(
		ID3D11Device *device,
		ID3D11DeviceContext *context,
		smSTAGE_OBJ3D &stageObject,
		const POINT3D &lightDirection,
		DWORD renderTime,
		D3D11TextureCache *textureCache)
		{
			if(!device || !context || !stageObject.Pattern)
				return false;

			smPAT3D &pattern = *stageObject.Pattern;
			skinned_ = false;
			if(lastPattern_ == &pattern &&
				lastFrame_ == pattern.Frame &&
				SamePoint(lastPosition_, stageObject.Posi) &&
				SamePoint(lastAngle_, stageObject.Angle) &&
				SamePoint(lastLightDirection_, lightDirection) &&
				lastRenderScale_ == renderScale_ &&
				!mesh_.Empty())
			{
				return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, false);
			}

			if(!frameMesh_.BuildFromStageObject(stageObject, lightDirection))
				return false;
			const float anchorX = FixedToWorldF(stageObject.Posi.x);
			const float anchorY = FixedToWorldF(stageObject.Posi.y);
			const float anchorZ = FixedToWorldF(stageObject.Posi.z);
			WorldVertex *stageVertices = frameMesh_.DeformedVertices();
			for(std::size_t index = 0; index < frameMesh_.Vertices().size(); ++index)
			{
				WorldVertex &vertex = stageVertices[index];
				vertex.x = anchorX + (vertex.x - anchorX) * renderScale_;
				vertex.y = anchorY + (vertex.y - anchorY) * renderScale_;
				vertex.z = anchorZ + (vertex.z - anchorZ) * renderScale_;
			}

			if(!mesh_.UpdateDynamic(device, context, frameMesh_))
				return false;

			lastPattern_ = &pattern;
			lastFrame_ = pattern.Frame;
			lastPosition_ = stageObject.Posi;
			lastAngle_ = stageObject.Angle;
			lastLightDirection_ = lightDirection;
			lastRenderScale_ = renderScale_;
			lastFrameInfoStart_ = 0;
			lastFrameInfoEnd_ = 0;
			return UpdateTextures(device, context, mesh_.Batches(), renderTime, textureCache, true);
		}

		bool D3D11ActorResources::UpdateTextures(ID3D11Device *device, ID3D11DeviceContext *context, const std::vector<MeshBatch> &batches, DWORD renderTime, D3D11TextureCache *textureCache, bool initializeAll)
		{
			textureOwner_ = textureCache;
			if (initializeAll || batchTextures_.size() != batches.size() || resolvedTextures_.size() != batches.size())
			{
				batchTextures_.assign(batches.size(), D3D11BatchTextureSet{});
				resolvedTextures_.assign(batches.size(), ResolvedBatchTextureSet{});
				animatedBatchIndices_.clear();

				if (!textureCache)
				{
					return true;
				}

				for (size_t i = 0; i < batches.size(); ++i)
				{
					for(unsigned int stage = 0; stage < batches[i].textureCount && stage < kMaxMaterialTextureStages; ++stage)
					{
						const smTEXTUREHANDLE *texture = ResolveBatchTexture(batches[i], renderTime, stage);
						resolvedTextures_[i].stages[stage] = texture;
						if(texture)
							batchTextures_[i].stages[stage] = textureCache->Load(device, context, texture, this);
					}
					if (batches[i].animatedTexture)
					{
						animatedBatchIndices_.push_back(i);
					}
				}
				return true;
			}

		if(!textureCache)
			return true;

		for(size_t listIndex = 0; listIndex < animatedBatchIndices_.size(); ++listIndex)
		{
			size_t batchIndex = animatedBatchIndices_[listIndex];
			if(batchIndex >= batches.size())
				continue;

			const smTEXTUREHANDLE *texture = ResolveBatchTexture(batches[batchIndex], renderTime, 0);
			if(texture != resolvedTextures_[batchIndex].stages[0])
			{
				resolvedTextures_[batchIndex].stages[0] = texture;
				batchTextures_[batchIndex].stages[0] = texture ? textureCache->Load(device, context, texture, this) : 0;
			}
		}

		return true;
	}

	void D3D11ActorResources::MarkDirty()
	{
		lastPattern_ = 0;
		lastFrame_ = -1;
		lastPosition_ = { 0, 0, 0 };
		lastAngle_ = { 0, 0, 0 };
		lastLightDirection_ = { 0, 0, 0 };
		lastFrameInfoStart_ = 0;
		lastFrameInfoEnd_ = 0;
	}
}
}
