#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/TextureResidency.h"
#include "render/materials/MaterialDescriptor.h"
#include "assets/textures/ImageDecode.h"
#include <filesystem>
#include <functional>
#include <smLib3d/Asset.h>
#include "render/materials/EffectMaterials.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	struct OpenGLTextureResource
	{
		GLuint texture = 0;
		int width = 0;
		int height = 0;
		~OpenGLTextureResource();
		OpenGLTextureResource() = default;
		OpenGLTextureResource(const OpenGLTextureResource &) = delete;
		OpenGLTextureResource &operator=(const OpenGLTextureResource &) = delete;
	};

    class OpenGLTextureCache : public TextureResidency<OpenGLTextureResource, GLuint, &OpenGLTextureResource::texture>
    {
	public:
		OpenGLTextureCache();
		~OpenGLTextureCache();

		void Clear();
		GLuint Load(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const Priston::Render::TextureReference *texture, bool srgb = false, const void *owner = nullptr);
		GLuint LoadAsset(OpenGLRenderBackend *device, OpenGLRenderBackend *context,
			const smLib3d::Texture &texture, const std::filesystem::path &directory,
			AssetTextureUsage usage = AssetTextureUsage::Source, const void *owner = nullptr);
		GLuint LoadLinear(OpenGLRenderBackend* device, OpenGLRenderBackend* context,
			const Priston::Render::TextureReference* texture, const void* owner = nullptr)
		{ return Load(device, context, texture, false, owner); }

	  private:
		float maxAnisotropy_ = 0.0f;
		GLuint Upload(const std::string &key, const DecodedImage &image, const std::function<void()> &uploadMips);
	};
}
}
