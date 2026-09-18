#include "render/backends/opengl/OpenGLUiTextureCache.h"

#include "assets/textures/ImageDecode.h"
#include "core/diagnostics/Log.h"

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
		return Upload(key, image.rgba.data(), image.width, image.height);
	}

	const UiTexture *OpenGLUiTextureCache::LoadWithOpacity(OpenGLRenderBackend *, const char *path, const char *opacityPath)
	{
		if(!path || !path[0] || !opacityPath || !opacityPath[0])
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

		// LoadDibSurfaceAlpha in the original D3D7 renderer gives a 32-bit color
		// TGA precedence over FileAlpha. Some SMD materials put that same TGA in
		// both Name and NameA; replacing its embedded alpha with RGB luminance makes
		// dark clothes and skin translucent. Only synthesize alpha for color images
		// that do not already carry it.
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
		return Upload(key, color.rgba.data(), color.width, color.height);
	}

	const UiTexture *OpenGLUiTextureCache::CreateFromRgba(OpenGLRenderBackend *, const char *key, const unsigned char *rgba, int width, int height)
	{
		if(!key || !key[0])
			return 0;
		std::string k(key);
		std::map<std::string, UiTexture>::iterator it = textures_.find(k);
		if(it != textures_.end())
			return &it->second;
		return Upload(k, rgba, width, height);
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
