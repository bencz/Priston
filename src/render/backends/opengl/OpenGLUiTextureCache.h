#pragma once
#include "render/shared/UiTextureStore.h"

#include <map>
#include <string>

#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	// GPU texture for the UI (OpenGL mirror of the D3D11 cache). Same UiTexture name as
	// the D3D11 backend (only one backend's headers compile per build), so the
	// cross-backend ModernRenderSystem code is identical.
	struct UiTexture
	{
		GLuint texture = 0;
		int width = 0;
		int height = 0;
	};

    class OpenGLUiTextureCache : private UiTextureStore<UiTexture>
    {
	public:
		using UiTextureStore<UiTexture>::ResidentBytes;
		const UiTexture *Load(OpenGLRenderBackend *device, const char *path);
		const UiTexture *LoadWithOpacity(OpenGLRenderBackend *device, const char *path, const char *opacityPath);
		const UiTexture *CreateFromRgba(OpenGLRenderBackend *device, const char *key, const unsigned char *rgba, int width, int height);
		bool UpdateFromRgba(OpenGLRenderBackend *device, OpenGLRenderBackend *context, UiTexture *texture, const unsigned char *rgba, int width, int height);
		void Clear();

	private:
		const UiTexture *Upload(const std::string &key, const unsigned char *rgba, int width, int height);
	};
}
}
