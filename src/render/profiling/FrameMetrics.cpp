#include "FrameMetrics.h"
#include "render/settings/GraphicsSettings.h"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Priston::Render::Profiling
{
bool ProjectedCpuProfilingAvailable() noexcept
{
#if defined(PRISTON_ENABLE_PROJECTED_PROFILING)
    return true;
#else
    return false;
#endif
}

namespace
{
constexpr std::size_t kMaximumBufferedBytes = 1024 * 1024;
constexpr std::size_t kWakeWriterAtBytes = 64 * 1024;
constexpr const char* kHeader =
    "recordType,frameId,simulationMs,submitMs,presentMs,frameIntervalMs,actorSubmissions,draws,triangles,constantBytes,textureBytes,gpuPass,gpuMs,metadataKey,metadataValue,uiDraws,projectedDraws,uiVertexBytes,projectedVertexBytes,shadowDraws,paletteBytes,textureBindings,pipelineStateChanges,replaySegments,capturedVertexBytes,uiTextureBytes,actorPrepareMs,actorCaptureMs,testedBatches,rejectedBatches,cpuScope,cpuScopeMs,cpuScopeCalls,pointLightsTested,pointLightsSelected,pointShadowCandidates,pointShadowResidents,pointShadowUpdates,pointShadowDraws,pointShadowCpuMs,waitMs,imageBarriers\n";
constexpr const char* kPassNames[] = {"world", "shadow0", "shadow1", "shadow2", "post", "ui", "frame", "pointShadows", "ambientOcclusion",
    "environmentProbe", "localProbe", "resolve", "volumetric", "depthOfField", "temporal", "motionBlur", "bloom", "adaptation", "composition", "cameraDepth",
    "atmosphere", "antiAliasing"};
static_assert(std::size(kPassNames) == static_cast<std::size_t>(GpuPass::Count));

bool CreateNewTrace(const char* path)
{
#ifdef _WIN32
    HANDLE handle = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if(handle == INVALID_HANDLE_VALUE) return false;
    CloseHandle(handle);
    return true;
#else
    const int descriptor = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if(descriptor < 0) return false;
    close(descriptor);
    return true;
#endif
}

std::string Escape(const char* value)
{
    std::string result = "\"";
    for(const char* p = value ? value : ""; *p; ++p)
    {
        if(*p == '\"') result += "\"\"";
        else if(*p != '\r' && *p != '\n') result += *p;
    }
    result += "\"";
    return result;
}

template<typename T>
void AppendNumber(std::string& row, T value)
{
    // All counters are at most uint64_t: 20 decimal digits fit in this buffer.
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    row.append(buffer, result.ptr);
}

void AppendMs(std::string& row, double value)
{
    if(!std::isfinite(value)) return;
    // Preserve defaultfloat/setprecision(9), independent of the process locale.
    // General notation needs at most 9 digits plus sign, point and exponent.
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value,
        std::chars_format::general, 9);
    row.append(buffer, result.ptr);
}
}

struct FrameMetricsRecorder::Impl
{
    std::ofstream file;
    std::mutex mutex;
    std::condition_variable workAvailable;
    std::condition_variable drained;
    std::deque<std::string> queue;
    std::size_t queuedBytes = 0;
    std::atomic<std::uint64_t> droppedRows{0};
    std::uint64_t reportedDrops = 0;
    std::atomic<bool> enabled{false};
    std::thread writer;
    bool stopping = false;
    std::uint64_t requestedFlushTicket = 0;
    std::uint64_t completedFlushTicket = 0;
    bool writing = false;
    bool writeFailed = false;

    explicit Impl(const char* path)
    {
        // A trace is evidence: refuse an existing path, rather than truncating
        // or appending to an earlier capture.
        if(!CreateNewTrace(path)) return;
        file.open(path, std::ios::out | std::ios::app);
        if(!file) return;
        enabled.store(true, std::memory_order_release);
        queue.emplace_back(kHeader);
        queuedBytes = queue.front().size();
        writer = std::thread(&Impl::Run, this);
    }

