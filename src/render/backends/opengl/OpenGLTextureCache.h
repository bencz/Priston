#pragma once

#include <map>
#include <set>
#include <string>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "smLib3d/smd3d.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;

	struct OpenGLTextureResource
	{
		GLuint texture;
		int width;
		int height;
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

	  private:
		float maxAnisotropy_ = 0.0f;
		std::string TextureKey(const smTEXTUREHANDLE *texture) const;
		std::map<std::string, OpenGLTextureResource> textures_;
		std::set<std::string> failedTextures_;
		std::map<std::string, std::set<const void *>> owners_;
	};
}
}
