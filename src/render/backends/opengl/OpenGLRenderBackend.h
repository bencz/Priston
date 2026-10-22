#pragma once

#include <vector>

#include <SDL.h>

#include "render/backends/RenderBackend.h"
#include "render/shared/VideoMemoryBudget.h"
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

		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
			unsigned int multisampleLimit = 8) override;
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
		// Framebuffer receiving the composed scene and UI; zero is the window.
		unsigned int PresentationFramebuffer() const { return presentationFramebuffer_; }
		// RGBA rows of the presentation target, bottom row first. Stalls the GPU;
		// tests and render evidence only.
		bool ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height) const;
		void SetPresentationFramebuffer(unsigned int framebuffer) { presentationFramebuffer_ = framebuffer; }
		int SwapInterval() const { return swapInterval_; }
		// Applies the swap interval immediately; the context must be current.
		void SetVSync(bool vsync);
		// The swap interval blocks inside Present, so BeginFrame never waits.
		double FrameWaitMilliseconds() const { return 0.0; }
		RenderBackendMetadata Metadata() const;
		// Free video memory and evictions from GL_NVX_gpu_memory_info or GL_ATI_meminfo;
		// invalid when the driver exposes neither.
		VideoMemoryStatus QueryVideoMemory() const;
		unsigned int DefaultVertexArray() const { return vertexArray_; }

	private:
		bool InitializeWindow(SDL_Window* window, int width, int height, bool vsync);
		void ApplySwapInterval();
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
		unsigned int presentationFramebuffer_ = 0;
		bool nvidiaMemoryInfo_ = false, atiMemoryInfo_ = false;
	};
}
}
