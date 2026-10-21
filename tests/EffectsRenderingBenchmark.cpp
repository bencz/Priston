#include "core/AngleTables.h"
#include "core/GameMath.h"
#include "render/bridge/GameRenderDevice.h"
#include "render/scene/ProjectedGeometry.h"
#include "render/materials/EffectMaterials.h"
#include "render/scene/RenderSystem.h"
#include "NativeTestWindow.h"
#include "RenderEvidence.h"
#include "presentation/PresentationSettings.h"
#include "platform/FileSystem.h"
#ifdef PRISTON_RENDER_OPENGL
#include <SDL.h>
#endif
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Unexpected gameplay collision"); }
DWORD GetSpeedSum(char* name)
{
    DWORD hash = 2166136261u;
    for(; *name; ++name) hash = (hash ^ static_cast<unsigned char>(*name)) * 16777619u;
    return hash;
}
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Unexpected game window pump"); }
#endif

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }

constexpr int width = 1920, height = 1009;

unsigned Argument(const char* text, unsigned maximum)
{
    unsigned value = 0;
    const auto end = text + std::strlen(text);
    const auto parsed = std::from_chars(text, end, value);
    Require(parsed.ec == std::errc{} && parsed.ptr == end && value <= maximum, "Invalid benchmark argument");
    return value;
}

// One textured billboard per effect instance, in the per-quad cycle used by
// cASSAFACE and HoPrimitiveBillboard: Init, camera, face, clip, project, submit.
void DrawEffects(unsigned count, const std::vector<int>& materials, unsigned frame)
{
    auto& geometry = projectedGeometry;
    for(unsigned i = 0; i < count; ++i)
    {
        const bool additive = i % 3 != 0;
        renderDevice.SetDefaultTextureAddress(UiAddressMode::Wrap);
        renderDevice.SetSpecularEnabled(TRUE);
        renderDevice.SetBlendEnabled(TRUE);
        renderDevice.SetSourceBlend(BlendFactor::SourceAlpha);
        renderDevice.SetDestinationBlend(additive ? BlendFactor::One : BlendFactor::InverseSourceAlpha);
        renderDevice.SetTextureMinFilter(0, UiSamplingMode::Linear);
        renderDevice.SetTextureMagFilter(0, UiSamplingMode::Linear);
        renderDevice.SetDepthWriteEnabled(FALSE);
        geometry.Init();
        geometry.SetMaterialGroup(smMaterialGroup);
        geometry.SetCameraPosi(0, 0, 0, 0, 0, 0);
        smFACE2D face{};
        const int column = static_cast<int>(i % 40), row = static_cast<int>((i / 40) % 20);
        const int drift = static_cast<int>((frame * 7 + i * 13) % 64) - 32;
        face.x = (column - 20) * 40 * fONE + drift * fONE;
        face.y = (row - 10) * 36 * fONE;
        face.z = (600 + static_cast<int>(i % 7) * 120) * fONE;
        face.width = face.height = 96 * fONE;
        face.TexRect = {0, 1, 0, 1};
        face.MatNum = materials[i % materials.size()];
        face.Transparency = 200;
        face.r = face.g = face.b = 255;
        if(!geometry.AddFace2D(&face)) continue;
        geometry.SetClipStates(SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM);
        geometry.ClipRendFace();
        geometry.GeomVertex2D(FALSE);
        geometry.RenderD3D();
    }
    renderDevice.SetDepthWriteEnabled(TRUE);
}
}

