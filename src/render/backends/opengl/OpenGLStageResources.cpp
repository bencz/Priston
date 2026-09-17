#include "render/backends/opengl/OpenGLStageResources.h"

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	void OpenGLStageResources::Shutdown()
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

	bool OpenGLStageResources::Upload(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const StageMesh &stageMesh, OpenGLTextureCache *textureCache)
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
			if(batch.descriptor.textureCount > 1)
				++multiTextureBatches;
			if(batch.descriptor.textureCount > maximumTextureStages)
				maximumTextureStages = batch.descriptor.textureCount;
		}
		Log::getInstance()->output(LOG_DEBUG,
			"OpenGL stage resources uploaded: vertices=%u indices=%u batches=%u "
			"textureStages=%u multiTextureBatches=%u maximumTextureStages=%u",
			(unsigned int)stageMesh.Vertices().size(),
			(unsigned int)stageMesh.Indices().size(),
			(unsigned int)stageMesh.Batches().size(),
			authoredTextureStages, multiTextureBatches, maximumTextureStages);
		return true;
	}

	bool OpenGLStageResources::UpdateTextures(OpenGLRenderBackend *device, OpenGLRenderBackend *context, OpenGLTextureCache *textureCache, DWORD renderTime, bool loadAllPending)
	{
		textureOwner_ = textureCache;
		if(!device || !context || mesh_.Empty())
			return false;

		const std::vector<MeshBatch> &batches = mesh_.Batches();
		bool initializeAll = batchTextures_.size() != batches.size() || resolvedTextures_.size() != batches.size();
		if(initializeAll)
		{
			batchTextures_.assign(batches.size(), OpenGLBatchTextureSet{});
			resolvedTextures_.assign(batches.size(), ResolvedBatchTextureSet{});
			animatedBatchIndices_.clear();
			// Resolve handles + collect animated batches now (no GPU work); the actual
			// GPU texture uploads are streamed in below across frames.
			for(size_t i = 0; i < batches.size(); ++i)
			{
				for(unsigned int stage = 0; stage < batches[i].descriptor.textureCount && stage < kMaxMaterialTextureStages; ++stage)
					resolvedTextures_[i].stages[stage] = ResolveBatchTexture(batches[i], renderTime, stage);
				if(batches[i].descriptor.animatedTexture)
					animatedBatchIndices_.push_back(i);
			}
			textureLoadCursor_ = 0;
		}

		if(!textureCache)
			return true;

		// Amortise the initial batch-texture GPU uploads: a handful per frame so a
		// newly streamed field spreads initial uploads over frames. Synchronous field
		// startup explicitly requests completion of all pending batches.
		const size_t kMaxTextureUploadsPerFrame = 4;
		const size_t totalSlots = batches.size() * kMaxMaterialTextureStages;
		const size_t uploadLimit = loadAllPending ? totalSlots : kMaxTextureUploadsPerFrame;
		for(size_t loaded = 0; textureLoadCursor_ < totalSlots && loaded < uploadLimit; ++textureLoadCursor_)
		{
			const size_t batchIndex = textureLoadCursor_ / kMaxMaterialTextureStages;
			const unsigned int stage = static_cast<unsigned int>(textureLoadCursor_ % kMaxMaterialTextureStages);
			if(stage >= batches[batchIndex].descriptor.textureCount)
				continue;
			const smTEXTUREHANDLE *texture = resolvedTextures_[batchIndex].stages[stage];
			if (texture)
			{
				batchTextures_[batchIndex].stages[stage] = textureCache->Load(device, context, texture, false, this);
				++loaded;
			}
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
				batchTextures_[batchIndex].stages[0] = texture ? textureCache->Load(device, context, texture, false, this) : 0;
			}
		}

		return true;
	}
}
}
