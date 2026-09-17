#include "render/backends/d3d11/D3D11ActorResources.h"

#include "core/diagnostics/Log.h"
#include "render/resources/BufferBounds.h"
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

	void D3D11ActorResources::ReleaseSkinnedGeometry()
	{
		if(skinnedGeometry_)
			skinnedGeometry_.reset();
		else
		{
			ReleaseCom(&skinnedVertexBuffer_);
			ReleaseCom(&skinnedIndexBuffer_);
		}
		skinnedVertexBuffer_ = skinnedIndexBuffer_ = nullptr;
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
		ReleaseSkinnedGeometry();
		skinnedBatches_.clear();
		skinnedBounds_.Clear();
		bones_.clear();
		paletteData_.clear();
		boneLighting_.clear();
		skinnedIndexCount_ = 0;
		skinned_ = false;
		skinnedPattern_ = 0;
		cpuPattern_ = nullptr;
		topologySelection_ = {};
		topologySelectionValid_ = false;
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

	bool D3D11ActorResources::BuildSkinnedStatic(ID3D11Device *device, smPAT3D &pattern,
		const PatternObjectSelection &selection)
	{
		paletteOverflow_ = false;
		ReleaseSkinnedGeometry();
		skinnedBatches_.clear();
		skinnedBounds_.Clear();
		bones_.clear();
		paletteData_.clear();
		boneLighting_.clear();
		skinnedIndexCount_ = 0;

		std::vector<SkinnedVertex> vertices;
		std::vector<unsigned int> indices;
		if(!BuildSkinnedMeshSource(pattern, selection, &vertices, &indices,
			&skinnedBatches_, &bones_, &paletteOverflow_))
			return false;
		skinnedBounds_.Build(vertices, indices, skinnedBatches_);

		std::uint32_t vertexByteWidth = 0;
		std::uint32_t indexByteWidth = 0;
		if(!TryD3D11ByteWidth(vertices.size(), sizeof(SkinnedVertex), &vertexByteWidth) ||
			!TryD3D11ByteWidth(indices.size(), sizeof(unsigned int), &indexByteWidth))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 skinned mesh upload skipped: buffer is too large");
			return false;
		}

		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		vertexDesc.ByteWidth = vertexByteWidth;
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA vertexData = {};
		vertexData.pSysMem = vertices.data();
		if(FAILED(device->CreateBuffer(&vertexDesc, &vertexData, &skinnedVertexBuffer_)))
			return false;

		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		indexDesc.ByteWidth = indexByteWidth;
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA indexData = {};
		indexData.pSysMem = indices.data();
		if(FAILED(device->CreateBuffer(&indexDesc, &indexData, &skinnedIndexBuffer_)))
		{
			ReleaseCom(&skinnedVertexBuffer_);
			return false;
		}

		skinnedGeometry_ = std::make_shared<D3D11SkinnedGeometry>(
			skinnedVertexBuffer_, skinnedIndexBuffer_);
		skinnedIndexCount_ = static_cast<unsigned int>(indices.size());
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
		skinnedBounds_.Update(paletteData_, skinnedBatches_);
	}

	bool D3D11ActorResources::Update(
		ID3D11Device *device,
		ID3D11DeviceContext *context,
		smPAT3D &pattern,
		const PatternObjectSelection &selection,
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

		const bool topologyChanged = !topologySelectionValid_ ||
			topologySelection_ != selection ||
			(cpuPattern_ != &pattern && (!skinned_ || skinnedPattern_ != &pattern || !skinnedVertexBuffer_));
		if (topologyChanged)
		{
			if (!BuildSkinnedStatic(device, pattern, selection))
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
			topologySelection_ = selection;
			topologySelectionValid_ = true;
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
				if (!frameMesh_.BuildFromPattern(pattern, selection, position, angle,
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
					for(unsigned int stage = 0; stage < batches[i].descriptor.textureCount && stage < kMaxMaterialTextureStages; ++stage)
					{
						const smTEXTUREHANDLE *texture = ResolveBatchTexture(batches[i], renderTime, stage);
						resolvedTextures_[i].stages[stage] = texture;
						if(texture)
							batchTextures_[i].stages[stage] = textureCache->Load(device, context, texture, this);
					}
					if (batches[i].descriptor.animatedTexture)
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
