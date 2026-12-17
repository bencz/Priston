#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include "render/profiling/CpuDurationScope.h"

namespace Priston::Render::Profiling
{
enum class ProjectedCpuSection : std::size_t
{
    GeomVertex2D, Projection, DynamicLight, ObjectLight, ClipFaces,
    BuildVertices, AddStageVertex, AddObjectVertex, Render, Picking, RenderMaterial,
    // Actor pose evaluation on the game thread, outside actorPrepareMs.
    ActorEvaluateModels, ActorNodeTransform, Count
};
using ProjectedCpuSamples = std::array<CpuScopeSample,
    static_cast<std::size_t>(ProjectedCpuSection::Count)>;
bool ProjectedCpuProfilingAvailable() noexcept;

// The existing frame recorder attaches this sink on its render thread only.
// It spans presentations, including CPU preparation before lazy BeginFrame.
// Fine per-vertex clocks require a separate opt-in, independent of the HUD.
inline thread_local ProjectedCpuSamples* projectedCpuSamples = nullptr;
inline CpuScopeSample* ProjectedCpuSample(ProjectedCpuSection section)
{
    return projectedCpuSamples ? &(*projectedCpuSamples)[static_cast<std::size_t>(section)] : nullptr;
}

// All durations are milliseconds. frameId belongs to the frame that produced
// the work, rather than the frame in which a delayed GPU query became ready.
struct CpuFrameSample
{
    std::uint64_t frameId = 0;
    double simulationMs = 0.0;
    // Render CPU work, excluding waitMs.
    double submitMs = 0.0;
    // Blocked on the swap chain's frame-latency object before rendering:
    // the GPU or the display was still busy with earlier frames.
    double waitMs = 0.0;
    double presentMs = 0.0;
    double frameIntervalMs = 0.0;
    // Draw-time actor-resource submissions. This is not a count of unique
    // visible gameplay entities: an actor may submit more than once.
    std::uint32_t actors = 0;
    std::uint32_t draws = 0;
    std::uint64_t triangles = 0;
    std::uint64_t constantBytes = 0;
    std::uint64_t textureBytes = 0;
    std::uint64_t uiDraws = 0, projectedDraws = 0;
    std::uint64_t uiVertexBytes = 0, projectedVertexBytes = 0;
    std::uint64_t shadowDraws = 0, paletteBytes = 0;
    std::uint64_t textureBindings = 0, pipelineStateChanges = 0;
    std::uint64_t replaySegments = 0, capturedVertexBytes = 0, uiTextureBytes = 0;
    // Inclusive CPU subscopes of submitMs; these overlap other frame work.
    double actorPrepareMs = 0.0, actorCaptureMs = 0.0;
    std::uint64_t testedBatches = 0, rejectedBatches = 0;
    // Per-batch light selection totals, not unique emitters or shaded pixels.
    std::uint64_t pointLightsTested = 0, pointLightsSelected = 0;
    std::uint64_t pointShadowCandidates = 0, pointShadowResidents = 0, pointShadowUpdates = 0;
    std::uint64_t pointShadowDraws = 0;
    // Inclusive CPU selection, caster invalidation and submission; not GPU time.
    double pointShadowCpuMs = 0.0;
    // Image layout and access barriers recorded for the frame.
    std::uint64_t imageBarriers = 0;
};

enum class GpuPass : std::size_t
{
    World,
    Shadow0,
    Shadow1,
    Shadow2,
    Post,
    Ui,
    Frame,
    PointShadows,
    AmbientOcclusion,
    EnvironmentProbe,
    LocalProbe,
    Resolve,
    Volumetric,
    DepthOfField,
    Temporal,
    MotionBlur,
    Bloom,
    Adaptation,
    Composition,
    CameraDepth,
    Atmosphere,
    AntiAliasing,
    Count
};

using GpuPassTimes = std::array<double, static_cast<std::size_t>(GpuPass::Count)>;

// An opt-in asynchronous CSV writer. The developer setting frameMetricsPath
// supplies its output path at construction; no game behaviour changes when it is empty.
class FrameMetricsRecorder
{
public:
    FrameMetricsRecorder();
    ~FrameMetricsRecorder();
    FrameMetricsRecorder(const FrameMetricsRecorder&) = delete;
    FrameMetricsRecorder& operator=(const FrameMetricsRecorder&) = delete;

    bool Enabled() const;
    void WriteMetadata(const char* key, const char* value);
    void WriteCpu(const CpuFrameSample& sample);
    void WriteGpu(std::uint64_t frameId, const GpuPassTimes& passMs, bool valid);
    void WriteProjectedCpu(std::uint64_t frameId, const ProjectedCpuSamples& samples);
    void Flush();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
