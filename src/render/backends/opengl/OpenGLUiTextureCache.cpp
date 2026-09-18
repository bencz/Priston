#include "render/backends/opengl/OpenGLUiTextureCache.h"

#include "core/diagnostics/Log.h"
#include "render/shared/TexturePixels.h"

namespace Priston
{
namespace Render
{
	const UiTexture *OpenGLUiTextureCache::Upload(const std::string &key, const unsigned char *rgba, int width, int height)
	{
		if(!rgba || width <= 0 || height <= 0)
			return 0;

		GLuint id = 0;
		glGenTextures(1, &id);
		if(!id)
			return 0;
		glBindTexture(GL_TEXTURE_2D, id);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);

		UiTexture entry;
		entry.texture = id;
		entry.width = width;
		entry.height = height;
		textures_[key] = entry;
		return &textures_[key];
	}

    const UiTexture *OpenGLUiTextureCache::Load(OpenGLRenderBackend *, const char *path)
    {
        return LoadImage(path, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(k, pixels, w, h);
        });
    }

    const UiTexture *OpenGLUiTextureCache::LoadWithOpacity(OpenGLRenderBackend *, const char *path,
                                                           const char *opacityPath)
    {
        return LoadOpacity(path, opacityPath, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(k, pixels, w, h);
        });
    }

    const UiTexture *OpenGLUiTextureCache::CreateFromRgba(OpenGLRenderBackend *, const char *key,
                                                          const unsigned char *rgba, int width, int height)
    {
        return LoadRgba(key, rgba, width, height, [&](const std::string &k, const unsigned char *pixels, int w, int h) {
            return Upload(k, pixels, w, h);
        });
    }

    bool OpenGLUiTextureCache::UpdateFromRgba(OpenGLRenderBackend *, OpenGLRenderBackend *, UiTexture *texture, const unsigned char *rgba, int width, int height)
	{
		if(!texture || !texture->texture || !rgba || width <= 0 || height <= 0)
			return false;
		glBindTexture(GL_TEXTURE_2D, texture->texture);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		if(texture->width == width && texture->height == height)
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
		glBindTexture(GL_TEXTURE_2D, 0);
		if(glGetError() != GL_NO_ERROR)
			return false;
		texture->width = width;
		texture->height = height;
		return true;
	}

	void OpenGLUiTextureCache::Clear()
	{
		for(std::map<std::string, UiTexture>::iterator it = textures_.begin(); it != textures_.end(); ++it)
		{
			if(it->second.texture)
				glDeleteTextures(1, &it->second.texture);
		}
		textures_.clear();
	}
}
}
