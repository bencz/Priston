#pragma once

#include <vector>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLTextureCache.h"

namespace Priston
{
namespace Render
{
	class OpenGLStageResources
	{
	public:
		void Shutdown();
		bool Upload(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const StageMesh &stageMesh, OpenGLTextureCache *textureCache);
		bool UpdateTextures(OpenGLRenderBackend *device, OpenGLRenderBackend *context, OpenGLTextureCache *textureCache, DWORD renderTime, bool loadAllPending = false);

		const OpenGLMesh &Mesh() const { return mesh_; }
		const std::vector<OpenGLBatchTextureSet> &BatchTextures() const { return batchTextures_; }

	private:
	  OpenGLTextureCache *textureOwner_ = nullptr;
	  OpenGLMesh mesh_;
	  std::vector<OpenGLBatchTextureSet> batchTextures_;
	  std::vector<ResolvedBatchTextureSet> resolvedTextures_;
	  std::vector<size_t> animatedBatchIndices_;
	  // Cursor for amortising the initial batch-texture GPU uploads across frames
	  // (uploading every stage texture in one frame freezes software GL / WSL).
	  size_t textureLoadCursor_ = 0;
	};
}
}
