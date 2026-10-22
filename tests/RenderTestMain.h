#pragma once

#include "NativeTestWindow.h"
#include "RenderTestWindow.h"
#ifdef PRISTON_RENDER_OPENGL
#include <SDL.h>
#endif

#include <cstdio>
#include <exception>

// Runs run(window) on a hidden width x height window for the build's backend:
// a Win32 window for Direct3D 11 and Vulkan, an SDL OpenGL 4.6 core context
// for OpenGL. Returns 77 (skipped) without a window, 1 when run throws.
template<typename Run>
int RunRenderTest(const wchar_t *title, int width, int height, Run &&run)
{
    int result = 0;
#ifndef PRISTON_RENDER_OPENGL
    const auto window = CreateRenderTestWindow(title, width, height);
    if(!window) return 77;
    try { run(window); }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        result = 1;
    }
    DestroyWindow(window);
#else
    (void)title;
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window = SDL_CreateWindow("Render test", 0, 0, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context)
    {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
    try { run(NativeTestWindow(window)); }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        result = 1;
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
#endif
    return result;
}
