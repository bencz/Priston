#include "render/backends/d3d11/D3D11TextureCache.h"

#include <cstdint>
#include <string>
#include <string.h>
#include <vector>

#include "core/diagnostics/Log.h"
#include "render/shared/TexturePixels.h"

using Priston::Render::ApplyAlphaImage;
using Priston::Render::BuildMipPath;
using Priston::Render::DownsampleRgba;
using Priston::Render::HasExtension;

namespace
{
using ImageData = Priston::Render::DecodedImage;

template <typename T> void SafeRelease(T **value)
{
	if (value && *value)
	{
		(*value)->Release();
		*value = 0;
	}
	}

	// "tex.bmp" -> "tex_mm1.bmp": Priston's hand-authored mipmap files (_mm1.._mm4).

	bool ToWidePath(const char *path, std::vector<wchar_t> *widePath)
	{
		if(!path || !widePath)
			return false;

		int length = MultiByteToWideChar(CP_ACP, 0, path, -1, NULL, 0);
		if(length <= 0)
			return false;

		widePath->assign((size_t)length, 0);
		return MultiByteToWideChar(CP_ACP, 0, path, -1, &(*widePath)[0], length) > 0;
	}

	bool LoadWic(IWICImagingFactory *factory, const char *path, ImageData *image)
	{
		if(!factory || !path || !image)
			return false;

		std::vector<wchar_t> widePath;
		if(!ToWidePath(path, &widePath))
			return false;

		IWICBitmapDecoder *decoder = 0;
		IWICBitmapFrameDecode *frame = 0;
		IWICFormatConverter *converter = 0;

		HRESULT hr = factory->CreateDecoderFromFilename(&widePath[0], NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
		if(SUCCEEDED(hr))
			hr = decoder->GetFrame(0, &frame);
		if(SUCCEEDED(hr))
			hr = factory->CreateFormatConverter(&converter);
		if(SUCCEEDED(hr))
		{
			hr = converter->Initialize(
				frame,
				GUID_WICPixelFormat32bppRGBA,
				WICBitmapDitherTypeNone,
				NULL,
				0.0,
				WICBitmapPaletteTypeCustom);
		}

		UINT width = 0;
		UINT height = 0;
		if(SUCCEEDED(hr))
			hr = converter->GetSize(&width, &height);
		if (SUCCEEDED(hr) && (width == 0 || height == 0 || static_cast<std::uint64_t>(width) * height > 64ull * 1024 * 1024))
		{
			hr = E_INVALIDARG;
		}
		if (SUCCEEDED(hr))
		{
			image->width = (int)width;
			image->height = (int)height;
			image->hasAlpha = true;
			image->rgba.resize((size_t)width * (size_t)height * 4);
			hr = converter->CopyPixels(NULL, width * 4, (UINT)image->rgba.size(), &image->rgba[0]);
		}

		SafeRelease(&converter);
		SafeRelease(&frame);
		SafeRelease(&decoder);
		return SUCCEEDED(hr) && !image->rgba.empty();
	}

	bool LoadImage(IWICImagingFactory *factory, const char *path, ImageData *image)
	{
		if (HasExtension(path, ".bmp") || HasExtension(path, ".tga") ||
			HasExtension(path, ".png") || HasExtension(path, ".jpg") || HasExtension(path, ".jpeg"))
		{
			return Priston::Render::DecodeImageFile(path, image);
		}
		return LoadWic(factory, path, image);
	}

}

namespace Priston
{
namespace Render
{
	D3D11TextureResource::~D3D11TextureResource()
	{
		SafeRelease(&view);
	}

	D3D11TextureCache::D3D11TextureCache() :
		wicFactory_(0),
		comInitialized_(false),
		mipSupportChecked_(false),
		gpuMipGenerationSupported_(false)
	{
	}

	D3D11TextureCache::~D3D11TextureCache()
	{
		Clear();
		SafeRelease(&wicFactory_);
		if(comInitialized_)
			CoUninitialize();
	}

	void D3D11TextureCache::Clear()
	{
		prepared_.Clear();
        ClearResidency();
    }

	bool D3D11TextureCache::EnsureWicFactory()
	{
		if(wicFactory_)
			return true;

		HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
		if(SUCCEEDED(hr))
			comInitialized_ = true;
		else if(hr != RPC_E_CHANGED_MODE)
			return false;

		hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory_));
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CoCreateInstance WIC failed: 0x%08X", hr);
			return false;
		}

