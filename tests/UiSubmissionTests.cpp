#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLUiRenderer.h"
#include "ItemImageAlphaChecks.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { return 0; }
#endif

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

void Draw(OpenGLUiRenderer& ui, OpenGLRenderBackend& backend, int batches)
{
    backend.Clear(0, 0, 0, 1);
    ui.Begin(&backend, 64, 64);
    for(int i = 0; i < batches; ++i)
    {
        // Alternating alpha thresholds force distinct batches without changing
        // opaque fixture pixels. Exercise both triangle and quad submission.
        ui.SetAlphaRef(i % 2 ? 0.1f : 0.0f);
        if(i % 2)
        {
            UiSpriteVertex triangle[] = {
                {{32, 16, 0}, {0, 0}, 0xff00ff00u},
                {{48, 16, 0}, {1, 0}, 0xff00ff00u},
                {{32, 48, 0}, {0, 1}, 0xff00ff00u}};
            ui.DrawTriangles(triangle, 3, nullptr);
        }
        else
            ui.DrawQuad({8, 16, 16, 32}, 0, 0, 1, 1, 0xff0000ffu, nullptr);
    }
    ui.End(&backend);
}

std::array<unsigned char, 64 * 64 * 4> Read()
{
    std::array<unsigned char, 64 * 64 * 4> pixels{};
    glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    Require(glGetError() == GL_NO_ERROR, "UI submission emitted GL error");
    Require(pixels[(32 * 64 + 16) * 4] > 240, "red quad missing");
    Require(pixels[(32 * 64 + 34) * 4 + 1] > 240, "green triangle missing");
    return pixels;
}
}

int main(int argc, char** argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    const int drawableSize = argc == 3 && std::string(argv[1]) == "--item-alpha" ? 128 : 64;
    auto* window = SDL_CreateWindow("UI submission fixture", 0, 0, drawableSize, drawableSize,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int status = 0;
    try
    {
        OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 64, 64, false), "backend failed");
        OpenGLUiRenderer ui;
        Require(ui.Initialize(&backend), "UI initialization failed");
        Draw(ui, backend, 2);
        const auto expected = Read();
        GLuint unrelated = 0;
        glGenVertexArrays(1, &unrelated);
        // A different renderer owns the current VAO between UI runs.
        glBindVertexArray(unrelated);
        Draw(ui, backend, 256);
        Require(Read() == expected, "batch transitions changed pixels");
        ui.Shutdown();
        Require(ui.Initialize(&backend), "UI reinitialization failed");
        Draw(ui, backend, 256);
        Require(Read() == expected, "reinitialization changed pixels");
        std::uint64_t hash = 1469598103934665603ull;
        for(auto byte : expected) hash = (hash ^ byte) * 1099511628211ull;
        std::printf("pixelHash=%llu\n", static_cast<unsigned long long>(hash));
        if(argc == 2 && std::string(argv[1]) == "--benchmark")
        {
            const auto finish = reinterpret_cast<void (APIENTRY*)()>(SDL_GL_GetProcAddress("glFinish"));
            Require(finish != nullptr, "benchmark completion function missing");
            for(int i = 0; i < 50; ++i) Draw(ui, backend, 256);
            finish();
            for(int sample = 0; sample < 7; ++sample)
            {
                const auto start = std::chrono::steady_clock::now();
                for(int frame = 0; frame < 100; ++frame) Draw(ui, backend, 256);
                finish(); // Benchmark only: include completion at sample boundary.
                const double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count() / 100;
                std::printf("sample=%d batches=256 cpuAndCompletionMs=%.6f\n", sample, ms);
            }
        }
        if(argc == 3 && std::string(argv[1]) == "--item-alpha")
            CheckItemImageAlpha(backend, ui, argv[2], [] {
                std::vector<unsigned char> pixels(128*128*4);
                glReadPixels(0, 0, 128, 128, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                Require(glGetError() == GL_NO_ERROR, "Item alpha GL readback failed");
                return pixels;
            });
        glDeleteVertexArrays(1, &unrelated);
        ui.Shutdown();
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
