#include "core/CpuFeatures.h"
#include "render/backends/BackendTypes.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int)
{
    return nullptr;
}
DWORD GetSpeedSum(char *)
{
    return 0;
}
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage()
{
    return 0;
}
#endif

namespace
{
void Require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}
void CheckAttachment(Priston::Render::ModernRenderBackend &backend)
{
    using namespace Priston::Render;
    smPAT3D pattern;
    auto *object = new smOBJ3D(3, 1);
    object->AddVertex(0, 0, 0);
    object->AddVertex(fONE, 0, 0);
    object->AddVertex(0, fONE, 0);
    object->AddFace(0, 1, 2);
    object->Face[0].v[3] = static_cast<WORD>(-1);
    pattern.AddObject(object);
    pattern.Frame = -1; // The caller supplies an animated hand matrix.
    smIdentityMatrix(object->mWorld);
    const POINT3D position{10 * fONE, 20 * fONE, 30 * fONE};
    const POINT3D angle{}, light{0, fONE, 0};
    const auto selection = SelectAllPatternObjects(pattern);
    ModernActorResources resource;
    auto update = [&] {
        Require(resource.Update(backend.Device(), backend.Context(), pattern, selection, position, angle, light,
                                nullptr, nullptr, 0, nullptr),
                "Attachment update failed");
        Require(resource.IsSkinned() && resource.PaletteData(), "Missing attachment palette");
        return resource.PaletteData()[12];
    };
    const float initial = update();
    object->mWorld._41 += 17 * fONE;
    Require(std::abs(update() - initial - 17.f) < 0.001f,
            "Manual hand transform stayed cached at the same character position");
    object->mWorld._41 -= 23 * fONE;
    Require(std::abs(update() - initial + 6.f) < 0.001f, "Shared attachment retained the previous actor's transform");
}
} // namespace

int main()
{
    Priston::InitializeCpuFeatures();
    initSinCos();
#ifdef PRISTON_RENDER_D3D11
    HWND window = CreateWindowExW(0, L"STATIC", L"Attachment regression", WS_OVERLAPPEDWINDOW, 0, 0, 32, 32, nullptr,
                                  nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window)
        return 77;
#else
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO))
        return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto *window = SDL_CreateWindow("Attachment regression", 0, 0, 32, 32, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context)
    {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
#endif
    int result = 0;
    try
    {
        Priston::Render::ModernRenderBackend backend;
        Require(backend.Initialize(window, 32, 32, false), "Backend initialization failed");
        CheckAttachment(backend);
        backend.Shutdown();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        result = 1;
    }
#ifdef PRISTON_RENDER_D3D11
    DestroyWindow(window);
#else
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
#endif
    return result;
}