		return true;
	}

	bool D3D11TextureCache::SupportsGpuMipGeneration(ID3D11Device *device)
	{
		if(mipSupportChecked_)
			return gpuMipGenerationSupported_;

		mipSupportChecked_ = true;
		gpuMipGenerationSupported_ = false;
		if(!device)
			return false;

		UINT formatSupport = 0;
		HRESULT hr = device->CheckFormatSupport(DXGI_FORMAT_R8G8B8A8_UNORM, &formatSupport);
		if(SUCCEEDED(hr))
		{
			gpuMipGenerationSupported_ =
				(formatSupport & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0 &&
				(formatSupport & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0;
		}

		return gpuMipGenerationSupported_;
	}

	ID3D11ShaderResourceView *D3D11TextureCache::Load(ID3D11Device *device, ID3D11DeviceContext *context, const Priston::Render::TextureReference *texture, const void *owner)
	{
		if(!device || !texture || !texture->Name[0])
			return 0;

        std::string key = LegacyTextureKey(texture);
        owners_[key].insert(owner);
		std::map<std::string, std::shared_ptr<D3D11TextureResource>>::iterator found = textures_.find(key);
		if(found != textures_.end())
		{
			// UI atlas helpers consume decoded dimensions on the smLib3d handle,
			// including cache hits from a different handle for the same image.
			Priston::Render::TextureReference *legacyTexture = const_cast<Priston::Render::TextureReference *>(texture);
			legacyTexture->Width = found->second->width;
			legacyTexture->Height = found->second->height;
			return found->second->view;
		}
		if(failedTextures_.find(key) != failedTextures_.end())
			return 0;

		if(!EnsureWicFactory())
		{
			failedTextures_.insert(key);
			return 0;
		}

		ImageData image;
		if(!LoadImage(wicFactory_, texture->Name, &image))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 texture load failed: %s", texture->Name);
			failedTextures_.insert(key);
			return 0;
		}

        const auto policy = PrepareWorldTexture(image, texture->NameA, false,
            [&](const char* path, ImageData* mask) { return LoadImage(wicFactory_, path, mask); });
        if(!policy.valid)
        {
            failedTextures_.insert(key);
            return 0;
        }
        if(policy.rejectedOpacity)
            Log::getInstance()->output(LOG_ERROR, "Invalid world opacity image: %s", texture->NameA);
        std::vector<ImageData> levels;
        ForEachTextureMip(
            image, texture->Name, policy.authoredMips, false,
            [&](const char *path, ImageData *mip) { return LoadImage(wicFactory_, path, mip); },
            [&](int, const ImageData &mip) { levels.push_back(mip); });

		auto *view = Upload(device, key, levels, false);
		if (view)
		{
			auto *legacyTexture = const_cast<Priston::Render::TextureReference *>(texture);
			legacyTexture->Width = image.width;
			legacyTexture->Height = image.height;
		}
		return view;
	}

	ID3D11ShaderResourceView *D3D11TextureCache::LoadAsset(ID3D11Device *device, ID3D11DeviceContext *,
		const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage, const void *owner,
		std::shared_ptr<const AssetTicket> *pending)
	{
		if (!device)
			return nullptr;
		const auto key = AssetTextureKey(texture, directory, usage);
		owners_[key].insert(owner);
		const auto found = textures_.find(key);
		if (found != textures_.end())
			return found->second->view;
		if (failedTextures_.count(key))
			return nullptr;
		if (usage != AssetTextureUsage::PristonColor)
		{
			auto ticket = prepared_.Request(key, texture, directory, usage, FormatSupport(device));
			if (pending) *pending = std::move(ticket);
			return nullptr;
		}
		std::vector<DecodedImage> levels;
		if (!DecodeAssetTexture(texture, directory, usage, levels))
		{
			failedTextures_.insert(key);
			return nullptr;
		}
		return Upload(device, key, levels, usage == AssetTextureUsage::Source && texture.colorSpace == smLib3d::ColorSpace::Srgb);
	}

	ID3D11ShaderResourceView *D3D11TextureCache::Upload(ID3D11Device *device, const std::string &key,
		const std::vector<DecodedImage> &levels, bool srgb)
	{
		if (levels.empty())
			return nullptr;
		const auto &image = levels.front();
		std::vector<D3D11_SUBRESOURCE_DATA> subresources(levels.size());
		for(size_t i = 0; i < levels.size(); ++i)
		{
			subresources[i].pSysMem = &levels[i].rgba[0];
			subresources[i].SysMemPitch = (UINT)(levels[i].width * 4);
			subresources[i].SysMemSlicePitch = 0;
		}

		D3D11_TEXTURE2D_DESC textureDesc = {};
		textureDesc.Width = image.width;
		textureDesc.Height = image.height;
		textureDesc.MipLevels = (UINT)levels.size();
		textureDesc.ArraySize = 1;
		textureDesc.Format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
		textureDesc.SampleDesc.Count = 1;
		textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
		textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		ID3D11Texture2D *d3dTexture = 0;
		HRESULT hr = device->CreateTexture2D(&textureDesc, &subresources[0], &d3dTexture);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateTexture2D failed for %s: 0x%08X", key.c_str(), hr);
			return 0;
		}

		return Register(key, d3dTexture, image.width, image.height, RgbaChainBytes(image.width, image.height));
	}

	ID3D11ShaderResourceView *D3D11TextureCache::Register(const std::string &key, ID3D11Texture2D *texture,
		int width, int height, std::size_t bytes)
	{
		ID3D11ShaderResourceView *view = 0;
		ID3D11Device *device = 0;
		texture->GetDevice(&device);
		const HRESULT hr = device ? device->CreateShaderResourceView(texture, NULL, &view) : E_FAIL;
		SafeRelease(&device);
		SafeRelease(&texture);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateShaderResourceView failed for %s: 0x%08X", key.c_str(), hr);
			return 0;
		}

		std::shared_ptr<D3D11TextureResource> resource(new D3D11TextureResource());
		resource->view = view;
		resource->width = width;
		resource->height = height;
		resource->bytes = bytes;
		textures_[key] = resource;
		residentBytesDirty_ = true;
		pinnedTextures_[view] = resource;
		return view;
	}

	const BlockFormatSupport &D3D11TextureCache::FormatSupport(ID3D11Device *device)
	{
		if(formatSupportChecked_ || !device)
			return formatSupport_;
		formatSupportChecked_ = true;
		const auto supports = [device](DXGI_FORMAT format) {
			UINT support = 0;
			const UINT required = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE | D3D11_FORMAT_SUPPORT_MIP;
			return SUCCEEDED(device->CheckFormatSupport(format, &support)) && (support & required) == required;
		};
		formatSupport_.bc4 = supports(DXGI_FORMAT_BC4_UNORM);
		formatSupport_.bc5 = supports(DXGI_FORMAT_BC5_UNORM);
		formatSupport_.bc7 = supports(DXGI_FORMAT_BC7_UNORM) && supports(DXGI_FORMAT_BC7_UNORM_SRGB);
		return formatSupport_;
	}

	ID3D11ShaderResourceView *D3D11TextureCache::UploadPrepared(ID3D11Device *device, const std::string &key, bool ok,
		const EncodedTexture &texture)
	{
		if(!ok || texture.levels.empty())
		{
			failedTextures_.insert(key);
			return 0;
		}
		const auto owners = owners_.find(key);
		if(!device || owners == owners_.end() || owners->second.empty())
			return 0;
		std::vector<D3D11_SUBRESOURCE_DATA> subresources(texture.levels.size());
		for(std::size_t level = 0; level < texture.levels.size(); ++level)
		{
			const auto &source = texture.levels[level];
			subresources[level].pSysMem = source.bytes.data();
			subresources[level].SysMemPitch = texture.compressed ?
				static_cast<UINT>(((source.width + 3) / 4) * BlockBytes(texture.format)) : static_cast<UINT>(source.width * 4);
		}
		D3D11_TEXTURE2D_DESC description = {};
		description.Width = static_cast<UINT>(texture.levels.front().width);
		description.Height = static_cast<UINT>(texture.levels.front().height);
		description.MipLevels = static_cast<UINT>(texture.levels.size());
		description.ArraySize = 1;
		description.Format = !texture.compressed ?
			(texture.srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM) :
			texture.format == BlockFormat::BC4 ? DXGI_FORMAT_BC4_UNORM :
			texture.format == BlockFormat::BC5 ? DXGI_FORMAT_BC5_UNORM :
			texture.srgb ? DXGI_FORMAT_BC7_UNORM_SRGB : DXGI_FORMAT_BC7_UNORM;
		description.SampleDesc.Count = 1;
		description.Usage = D3D11_USAGE_IMMUTABLE;
		description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		ID3D11Texture2D *resource = 0;
		const HRESULT hr = device->CreateTexture2D(&description, subresources.data(), &resource);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateTexture2D failed for %s: 0x%08X", key.c_str(), hr);
			failedTextures_.insert(key);
			return 0;
		}
		auto *view = Register(key, resource, texture.levels.front().width, texture.levels.front().height, texture.Bytes());
		if(!view)
			failedTextures_.insert(key);
		return view;
	}

	void D3D11TextureCache::UploadPreparedTextures(ID3D11Device *device, std::chrono::steady_clock::duration budget)
	{
		prepared_.Deliver([&](const std::string &key, bool ok, const EncodedTexture &texture) {
			return UploadPrepared(device, key, ok, texture);
		}, budget);
	}

	void D3D11TextureCache::FinishPreparedTextures(ID3D11Device *device)
	{
		prepared_.Finish([&](const std::string &key, bool ok, const EncodedTexture &texture) {
			return UploadPrepared(device, key, ok, texture);
		});
	}
}
}
