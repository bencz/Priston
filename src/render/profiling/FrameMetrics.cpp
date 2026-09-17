#include "FrameMetrics.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iomanip>
#include <locale>
#include <mutex>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Priston::Render::Profiling
{
namespace
{
constexpr std::size_t kMaximumBufferedBytes = 1024 * 1024;
constexpr std::size_t kWakeWriterAtBytes = 64 * 1024;
constexpr const char* kHeader =
    "recordType,frameId,simulationMs,submitMs,presentMs,frameIntervalMs,actorSubmissions,draws,triangles,constantBytes,textureBytes,gpuPass,gpuMs,metadataKey,metadataValue\n";
constexpr const char* kPassNames[] = {"world", "shadow0", "shadow1", "shadow2", "post", "ui", "frame"};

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
void AppendNumber(std::ostringstream& row, T value)
{
    row << value;
}

void AppendMs(std::ostringstream& row, double value)
{
    row.imbue(std::locale::classic());
    if(std::isfinite(value)) row << std::setprecision(9) << value;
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

    void Append(const std::string& row)
    {
        if(!enabled.load(std::memory_order_acquire)) return;
        // This lock only updates the bounded queue. The writer swaps it under
        // the same lock, then releases it before formatting or doing any I/O.
        std::lock_guard<std::mutex> lock(mutex);
        if(stopping || row.size() > kMaximumBufferedBytes ||
           queuedBytes + row.size() > kMaximumBufferedBytes)
        {
            droppedRows.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        queue.push_back(row);
        queuedBytes += row.size();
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
    const char* path = std::getenv("PRISTON_FRAME_METRICS");
    if(path && *path) impl_ = std::make_unique<Impl>(path);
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
    std::ostringstream row;
    row.imbue(std::locale::classic());
    row << "cpu,";
    AppendNumber(row, sample.frameId); row << ',';
    AppendMs(row, sample.simulationMs); row << ',';
    AppendMs(row, sample.submitMs); row << ',';
    AppendMs(row, sample.presentMs); row << ',';
    AppendMs(row, sample.frameIntervalMs); row << ',';
    AppendNumber(row, sample.actors); row << ',';
    AppendNumber(row, sample.draws); row << ',';
    AppendNumber(row, sample.triangles); row << ',';
    AppendNumber(row, sample.constantBytes); row << ',';
    AppendNumber(row, sample.textureBytes); row << ",,,,\n";
    impl_->Append(row.str());
}

void FrameMetricsRecorder::WriteGpu(std::uint64_t frameId, const GpuPassTimes& passMs, bool valid)
{
    if(!Enabled() || !valid) return;
    for(std::size_t index = 0; index < passMs.size(); ++index)
    {
        if(!std::isfinite(passMs[index])) continue;
        std::ostringstream row;
        row.imbue(std::locale::classic());
        row << "gpu," << frameId << ",,,,,,,,,," << kPassNames[index] << ',';
        AppendMs(row, passMs[index]);
        row << ",,\n";
        impl_->Append(row.str());
    }
}

void FrameMetricsRecorder::Flush()
{
    if(!impl_) return;
    impl_->Flush();
}
}
