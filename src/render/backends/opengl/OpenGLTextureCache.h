#pragma once

#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/shared/AssetTexturePreparation.h"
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
		std::size_t bytes = 0;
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
		using AssetTicket = AssetTextureTicket<GLuint>;
		// Priston color loads synchronously. Other usages are prepared on worker
		// threads: the first request returns 0 and, through pending, a ticket
		// that UploadPreparedTextures completes on the render thread.
		GLuint LoadAsset(OpenGLRenderBackend *device, OpenGLRenderBackend *context,
			const smLib3d::Texture &texture, const std::filesystem::path &directory,
			AssetTextureUsage usage = AssetTextureUsage::Source, const void *owner = nullptr,
			std::shared_ptr<const AssetTicket> *pending = nullptr);
		void UploadPreparedTextures(OpenGLRenderBackend *device, std::chrono::steady_clock::duration budget);
		// Blocks until every requested asset texture is resident or failed.
		void FinishPreparedTextures(OpenGLRenderBackend *device);
		bool PreparingTextures() const { return !prepared_.Empty(); }
		GLuint LoadLinear(OpenGLRenderBackend* device, OpenGLRenderBackend* context,
			const Priston::Render::TextureReference* texture, const void* owner = nullptr)
		{ return Load(device, context, texture, false, owner); }

	  private:
		float maxAnisotropy_ = 0.0f;
		bool formatSupportChecked_ = false;
		BlockFormatSupport formatSupport_;
		PreparedAssetTextures<GLuint> prepared_;
		GLuint Upload(const std::string &key, const DecodedImage &image, const std::function<void()> &uploadMips,
			std::size_t bytes);
		GLuint UploadPrepared(const std::string &key, bool ok, const EncodedTexture &texture);
		const BlockFormatSupport &FormatSupport();
	};
}
}
