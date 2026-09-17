#pragma once

#include <d3d11.h>
#include <map>
#include <set>
#include <string>
#include <wincodec.h>

#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
	struct D3D11TextureResource
	{
		ID3D11ShaderResourceView *view;
		int width;
		int height;
	};

	class D3D11TextureCache
	{
	public:
		D3D11TextureCache();
		~D3D11TextureCache();

		ID3D11ShaderResourceView *Load(ID3D11Device *device, ID3D11DeviceContext *context, const smTEXTUREHANDLE *texture, const void *owner = nullptr);
		void Clear();
		void ReleaseOwner(const void *owner);
		size_t ResidentBytes() const;

	  private:
		bool EnsureWicFactory();
		bool SupportsGpuMipGeneration(ID3D11Device *device);
		std::string TextureKey(const smTEXTUREHANDLE *texture) const;

		IWICImagingFactory *wicFactory_;
		bool comInitialized_;
		bool mipSupportChecked_;
		bool gpuMipGenerationSupported_;
		std::map<std::string, D3D11TextureResource> textures_;
		std::set<std::string> failedTextures_;
		std::map<std::string, std::set<const void *>> owners_;
	};
}
}
