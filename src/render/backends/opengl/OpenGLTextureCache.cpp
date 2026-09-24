#include "render/backends/opengl/OpenGLTextureCache.h"

#include <algorithm>
#include <cmath>
#include <SDL.h>
#include <string.h>
#include <vector>

#include "core/diagnostics/Log.h"
#include "render/shared/TexturePixels.h"

using Priston::Render::ApplyAlphaImage;
using Priston::Render::BuildMipPath;
using Priston::Render::DownsampleRgba;
using Priston::Render::HasExtension;
#include "platform/Platform.h"

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace
{
	// Capability state belongs to this cache/context lifetime, not the process.
	float QueryMaxAnisotropy()
	{
		if (!SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic") && !SDL_GL_ExtensionSupported("GL_ARB_texture_filter_anisotropic"))
		{
			return 1.0f;
		}
		GLfloat maximum = 1.0f;
		glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maximum);
		const float selected = std::max(1.0f, std::min(16.0f, maximum));
		Log::getInstance()->output(LOG_DEBUG, "OpenGL texture anisotropy: selected=%.1f maximum=%.1f", selected, maximum);
		return selected;
	}

	using ImageData = Priston::Render::DecodedImage;

	// Builds the hand-authored mipmap filename Priston ships for level N (1..4):
	// "tex.bmp" -> "tex_mm1.bmp" (matches the legacy smTexture _mm1.._mm4 scheme).

	bool DecodeWorldImage(const char *path, ImageData *image)
	{
		const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
		return Priston::Render::DecodeImageFile(normalized.c_str(), image);
	}

    }

namespace Priston
{
namespace Render
{
	OpenGLTextureResource::~OpenGLTextureResource()
	{
		if(texture)
			glDeleteTextures(1, &texture);
	}

	OpenGLTextureCache::OpenGLTextureCache()
	{
	}

	OpenGLTextureCache::~OpenGLTextureCache()
	{
		Clear();
	}

	void OpenGLTextureCache::Clear()
	{
        ClearResidency();
        maxAnisotropy_ = 0.0f;
	}

	GLuint OpenGLTextureCache::Load(OpenGLRenderBackend *, OpenGLRenderBackend *, const Priston::Render::TextureReference *texture, bool srgb, const void *owner)
	{
		if(!texture || !texture->Name[0])
			return 0;

        std::string key = LegacyTextureKey(texture);
        if (srgb)
		{
			key += "|srgb";
		}
		owners_[key].insert(owner);
		std::map<std::string, std::shared_ptr<OpenGLTextureResource>>::iterator found = textures_.find(key);
		if(found != textures_.end())
		{
			// Width/Height are part of smLib3d's texture-handle contract. Legacy
			// screen-space helpers use them to turn pixel atlas rectangles into UVs.
			// The modern cache owns image decoding, so publish the decoded dimensions
			// when the texture becomes resident (including cache hits).
			Priston::Render::TextureReference *legacyTexture = const_cast<Priston::Render::TextureReference *>(texture);
			legacyTexture->Width = found->second->width;
			legacyTexture->Height = found->second->height;
			return found->second->texture;
		}
		if(failedTextures_.find(key) != failedTextures_.end())
			return 0;

		ImageData image;
		if(!DecodeWorldImage(texture->Name, &image))
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL texture load failed: %s", texture->Name);
			failedTextures_.insert(key);
			return 0;
		}

		const auto policy = PrepareWorldTexture(image, texture->NameA, srgb, DecodeWorldImage);
		if(!policy.valid)
		{
			failedTextures_.insert(key);
			return 0;
		}
		if(policy.rejectedOpacity)
		{
			Log::getInstance()->output(LOG_ERROR, "Invalid world opacity image: %s", texture->NameA);
		}

		const auto id = Upload(key, image, [&]
		{
			ForEachTextureMip(image, texture->Name, policy.authoredMips, srgb, DecodeWorldImage,
				[&](int level, const DecodedImage &mip)
				{
					glTexImage2D(GL_TEXTURE_2D, level, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,
						mip.width, mip.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, mip.rgba.data());
				});
		});
		if (id)
		{
			auto *legacyTexture = const_cast<Priston::Render::TextureReference *>(texture);
			legacyTexture->Width = image.width;
			legacyTexture->Height = image.height;
		}
		return id;
	}

	GLuint OpenGLTextureCache::LoadAsset(OpenGLRenderBackend *, OpenGLRenderBackend *,
		const smLib3d::Texture &texture, const std::filesystem::path &directory, AssetTextureUsage usage, const void *owner)
	{
		const auto key = AssetTextureKey(texture, directory, usage);
		owners_[key].insert(owner);
		const auto found = textures_.find(key);
		if (found != textures_.end())
			return found->second->texture;
		if (failedTextures_.count(key))
			return 0;
		std::vector<DecodedImage> levels;
		if (!DecodeAssetTexture(texture, directory, usage, levels))
		{
			failedTextures_.insert(key);
			return 0;
		}
		return Upload(key, levels.front(), [&]
		{
			const bool srgb = usage == AssetTextureUsage::Source && texture.colorSpace == smLib3d::ColorSpace::Srgb;
			for (std::size_t level = 0; level < levels.size(); ++level)
			{
				const auto &mip = levels[level];
				glTexImage2D(GL_TEXTURE_2D, static_cast<GLint>(level), srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,
					mip.width, mip.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, mip.rgba.data());
			}
		});
	}

	GLuint OpenGLTextureCache::Upload(const std::string &key, const DecodedImage &image,
		const std::function<void()> &uploadMips)
	{
			GLuint textureId = 0;
			glGenTextures(1, &textureId);
			glBindTexture(GL_TEXTURE_2D, textureId);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, image.width > 1 || image.height > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

			if (maxAnisotropy_ == 0.0f)
			{
				maxAnisotropy_ = QueryMaxAnisotropy();
			}
			if (maxAnisotropy_ > 1.0f)
			{
				glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy_);
			}

			// Keep the full base image and let the anisotropic footprint select mip
			// levels. Negative LOD bias undersamples detail and promotes shimmer.

			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

			// Hand-authored _mm mipmaps are color-only, so they cannot represent an
			// alpha channel merged from a separate NameA file; fall back to
			// downsampling in that case to preserve the synthesized alpha.
			uploadMips();

		if(glGetError() != GL_NO_ERROR)
		{
			glDeleteTextures(1, &textureId);
			failedTextures_.insert(key);
			return 0;
		}

		std::shared_ptr<OpenGLTextureResource> resource(new OpenGLTextureResource());
		resource->texture = textureId;
		resource->width = image.width;
		resource->height = image.height;
		textures_[key] = resource;
		residentBytesDirty_ = true;
		pinnedTextures_[textureId] = resource;
		return textureId;
	}
}
}
