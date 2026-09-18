#include "render/backends/opengl/OpenGLTextureCache.h"

#include <algorithm>
#include <cmath>
#include <SDL.h>
#include <string.h>
#include <vector>

#include "core/diagnostics/Log.h"
#include "assets/textures/ImageDecode.h"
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

	bool HasExtension(const char *path, const char *extension)
	{
		if(!path || !extension)
			return false;
		const char *dot = strrchr(path, '.');
		return dot && _stricmp(dot, extension) == 0;
	}

	// Builds the hand-authored mipmap filename Priston ships for level N (1..4):
	// "tex.bmp" -> "tex_mm1.bmp" (matches the legacy smTexture _mm1.._mm4 scheme).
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

	bool LoadImage(const char *path, ImageData *image)
	{
		if (!HasExtension(path, ".bmp") && !HasExtension(path, ".tga"))
		{
			return false;
		}
		const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
		return Priston::Render::DecodeImageFile(normalized.c_str(), image);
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

		void DownsampleRgba(
			const std::vector<unsigned char> &source,
			int sourceWidth,
			int sourceHeight,
			std::vector<unsigned char> *target,
			int *targetWidth,
			int *targetHeight,
			bool srgb)
		{
			*targetWidth = sourceWidth > 1 ? sourceWidth / 2 : 1;
			*targetHeight = sourceHeight > 1 ? sourceHeight / 2 : 1;
			target->assign((size_t)(*targetWidth) * (size_t)(*targetHeight) * 4, 0);

			for(int y = 0; y < *targetHeight; ++y)
			{
				for(int x = 0; x < *targetWidth; ++x)
				{
					unsigned int sum[4] = {};
					float linearSum[3] = {};
					unsigned int count = 0;
					int sourceX0 = x * 2;
					int sourceY0 = y * 2;
					int sourceX1 = sourceX0 + 2 < sourceWidth ? sourceX0 + 2 : sourceWidth;
					int sourceY1 = sourceY0 + 2 < sourceHeight ? sourceY0 + 2 : sourceHeight;
					for(int sourceY = sourceY0; sourceY < sourceY1; ++sourceY)
					{
						for(int sourceX = sourceX0; sourceX < sourceX1; ++sourceX)
						{
							size_t sourceIndex = ((size_t)sourceY * (size_t)sourceWidth + (size_t)sourceX) * 4;
							sum[0] += source[sourceIndex + 0];
							sum[1] += source[sourceIndex + 1];
							sum[2] += source[sourceIndex + 2];
							sum[3] += source[sourceIndex + 3];
							if (srgb)
							{
								for (int channel = 0; channel < 3; ++channel)
								{
									const float value = source[sourceIndex + channel] / 255.0f;
									linearSum[channel] += value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
								}
							}
							++count;
						}
					}

					size_t targetIndex = ((size_t)y * (size_t)(*targetWidth) + (size_t)x) * 4;
					target->at(targetIndex + 0) = (unsigned char)(sum[0] / count);
					target->at(targetIndex + 1) = (unsigned char)(sum[1] / count);
					target->at(targetIndex + 2) = (unsigned char)(sum[2] / count);
					target->at(targetIndex + 3) = (unsigned char)(sum[3] / count);
					if (srgb)
					{
						for (int channel = 0; channel < 3; ++channel)
						{
							const float linear = linearSum[channel] / count;
							const float encoded = linear <= 0.0031308f ? linear * 12.92f : 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
							target->at(targetIndex + channel) = static_cast<unsigned char>(std::round(encoded * 255.0f));
						}
					}
				}
			}
		}

		void UploadTextureWithMipmaps(const ImageData &image, const char *basePath, bool useAuthoredMips, bool srgb)
		{
			int width = image.width;
			int height = image.height;
			int level = 0;

			// Pixels backing the current level (level 0 is the base image). Each
			// subsequent level prefers Priston's hand-authored _mmN file (sharper and
			// art-directed for distance) when it exists at the exact expected size,
			// otherwise falls back to a box-downsample of the current level.
			std::vector<unsigned char> currentPixels = image.rgba;
			glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &currentPixels[0]);

			while(!(width == 1 && height == 1))
			{
				int nextWidth = width > 1 ? width / 2 : 1;
				int nextHeight = height > 1 ? height / 2 : 1;
				std::vector<unsigned char> nextPixels;
				bool authored = false;

				if(useAuthoredMips && basePath)
				{
					std::string mipPath;
					ImageData mip;
					if(BuildMipPath(basePath, level + 1, &mipPath) &&
						LoadImage(mipPath.c_str(), &mip) &&
						mip.width == nextWidth && mip.height == nextHeight)
					{
						nextPixels.swap(mip.rgba);
						authored = true;
					}
				}

				if(!authored)
				{
					int downWidth = 1;
					int downHeight = 1;
					DownsampleRgba(currentPixels, width, height, &nextPixels, &downWidth, &downHeight, srgb);
				}

				++level;
				glTexImage2D(GL_TEXTURE_2D, level, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, nextWidth, nextHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, &nextPixels[0]);
				currentPixels.swap(nextPixels);
				width = nextWidth;
				height = nextHeight;
			}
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
		textures_.clear();
		residentBytes_ = 0;
		residentBytesDirty_ = false;
		pinnedTextures_.clear();
		owners_.clear();
		failedTextures_.clear();
		maxAnisotropy_ = 0.0f;
	}

	void OpenGLTextureCache::ReleaseOwner(const void *owner)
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
				pinnedTextures_.erase(entry->second->texture);
				textures_.erase(entry);
				residentBytesDirty_ = true;
			}
			failedTextures_.erase(lease->first);
			lease = owners_.erase(lease);
		}
	}

	size_t OpenGLTextureCache::ResidentBytes() const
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

	std::shared_ptr<const OpenGLTextureResource> OpenGLTextureCache::Pin(GLuint texture) const
	{
		const auto found = pinnedTextures_.find(texture);
		return found == pinnedTextures_.end() ? std::shared_ptr<const OpenGLTextureResource>() : found->second.lock();
	}

	std::string OpenGLTextureCache::TextureKey(const smTEXTUREHANDLE *texture) const
	{
		std::string key = texture && texture->Name[0] ? texture->Name : "";
		if(texture && (unsigned char)texture->NameA[0] > 1)
		{
			key += "|";
			key += texture->NameA;
		}
		return key;
	}

	GLuint OpenGLTextureCache::Load(OpenGLRenderBackend *, OpenGLRenderBackend *, const smTEXTUREHANDLE *texture, bool srgb, const void *owner)
	{
		if(!texture || !texture->Name[0])
			return 0;

		std::string key = TextureKey(texture);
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
			smTEXTUREHANDLE *legacyTexture = const_cast<smTEXTUREHANDLE *>(texture);
			legacyTexture->Width = found->second->width;
			legacyTexture->Height = found->second->height;
			return found->second->texture;
		}
		if(failedTextures_.find(key) != failedTextures_.end())
			return 0;

		ImageData image;
		if(!LoadImage(texture->Name, &image))
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL texture load failed: %s", texture->Name);
			failedTextures_.insert(key);
			return 0;
		}

		bool mergedAlpha = false;
		if ((unsigned char)texture->NameA[0] > 1 && !image.hasAlpha)
		{
			ImageData alpha;
			if(LoadImage(texture->NameA, &alpha))
			{
				ApplyAlphaImage(&image, alpha);
				mergedAlpha = true;
			}
			else
				Log::getInstance()->output(LOG_ERROR, "OpenGL alpha texture load failed: %s", texture->NameA);
		}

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
			UploadTextureWithMipmaps(image, texture->Name, !mergedAlpha && !srgb, srgb);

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
		smTEXTUREHANDLE *legacyTexture = const_cast<smTEXTUREHANDLE *>(texture);
		legacyTexture->Width = image.width;
		legacyTexture->Height = image.height;
		return textureId;
	}
}
}
