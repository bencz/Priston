#include "render/profiling/RenderFrameMetrics.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace
{
using namespace Priston::Render;
auto realGetQuery = glGetQueryObjectuiv;
auto realGetResult = glGetQueryObjectui64v;
auto realTimestamp = glQueryCounter;
bool holdQueries = false;
unsigned resultReads = 0, timestampWrites = 0;

void APIENTRY GetQuery(GLuint object, GLenum parameter, GLuint* value)
{
    if(holdQueries && parameter == GL_QUERY_RESULT_AVAILABLE) { *value = GL_FALSE; return; }
    realGetQuery(object, parameter, value);
}
void APIENTRY GetResult(GLuint object, GLenum parameter, GLuint64* value)
{
    ++resultReads;
    realGetResult(object, parameter, value);
}
void APIENTRY Timestamp(GLuint object, GLenum target)
{
    ++timestampWrites;
    realTimestamp(object, target);
}
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

void FinishFrame(Profiling::RenderFrameMetrics& metrics, OpenGLRenderBackend& backend, bool shadow)
{
    if(shadow)
    {
        metrics.Begin(GpuProfilePass::Shadow0);
        backend.Clear(0, 0, 0, 1);
        metrics.End(GpuProfilePass::Shadow0);
    }
    metrics.Begin(GpuProfilePass::World);
    backend.Clear(0, 0, 0, 1);
    metrics.End(GpuProfilePass::World);
    metrics.BeforePresent();
}
}

int main()
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("GPU diagnostics fixture", 0, 0, 64, 64,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int status = 0;
    try
    {
        OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 64, 64, false), "backend initialization failed");
        realGetQuery = glGetQueryObjectuiv;
        realGetResult = glGetQueryObjectui64v;
        realTimestamp = glQueryCounter;
        glGetQueryObjectuiv = GetQuery;
        glGetQueryObjectui64v = GetResult;
        glQueryCounter = Timestamp;
        auto finish = reinterpret_cast<void (APIENTRY*)()>(SDL_GL_GetProcAddress("glFinish"));
        Require(finish != nullptr, "test completion function unavailable");

        Profiling::RenderFrameMetrics metrics;
        metrics.Initialize(backend);
        metrics.BeginFrame();
        FinishFrame(metrics, backend, true);
        Require(!metrics.Enabled() && timestampWrites == 0, "profiling active while F9/CSV disabled");
        metrics.SetDiagnosticsEnabled(true);
        metrics.BeginFrame();
        FinishFrame(metrics, backend, true); // frame 2
        Require(metrics.GpuTimings().available, "GPU timestamps unavailable");
        holdQueries = true;
        metrics.BeginFrame();
        Require(resultReads == 0 && metrics.GpuTimings().sample.validPassMask == 0,
            "pending query read back or fabricated a sample");
        FinishFrame(metrics, backend, false); // frame 3 has no shadow
        finish(); // Fixture only, never in the profiler.
        holdQueries = false;
        metrics.BeginFrame();
        const auto sample = metrics.GpuTimings();
        Require(sample.sample.frameId == 3 && sample.ageFrames == 1,
            "diagnostics lost source frame or age");
        Require(sample.sample.validPassMask == (GpuProfilePassBit(GpuProfilePass::World) |
            GpuProfilePassBit(GpuProfilePass::Frame)), "absent passes retained stale shadow timing");
        Require(sample.sample.milliseconds[static_cast<unsigned>(GpuProfilePass::Frame)] >=
            sample.sample.milliseconds[static_cast<unsigned>(GpuProfilePass::World)],
            "frame GPU span smaller than nested world span");
        FinishFrame(metrics, backend, false);

        // Saturate the ring. Queries must be skipped, never synchronously read
        // or overwritten, while all prior frames remain unavailable.
        holdQueries = true;
        const unsigned readsBefore = resultReads;
        for(int i = 0; i < 20; ++i)
        {
            metrics.BeginFrame();
            FinishFrame(metrics, backend, false);
        }
        Require(resultReads == readsBefore, "ring pressure forced a blocking result read");
        const unsigned writesWhenFull = timestampWrites;
        metrics.BeginFrame();
        FinishFrame(metrics, backend, false);
        Require(timestampWrites == writesWhenFull, "pending query slot overwritten");
        finish();
        holdQueries = false;
        metrics.BeginFrame();
        Require(metrics.GpuTimings().sample.frameId == 19,
            "ring storage order replaced the newest completed sample");
        metrics.SetDiagnosticsEnabled(false); // mid-frame; still close scopes
        FinishFrame(metrics, backend, false);
        const unsigned disabledWrites = timestampWrites;
        metrics.BeginFrame();
        FinishFrame(metrics, backend, true);
        Require(timestampWrites == disabledWrites && !metrics.GpuTimings().enabled,
            "turning F9 off kept issuing queries");
        metrics.SetDiagnosticsEnabled(true);
        metrics.BeginFrame();
        Require(metrics.GpuTimings().sample.validPassMask == 0, "previous F9 session sample reused");
        FinishFrame(metrics, backend, false);

        // Every pass fits one frame's queries, including the composition spans
        // recorded through the timer interface the filter effect holds.
        metrics.BeginFrame();
        GpuPassTimer& timer = metrics;
        for(std::size_t index = 0; index < kGpuProfilePassCount; ++index)
        {
            const auto pass = static_cast<GpuProfilePass>(index);
            if(pass == GpuProfilePass::Frame)
                continue;
            timer.Begin(pass);
            backend.Clear(0, 0, 0, 1);
            timer.End(pass);
        }
        metrics.BeforePresent();
        finish();
        metrics.BeginFrame();
        Require(metrics.GpuTimings().sample.validPassMask == (1u << kGpuProfilePassCount) - 1,
            "a GPU pass span was not recorded");
        FinishFrame(metrics, backend, false);
        metrics.Shutdown();
        Require(!metrics.GpuTimings().available, "shutdown retained query resources");
        glGetQueryObjectuiv = realGetQuery;
        glGetQueryObjectui64v = realGetResult;
        glQueryCounter = realTimestamp;
        Require(glGetError() == GL_NO_ERROR, "GPU diagnostics emitted GL error");
        backend.Shutdown();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what()); status = 1;
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
