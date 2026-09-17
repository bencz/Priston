#pragma once

#include <d3d11.h>
#include <vector>

#include "render/backends/d3d11/D3D11Mesh.h"
#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "render/backends/d3d11/D3D11TextureCache.h"

namespace Priston
{
namespace Render
{
	class D3D11StageResources
	{
	public:
		bool Upload(ID3D11Device *device, ID3D11DeviceContext *context, const StageMesh &stageMesh, D3D11TextureCache *textureCache);
		bool UpdateTextures(ID3D11Device *device, ID3D11DeviceContext *context, D3D11TextureCache *textureCache, DWORD renderTime, bool loadAllPending = false);
		void Shutdown();

		const D3D11Mesh &Mesh() const { return mesh_; }
		const std::vector<D3D11BatchTextureSet> &BatchTextures() const { return batchTextures_; }

	private:
	  D3D11TextureCache *textureOwner_ = nullptr;
	  D3D11Mesh mesh_;
	  std::vector<D3D11BatchTextureSet> batchTextures_;
	  std::vector<ResolvedBatchTextureSet> resolvedTextures_;
	  std::vector<size_t> animatedBatchIndices_;
	  size_t textureLoadCursor_ = 0;
	};
}
}
