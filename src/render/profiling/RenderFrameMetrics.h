#pragma once

#include <algorithm>
#include <chrono>
#include "presentation/PresentationSettings.h"
#include <limits>
#include <memory>
#include <string>

#include "render/profiling/FrameMetrics.h"
#include "render/profiling/GameFrameTiming.h"
#include "render/backends/BackendTypes.h"

namespace Priston::Render::Profiling
{
// Diagnostic scopes mirror the existing submission order. They never reorder
// work, wait for GPU completion, or select rendering quality.
class RenderFrameMetrics final : public GpuPassTimer
{
    using Clock = std::chrono::steady_clock;
    using Backend = ModernRenderBackend;
    ModernGpuFrameProfiler gpu_;
    // Opened by the first Initialize, after the developer settings are read.
    std::unique_ptr<FrameMetricsRecorder> recorder_;
    Backend* backend_ = nullptr;
    std::uint64_t frameId_ = 0;
    Clock::time_point previousPresent_{};
    Clock::time_point presentStart_{};
    int width_ = 0, height_ = 0, samples_ = 0;
    bool diagnosticsRequested_ = false;
    bool activeFrame_ = false;
    bool gpuAttempted_ = false;
    std::uint64_t diagnosticsFirstFrame_ = 0;
    GpuFrameProfileSample latestGpu_{};
    ProjectedCpuSamples projectedSamples_{};
    bool projectedRequested_ = false;

public:
    bool Enabled() const { return backend_ && activeFrame_; }
    void SetDiagnosticsEnabled(bool enabled)
    {
        if(enabled == diagnosticsRequested_) return;
        diagnosticsRequested_ = enabled;
        latestGpu_ = {};
        diagnosticsFirstFrame_ = frameId_ + 1;
        // Query allocation and scopes change only at the next frame boundary.
    }
    GpuTimingSnapshot GpuTimings() const
    {
        GpuTimingSnapshot snapshot;
        snapshot.enabled = diagnosticsRequested_ || RecorderEnabled();
        snapshot.available = gpu_.Ready();
        snapshot.sample = latestGpu_;
        snapshot.ageFrames = latestGpu_.frameId ? frameId_ - latestGpu_.frameId : 0;
        return snapshot;
    }

    void Initialize(Backend& backend)
    {
        backend_ = &backend;
        if(!recorder_) recorder_ = std::make_unique<FrameMetricsRecorder>();
        if(!RecorderEnabled()) return;
        const auto& developer = Priston::Presentation::CurrentDeveloperSettings();
        projectedRequested_ = ProjectedCpuProfilingAvailable() && developer.projectedMetrics;
        projectedSamples_ = {};
        if(projectedRequested_) projectedCpuSamples = &projectedSamples_;
        recorder_->WriteMetadata("projectedCpuProfilingAvailable", ProjectedCpuProfilingAvailable() ? "true" : "false");
        recorder_->WriteMetadata("projectedCpuScopes", projectedRequested_
            ? "inclusive; render thread between presentations; per-call clocks enabled; not additive or directly comparable to uninstrumented FPS"
            : "disabled");
        InitializeGpu();
        const auto metadata = backend.Metadata();
        recorder_->WriteMetadata("renderer", metadata.renderer.c_str());
        recorder_->WriteMetadata("vendor", metadata.vendor.c_str());
        recorder_->WriteMetadata("version", metadata.version.c_str());
        recorder_->WriteMetadata("vsync", std::to_string(metadata.swapInterval).c_str());
        recorder_->WriteMetadata("gpuQueries", gpu_.Ready() ? "available" : "unavailable");
        recorder_->WriteMetadata("scene", developer.metricsScene.empty() ? "unspecified" :
            developer.metricsScene.c_str());
        recorder_->WriteMetadata("entityCount", developer.metricsEntityCount.empty() ? "unverified" :
            developer.metricsEntityCount.c_str());
        recorder_->WriteMetadata("sceneProvenance", "operator-supplied; not counted by renderer");
#ifdef PRISTON_METRICS_COMPILER
        recorder_->WriteMetadata("compiler", PRISTON_METRICS_COMPILER);
        recorder_->WriteMetadata("buildMode", PRISTON_METRICS_BUILD_TYPE);
#endif
        recorder_->WriteMetadata("counterScope", "draws/triangles/constants: world stage renderer; actors: resource submissions; textureBytes: world cache");
        recorder_->WriteMetadata("streamCounterScope", "uiDraws: UI and screen renderer; projectedDraws: effects and visibility probes; vertexBytes: upload payloads; uiTextureBytes: RGBA8 cache; excludes driver storage");
        recorder_->WriteMetadata("stateCounterScope", "textureBindings/pipelineStateChanges/paletteBytes/shadowDraws: stage renderer; replaySegments/capturedVertexBytes: ordered scene replay; not total allocations");
        recorder_->WriteMetadata("pointLightingScope", "pointLightsTested/Selected: per-batch totals, not unique lights or pixels; pointShadowCandidates/Residents/Updates: emitters; pointShadowDraws: subset of shadowDraws; pointShadowCpuMs: inclusive CPU selection/invalidation/submission, not GPU time or atlas allocation");
        recorder_->WriteMetadata("worldGpuScope", "first scene replay through final scene replay; excludes early shadows and initial capture/uploads");
        recorder_->WriteMetadata("frameGpuScope", "GPU timestamp span before scene clear through final UI; excludes swap; includes pipeline idle intervals; overlaps passes");
        recorder_->WriteMetadata("pointerBits", std::to_string(sizeof(void*) * 8).c_str());
        previousPresent_ = {};
        width_ = height_ = samples_ = 0;
    }

