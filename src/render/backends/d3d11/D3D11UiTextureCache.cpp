#include "render/backends/d3d11/D3D11UiTextureCache.h"

#include "assets/textures/ImageDecode.h"
#include "render/resources/BufferBounds.h"
#include "core/diagnostics/Log.h"
#include <cstring>

namespace Priston
{
namespace Render
{
	const UiTexture *D3D11UiTextureCache::Upload(ID3D11Device *device, const std::string &key, const unsigned char *rgba, int width, int height, bool dynamic)
	{
		if(!device || !rgba || width <= 0 || height <= 0)
			return 0;

		std::uint32_t rowPitch = 0;
		if(!TryD3D11ByteWidth(static_cast<std::size_t>(width), 4, &rowPitch))
			return 0;

		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = (UINT)width;
		desc.Height = (UINT)height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
		desc.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		D3D11_SUBRESOURCE_DATA init = {};
		init.pSysMem = rgba;
		init.SysMemPitch = rowPitch;

		ID3D11Texture2D *texture = 0;
		if(FAILED(device->CreateTexture2D(&desc, &init, &texture)) || !texture)
		{
			Log::getInstance()->output(LOG_ERROR, "UI texture create failed: %s", key.c_str());
			return 0;
		}

		UiTexture entry;
		entry.width = width;
		entry.height = height;
		HRESULT hr = device->CreateShaderResourceView(texture, NULL, &entry.srv);
		if(dynamic && SUCCEEDED(hr) && entry.srv)
			entry.dynamicTexture = texture;
		else
			texture->Release();
		if(FAILED(hr) || !entry.srv)
		{
			Log::getInstance()->output(LOG_ERROR, "UI SRV create failed: %s", key.c_str());
			return 0;
		}

		textures_[key] = entry;
		return &textures_[key];
	}

	const UiTexture *D3D11UiTextureCache::Load(ID3D11Device *device, const char *path)
	{
		if(!path || !path[0])
			return 0;
		std::string key(path);
		std::map<std::string, UiTexture>::iterator it = textures_.find(key);
		if(it != textures_.end())
			return &it->second;

		DecodedImage image;
		if(!DecodeImageFile(path, &image) || image.rgba.empty())
		{
			Log::getInstance()->output(LOG_ERROR, "UI image decode failed: %s", path);
			return 0;
		}
		return Upload(device, key, image.rgba.data(), image.width, image.height);
	}

	const UiTexture *D3D11UiTextureCache::LoadWithOpacity(ID3D11Device *device, const char *path, const char *opacityPath)
	{
		if(!device || !path || !path[0] || !opacityPath || !opacityPath[0])
			return 0;
		const std::string key = std::string(path) + "\x1f" + opacityPath;
		const auto found = textures_.find(key);
		if(found != textures_.end())
			return &found->second;

		DecodedImage color;
		if(!DecodeImageFile(path, &color) || color.rgba.empty())
		{
			Log::getInstance()->output(LOG_ERROR, "UI opacity texture decode failed: color=%s opacity=%s", path, opacityPath);
			return 0;
		}

		// Match LoadDibSurfaceAlpha: a 32-bit color TGA supplies its own alpha.
		// Legacy SMDs may repeat that file in NameA, where treating RGB luminance as
		// another mask incorrectly makes every dark part of the actor translucent.
		if(!color.hasAlpha)
		{
			DecodedImage opacity;
			if(!DecodeImageFile(opacityPath, &opacity) || opacity.rgba.empty() ||
				color.width != opacity.width || color.height != opacity.height)
			{
				Log::getInstance()->output(LOG_ERROR, "UI opacity texture decode failed: color=%s opacity=%s", path, opacityPath);
				return 0;
			}

			const std::size_t pixels = static_cast<std::size_t>(color.width) * static_cast<std::size_t>(color.height);
			for(std::size_t pixel = 0; pixel < pixels; ++pixel)
			{
				const std::size_t offset = pixel * 4;
				color.rgba[offset + 3] = static_cast<unsigned char>((
					static_cast<unsigned int>(opacity.rgba[offset]) +
					static_cast<unsigned int>(opacity.rgba[offset + 1]) +
					static_cast<unsigned int>(opacity.rgba[offset + 2])) / 3u);
			}
		}
		return Upload(device, key, color.rgba.data(), color.width, color.height);
	}

	const UiTexture *D3D11UiTextureCache::CreateFromRgba(ID3D11Device *device, const char *key, const unsigned char *rgba, int width, int height)
	{
		if(!key || !key[0])
			return 0;
		std::string k(key);
		std::map<std::string, UiTexture>::iterator it = textures_.find(k);
		if(it != textures_.end())
			return &it->second;
		return Upload(device, k, rgba, width, height, true);
	}

	bool D3D11UiTextureCache::UpdateFromRgba(ID3D11Device *device, ID3D11DeviceContext *context, UiTexture *texture, const unsigned char *rgba, int width, int height)
	{
		if(!device || !context || !texture || !rgba || width <= 0 || height <= 0)
			return false;

		std::uint32_t rowPitch = 0;
		if(!TryD3D11ByteWidth(static_cast<std::size_t>(width), 4, &rowPitch))
			return false;

		if(texture->dynamicTexture && texture->width == width && texture->height == height)
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if(FAILED(context->Map(texture->dynamicTexture, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
				return false;
			for(int y = 0; y < height; ++y)
				std::memcpy(static_cast<unsigned char*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch,
					rgba + static_cast<size_t>(y) * rowPitch, rowPitch);
			context->Unmap(texture->dynamicTexture, 0);
			return true;
		}

		D3D11_TEXTURE2D_DESC description = {};
		description.Width = static_cast<UINT>(width);
		description.Height = static_cast<UINT>(height);
		description.MipLevels = 1;
		description.ArraySize = 1;
		description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		description.SampleDesc.Count = 1;
		description.Usage = D3D11_USAGE_DYNAMIC;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SUBRESOURCE_DATA initial = {};
		initial.pSysMem = rgba;
		initial.SysMemPitch = rowPitch;
		ID3D11Texture2D *resource = nullptr;
		ID3D11ShaderResourceView *view = nullptr;
		if(FAILED(device->CreateTexture2D(&description, &initial, &resource)))
			return false;
		const HRESULT result = device->CreateShaderResourceView(resource, nullptr, &view);
		if(FAILED(result))
		{
			resource->Release();
			return false;
		}
		if(texture->srv)
			texture->srv->Release();
		if(texture->dynamicTexture)
			texture->dynamicTexture->Release();
		texture->dynamicTexture = resource;
		texture->srv = view;
		texture->width = width;
		texture->height = height;
		return true;
	}

	void D3D11UiTextureCache::Clear()
	{
		for(std::map<std::string, UiTexture>::iterator it = textures_.begin(); it != textures_.end(); ++it)
		{
			if(it->second.srv)
				it->second.srv->Release();
			if(it->second.dynamicTexture)
				it->second.dynamicTexture->Release();
		}
		textures_.clear();
	}
}
}
