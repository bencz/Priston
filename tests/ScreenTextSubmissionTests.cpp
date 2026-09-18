#include "compat/render/GameRenderDevice.h"
#include "render/backends/opengl/OpenGLHeaders.h"
#include <SDL.h>
#include "platform/win32_compat/windows.h"

#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
constexpr int width = 1280, height = 720;
std::uint64_t fullSurfaceBytes = 0;
auto realImage = glTexImage2D;
auto realSubImage = glTexSubImage2D;
void APIENTRY Image(GLenum target, GLint level, GLint format, GLsizei w, GLsizei h,
    GLint border, GLenum inputFormat, GLenum type, const void* data)
{
    if(w == width && h == height && data) fullSurfaceBytes += w * h * 4;
    realImage(target, level, format, w, h, border, inputFormat, type, data);
}
void APIENTRY SubImage(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h,
    GLenum format, GLenum type, const void* data)
{
    if(w == width && h == height && data) fullSurfaceBytes += w * h * 4;
    realSubImage(target, level, x, y, w, h, format, type, data);
}
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

void Draw()
{
    renderDevice.BeginScene();
    // dsDrawColorBox uses this untextured FVF path for red inventory cells.
    struct Vertex { float x, y, z, rhw; DWORD diffuse, specular; float u, v; };
    const Vertex cells[] = {{300,100,0,1,0x80ff0000u,0,0,0}, {300,140,0,1,0x80ff0000u,0,0,1},
        {340,100,0,1,0x80ff0000u,0,1,0}, {340,140,0,1,0x80ff0000u,0,1,1}};
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
    renderDevice.SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
    renderDevice.SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
    renderDevice.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    renderDevice.SetTexture(0, nullptr);
    Require(SUCCEEDED(renderDevice.DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, cells, 4, 0)),
        "Solid inventory cell rejected");
    for(int i = 0; i < 2; ++i)
    {
        HDC dc = nullptr;
        Require(renderDevice.lpDDSBack->GetDC(&dc) == S_OK, "GetDC failed");
        SetTextColor(dc, RGB(255, 255, 255));
        Require(TextOut(dc, 8, 8 + i * 18, "GPU atlas text: 0123456789", 26), "TextOut failed");
        Require(renderDevice.lpDDSBack->ReleaseDC(dc) == S_OK, "ReleaseDC failed");
    }
    renderDevice.FlushUi();
}
}

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("Screen text fixture", 0, 0, width, height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int status = 0;
    try
    {
        Require(renderDevice.CreateD3D() && renderDevice.SetDisplayMode(window, width, height, 32),
            "render bridge initialization failed");
        realImage = glTexImage2D; realSubImage = glTexSubImage2D;
        glTexImage2D = Image; glTexSubImage2D = SubImage;
        Draw();
        std::vector<unsigned char> pixels(width * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const auto* cell = pixels.data() + ((height - 120) * width + 320) * 4;
        Require(cell[0] >= 125 && cell[1] < 5 && cell[2] < 5, "Untextured red inventory cell disappeared");
        std::uint64_t hash = 1469598103934665603ull;
        bool hasText = false;
        for(std::size_t i = 0; i < pixels.size(); ++i) hash = (hash ^ pixels[i]) * 1099511628211ull;
        for(int y = height - 48; y < height; ++y)
            for(int x = 8; x < 240; ++x)
                hasText = hasText || pixels[(y * width + x) * 4] > 128;
        Require(hasText, "GPU text disappeared");
        Require(fullSurfaceBytes == 0, "atlas-only text uploaded the full CPU screen surface");
        std::printf("pixelHash=%llu fullSurfaceBytes=%llu\n",
            static_cast<unsigned long long>(hash), static_cast<unsigned long long>(fullSurfaceBytes));
        renderDevice.Flip();
        if(argc == 2 && std::string(argv[1]) == "--benchmark")
        {
            const auto finish = reinterpret_cast<void (APIENTRY*)()>(SDL_GL_GetProcAddress("glFinish"));
            Require(finish != nullptr, "benchmark completion function unavailable");
            for(int i = 0; i < 10; ++i) { Draw(); renderDevice.Flip(); }
            finish();
            for(int sample = 0; sample < 5; ++sample)
            {
                fullSurfaceBytes = 0;
                const auto start = std::chrono::steady_clock::now();
                for(int i = 0; i < 30; ++i) { Draw(); renderDevice.Flip(); }
                finish();
                const double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count() / 30;
                std::printf("sample=%d ms=%.6f fullSurfaceBytesPerFrame=%llu\n", sample, ms,
                    static_cast<unsigned long long>(fullSurfaceBytes / 30));
            }
        }
        // Explicit CPU pixels must still be presented by the compatibility path.
        DDSURFACEDESC2 description{};
        Require(renderDevice.lpDDSBack->Lock(nullptr, &description, 0, nullptr) == S_OK, "screen Lock failed");
        auto* rgba = static_cast<unsigned char*>(description.lpSurface);
        for(int y = 80; y < 96; ++y)
            for(int x = 80; x < 96; ++x)
            {
                auto* pixel = rgba + y * description.lPitch + x * 4;
                pixel[0] = 255; pixel[1] = pixel[2] = 0; pixel[3] = 255;
            }
        renderDevice.lpDDSBack->Unlock(nullptr);
        Draw();
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        Require(pixels[((height - 88) * width + 88) * 4] > 240,
            "explicit CPU surface write was not presented");
        Require(glGetError() == GL_NO_ERROR, "screen text emitted GL error");
        glTexImage2D = realImage; glTexSubImage2D = realSubImage;
        renderDevice.ReleaseD3D();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what()); status = 1;
        renderDevice.ReleaseD3D();
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
