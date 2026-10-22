#include "render/backends/BackendTypes.h"
#include "RenderTestMain.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
constexpr int kSize = 32;

void Require(bool condition, const char *message)
{
    if(!condition) throw std::runtime_error(message);
}

std::array<unsigned char, 4> Pixel(ModernRenderBackend &backend, int x, int y)
{
    std::vector<unsigned char> rgba;
    int width = 0, height = 0;
    Require(backend.ReadPresentation(rgba, width, height) && width == kSize && height == kSize,
        "back buffer readback failed");
    const unsigned char *pixel = rgba.data() + (static_cast<std::size_t>(y) * width + x) * 4;
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

// An 8x8 quad at the probe's position and the given depth.
void DrawQuad(ModernRenderBackend &backend, ModernProjectedPrimitiveRenderer &renderer, float depth,
    std::uint32_t color, UiDepthMode depthMode, bool colorWrite)
{
    auto vertices = DepthVisibilityProbe{0, 16, 16, depth, kSize, kSize, 1}.Vertices();
    for(auto &vertex : vertices) vertex.diffuse = color;
    ProjectedPrimitiveState state;
    state.cullMode = CullMode::None;
    renderer.Draw(backend.Context(), vertices.data(), vertices.size(), nullptr, state, UiBlendMode::Opaque,
        depthMode, 0.0f, kSize, kSize, colorWrite);
}

bool Green(const std::array<unsigned char, 4> &pixel)
{
    return pixel[0] < 5 && pixel[1] > 250 && pixel[2] < 5;
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderBackend backend;
    Require(backend.Initialize(window, kSize, kSize, false), "backend initialization failed");
    ModernProjectedPrimitiveRenderer renderer;
    Require(renderer.Initialize(backend.Device()), "projected renderer initialization failed");
    Require(backend.BeginFrame(), "backend frame initialization failed");
    backend.Clear(0.25f, 0.5f, 0.75f, 1.0f);
    const auto scene = Pixel(backend, 16, 16);
    // The back buffer is single-sampled: an unoccluded 8x8 probe passes 64 samples.
    DepthVisibilityProbe probe{16, 16, 16, 0.9f, kSize, kSize, 64.0f};
    const auto finish = [&] { backend.Device()->Flush(); }; // Test synchronization only.

    renderer.BeginFrame(1);
    Require(renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "initial query not reserved");
    Require(!renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "duplicate query reserved");
    Require(renderer.IssuedVisibilityQueries() == 0, "prepare issued GPU work");
    // Discarding a captured segment must not leave its query reserved forever.
    renderer.BeginFrame(2);
    Require(renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "discarded query not released");
    renderer.IssueDepthVisibility(backend.Context(), probe);
    renderer.IssueDepthVisibility(backend.Context(), probe);
    Require(renderer.IssuedVisibilityQueries() == 1, "query issued more than once");
    // Depth 0.95 behind the probe passes only if the probe left the cleared depth.
    DrawQuad(backend, renderer, 0.95f, 0xff00ff00u, UiDepthMode::Read, true);
    finish();
    Require(Green(Pixel(backend, 16, 16)), "visible probe wrote to the scene depth buffer");
    Require(!renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "same-frame query reissued");

    renderer.BeginFrame(3);
    const auto visible = renderer.PrepareDepthVisibility(backend.Context(), probe.key);
    Require(!visible.issue && visible.coverage == 1.0f, "visible result/cadence incorrect");
    renderer.BeginFrame(5); // key 16 is assigned to slot 1 of the four-frame cadence.
    Require(renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "scheduled cadence skipped");
    backend.Clear(0.25f, 0.5f, 0.75f, 1.0f);
    DrawQuad(backend, renderer, 0.2f, 0xffffffffu, UiDepthMode::ReadWrite, false);
    renderer.IssueDepthVisibility(backend.Context(), probe);
    finish();
    const auto sameFrame = renderer.PrepareDepthVisibility(backend.Context(), probe.key);
    Require(!sameFrame.issue && sameFrame.coverage == 1.0f, "result consumed in issuing frame");
    Require(Pixel(backend, 16, 16) == scene, "occlusion query changed scene color");
    DrawQuad(backend, renderer, 0.25f, 0xff00ff00u, UiDepthMode::Read, true);
    Require(Pixel(backend, 16, 16) == scene, "occlusion query cleared the blocking scene depth");
    DrawQuad(backend, renderer, 0.15f, 0xff00ff00u, UiDepthMode::Read, true);
    Require(Green(Pixel(backend, 16, 16)), "occlusion query raised the scene depth");
    renderer.BeginFrame(6);
    const auto blocked = renderer.PrepareDepthVisibility(backend.Context(), probe.key);
    Require(!blocked.issue && blocked.coverage == 0.0f, "blocked query result/cadence incorrect");

    renderer.BeginFrame(9);
    Require(renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "next cadence not reserved");
    backend.ClearDepth();
    const float normalSamples = probe.expectedSamples;
    probe.expectedSamples *= 2.0f;
    renderer.IssueDepthVisibility(backend.Context(), probe);
    probe.expectedSamples = normalSamples;
    finish();
    renderer.BeginFrame(10);
    const auto normalized = renderer.PrepareDepthVisibility(backend.Context(), probe.key);
    Require(!normalized.issue && std::abs(normalized.coverage - 0.5f) < 0.001f,
        "result did not retain the normalization used by its issued probe");

    renderer.BeginFrame(311); // Unused query lifetime is still 300 frames.
    const auto expired = renderer.PrepareDepthVisibility(backend.Context(), probe.key);
    Require(expired.issue && expired.coverage == 0.0f, "expired query state survived eviction");
    probe.width = 0;
    renderer.IssueDepthVisibility(backend.Context(), probe);
    Require(renderer.IssuedVisibilityQueries() == 0, "invalid probe issued GPU work");
    Require(renderer.PrepareDepthVisibility(backend.Context(), probe.key).issue, "invalid probe kept its reservation");
    renderer.EndPass(backend.Context());
    Require(backend.EndFrame(), "presentation failed");
    Require(backend.Device()->ValidationErrors() == 0, "visibility fixture emitted Vulkan validation errors");
    renderer.Shutdown();
    backend.Shutdown();
}
} // namespace

int main()
{
    return RunRenderTest(L"Depth visibility", kSize, kSize, Run);
}
