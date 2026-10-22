#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "presentation/PresentationSettings.h"

#include "core/diagnostics/Log.h"
#include "render/backends/opengl/OpenGLHeaders.h"
#include <algorithm>
#include <cstdlib>
#ifdef _WIN32
#include <SDL_syswm.h>
#endif

namespace
{
void APIENTRY ReportOpenGLMessage(GLenum, GLenum type, GLuint id, GLenum severity, GLsizei, const GLchar *message, const void *)
{
	if (type == GL_DEBUG_TYPE_ERROR || type == GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR || severity == GL_DEBUG_SEVERITY_HIGH)
	{
		Log::getInstance()->output(LOG_ERROR, "OpenGL debug message %u: %s", id, message);
	}
}

void EnableOpenGLDiagnostics()
{
	if (!Priston::Presentation::CurrentDeveloperSettings().openGlDebug)
	{
		return;
	}
	if (!SDL_GL_ExtensionSupported("GL_KHR_debug"))
	{
		Log::getInstance()->output(LOG_DEBUG, "OpenGL debug callback unavailable: GL_KHR_debug is not exposed");
		return;
	}
	const auto callback = reinterpret_cast<PFNGLDEBUGMESSAGECALLBACKPROC>(SDL_GL_GetProcAddress("glDebugMessageCallback"));
	if (callback)
	{
		glEnable(GL_DEBUG_OUTPUT);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		callback(ReportOpenGLMessage, nullptr);
		Log::getInstance()->output(LOG_DEBUG, "OpenGL synchronous diagnostics enabled");
	}
}
} // namespace

namespace Priston
{
namespace Render
{
	OpenGLRenderBackend::OpenGLRenderBackend() :
		window_(0),
		context_(0),
		ownsContext_(false),
		vsync_(false),
		width_(0),
		height_(0)
	{
	}

	OpenGLRenderBackend::~OpenGLRenderBackend()
	{
		Shutdown();
	}

	bool OpenGLRenderBackend::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
		unsigned int)
	{
		Shutdown();
		if(!window || width <= 0 || height <= 0) return false;
#ifdef _WIN32
		// An SDL host may already own this HWND and its current GL context.
		if(auto* current = SDL_GL_GetCurrentWindow())
		{
			SDL_SysWMinfo info{};
			SDL_VERSION(&info.version);
			if(SDL_GetWindowWMInfo(current, &info) && info.subsystem == SDL_SYSWM_WINDOWS &&
				info.info.win.window == window)
				return InitializeWindow(current, width, height, vsync);
		}
		SDL_SetMainReady();
		if(!videoLease_.Acquire()) return false;
		const char* priorHint = SDL_GetHint(SDL_HINT_VIDEO_FOREIGN_WINDOW_OPENGL);
		const std::string savedHint = priorHint ? priorHint : "";
		const bool hadHint = priorHint != nullptr;
		SDL_SetHint(SDL_HINT_VIDEO_FOREIGN_WINDOW_OPENGL, "1");
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
		SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
		// Scene MSAA lives in the filter's framebuffer; the window only receives the
		// single-sample composition and UI.
		SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
		SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
		const auto hostProcedure = GetWindowLongPtrW(window, GWLP_WNDPROC);
		window_ = SDL_CreateWindowFrom(window);
		// SDL subclasses foreign windows for its own event/resize model. The
		// game's Win32 host owns both: in particular SDL's borderless handler
		// clamps WM_NCCALCSIZE to its uninitialized foreign-windowed bounds.
		// Keep only SDL's drawable/context ownership, not its window procedure.
		if(window_) SetWindowLongPtrW(window, GWLP_WNDPROC, hostProcedure);
		if(window_) context_ = SDL_GL_CreateContext(window_);
		if(!context_ && window_)
		{
			SDL_DestroyWindow(window_);
			window_ = nullptr;
		}
		if(hadHint) SDL_SetHint(SDL_HINT_VIDEO_FOREIGN_WINDOW_OPENGL, savedHint.c_str());
		else SDL_ResetHint(SDL_HINT_VIDEO_FOREIGN_WINDOW_OPENGL);
		ownsWindowWrapper_ = window_ != nullptr;
		ownsContext_ = context_ != nullptr;
		if(!context_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL Win32 window/context setup failed: %s", SDL_GetError());
			Shutdown();
			return false;
		}
		return InitializeWindow(window_, width, height, vsync);
#else
		return InitializeWindow(window, width, height, vsync);
#endif
	}

#ifdef _WIN32
	bool OpenGLRenderBackend::Initialize(SDL_Window* window, int width, int height, bool vsync)
	{
		Shutdown();
		return InitializeWindow(window, width, height, vsync);
	}
#endif

	void OpenGLRenderBackend::ApplySwapInterval()
	{
		// Adaptive synchronization tears a late frame instead of waiting a whole
		// extra refresh; drivers without it get ordinary synchronization.
		int swapResult = SDL_GL_SetSwapInterval(vsync_ ? -1 : 0);
		if(vsync_ && swapResult != 0)
			swapResult = SDL_GL_SetSwapInterval(1);
		swapInterval_ = SDL_GL_GetSwapInterval();
		Log::getInstance()->output(LOG_DEBUG,
			"OpenGL presentation: synchronized=%d effective interval=%d result=%d",
			vsync_ ? 1 : 0, swapInterval_, swapResult);
	}

