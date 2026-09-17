#pragma once

#include <chrono>
#include <limits>
#include <string>

#include "render/profiling/FrameMetrics.h"
#include "render/profiling/GameFrameTiming.h"
#if defined(PRISTON_RENDER_OPENGL)
#include "render/backends/opengl/OpenGLGpuFrameProfiler.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#else
#include "render/backends/d3d11/D3D11GpuFrameProfiler.h"
#include "render/backends/d3d11/D3D11RenderBackend.h"
#endif

namespace Priston::Render::Profiling
{
// Diagnostic scopes mirror the existing submission order. They never reorder
// work, wait for GPU completion, or select rendering quality.
class RenderFrameMetrics
{
    using Clock = std::chrono::steady_clock;
#if defined(PRISTON_RENDER_OPENGL)
    using Backend = OpenGLRenderBackend;
    OpenGLGpuFrameProfiler gpu_;
#else
    using Backend = D3D11RenderBackend;
    D3D11GpuFrameProfiler gpu_;
#endif
    FrameMetricsRecorder recorder_;
    Backend* backend_ = nullptr;
    std::uint64_t frameId_ = 0;
    Clock::time_point previousPresent_{};
    Clock::time_point presentStart_{};
    int width_ = 0, height_ = 0, samples_ = 0;

public:
    bool Enabled() const { return backend_ != nullptr; }

    void Initialize(Backend& backend, bool vsync)
    {
        if(!recorder_.Enabled()) return;
        backend_ = &backend;
#if defined(PRISTON_RENDER_OPENGL)
        gpu_.Initialize();
        recorder_.WriteMetadata("renderer", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        recorder_.WriteMetadata("vendor", reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
        recorder_.WriteMetadata("version", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
        recorder_.WriteMetadata("vsync", std::to_string(SDL_GL_GetSwapInterval()).c_str());
#else
        gpu_.Initialize(backend.Device());
        recorder_.WriteMetadata("renderer", "D3D11");
        recorder_.WriteMetadata("vendor", "unverified");
        recorder_.WriteMetadata("version", std::to_string(backend.Device()->GetFeatureLevel()).c_str());
        recorder_.WriteMetadata("vsync", vsync ? "1" : "0");
        IDXGIDevice* device = nullptr;
        if(SUCCEEDED(backend.Device()->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&device))))
        {
            IDXGIAdapter* adapter = nullptr;
            if(SUCCEEDED(device->GetAdapter(&adapter)))
            {
                DXGI_ADAPTER_DESC description{};
                if(SUCCEEDED(adapter->GetDesc(&description)))
                {
                    char name[512]{};
                    WideCharToMultiByte(CP_UTF8, 0, description.Description, -1, name, sizeof(name), nullptr, nullptr);
                    recorder_.WriteMetadata("renderer", name);
                    recorder_.WriteMetadata("vendor", std::to_string(description.VendorId).c_str());
                }
                adapter->Release();
            }
            device->Release();
        }
#endif
        recorder_.WriteMetadata("gpuQueries", gpu_.Ready() ? "available" : "unavailable");
        const char* scene = std::getenv("PRISTON_METRICS_SCENE");
        const char* entities = std::getenv("PRISTON_METRICS_ENTITY_COUNT");
        recorder_.WriteMetadata("scene", scene && *scene ? scene : "unspecified");
        recorder_.WriteMetadata("entityCount", entities && *entities ? entities : "unverified");
        recorder_.WriteMetadata("sceneProvenance", "operator-supplied; not counted by renderer");
#ifdef PRISTON_METRICS_COMPILER
        recorder_.WriteMetadata("compiler", PRISTON_METRICS_COMPILER);
        recorder_.WriteMetadata("buildMode", PRISTON_METRICS_BUILD_TYPE);
#endif
        recorder_.WriteMetadata("counterScope", "draws/triangles/constants: world stage renderer; actors: resource submissions; textureBytes: world cache");
        recorder_.WriteMetadata("worldGpuScope", "first scene replay through final scene replay; excludes early shadows and initial capture/uploads");
        recorder_.WriteMetadata("pointerBits", std::to_string(sizeof(void*) * 8).c_str());
        previousPresent_ = {};
        width_ = height_ = samples_ = 0;
    }

    void Shutdown()
    {
        if(!backend_) return;
        Poll(); // Completed results only; pending tail stays explicitly absent.
        gpu_.Shutdown();
        backend_ = nullptr;
    }

    void BeginFrame()
    {
        if(!backend_) return;
        Poll();
        ++frameId_;
#if defined(PRISTON_RENDER_OPENGL)
        gpu_.BeginFrame(frameId_);
#else
        gpu_.BeginFrame(backend_->Context(), frameId_);
#endif
    }

    void Conditions(int width, int height, int samples)
    {
        if(!backend_) return;
        if(width != width_ || height != height_)
        {
            recorder_.WriteMetadata("resolution", (std::to_string(width) + "x" + std::to_string(height)).c_str());
            width_ = width; height_ = height;
        }
        if(samples != samples_)
        {
            recorder_.WriteMetadata("effectiveMSAA", std::to_string(samples).c_str());
            samples_ = samples;
        }
    }

    void Begin(GpuProfilePass pass)
    {
        if(!backend_) return;
#if defined(PRISTON_RENDER_OPENGL)
        gpu_.Begin(pass);
#else
        gpu_.Begin(backend_->Context(), pass);
#endif
    }
    void End(GpuProfilePass pass)
    {
        if(!backend_) return;
#if defined(PRISTON_RENDER_OPENGL)
        gpu_.End(pass);
#else
        gpu_.End(backend_->Context(), pass);
#endif
    }
    void BeforePresent()
    {
        if(!backend_) return;
#if defined(PRISTON_RENDER_OPENGL)
        gpu_.EndFrame();
#else
        gpu_.EndFrame(backend_->Context());
#endif
        presentStart_ = Clock::now();
    }
    void AfterPresent(Clock::time_point submitStart, CpuFrameSample counters)
    {
        if(!backend_) return;
        const auto now = Clock::now();
        counters.frameId = frameId_;
        counters.simulationMs = ConsumeSimulationTime();
        counters.submitMs = std::chrono::duration<double, std::milli>(presentStart_ - submitStart).count();
        counters.presentMs = std::chrono::duration<double, std::milli>(now - presentStart_).count();
        counters.frameIntervalMs = previousPresent_ == Clock::time_point{} ? 0.0 :
            std::chrono::duration<double, std::milli>(now - previousPresent_).count();
        previousPresent_ = now;
        recorder_.WriteCpu(counters);
    }

private:
    void Poll()
    {
        GpuFrameProfileSample result;
#if defined(PRISTON_RENDER_OPENGL)
        while(gpu_.Poll(&result))
#else
        while(gpu_.Poll(backend_->Context(), &result))
#endif
        {
            GpuPassTimes times;
            times.fill(std::numeric_limits<double>::quiet_NaN());
            static_assert(static_cast<std::size_t>(GpuPass::Count) == kGpuProfilePassCount);
            for(std::size_t i = 0; i < times.size(); ++i)
                if(result.validPassMask & (1u << i)) times[i] = result.milliseconds[i];
            recorder_.WriteGpu(result.frameId, times, result.validPassMask != 0);
        }
    }
};
}
