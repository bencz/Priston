#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "render/backends/opengl/OpenGLUiRenderer.h"
#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"

#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

// Link-only hooks pulled in by the legacy mesh translation unit. This fixture
// must not enter collision or file-name hashing; fail if that contract changes.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
}

// A hidden, asset-free fixture: compile/link every production GL shader family,
// exercise shadow FBO restoration, post composition and UI, then read pixels.
// An optional output path captures the fixture for before/after byte comparison.
int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window* window = SDL_CreateWindow("Render pipeline fixture", 0, 0, 64, 64,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context)
    {
        std::cerr << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
    int status = 0;
    try
    {
        using namespace Priston::Render;
        OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 64, 64, false), "backend initialization failed");
        OpenGLStageRenderer stage;
        OpenGLShadowMap shadow;
        OpenGLFilterEffect filter;
        OpenGLUiRenderer ui;
        OpenGLProjectedPrimitiveRenderer projected;
        Require(stage.Initialize(&backend), "world/skinning/shadow shader initialization failed");
        GLuint bindingProbe = 0;
        glGenFramebuffers(1, &bindingProbe);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, bindingProbe);
        glActiveTexture(GL_TEXTURE3);
        Require(shadow.Initialize(64), "shadow target initialization failed");
        GLint restoredDraw = 0, restoredTextureUnit = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &restoredDraw);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &restoredTextureUnit);
        Require(restoredDraw == static_cast<GLint>(bindingProbe) && restoredTextureUnit == GL_TEXTURE3,
            "on-demand shadow allocation changed active-frame bindings");
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &bindingProbe);
        glActiveTexture(GL_TEXTURE0);
        Require(filter.Initialize(&backend), "post shader initialization failed");
        Require(ui.Initialize(&backend), "UI shader initialization failed");
        Require(projected.Initialize(&backend), "projected shader initialization failed");
        const float clear[4] = {0, 0, 0, 1};
        Require(filter.BeginScene(&backend, &backend, 64, 64, clear), "scene target failed");
        glEnable(GL_SCISSOR_TEST);
        glScissor(3, 5, 7, 9);
        for (unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
        {
            shadow.BeginCascade(cascade);
            Require(glIsEnabled(GL_SCISSOR_TEST) == GL_FALSE, "scene scissor leaked into shadow cascade");
        }
        shadow.EndCascades();
        GLint restoredScissor[4]{};
        glGetIntegerv(GL_SCISSOR_BOX, restoredScissor);
        Require(glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE && restoredScissor[0] == 3 &&
            restoredScissor[1] == 5 && restoredScissor[2] == 7 && restoredScissor[3] == 9,
            "shadow cascade did not restore scene scissor state");
        glDisable(GL_SCISSOR_TEST);
        ui.Begin(&backend, 64, 64);
        ui.DrawQuad({16, 16, 32, 32}, 0, 0, 1, 1, 0xff0000ffu, nullptr);
        ui.End(&backend);
        FilterEffectSettings settings;
        settings.motionBlur = true;
        settings.motionAlpha = 0.0f;
        filter.SetSettings(settings);
        filter.Apply(&backend, nullptr, 64, 64);
        // Overlay after composition must remain on top of the scene.
        ui.Begin(&backend, 64, 64);
        ui.DrawQuad({24, 24, 16, 16}, 0, 0, 1, 1, 0xff00ff00u, nullptr);
        ui.End(&backend);
        using ReadPixels = void (APIENTRYP)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
        const auto readPixels = reinterpret_cast<ReadPixels>(SDL_GL_GetProcAddress("glReadPixels"));
        Require(readPixels != nullptr, "pixel readback unavailable");
        std::array<unsigned char, 64 * 64 * 4> pixels{};
        readPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const auto at = [&](int x, int y, int channel) { return pixels[(y * 64 + x) * 4 + channel]; };
        Require(at(32, 32, 1) > 240 && at(32, 32, 0) < 5, "UI composition order changed");
        // The scene quad is linear red 1: PBR Neutral compresses and slightly
        // desaturates it before sRGB encoding.
        float red[3] = {1.0f, 0.0f, 0.0f};
        Priston::Render::ToneMapColor(red, Priston::Render::HdrCompositionSettings{});
        const int redByte = int(std::lround(Priston::Render::LinearToSrgb(red[0]) * 255.0f));
        const int greenByte = int(std::lround(Priston::Render::LinearToSrgb(red[1]) * 255.0f));
        Require(std::abs(at(20, 20, 0) - redByte) <= 2 && std::abs(at(20, 20, 1) - greenByte) <= 2,
            "scene composition changed");
        Require(at(4, 4, 0) < 5 && at(4, 4, 1) < 5, "draw escaped fixture bounds");
        Require(glGetError() == GL_NO_ERROR, "pipeline emitted OpenGL error");
        if (argc == 2)
        {
            std::ofstream output(argv[1], std::ios::binary);
            output.write(reinterpret_cast<const char*>(pixels.data()), pixels.size());
            Require(static_cast<bool>(output), "fixture output failed");
        }
        projected.Shutdown();
        ui.Shutdown();
        filter.Shutdown();
        shadow.Shutdown();
        stage.Shutdown();
        backend.Shutdown();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        status = 1;
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
