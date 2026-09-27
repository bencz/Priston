#pragma once

#include <d3d11.h>
#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <wincodec.h>

#include "render/shared/AssetTexturePreparation.h"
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
		std::size_t bytes = 0;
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
		using AssetTicket = AssetTextureTicket<ID3D11ShaderResourceView *>;
		// Priston color loads synchronously. Other usages are prepared on worker
		// threads: the first request returns null and, through pending, a ticket
		// that UploadPreparedTextures completes on the render thread.
		ID3D11ShaderResourceView *LoadAsset(ID3D11Device *device, ID3D11DeviceContext *context,
			const smLib3d::Texture &texture, const std::filesystem::path &directory,
			AssetTextureUsage usage = AssetTextureUsage::Source, const void *owner = nullptr,
			std::shared_ptr<const AssetTicket> *pending = nullptr);
		void UploadPreparedTextures(ID3D11Device *device, std::chrono::steady_clock::duration budget);
		// Blocks until every requested asset texture is resident or failed.
		void FinishPreparedTextures(ID3D11Device *device);
		bool PreparingTextures() const { return !prepared_.Empty(); }
		ID3D11ShaderResourceView* LoadLinear(ID3D11Device* device, ID3D11DeviceContext* context,
			const Priston::Render::TextureReference* texture, const void* owner = nullptr)
		{ return Load(device, context, texture, owner); }
		void Clear();

	  private:
		bool EnsureWicFactory();
		bool SupportsGpuMipGeneration(ID3D11Device *device);
		ID3D11ShaderResourceView *Upload(ID3D11Device *device, const std::string &key,
			const std::vector<DecodedImage> &levels, bool srgb);
		ID3D11ShaderResourceView *UploadPrepared(ID3D11Device *device, const std::string &key, bool ok,
			const EncodedTexture &texture);
		const BlockFormatSupport &FormatSupport(ID3D11Device *device);
		ID3D11ShaderResourceView *Register(const std::string &key, ID3D11Texture2D *texture, int width, int height,
			std::size_t bytes);

		IWICImagingFactory *wicFactory_;
		bool comInitialized_;
		bool mipSupportChecked_;
		bool gpuMipGenerationSupported_;
		bool formatSupportChecked_ = false;
		BlockFormatSupport formatSupport_;
		PreparedAssetTextures<ID3D11ShaderResourceView *> prepared_;
	};
}
}
