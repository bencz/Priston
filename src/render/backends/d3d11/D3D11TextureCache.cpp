#include "render/backends/d3d11/D3D11TextureCache.h"

#include <cstdint>
#include <string>
#include <string.h>
#include <vector>

#include "core/diagnostics/Log.h"
#include "assets/textures/ImageDecode.h"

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

	bool HasExtension(const char *path, const char *extension)
	{
		if(!path || !extension)
			return false;

		const char *dot = strrchr(path, '.');
		return dot && _stricmp(dot, extension) == 0;
	}

	// "tex.bmp" -> "tex_mm1.bmp": Priston's hand-authored mipmap files (_mm1.._mm4).
	bool BuildMipPath(const char *basePath, int level, std::string *out)
	{
		if(!basePath || !out || level < 1 || level > 4)
			return false;
		const char *dot = strrchr(basePath, '.');
		if(!dot)
			return false;
		out->assign(basePath, (size_t)(dot - basePath));
		*out += "_mm";
		*out += (char)('0' + level);
		*out += dot;
		return true;
	}

	void DownsampleRgba(const std::vector<unsigned char> &source, int sourceWidth, int sourceHeight, std::vector<unsigned char> *target, int *targetWidth, int *targetHeight)
	{
		*targetWidth = sourceWidth > 1 ? sourceWidth / 2 : 1;
		*targetHeight = sourceHeight > 1 ? sourceHeight / 2 : 1;
		target->assign((size_t)(*targetWidth) * (size_t)(*targetHeight) * 4, 0);
		for(int y = 0; y < *targetHeight; ++y)
		{
			for(int x = 0; x < *targetWidth; ++x)
			{
				unsigned int sum[4] = {};
				unsigned int count = 0;
				int sx1 = (x * 2 + 2 < sourceWidth) ? x * 2 + 2 : sourceWidth;
				int sy1 = (y * 2 + 2 < sourceHeight) ? y * 2 + 2 : sourceHeight;
				for(int sy = y * 2; sy < sy1; ++sy)
					for(int sx = x * 2; sx < sx1; ++sx)
					{
						size_t si = ((size_t)sy * (size_t)sourceWidth + (size_t)sx) * 4;
						sum[0] += source[si + 0]; sum[1] += source[si + 1];
						sum[2] += source[si + 2]; sum[3] += source[si + 3];
						++count;
					}
				size_t ti = ((size_t)y * (size_t)(*targetWidth) + (size_t)x) * 4;
				(*target)[ti + 0] = (unsigned char)(sum[0] / count);
				(*target)[ti + 1] = (unsigned char)(sum[1] / count);
				(*target)[ti + 2] = (unsigned char)(sum[2] / count);
				(*target)[ti + 3] = (unsigned char)(sum[3] / count);
			}
		}
	}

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
		if (HasExtension(path, ".bmp") || HasExtension(path, ".tga"))
		{
			return Priston::Render::DecodeImageFile(path, image);
		}
		return LoadWic(factory, path, image);
	}

	void ApplyAlphaImage(ImageData *color, const ImageData &alpha)
	{
		if(!color || color->width != alpha.width || color->height != alpha.height)
			return;

		color->hasAlpha = true;
		size_t pixelCount = (size_t)color->width * (size_t)color->height;
		for(size_t i = 0; i < pixelCount; ++i)
		{
			size_t index = i * 4;
			color->rgba[index + 3] = (unsigned char)(((unsigned int)alpha.rgba[index + 0] +
				(unsigned int)alpha.rgba[index + 1] +
				(unsigned int)alpha.rgba[index + 2]) / 3);
		}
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
		textures_.clear();
		residentBytes_ = 0;
		residentBytesDirty_ = false;
		pinnedTextures_.clear();
		owners_.clear();
		failedTextures_.clear();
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

	void D3D11TextureCache::ReleaseOwner(const void *owner)
	{
		if (!owner)
		{
			return;
		}
		for (auto lease = owners_.begin(); lease != owners_.end();)
		{
			lease->second.erase(owner);
			if (!lease->second.empty())
			{
				++lease;
				continue;
			}
			auto entry = textures_.find(lease->first);
			if (entry != textures_.end())
			{
				pinnedTextures_.erase(entry->second->view);
				textures_.erase(entry);
				residentBytesDirty_ = true;
			}
			failedTextures_.erase(lease->first);
			lease = owners_.erase(lease);
		}
	}

	size_t D3D11TextureCache::ResidentBytes() const
	{
		// Loading/eviction changes this sum; drawing another frame does not.
		if (!residentBytesDirty_) return residentBytes_;
		size_t bytes = 0;
		for (const auto &entry : textures_)
		{
			int width = entry.second->width;
			int height = entry.second->height;
			while (width > 0 && height > 0)
			{
				bytes += static_cast<size_t>(width) * height * 4;
				if (width == 1 && height == 1)
				{
					break;
				}
				width = width > 1 ? width / 2 : 1;
				height = height > 1 ? height / 2 : 1;
			}
		}
		residentBytes_ = bytes;
		residentBytesDirty_ = false;
		return residentBytes_;
	}

	std::shared_ptr<const D3D11TextureResource> D3D11TextureCache::Pin(ID3D11ShaderResourceView *view) const
	{
		const auto found = pinnedTextures_.find(view);
		return found == pinnedTextures_.end() ? std::shared_ptr<const D3D11TextureResource>() : found->second.lock();
	}

	std::string D3D11TextureCache::TextureKey(const smTEXTUREHANDLE *texture) const
	{
		std::string key = texture && texture->Name[0] ? texture->Name : "";
		if(texture && (unsigned char)texture->NameA[0] > 1)
		{
			key += "|";
			key += texture->NameA;
		}
		return key;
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

	ID3D11ShaderResourceView *D3D11TextureCache::Load(ID3D11Device *device, ID3D11DeviceContext *context, const smTEXTUREHANDLE *texture, const void *owner)
	{
		if(!device || !texture || !texture->Name[0])
			return 0;

		std::string key = TextureKey(texture);
		owners_[key].insert(owner);
		std::map<std::string, std::shared_ptr<D3D11TextureResource>>::iterator found = textures_.find(key);
		if(found != textures_.end())
		{
			// Preserve the smLib3d handle metadata populated by the former D3D7
			// loader. UI atlas helpers still consume these decoded dimensions.
			smTEXTUREHANDLE *legacyTexture = const_cast<smTEXTUREHANDLE *>(texture);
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

		if((unsigned char)texture->NameA[0] > 1)
		{
			if (!image.hasAlpha)
			{
				ImageData alpha;
				if(LoadImage(wicFactory_, texture->NameA, &alpha))
					ApplyAlphaImage(&image, alpha);
				else
					Log::getInstance()->output(LOG_ERROR, "D3D11 alpha texture load failed: %s", texture->NameA);
			}
		}

		const bool wantMips = image.width > 1 || image.height > 1;
		const bool useAuthoredMips = static_cast<unsigned char>(texture->NameA[0]) <= 1;

		// Build the full mip chain on the CPU so we can use Priston's hand-authored
		// _mm mipmaps (sharper/art-directed for distance) where they exist at the
		// exact expected size, falling back to a box-downsample otherwise. This
		// also applies to alpha textures: omitting their mip chain causes distant
		// foliage to shimmer. A separate opacity map must survive every mip.
		std::vector<ImageData> levels;
		levels.push_back(image);
		if(wantMips)
		{
			int w = image.width;
			int h = image.height;
			int level = 0;
			while(!(w == 1 && h == 1))
			{
				int nw = w > 1 ? w / 2 : 1;
				int nh = h > 1 ? h / 2 : 1;
				ImageData mip;
				std::string mipPath;
				bool authored = useAuthoredMips && BuildMipPath(texture->Name, level + 1, &mipPath) &&
					LoadImage(wicFactory_, mipPath.c_str(), &mip) &&
					mip.width == nw && mip.height == nh;
				if(authored)
				{
					levels.push_back(mip);
				}
				else
				{
					ImageData down;
					down.width = nw;
					down.height = nh;
					down.hasAlpha = image.hasAlpha;
					int dw = nw;
					int dh = nh;
					DownsampleRgba(levels.back().rgba, w, h, &down.rgba, &dw, &dh);
					levels.push_back(down);
				}
				w = nw;
				h = nh;
				++level;
			}
		}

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
		textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		textureDesc.SampleDesc.Count = 1;
		textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
		textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		ID3D11Texture2D *d3dTexture = 0;
		HRESULT hr = device->CreateTexture2D(&textureDesc, &subresources[0], &d3dTexture);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateTexture2D failed for %s: 0x%08X", texture->Name, hr);
			return 0;
		}

		ID3D11ShaderResourceView *view = 0;
		hr = device->CreateShaderResourceView(d3dTexture, NULL, &view);
		if(FAILED(hr))
		{
			SafeRelease(&d3dTexture);
			Log::getInstance()->output(LOG_ERROR, "CreateShaderResourceView failed for %s: 0x%08X", texture->Name, hr);
			return 0;
		}
		SafeRelease(&d3dTexture);

		std::shared_ptr<D3D11TextureResource> resource(new D3D11TextureResource());
		resource->view = view;
		resource->width = image.width;
		resource->height = image.height;
		textures_[key] = resource;
		residentBytesDirty_ = true;
		pinnedTextures_[view] = resource;
		smTEXTUREHANDLE *legacyTexture = const_cast<smTEXTUREHANDLE *>(texture);
		legacyTexture->Width = image.width;
		legacyTexture->Height = image.height;
		return view;
	}
}
}