    void Append(std::string row, std::uint64_t rowCount = 1)
    {
        if(!enabled.load(std::memory_order_acquire)) return;
        // This lock only updates the bounded queue. The writer swaps it under
        // the same lock, then releases it before formatting or doing any I/O.
        std::lock_guard<std::mutex> lock(mutex);
        if(stopping || row.size() > kMaximumBufferedBytes ||
           queuedBytes + row.size() > kMaximumBufferedBytes)
        {
            droppedRows.fetch_add(rowCount, std::memory_order_relaxed);
            return;
        }
        const auto bytes = row.size();
        queue.push_back(std::move(row));
        queuedBytes += bytes;
        if(queuedBytes >= kWakeWriterAtBytes)
            workAvailable.notify_one();
    }

    void WriteRows(std::deque<std::string>& rows)
    {
        if(!enabled.load(std::memory_order_acquire) || rows.empty()) return;
        std::string batch;
        for(const auto& row : rows) batch += row;
        const std::uint64_t dropped = droppedRows.load(std::memory_order_relaxed);
        if(dropped > reportedDrops)
        {
            batch += std::string("metadata,,,,,,,,,,,,,") + Escape("droppedRows") + ",\"" +
                std::to_string(dropped) + "\"\n";
            reportedDrops = dropped;
        }
        file.write(batch.data(), static_cast<std::streamsize>(batch.size()));
        if(!file) { writeFailed = true; enabled.store(false, std::memory_order_release); }
    }

    void Run()
    {
        for(;;)
        {
            std::deque<std::string> rows;
            std::uint64_t flushTicket = 0;
            {
                std::unique_lock<std::mutex> lock(mutex);
                workAvailable.wait_for(lock, std::chrono::milliseconds(20));
                if(queue.empty() && stopping) break;
                rows.swap(queue);
                queuedBytes = 0;
                flushTicket = requestedFlushTicket;
                writing = !rows.empty() || completedFlushTicket < flushTicket;
            }
            WriteRows(rows);
            if(completedFlushTicket < flushTicket && enabled.load(std::memory_order_acquire))
            {
                file.flush();
                if(!file) { writeFailed = true; enabled.store(false, std::memory_order_release); }
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                completedFlushTicket = std::max(completedFlushTicket, flushTicket);
                writing = false;
            }
            drained.notify_all();
        }

        const std::uint64_t dropped = droppedRows.load(std::memory_order_relaxed);
        if(file && !writeFailed)
        {
            if(dropped > reportedDrops)
                file << "metadata,,,,,,,,,,,,,\"droppedRows\",\"" << dropped << "\"\n";
            file << "metadata,,,,,,,,,,,,,\"captureComplete\",\"true\"\n";
            file.flush();
            if(!file) writeFailed = true;
        }
        drained.notify_all();
    }

    void Flush()
    {
        if(!writer.joinable()) return;
        std::unique_lock<std::mutex> lock(mutex);
        const std::uint64_t ticket = ++requestedFlushTicket;
        workAvailable.notify_one();
        drained.wait(lock, [this, ticket] { return completedFlushTicket >= ticket && queue.empty() && !writing; });
    }

    void Stop()
    {
        if(!writer.joinable()) return;
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        workAvailable.notify_one();
        writer.join();
    }
};

FrameMetricsRecorder::FrameMetricsRecorder()
{
    const std::string& path = Priston::Render::CurrentDeveloperSettings().frameMetricsPath;
    if(!path.empty()) impl_ = std::make_unique<Impl>(path.c_str());
}

FrameMetricsRecorder::~FrameMetricsRecorder()
{
    if(impl_) impl_->Stop();
}

bool FrameMetricsRecorder::Enabled() const { return impl_ && impl_->enabled.load(std::memory_order_acquire); }

void FrameMetricsRecorder::WriteMetadata(const char* key, const char* value)
{
    if(!Enabled() || !key || !*key) return;
    impl_->Append(std::string("metadata,,,,,,,,,,,,,") + Escape(key) + ',' + Escape(value) + "\n");
}

