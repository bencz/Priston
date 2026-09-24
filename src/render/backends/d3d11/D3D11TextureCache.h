#pragma once

#include <d3d11.h>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <wincodec.h>

#include "render/shared/TextureResidency.h"
#include "render/materials/MaterialDescriptor.h"
#include "assets/textures/ImageDecode.h"
#include <filesystem>
#include <smLib3d/Asset.h>
#include "render/materials/EffectMaterials.h"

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
        : public TextureResidency<D3D11TextureResource, ID3D11ShaderResourceView *, &D3D11TextureResource::view>
    {
	public:
		D3D11TextureCache();
		~D3D11TextureCache();

		ID3D11ShaderResourceView *Load(ID3D11Device *device, ID3D11DeviceContext *context, const Priston::Render::TextureReference *texture, const void *owner = nullptr);
		ID3D11ShaderResourceView *LoadAsset(ID3D11Device *device, ID3D11DeviceContext *context,
			const smLib3d::Texture &texture, const std::filesystem::path &directory,
			AssetTextureUsage usage = AssetTextureUsage::Source, const void *owner = nullptr);
		ID3D11ShaderResourceView* LoadLinear(ID3D11Device* device, ID3D11DeviceContext* context,
			const Priston::Render::TextureReference* texture, const void* owner = nullptr)
		{ return Load(device, context, texture, owner); }
		void Clear();

	  private:
		bool EnsureWicFactory();
		bool SupportsGpuMipGeneration(ID3D11Device *device);
		ID3D11ShaderResourceView *Upload(ID3D11Device *device, const std::string &key,
			const std::vector<DecodedImage> &levels, bool srgb);

		IWICImagingFactory *wicFactory_;
		bool comInitialized_;
		bool mipSupportChecked_;
		bool gpuMipGenerationSupported_;
	};
}
}
