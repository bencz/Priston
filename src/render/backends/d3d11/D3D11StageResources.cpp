#include "render/backends/d3d11/D3D11StageResources.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	void D3D11StageResources::Shutdown()
	{
		if (textureOwner_)
		{
			textureOwner_->ReleaseOwner(this);
			textureOwner_ = nullptr;
		}

		mesh_.Shutdown();
		batchTextures_.clear();
		resolvedTextures_.clear();
		animatedBatchIndices_.clear();
		textureLoadCursor_ = 0;
	}

	bool D3D11StageResources::Upload(ID3D11Device *device, ID3D11DeviceContext *context, const StageMesh &stageMesh, D3D11TextureCache *textureCache)
	{
		Shutdown();

		if(!device || !context || stageMesh.Empty())
			return false;

		if(!mesh_.Upload(device, stageMesh))
			return false;

		UpdateTextures(device, context, textureCache, 0);

		unsigned int authoredTextureStages = 0;
		unsigned int multiTextureBatches = 0;
		unsigned int maximumTextureStages = 0;
		for(const MeshBatch &batch : stageMesh.Batches())
		{
			authoredTextureStages += batch.descriptor.textureCount;
			if(batch.descriptor.textureCount > 1) ++multiTextureBatches;
			if(batch.descriptor.textureCount > maximumTextureStages) maximumTextureStages = batch.descriptor.textureCount;
		}
		Log::getInstance()->output(LOG_DEBUG,
			"D3D11 stage resources uploaded: vertices=%u indices=%u batches=%u "
			"textureStages=%u multiTextureBatches=%u maximumTextureStages=%u",
			(unsigned int)stageMesh.Vertices().size(),
			(unsigned int)stageMesh.Indices().size(),
			(unsigned int)stageMesh.Batches().size(),
			authoredTextureStages, multiTextureBatches, maximumTextureStages);
		return true;
	}

	bool D3D11StageResources::UpdateTextures(ID3D11Device *device, ID3D11DeviceContext *context, D3D11TextureCache *textureCache, DWORD renderTime, bool /*loadAllPending*/)
	{
		textureOwner_ = textureCache;
		if(!device || !context || mesh_.Empty())
			return false;

		// This backend already loads all initial textures during Upload().
		const std::vector<MeshBatch> &batches = mesh_.Batches();
		bool initializeAll = batchTextures_.size() != batches.size() || resolvedTextures_.size() != batches.size();
		if(initializeAll)
		{
			batchTextures_.assign(batches.size(), D3D11BatchTextureSet{});
			resolvedTextures_.assign(batches.size(), ResolvedBatchTextureSet{});
			animatedBatchIndices_.clear();
		}

		if(!textureCache)
			return true;

		if(initializeAll)
		{
			for(size_t i = 0; i < batches.size(); ++i)
			{
				for(unsigned int stage = 0; stage < batches[i].descriptor.textureCount && stage < kMaxMaterialTextureStages; ++stage)
				{
					const smTEXTUREHANDLE *texture = ResolveBatchTexture(batches[i], renderTime, stage);
					resolvedTextures_[i].stages[stage] = texture;
					if(texture)
						batchTextures_[i].stages[stage] = textureCache->Load(device, context, texture, this);
				}
				if(batches[i].descriptor.animatedTexture)
					animatedBatchIndices_.push_back(i);
			}
			return true;
		}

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
}
}
