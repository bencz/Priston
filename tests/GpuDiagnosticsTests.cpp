#include "render/profiling/RenderFrameMetrics.h"
#include "render/shared/GpuQueryFrameState.h"
#include "RenderTestMain.h"

#include <stdexcept>
#include <vector>

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

// Profiled frames recorded inside one backend frame are submitted at its
// present, so their timestamps stay pending however fast the GPU is. OpenGL
// flushes when a pending query is polled and can complete them at any time.
#ifdef PRISTON_RENDER_OPENGL
constexpr bool kPendingUntilPresent = false;
#else
constexpr bool kPendingUntilPresent = true;
#endif

struct Fixture
{
    ModernRenderBackend backend;
    Profiling::RenderFrameMetrics metrics;
    std::uint64_t frame = 0;

    void Begin()
    {
        metrics.BeginFrame();
        ++frame;
    }
    void Finish(bool shadow = false)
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
    void FinishEveryPass()
    {
        // Includes the composition spans recorded through the timer interface
        // the filter effect holds.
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
    }
    // Fixture only, never in the profiler: presenting and reading back
    // completes the recorded frames.
    void Present()
    {
        Require(backend.EndFrame(), "presentation failed");
        Require(backend.BeginFrame(), "backend frame failed");
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(backend.ReadPresentation(rgba, width, height), "GPU completion readback failed");
    }
    // Begins the frame whose poll reads the completed frames. OpenGL reports
    // completed timestamps some polls late; it repeats the last frame's spans
    // until target or a newer frame arrives.
    template<class Record> void Complete(std::uint64_t target, Record&& record)
    {
        Present();
        Begin();
        for(int poll = 0; !kPendingUntilPresent && poll < 32 && metrics.GpuTimings().sample.frameId < target; ++poll)
        {
            record();
            Begin();
        }
    }
    void Complete()
    {
        Complete(frame, [this] { Finish(); });
    }
    bool Newest(std::uint64_t target) const
    {
        const auto id = metrics.GpuTimings().sample.frameId;
        return kPendingUntilPresent ? id == target : id >= target;
    }
};

void Run(Priston::Platform::NativeWindowHandle window)
{
    Fixture fixture;
    auto& metrics = fixture.metrics;
    Require(fixture.backend.Initialize(window, 64, 64, false), "backend initialization failed");
    Require(fixture.backend.BeginFrame(), "backend frame failed");

    metrics.Initialize(fixture.backend);
    fixture.Begin();
    fixture.Finish(true);
    Require(!metrics.Enabled() && !metrics.GpuTimings().enabled && !metrics.GpuTimings().available,
        "profiling active while F9/CSV disabled");
    metrics.SetDiagnosticsEnabled(true);
    fixture.Begin();
    fixture.Finish(true);
    Require(metrics.GpuTimings().available, "GPU timestamps unavailable");
    fixture.Begin();
    Require(!kPendingUntilPresent ||
        (metrics.GpuTimings().sample.frameId == 0 && metrics.GpuTimings().sample.validPassMask == 0),
        "pending query read back or fabricated a sample");
    fixture.Finish(); // no shadow
    const auto unshadowed = fixture.frame;
    fixture.Complete();
    const auto sample = metrics.GpuTimings();
    Require(fixture.Newest(unshadowed) && sample.ageFrames == fixture.frame - sample.sample.frameId &&
        sample.ageFrames >= 1, "diagnostics lost source frame or age");
    Require(sample.sample.validPassMask == (GpuProfilePassBit(GpuProfilePass::World) |
        GpuProfilePassBit(GpuProfilePass::Frame)), "absent passes retained stale shadow timing");
    Require(sample.sample.milliseconds[static_cast<unsigned>(GpuProfilePass::Frame)] >=
        sample.sample.milliseconds[static_cast<unsigned>(GpuProfilePass::World)],
        "frame GPU span smaller than nested world span");
    fixture.Finish();

    // Saturate the ring while its frames are pending. Later frames must be
    // skipped, never read synchronously or written over a pending slot.
    const auto lastHeld = fixture.frame + kGpuQueryFrameRingSize - 1;
    const auto previous = sample.sample.frameId;
    for(int i = 0; i < 20; ++i)
    {
        fixture.Begin();
        Require(!kPendingUntilPresent || metrics.GpuTimings().sample.frameId == previous,
            "ring pressure read back a pending result");
        fixture.Finish();
    }
    fixture.Complete(lastHeld, [&] { fixture.Finish(); });
    Require(fixture.Newest(lastHeld),
        "pending query slot overwritten or an older ring slot replaced the newest sample");
    metrics.SetDiagnosticsEnabled(false); // mid-frame; still close scopes
    fixture.Finish();
    fixture.Present();
    // A full ring of disabled frames, recorded together with the next enabled
    // one: any query they issued would leave its slot pending.
    for(std::size_t i = 0; i < kGpuQueryFrameRingSize; ++i)
    {
        fixture.Begin();
        fixture.Finish(true);
        Require(!metrics.Enabled() && !metrics.GpuTimings().enabled, "turning F9 off kept profiling");
    }
    metrics.SetDiagnosticsEnabled(true);
    fixture.Begin();
    Require(metrics.GpuTimings().sample.frameId == 0 && metrics.GpuTimings().sample.validPassMask == 0,
        "previous F9 session sample reused");
    fixture.Finish();
    const auto enabled = fixture.frame;
    fixture.Complete();
    Require(fixture.Newest(enabled), "turning F9 off kept issuing queries");
    fixture.Finish();

    // Every pass fits one frame's queries.
    fixture.Begin();
    fixture.FinishEveryPass();
    const auto everyPass = fixture.frame;
    fixture.Complete(everyPass, [&] { fixture.FinishEveryPass(); });
    Require(fixture.Newest(everyPass) &&
        metrics.GpuTimings().sample.validPassMask == (1u << kGpuProfilePassCount) - 1,
        "a GPU pass span was not recorded");
    fixture.Finish();
    Require(fixture.backend.EndFrame(), "presentation failed");
    metrics.Shutdown();
    Require(!metrics.GpuTimings().available, "shutdown retained query resources");
#ifdef PRISTON_RENDER_VULKAN
    Require(fixture.backend.Device()->ValidationErrors() == 0, "GPU diagnostics emitted Vulkan validation errors");
#endif
    fixture.backend.Shutdown();
}
}

int main()
{
    return RunRenderTest(L"GPU diagnostics fixture", 64, 64, Run);
}