    void Shutdown()
    {
        if(projectedCpuSamples == &projectedSamples_) projectedCpuSamples = nullptr;
        projectedRequested_ = false;
        projectedSamples_ = {};
        if(!backend_) return;
        Poll(); // Completed results only; pending tail stays explicitly absent.
        gpu_.Shutdown();
        backend_ = nullptr;
        gpuAttempted_ = activeFrame_ = false;
        latestGpu_ = {};
        frameId_ = 0;
        diagnosticsFirstFrame_ = 0;
    }

    void BeginFrame()
    {
        if(!backend_) return;
        ++frameId_;
        activeFrame_ = diagnosticsRequested_ || RecorderEnabled();
        if(!activeFrame_) return;
        InitializeGpu();
        Poll();
        gpu_.BeginFrame(backend_->Context(), frameId_);
        Begin(GpuProfilePass::Frame);
    }

    void Conditions(int width, int height, int samples)
    {
        if(!backend_ || !RecorderEnabled()) return;
        if(width != width_ || height != height_)
        {
            recorder_->WriteMetadata("resolution", (std::to_string(width) + "x" + std::to_string(height)).c_str());
            width_ = width; height_ = height;
        }
        if(samples != samples_)
        {
            recorder_->WriteMetadata("effectiveMSAA", std::to_string(samples).c_str());
            samples_ = samples;
        }
    }

    void Begin(GpuProfilePass pass) override
    {
        if(!Enabled()) return;
        gpu_.Begin(backend_->Context(), pass);
    }
    void End(GpuProfilePass pass) override
    {
        if(!Enabled()) return;
        gpu_.End(backend_->Context(), pass);
    }
    // A pass recorded by a parallel context.
    void Begin(GpuProfilePass pass, ModernContext &context)
    {
        if(!Enabled()) return;
        gpu_.Begin(&context, pass);
    }
    void End(GpuProfilePass pass, ModernContext &context)
    {
        if(!Enabled()) return;
        gpu_.End(&context, pass);
    }
    void BeforePresent()
    {
        if(!Enabled()) return;
        End(GpuProfilePass::Frame);
        gpu_.EndFrame(backend_->Context());
        presentStart_ = Clock::now();
    }
    void AfterPresent(Clock::time_point submitStart, CpuFrameSample counters, bool presented)
    {
        if(!Enabled() || !RecorderEnabled()) return;
        if(!presented)
        {
            projectedSamples_ = {};
            recorder_->WriteMetadata("failedPresentationFrame", std::to_string(frameId_).c_str());
            previousPresent_ = {};
            return; // A failed swap is not a completed CPU frame sample.
        }
        const auto now = Clock::now();
        counters.frameId = frameId_;
        counters.simulationMs = ConsumeSimulationTime();
        counters.submitMs = std::max(0.0,
            std::chrono::duration<double, std::milli>(presentStart_ - submitStart).count() - counters.waitMs);
        counters.presentMs = std::chrono::duration<double, std::milli>(now - presentStart_).count();
        counters.frameIntervalMs = previousPresent_ == Clock::time_point{} ? 0.0 :
            std::chrono::duration<double, std::milli>(now - previousPresent_).count();
        previousPresent_ = now;
        recorder_->WriteCpu(counters);
        if(projectedRequested_)
        {
            recorder_->WriteProjectedCpu(frameId_, projectedSamples_);
            projectedSamples_ = {};
        }
    }

private:
    bool RecorderEnabled() const { return recorder_ && recorder_->Enabled(); }
    void InitializeGpu()
    {
        if(gpuAttempted_ || !backend_) return;
        gpuAttempted_ = true;
        gpu_.Initialize(backend_->Device());
    }
    void Poll()
    {
        GpuFrameProfileSample result;
        while(gpu_.Poll(backend_->Context(), &result))
        {
            // Ring slots are polled in storage order, not frame order. Never
            // replace newer results with an older slot or a previous F9 run.
            if(result.frameId >= diagnosticsFirstFrame_ && result.frameId > latestGpu_.frameId)
                latestGpu_ = result;
            if(!RecorderEnabled()) continue;
            GpuPassTimes times;
            times.fill(std::numeric_limits<double>::quiet_NaN());
            static_assert(static_cast<std::size_t>(GpuPass::Count) == kGpuProfilePassCount);
            for(std::size_t i = 0; i < times.size(); ++i)
                if(result.validPassMask & (1u << i)) times[i] = result.milliseconds[i];
            recorder_->WriteGpu(result.frameId, times, result.validPassMask != 0);
        }
    }
};
}
