#pragma once

#include <cstdint>
#include "render/profiling/GpuFrameProfiler.h"

namespace Priston::Render
{
// Completed-frame presentation data. CPU submission includes capture and render
// commands; the wait is the time blocked on the swap chain's frame-latency object
// before rendering (GPU or display still busy); Present is the CPU time in the
// backend's swap/present operation.
// Neither field measures GPU execution time. Counts are from the last frame,
// while the three timing fields are averaged over approximately 250 ms.
struct RenderDiagnostics
{
    bool valid = false;
    double frameMs = 0, cpuSubmitMs = 0, cpuWaitMs = 0, presentMs = 0;
    std::uint64_t worldDraws = 0, shadowDraws = 0, depthPrepassDraws = 0, triangles = 0;
    std::uint64_t testedBatches = 0, rejectedBatches = 0;
    std::uint64_t constantUpdates = 0, constantBytes = 0, paletteBytes = 0;
    // Image layout and access barriers recorded for the frame.
    std::uint64_t imageBarriers = 0;
    // Raw last-frame CPU durations, enabled with F9/CSV. Preparation includes
    // pose/bounds/textures; capture includes resource snapshots and shadows.
    bool actorTimingsValid = false;
    double actorPrepareMs = 0, actorCaptureMs = 0;
    std::uint64_t actorSubmissions = 0, skinnedDraws = 0;
    std::uint64_t skinnedShadowTested = 0, skinnedShadowRejected = 0;
    unsigned pointShadowCandidates = 0, pointShadowResidents = 0, pointShadowUpdates = 0;
    std::uint64_t pointShadowDraws = 0;
    double pointShadowCpuMs = 0; // Valid with actorTimingsValid; inclusive CPU pass cost.
    std::uint64_t textureBytes = 0;
    // Name plate and balloon text (RenderDevice::DrawUiTextLabel): labels held, and labels rasterized since start.
    std::uint64_t textLabelsCached = 0, textLabelsRasterized = 0, textLabelsDeferred = 0;
    int width = 0, height = 0;
    unsigned int sampleCount = 1, sampleLimit = 1;
    // Local video memory in use and the budget, as the backend reports them.
    bool videoMemoryValid = false;
    std::uint64_t videoMemoryUsage = 0, videoMemoryBudget = 0;
    int swapInterval = -1;
    unsigned int frameRateLimit = 0;
    GpuTimingSnapshot gpu;
};

class RenderDiagnosticsWindow
{
public:
    const RenderDiagnostics& Snapshot() const { return snapshot_; }

    void Record(const RenderDiagnostics& sample)
    {
        snapshot_ = sample;
        if(sample.frameMs > 0)
        {
            frameSum_ += sample.frameMs;
            submitSum_ += sample.cpuSubmitMs;
            waitSum_ += sample.cpuWaitMs;
            presentSum_ += sample.presentMs;
            ++frames_;
            if(frameSum_ >= 250.0 || frameAverage_ == 0.0)
            {
                frameAverage_ = frameSum_ / frames_;
                submitAverage_ = submitSum_ / frames_;
                waitAverage_ = waitSum_ / frames_;
                presentAverage_ = presentSum_ / frames_;
                frameSum_ = submitSum_ = waitSum_ = presentSum_ = 0;
                frames_ = 0;
            }
        }
        snapshot_.frameMs = frameAverage_;
        snapshot_.cpuSubmitMs = submitAverage_;
        snapshot_.cpuWaitMs = waitAverage_;
        snapshot_.presentMs = presentAverage_;
    }

private:
    RenderDiagnostics snapshot_{};
    double frameSum_ = 0, submitSum_ = 0, waitSum_ = 0, presentSum_ = 0;
    double frameAverage_ = 0, submitAverage_ = 0, waitAverage_ = 0, presentAverage_ = 0;
    unsigned int frames_ = 0;
};
}
