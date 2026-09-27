#pragma once

#include "platform/Platform.h"
#include "platform/Window.h"
#include <string>

namespace Priston
{
namespace Render
{
	struct RenderBackendMetadata
	{
		std::string renderer;
		std::string vendor;
		std::string version;
		int swapInterval = 0;
	};

	class IRenderBackend
	{
	public:
		virtual ~IRenderBackend() {}

		// multisampleLimit bounds scene MSAA where the backend owns it.
		virtual bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
			unsigned int multisampleLimit = 8) = 0;
		virtual void Shutdown() = 0;
		virtual bool Resize(int width, int height) = 0;

		virtual bool BeginFrame() = 0;
		virtual void Clear(float r, float g, float b, float a) = 0;
		// Clears ONLY the depth buffer (not color), so subsequent draws are never
		// occluded by what was already drawn this frame (e.g. a depth-cleared
		// portrait pass that must sit on top of the stage).
		virtual void ClearDepth() = 0;
		virtual void SetScissorRect(bool enabled, int left, int top, int right, int bottom) = 0;
		// True includes nonfatal occlusion; false means presentation failed.
		virtual bool EndFrame() = 0;
	};
}
}
