#pragma once

#include <d3d11.h>
#include <map>
#include <string>

namespace Priston
{
namespace Render
{
	// A GPU texture for the UI: an SRV plus its pixel size (widgets need the size to
	// map atlas sub-rects to UVs).
	struct UiTexture
	{
		ID3D11ShaderResourceView *srv = 0;
		int width = 0;
		int height = 0;
	};

	// Loads UI images by path (cached) into single-mip RGBA textures, and uploads raw
	// RGBA (the decoded font atlas). Separate from the 3D texture cache so it can key
	// on path and skip mip generation; owned by ModernRenderSystem.
	class D3D11UiTextureCache
	{
	public:
		const UiTexture *Load(ID3D11Device *device, const char *path);
		const UiTexture *LoadWithOpacity(ID3D11Device *device, const char *path, const char *opacityPath);
		const UiTexture *CreateFromRgba(ID3D11Device *device, const char *key, const unsigned char *rgba, int width, int height);
		bool UpdateFromRgba(ID3D11Device *device, UiTexture *texture, const unsigned char *rgba, int width, int height);
		void Clear();

	private:
		const UiTexture *Upload(ID3D11Device *device, const std::string &key, const unsigned char *rgba, int width, int height);
		std::map<std::string, UiTexture> textures_;
	};
}
}
