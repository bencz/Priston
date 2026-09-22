#pragma once

#include <SDL.h>

#include "render/backends/RenderBackend.h"
#include "platform/sdl/SubsystemLease.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend : public IRenderBackend
	{
	public:
		OpenGLRenderBackend();
		~OpenGLRenderBackend();

		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync) override;
#ifdef _WIN32
		// Native SDL fixtures/hosts may lend an existing window and context.
		bool Initialize(SDL_Window* window, int width, int height, bool vsync);
#endif
		void Shutdown() override;
		bool Resize(int width, int height) override;

		bool BeginFrame() override;
		void Clear(float r, float g, float b, float a) override;
		void ClearDepth() override;
		void SetScissorRect(bool enabled, int left, int top, int right, int bottom) override;
		bool EndFrame() override;

		OpenGLRenderBackend *Device() { return this; }
		OpenGLRenderBackend *Context() { return this; }
		void *BackBufferView() { return 0; }

		int Width() const { return width_; }
		int Height() const { return height_; }
		unsigned int SampleCount() const { return sampleCount_; }
		int SwapInterval() const { return swapInterval_; }
		RenderBackendMetadata Metadata() const;
		unsigned int DefaultVertexArray() const { return vertexArray_; }

	private:
		bool InitializeWindow(SDL_Window* window, int width, int height, bool vsync);
		Priston::Platform::SdlSubsystemLease videoLease_{SDL_INIT_VIDEO};
		bool ownsWindowWrapper_ = false;
		unsigned int vertexArray_ = 0;
		SDL_Window *window_;
		SDL_GLContext context_;
		bool ownsContext_;
		bool vsync_;
		int width_;
		int height_;
		unsigned int sampleCount_ = 1;
		int swapInterval_ = -1;
	};
}
}
