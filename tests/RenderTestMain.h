#pragma once

#include "RenderTestWindow.h"

#include <cstdio>
#include <exception>

// Runs run(window) on a hidden width x height window. Returns 77 (skipped)
// without a window, 1 when run throws.
template<typename Run>
int RunRenderTest(const wchar_t *title, int width, int height, Run &&run)
{
    const auto window = CreateRenderTestWindow(title, width, height);
    if(!window) return 77;
    int result = 0;
    try { run(window); }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        result = 1;
    }
    DestroyRenderTestWindow(window);
    return result;
}