int main(int argc, char** argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    // Absolute before main switches to the asset root.
    const std::string metrics = TakeArgument(argc, argv, "--metrics");
    const std::string trace = metrics.empty() ? std::string() : std::filesystem::absolute(metrics).string();
    const std::string framesArgument = TakeArgument(argc, argv, "--frames");
    if(argc != 2 && argc != 3)
    {
        std::fprintf(stderr, "Usage: PristonEffectsRenderingBenchmark [--metrics trace.csv] [--frames n] "
            "[--evidence directory] effects[0..5000] [client-assets-root]\n");
        return 1;
    }
    int result = 0;
    try
    {
        const auto count = Argument(argv[1], 5000);
        unsigned frames = 300;
        if(!framesArgument.empty())
            frames = std::max(64u, Argument(framesArgument.c_str(), 100000));
        const auto root = Priston::Platform::NormalizeAssetPath(argc == 3 ? argv[2] : "bin/Client");
        Require(std::filesystem::is_directory(root), "Client asset root does not exist");
        std::filesystem::current_path(root);
        const std::string scene = "Projected billboards: " + std::to_string(count) +
            " instances, per-instance Init/camera/clip/RenderD3D, no world geometry";
        Priston::Presentation::DeveloperSettings developer;
        developer.frameMetricsPath = trace;
        developer.metricsScene = scene;
        developer.metricsEntityCount = argv[1];
        Priston::Presentation::SetDeveloperSettings(developer);
        initSinCos();
#ifdef PRISTON_RENDER_OPENGL
        SDL_SetMainReady();
        if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_Window* window = SDL_CreateWindow("Effects probe", 0, 0, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        const auto context = window ? SDL_GL_CreateContext(window) : nullptr;
        if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
#else
        HWND window = CreateWindowExW(0, L"STATIC", L"Effects probe", WS_OVERLAPPEDWINDOW,
            0, 0, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        Require(window != nullptr, "Window failed");
#endif
        try
        {
            Require(renderDevice.Create() && renderDevice.SetDisplayMode(NativeTestWindow(window), width, height, 32),
                "Render bridge initialization failed");
            renderDevice.SetRenderDiagnosticsEnabled(true);
            SetDxProjection(g_PI / 4.4f, width, height, 20.f, kSceneFarPlane);
            projectedGeometry.CreateRenderBuff(0);
            InitMaterial();
            projectedGeometry.SetMaterialGroup(smMaterialGroup);
            const char* textures[] = {"Effect\\AssaEffect\\flare.tga", "Effect\\AssaEffect\\devine_nature_cross.tga",
                "Effect\\AssaEffect\\BossRunic\\R_e001.bmp", "Effect\\AssaEffect\\BossRunic\\R_e002.bmp",
                "Effect\\AssaEffect\\EvilMaple\\NatureSplash.TGA", "Effect\\AssaEffect\\ChaosKara\\chao_glacial.BMP"};
            std::vector<int> materials;
            for(const char* texture : textures)
            {
                Require(std::filesystem::exists(Priston::Platform::NormalizeAssetPath(texture)), "Effect texture is missing");
                char name[64];
                std::snprintf(name, sizeof(name), "%s", texture);
                const int material = CreateTextureMaterial(name, nullptr, TRUE, FALSE, 0, SMMAT_BLEND_LAMP);
                Require(material >= 0, "Effect material creation failed");
                materials.push_back(material);
            }
            std::vector<double> effectMs;
            for(unsigned frame = 0; frame < frames; ++frame)
            {
                renderDevice.ClearViewport(ClearTarget::ColorAndDepth);
                renderDevice.BeginScene();
                renderDevice.CompleteWorld();
                const auto start = std::chrono::steady_clock::now();
                DrawEffects(count, materials, frame);
                effectMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                if(frame == frames - 1 && !RenderEvidenceDirectory().empty())
                {
                    std::vector<unsigned char> rgba;
                    int capturedWidth = 0, capturedHeight = 0;
                    Require(GetModernRenderSystem()->ReadSceneColor(rgba, capturedWidth, capturedHeight), "Scene readback failed");
                    SaveRenderEvidence(rgba, capturedWidth, capturedHeight, "effects-" + std::to_string(count));
                }
                renderDevice.EndScene();
                renderDevice.Flip();
                IncTextureFrame();
            }
            std::vector<double> measured(effectMs.begin() + std::min<std::size_t>(effectMs.size(), 60), effectMs.end());
            std::sort(measured.begin(), measured.end());
            const auto diagnostics = renderDevice.GetRenderDiagnostics();
            std::printf("effects=%u frames=%u effectCpu p50=%.3f ms p95=%.3f ms cpuSubmit=%.3f ms\n", count, frames,
                measured[measured.size() / 2], measured[measured.size() * 95 / 100], diagnostics.cpuSubmitMs);
            CloseMaterial();
            renderDevice.Shutdown();
        }
        catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
#ifdef PRISTON_RENDER_OPENGL
        SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
#else
        DestroyWindow(window);
#endif
    }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
    return result;
}
