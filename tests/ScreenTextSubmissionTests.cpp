#include "render/bridge/GameRenderDevice.h"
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
    // dsDrawColorBox uses these typed untextured vertices for inventory cells.
    const Priston::Render::ScreenVertex cells[] = {{300,100,0,1,0x80ff0000u,0,0,0}, {300,140,0,1,0x80ff0000u,0,0,1},
        {340,100,0,1,0x80ff0000u,0,1,0}, {340,140,0,1,0x80ff0000u,0,1,1}};
    renderDevice.SetBlendEnabled(TRUE);
    renderDevice.SetSourceBlend(Priston::Render::BlendFactor::SourceAlpha);
    renderDevice.SetDestinationBlend(Priston::Render::BlendFactor::InverseSourceAlpha);
    renderDevice.SetMaterialLayer(0, Priston::Render::TextureOperation::Modulate);
    renderDevice.SetTexture(0, nullptr);
    Require(SUCCEEDED(renderDevice.SubmitVertices(Priston::Render::PrimitiveTopology::TriangleStrip, cells, 4)),
        "Solid inventory cell rejected");
    for(int i = 0; i < 2; ++i)
    {
        HDC dc = nullptr;
        Require(renderDevice.GetUiTextDC(&dc) == S_OK, "GetDC failed");
        SetTextColor(dc, RGB(255, 255, 255));
        Require(TextOut(dc, 8, 8 + i * 18, "GPU atlas text: 0123456789", 26), "TextOut failed");
        Require(renderDevice.ReleaseUiTextDC(dc) == S_OK, "ReleaseDC failed");
    }
    renderDevice.FlushUi();
}
}

int main(int argc, char** argv)
{
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("Screen text fixture", 0, 0, width, height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int status = 0;
    try
    {
        Require(renderDevice.Create() && renderDevice.SetDisplayMode(window, width, height, 32),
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
        // CPU-produced images (including video) require explicit UI submission;
        // acquiring/releasing a text context cannot publish image pixels.
        UiImage image(width, height);
        UiImagePixels description{};
        Require(image.MapPixels(nullptr, &description) == S_OK, "image map failed");
        auto* rgba = static_cast<unsigned char*>(description.pixels);
        for(int y = 80; y < 96; ++y)
            for(int x = 80; x < 96; ++x)
            {
                auto* pixel = rgba + y * description.pitchBytes + x * 4;
                pixel[0] = 255; pixel[1] = pixel[2] = 0; pixel[3] = 255;
            }
        image.UnmapPixels();
        Draw();
        Require(renderDevice.DrawImage(nullptr, &image, nullptr) == S_OK, "CPU image submission failed");
        renderDevice.FlushUi();
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        Require(pixels[((height - 88) * width + 88) * 4] > 240,
            "explicit CPU image write was not presented");
        // The CPU image outlives the device; cached GPU IDs must not alias an
        // unrelated texture registered at the same index after reinitializing.
        renderDevice.Shutdown();
        Require(renderDevice.Create() && renderDevice.SetDisplayMode(window, width, height, 32),
            "image lifetime reinitialization failed");
        UiImage decoy(1, 1);
        decoy.FillRectangle(nullptr, 0x00ff0000u); // blue in CPU RGB byte order
        Require(renderDevice.DrawImage(nullptr, &decoy, nullptr) == S_OK &&
            renderDevice.DrawImage(nullptr, &image, nullptr) == S_OK, "image generation submission failed");
        renderDevice.FlushUi();
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const auto* restored = pixels.data() + ((height - 88) * width + 88) * 4;
        Require(restored[0] > 240 && restored[2] < 5, "CPU image reused a stale GPU texture ID");
        Require(glGetError() == GL_NO_ERROR, "screen text emitted GL error");
        glTexImage2D = realImage; glTexSubImage2D = realSubImage;
        renderDevice.Shutdown();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what()); status = 1;
        renderDevice.Shutdown();
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
