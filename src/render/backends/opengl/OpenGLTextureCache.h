#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "smLib3d/smd3d.h"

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

	class OpenGLTextureCache
	{
	public:
		OpenGLTextureCache();
		~OpenGLTextureCache();

		void Clear();
		void ReleaseOwner(const void *owner);
		size_t ResidentBytes() const;
		GLuint Load(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const smTEXTUREHANDLE *texture, bool srgb = false, const void *owner = nullptr);
		std::shared_ptr<const OpenGLTextureResource> Pin(GLuint texture) const;

	  private:
		float maxAnisotropy_ = 0.0f;
		std::string TextureKey(const smTEXTUREHANDLE *texture) const;
		std::map<std::string, std::shared_ptr<OpenGLTextureResource>> textures_;
		std::unordered_map<GLuint, std::weak_ptr<const OpenGLTextureResource>> pinnedTextures_;
		mutable size_t residentBytes_ = 0;
		mutable bool residentBytesDirty_ = false;
		std::set<std::string> failedTextures_;
		std::map<std::string, std::set<const void *>> owners_;
	};
}
}
