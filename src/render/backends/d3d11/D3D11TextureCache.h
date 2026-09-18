#pragma once

#include <d3d11.h>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <wincodec.h>

#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
	struct D3D11TextureResource
	{
		ID3D11ShaderResourceView *view = nullptr;
		int width = 0;
		int height = 0;
		~D3D11TextureResource();
		D3D11TextureResource() = default;
		D3D11TextureResource(const D3D11TextureResource &) = delete;
		D3D11TextureResource &operator=(const D3D11TextureResource &) = delete;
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
		std::shared_ptr<const D3D11TextureResource> Pin(ID3D11ShaderResourceView *view) const;

	  private:
		bool EnsureWicFactory();
		bool SupportsGpuMipGeneration(ID3D11Device *device);
		std::string TextureKey(const smTEXTUREHANDLE *texture) const;

		IWICImagingFactory *wicFactory_;
		bool comInitialized_;
		bool mipSupportChecked_;
		bool gpuMipGenerationSupported_;
		std::map<std::string, std::shared_ptr<D3D11TextureResource>> textures_;
		std::unordered_map<ID3D11ShaderResourceView *, std::weak_ptr<const D3D11TextureResource>> pinnedTextures_;
		mutable size_t residentBytes_ = 0;
		mutable bool residentBytesDirty_ = false;
		std::set<std::string> failedTextures_;
		std::map<std::string, std::set<const void *>> owners_;
	};
}
}
