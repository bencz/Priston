#include "render/backends/d3d11/D3D11UiTextureCache.h"

#include "core/diagnostics/Log.h"
#include "render/resources/BufferBounds.h"
#include "render/shared/TexturePixels.h"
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
        return LoadImage(path, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(device, k, pixels, w, h);
        });
    }

    const UiTexture *D3D11UiTextureCache::LoadWithOpacity(ID3D11Device *device, const char *path,
                                                          const char *opacityPath)
    {
        if (!device)
            return nullptr;
        return LoadOpacity(path, opacityPath, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(device, k, pixels, w, h);
        });
    }

    const UiTexture *D3D11UiTextureCache::CreateFromRgba(ID3D11Device *device, const char *key,
                                                         const unsigned char *rgba, int width, int height)
    {
        return LoadRgba(key, rgba, width, height, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(device, k, pixels, w, h, true);
        });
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
