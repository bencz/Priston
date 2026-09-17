#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "render/backends/opengl/OpenGLUiRenderer.h"
#include "client/drawsub.h"

#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}
}

int main()
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        std::cout << "No SDL video device: " << SDL_GetError() << '\n';
        return 77;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *window = SDL_CreateWindow("Priston renderer regression", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context)
    {
        std::cout << "No OpenGL 3.3 core context: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
    int status = 0;
    try
    {
        using namespace Priston::Render;
        OpenGLRenderBackend backend;
        Require(backend.Initialize(window, 64, 64, false), "OpenGL backend failed");
        {
            OpenGLStageRenderer stage;
            OpenGLShadowMap shadow;
            OpenGLFilterEffect filter;
            OpenGLUiRenderer ui;
            Require(stage.Initialize(&backend), "Stage/skinning/depth shaders failed in core profile");
            Require(shadow.Initialize(64), "Shadow framebuffer failed");
            Require(filter.Initialize(&backend), "Postprocessing shader failed in core profile");
            Require(ui.Initialize(&backend), "UI shader failed in core profile");
            backend.Clear(0, 0, 0, 1);
            ui.Begin(&backend, 64, 64);
            Priston::Client::UiFrame frame;
            frame.width = frame.height = 64;
            dsBeginUiFrame(frame);
            Require(dsDrawColorBox(0xFFFF0000u, 200, 200, 400, 400), "Original client draw rejected");
            for (const auto& draw : frame.drawList.commands)
                ui.DrawQuad(draw.dst, draw.u0, draw.v0, draw.u1, draw.v1, draw.color, nullptr, draw.additive);
            dsEndUiFrame();
            ui.End(&backend);
            D3D11FilterEffectSettings settings;
            settings.amount = 1.0f;
            filter.SetSettings(settings);
            filter.Apply(&backend, nullptr, 64, 64);
            using ReadPixels = void (APIENTRYP)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
            const auto readPixels = reinterpret_cast<ReadPixels>(SDL_GL_GetProcAddress("glReadPixels"));
            Require(readPixels != nullptr, "Pixel readback unavailable");
            unsigned char pixel[4] = {};
            readPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            Require(pixel[0] > 240 && pixel[1] < 5 && pixel[2] < 5, "UI/filter core-profile draw produced the wrong pixel");
            readPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            Require(pixel[0] < 5 && pixel[1] < 5 && pixel[2] < 5, "scaled UI rectangle covered pixels outside its bounds");
            ui.Begin(&backend, 64, 64);
            ui.DrawQuad({0, 0, 64, 64}, 0, 0, 1, 1, 0xFF202020u, nullptr, 0.25f);
            ui.End(&backend);
            readPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            Require(pixel[0] >= 94 && pixel[0] <= 97 && pixel[0] == pixel[1] && pixel[1] == pixel[2],
                    "UI additive brightness was lost in the shader/vertex layout");
            Require(glGetError() == GL_NO_ERROR, "Core-profile rendering produced an OpenGL error");
            ui.Shutdown();
            filter.Shutdown();
            shadow.Shutdown();
            stage.Shutdown();
        }
        backend.Shutdown();
        std::cout << "OpenGL core-profile shaders, UI, postprocessing and teardown passed\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        status = 1;
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