void FrameMetricsRecorder::WriteCpu(const CpuFrameSample& sample)
{
    if(!Enabled()) return;
    std::string row;
    row.reserve(256);
    row += "cpu,";
    AppendNumber(row, sample.frameId); row += ',';
    AppendMs(row, sample.simulationMs); row += ',';
    AppendMs(row, sample.submitMs); row += ',';
    AppendMs(row, sample.presentMs); row += ',';
    AppendMs(row, sample.frameIntervalMs); row += ',';
    AppendNumber(row, sample.actors); row += ',';
    AppendNumber(row, sample.draws); row += ',';
    AppendNumber(row, sample.triangles); row += ',';
    AppendNumber(row, sample.constantBytes); row += ',';
    AppendNumber(row, sample.textureBytes); row += ",,,,";
    for(const auto value : {sample.uiDraws, sample.projectedDraws,
        sample.uiVertexBytes, sample.projectedVertexBytes, sample.shadowDraws,
        sample.paletteBytes, sample.textureBindings, sample.pipelineStateChanges,
        sample.replaySegments, sample.capturedVertexBytes, sample.uiTextureBytes})
    {
        row += ',';
        AppendNumber(row, value);
    }
    row += ','; AppendMs(row, sample.actorPrepareMs);
    row += ','; AppendMs(row, sample.actorCaptureMs);
    row += ','; AppendNumber(row, sample.testedBatches);
    row += ','; AppendNumber(row, sample.rejectedBatches);
    row += ",,,"; // Keep cpuScope/cpuScopeMs/cpuScopeCalls at indices 30..32.
    for(const auto value : {sample.pointLightsTested, sample.pointLightsSelected,
        sample.pointShadowCandidates, sample.pointShadowResidents,
        sample.pointShadowUpdates, sample.pointShadowDraws})
    {
        row += ',';
        AppendNumber(row, value);
    }
    row += ','; AppendMs(row, sample.pointShadowCpuMs);
    row += ','; AppendMs(row, sample.waitMs);
    row += ','; AppendNumber(row, sample.imageBarriers);
    row += '\n';
    impl_->Append(std::move(row));
}

void FrameMetricsRecorder::WriteGpu(std::uint64_t frameId, const GpuPassTimes& passMs, bool valid)
{
    if(!Enabled() || !valid) return;
    for(std::size_t index = 0; index < passMs.size(); ++index)
    {
        if(!std::isfinite(passMs[index])) continue;
        std::string row;
        row.reserve(80);
        row += "gpu,";
        AppendNumber(row, frameId);
        row += ",,,,,,,,,,";
        row += kPassNames[index];
        row += ',';
        AppendMs(row, passMs[index]);
        row += ",,\n";
        impl_->Append(std::move(row));
    }
}

void FrameMetricsRecorder::WriteProjectedCpu(std::uint64_t frameId, const ProjectedCpuSamples& samples)
{
    if(!Enabled()) return;
    static constexpr const char* names[] = {"GeomVertex2D", "DxProjectionWork",
        "SetDynamicLight", "SetDynamicObjLight", "ClipRendFace", "BuildProjectedVertices",
        "AddStageVertex", "AddObjectVertex", "RenderD3D", "FindRenderFace2D", "RenderD3DMaterial",
        "EvaluateModels", "GetNodeTransform"};
    static_assert(std::size(names) == std::tuple_size<ProjectedCpuSamples>::value);
    std::string rows;
    rows.reserve(1000);
    for(std::size_t index = 0; index < samples.size(); ++index)
    {
        rows += "cpuScope,";
        AppendNumber(rows, frameId);
        rows.append(29, ',');
        rows += names[index]; rows += ',';
        AppendMs(rows, samples[index].milliseconds); rows += ',';
        AppendNumber(rows, samples[index].calls); rows += '\n';
    }
    impl_->Append(std::move(rows), samples.size());
}

void FrameMetricsRecorder::Flush()
{
    if(!impl_) return;
    impl_->Flush();
}
}
