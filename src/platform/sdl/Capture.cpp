#include "render/resources/CaptureImage.h"

#include "platform/Platform.h"

#include <SDL.h>
#include <SDL_opengl.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
constexpr int CaptureBmp = 100;
constexpr int CaptureJpg = 200;

using ReadPixelsFunction = void (APIENTRYP)(GLint, GLint, GLsizei, GLsizei,
                                             GLenum, GLenum, void*);
using ReadBufferFunction = void (APIENTRYP)(GLenum);
using PixelStoreFunction = void (APIENTRYP)(GLenum, GLint);
using GetErrorFunction = GLenum (APIENTRYP)(void);

std::size_t BgrStride(int width)
{
    return (static_cast<std::size_t>(width) * 3u + 3u) & ~std::size_t(3u);
}
}

void Capture(SDL_Window* handle, int fileFormatFlag)
{
    if (fileFormatFlag != CaptureBmp && fileFormatFlag != CaptureJpg)
        return;

    SDL_Window* window = handle ? handle : SDL_GL_GetCurrentWindow();
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    if (!window || !context || SDL_GL_MakeCurrent(window, context) != 0)
        return;

    const auto readPixels = reinterpret_cast<ReadPixelsFunction>(SDL_GL_GetProcAddress("glReadPixels"));
    const auto readBuffer = reinterpret_cast<ReadBufferFunction>(SDL_GL_GetProcAddress("glReadBuffer"));
    const auto pixelStore = reinterpret_cast<PixelStoreFunction>(SDL_GL_GetProcAddress("glPixelStorei"));
    const auto getError = reinterpret_cast<GetErrorFunction>(SDL_GL_GetProcAddress("glGetError"));
    if (!readPixels || !readBuffer || !pixelStore || !getError)
        return;

    int width = 0;
    int height = 0;
    SDL_GL_GetDrawableSize(window, &width, &height);
    if (width <= 0 || height <= 0)
        return;

    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) *
                                   static_cast<std::size_t>(height) * 4u);
    while (getError() != GL_NO_ERROR) {}
    readBuffer(GL_FRONT);
    pixelStore(GL_PACK_ALIGNMENT, 1);
    readPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    if (getError() != GL_NO_ERROR)
        return;

    const std::size_t stride = BgrStride(width);
    std::vector<std::uint8_t> bgr(stride * static_cast<std::size_t>(height), 0u);
    for (int y = 0; y < height; ++y)
    {
        const std::uint8_t* source = rgba.data() +
            static_cast<std::size_t>(height - 1 - y) * static_cast<std::size_t>(width) * 4u;
        std::uint8_t* destination = bgr.data() + stride * static_cast<std::size_t>(y);
        for (int x = 0; x < width; ++x)
        {
            destination[x * 3 + 0] = source[x * 4 + 2];
            destination[x * 3 + 1] = source[x * 4 + 1];
            destination[x * 3 + 2] = source[x * 4 + 0];
        }
    }

    const bool jpeg = fileFormatFlag == CaptureJpg;
    const std::string timestamp = Priston::Render::Capture::Timestamp(true);
    if (jpeg)
        Priston::Render::Capture::DrawTimestamp(bgr, width, height, timestamp);
    if (!Priston::Platform::EnsureDirectory("Capture"))
        return;
    Priston::Render::Capture::Save("Capture/" + timestamp + (jpeg ? ".jpg" : ".Bmp"),
                                   width, height, bgr, jpeg);
}