	void OpenGLRenderBackend::SetVSync(bool vsync)
	{
		if(vsync == vsync_ || !context_)
			return;
		vsync_ = vsync;
		ApplySwapInterval();
	}

	bool OpenGLRenderBackend::InitializeWindow(SDL_Window* window, int width, int height, bool vsync)
	{
		if (!window || width <= 0 || height <= 0)
		{
			return false;
		}

		window_ = window;
		width_ = width;
		height_ = height;
		vsync_ = vsync;

		if(!context_ && SDL_GL_GetCurrentWindow() == window_)
			context_ = SDL_GL_GetCurrentContext();
		if (!context_)
		{
			context_ = SDL_GL_CreateContext(window_);
			ownsContext_ = context_ != 0;
		}

		if (!context_)
		{
			Log::getInstance()->output(LOG_ERROR, "SDL_GL_CreateContext failed: %s", SDL_GetError());
			Shutdown();
			return false;
		}

		if (SDL_GL_MakeCurrent(window_, context_) != 0)
		{
			Log::getInstance()->output(LOG_ERROR, "SDL_GL_MakeCurrent failed: %s", SDL_GetError());
			Shutdown();
			return false;
		}
		if (!InitializeOpenGLFunctions())
		{
			Shutdown();
			return false;
		}
		EnableOpenGLDiagnostics();
		Log::getInstance()->output(LOG_DEBUG, "OpenGL device: vendor=%s renderer=%s version=%s", glGetString(GL_VENDOR), glGetString(GL_RENDERER), glGetString(GL_VERSION));
		int windowWidth = 0;
		int windowHeight = 0;
		int drawableWidth = 0;
		int drawableHeight = 0;
		SDL_GetWindowSize(window_, &windowWidth, &windowHeight);
		SDL_GL_GetDrawableSize(window_, &drawableWidth, &drawableHeight);
		Log::getInstance()->output(LOG_DEBUG,
			"SDL video: driver=%s flags=0x%x requested=%dx%d window=%dx%d drawable=%dx%d",
			SDL_GetCurrentVideoDriver(), SDL_GetWindowFlags(window_),
			width_, height_, windowWidth, windowHeight, drawableWidth, drawableHeight);
		GLint major = 0;
		GLint minor = 0;
		glGetIntegerv(GL_MAJOR_VERSION, &major);
		glGetIntegerv(GL_MINOR_VERSION, &minor);
		if (major < 4 || (major == 4 && minor < 6))
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL 4.6 core or later is required (driver provides %d.%d)", major, minor);
			Shutdown();
			return false;
		}
		GLint textureUnits = 0;
		glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &textureUnits);
		// Eight material stages, three directional cascades, the local atlas, the
		// environment probe's two cubes and BRDF table, the light-cluster buffer
		// (as words and as texels), the scene occlusion, the screen reflections'
		// previous scene and camera depth and the local reflection probe are
		// visible to the world shaders (bindings 0-20).
		constexpr GLint requiredTextureUnits = 21;
		if (textureUnits < requiredTextureUnits)
		{
			Log::getInstance()->output(LOG_ERROR,
				"OpenGL requires at least %d fragment texture units (driver exposes %d)",
				requiredTextureUnits, textureUnits);
			Shutdown();
			return false;
		}

		ApplySwapInterval();
		Resize(width_, height_);

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDisable(GL_CULL_FACE);
		glGenVertexArrays(1, &vertexArray_);
		glBindVertexArray(vertexArray_);
		glEnable(GL_BLEND);
		glClearDepth(1.0);
		glEnable(GL_MULTISAMPLE);
		nvidiaMemoryInfo_ = SDL_GL_ExtensionSupported("GL_NVX_gpu_memory_info") == SDL_TRUE;
		atiMemoryInfo_ = SDL_GL_ExtensionSupported("GL_ATI_meminfo") == SDL_TRUE;
		GLint sampleBuffers = 0;
		GLint samples = 0;
		glGetIntegerv(GL_SAMPLE_BUFFERS, &sampleBuffers);
		glGetIntegerv(GL_SAMPLES, &samples);
		sampleCount_ = sampleBuffers > 0 && samples > 0
			? static_cast<unsigned int>(samples) : 1u;
		Log::getInstance()->output(LOG_DEBUG,
			"OpenGL framebuffer multisampling: buffers=%d samples=%d",
			sampleBuffers, samples);
		if(glGetError() == GL_NO_ERROR) return true;
		Shutdown();
		return false;
	}

	VideoMemoryStatus OpenGLRenderBackend::QueryVideoMemory() const
	{
		VideoMemoryStatus status;
		constexpr std::int64_t kKilobyte = 1024;
		if(nvidiaMemoryInfo_)
		{
			constexpr GLenum kTotal = 0x9048, kAvailable = 0x9049, kEvictions = 0x904A;
			GLint total = 0, available = 0, evictions = 0;
			glGetIntegerv(kTotal, &total);
			glGetIntegerv(kAvailable, &available);
			glGetIntegerv(kEvictions, &evictions);
			if(total <= 0) return status;
			status.valid = true;
			status.budget = static_cast<std::uint64_t>(total) * kKilobyte;
			status.usage = static_cast<std::uint64_t>(std::max(total - available, 0)) * kKilobyte;
			status.headroom = static_cast<std::int64_t>(available) * kKilobyte;
			status.evictions = static_cast<std::uint64_t>(std::max(evictions, 0));
		}
		else if(atiMemoryInfo_)
		{
			// Free texture memory, largest free block, auxiliary free, largest auxiliary block.
			constexpr GLenum kTextureFree = 0x87FC;
			GLint free[4] = {};
			glGetIntegerv(kTextureFree, free);
			if(free[0] <= 0) return status;
			status.valid = true;
			status.headroom = static_cast<std::int64_t>(free[0]) * kKilobyte;
		}
		return status;
	}

	void OpenGLRenderBackend::Shutdown()
	{
		if (vertexArray_ && context_)
		{
			SDL_GL_MakeCurrent(window_, context_);
			glDeleteVertexArrays(1, &vertexArray_);
			vertexArray_ = 0;
		}
		if (ownsContext_ && context_)
		{
			SDL_GL_DeleteContext(context_);
		}
		context_ = 0;
		sampleCount_ = 1;
		ownsContext_ = false;
		if(ownsWindowWrapper_ && window_) SDL_DestroyWindow(window_);
		ownsWindowWrapper_ = false;
		window_ = 0;
		videoLease_.Reset();
		width_ = 0;
		height_ = 0;
	}

	bool OpenGLRenderBackend::Resize(int width, int height)
	{
		if(width <= 0 || height <= 0)
			return false;
		width_ = width;
		height_ = height;
		glViewport(0, 0, width_, height_);
		return true;
	}

	bool OpenGLRenderBackend::BeginFrame()
	{
		if (!window_ || !context_)
		{
			return false;
		}
		if (SDL_GL_MakeCurrent(window_, context_) != 0)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL frame context activation failed: %s", SDL_GetError());
			return false;
		}
		glDisable(GL_SCISSOR_TEST);
		return true;
	}

	void OpenGLRenderBackend::Clear(float r, float g, float b, float a)
	{
		glDepthMask(GL_TRUE);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glClearColor(r, g, b, a);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	void OpenGLRenderBackend::ClearDepth()
	{
		// Depth-only clear. Depth WRITES must be enabled for glClear to touch the
		// depth buffer; some draw paths leave glDepthMask(GL_FALSE) (e.g. blended
		// passes), so force it on before clearing.
		glDepthMask(GL_TRUE);
		glClear(GL_DEPTH_BUFFER_BIT);
	}

	void OpenGLRenderBackend::SetScissorRect(bool enabled, int left, int top, int right, int bottom)
	{
		if(!enabled)
		{
			glDisable(GL_SCISSOR_TEST);
			return;
		}
		left = std::max(0, std::min(left, width_));
		right = std::max(left, std::min(right, width_));
		top = std::max(0, std::min(top, height_));
		bottom = std::max(top, std::min(bottom, height_));
		glScissor(left, height_ - bottom, right - left, bottom - top);
		glEnable(GL_SCISSOR_TEST);
	}

	bool OpenGLRenderBackend::EndFrame()
	{
		if(!window_ || !context_ || SDL_GL_GetCurrentContext() != context_)
			return false;
		// SDL2's swap API has no return status; do not invent driver-loss detection.
		SDL_GL_SwapWindow(window_);
		return true;
	}

	RenderBackendMetadata OpenGLRenderBackend::Metadata() const
	{
		const auto description = [](GLenum field) -> std::string {
			const auto* value = glGetString(field);
			return value ? reinterpret_cast<const char*>(value) : "unavailable";
		};
		if(!context_) return {"OpenGL", "unavailable", "unavailable", swapInterval_};
		return {description(GL_RENDERER), description(GL_VENDOR), description(GL_VERSION),
			SDL_GL_GetSwapInterval()};
	}

	bool OpenGLRenderBackend::ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height) const
	{
		GLint priorRead = 0, priorBuffer = 0;
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &priorRead);
		glGetIntegerv(GL_READ_BUFFER, &priorBuffer);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, presentationFramebuffer_);
		glReadBuffer(presentationFramebuffer_ ? GL_COLOR_ATTACHMENT0 : GL_BACK);
		width = width_;
		height = height_;
		rgba.resize(static_cast<std::size_t>(width) * height * 4);
		glPixelStorei(GL_PACK_ALIGNMENT, 4);
		glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		glReadBuffer(static_cast<GLenum>(priorBuffer));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(priorRead));
		return glGetError() == GL_NO_ERROR && width > 0 && height > 0;
	}
}
}
