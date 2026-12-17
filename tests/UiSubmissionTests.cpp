#include "render/scene/RenderSystem.h"
#include "ItemImageAlphaChecks.h"
#include "RenderTestMain.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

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
using Pixels = std::vector<unsigned char>;

constexpr int kWidth = 160;
constexpr int kHeight = 64;
constexpr int kItemSize = 128;

void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

// Row y counted from the top of the image.
const unsigned char* At(const Pixels& pixels, int x, int y)
{
    return pixels.data() + (static_cast<std::size_t>(y) * kWidth + x) * 4;
}

// A pixel of the screen-triangle scene, which is tone mapped before readback.
void RequireMostly(const Pixels& pixels, int x, int y, int channel, const char* message)
{
    const unsigned char* pixel = At(pixels, x, y);
    for(int component = 0; component < 3; ++component)
        Require(component == channel ? pixel[component] > 200 : pixel[component] < (channel < 0 ? 15 : 45), message);
}

void RequireBlack(const Pixels& pixels, int x, int y, const char* message)
{
    RequireMostly(pixels, x, y, -1, message);
}

void RequireExact(const Pixels& pixels, int x, int y, std::array<unsigned char, 3> rgb, const char* message)
{
    const unsigned char* pixel = At(pixels, x, y);
    Require(pixel[0] == rgb[0] && pixel[1] == rgb[1] && pixel[2] == rgb[2], message);
}

void Begin(ModernRenderSystem& renderer)
{
    const float black[4] = {0, 0, 0, 1};
    Require(renderer.BeginFrame(kWidth, kHeight, black), "BeginFrame failed");
}

Pixels ReadScene(ModernRenderSystem& renderer)
{
    Pixels pixels;
    int width = 0, height = 0;
    Require(renderer.ReadSceneColor(pixels, width, height) && width == kWidth && height == kHeight,
        "scene readback failed");
    return pixels;
}

// The HUD as presented: EndFrame draws the list over the composed frame. The
// opaque backdrop keeps the composition's output dither out of the image.
template<class Build>
Pixels PresentUi(ModernRenderSystem& renderer, Build&& build)
{
    Begin(renderer);
    UiDrawList list;
    list.AddRect(-1, UiRect{0, 0, kWidth, kHeight}, 0xff000000u);
    build(list);
    renderer.SubmitUi(&list);
    renderer.CaptureNextComposition(true);
    Require(renderer.EndFrame(kWidth, kHeight), "EndFrame failed");
    Pixels pixels;
    int width = 0, height = 0;
    Require(renderer.CapturedComposition(pixels, width, height) && width == kWidth && height == kHeight,
        "presentation capture failed");
    return pixels;
}

void AddQuad(UiDrawList& list, int texture, UiRect rect, unsigned int color, UiBlendMode blend)
{
    list.AddRect(texture, rect, color);
    list.commands.back().blendMode = blend;
}

std::array<UiSpriteVertex, 6> Quad(UiRect rect, unsigned int color)
{
    const UiSpriteVertex tl{{rect.x, rect.y, 0}, {0, 0}, color};
    const UiSpriteVertex tr{{rect.x + rect.w, rect.y, 0}, {1, 0}, color};
    const UiSpriteVertex bl{{rect.x, rect.y + rect.h, 0}, {0, 1}, color};
    const UiSpriteVertex br{{rect.x + rect.w, rect.y + rect.h, 0}, {1, 1}, color};
    return {{tl, tr, bl, bl, tr, br}};
}

constexpr std::array<UiSpriteVertex, 3> kGreenTriangle = {{
    {{32, 16, 0}, {0, 0}, 0xff00ff00u},
    {{48, 16, 0}, {1, 0}, 0xff00ff00u},
    {{32, 48, 0}, {0, 1}, 0xff00ff00u}}};
constexpr UiRect kRedQuad{8, 16, 16, 32};

void Screen(ModernRenderSystem& renderer, int texture, const UiSpriteVertex* vertices, std::size_t count,
    UiBlendMode blend, float alphaRef, int width = kWidth, int height = kHeight)
{
    renderer.DrawScreenTriangles(texture, vertices, count, blend, UiDepthMode::Off, UiSamplingMode::Point,
        UiAddressMode::Clamp, UiAddressMode::Clamp, alphaRef, width, height);
}

void ScreenQuad(ModernRenderSystem& renderer, int texture, UiRect rect, unsigned int color, UiBlendMode blend,
    float alphaRef, int width = kWidth, int height = kHeight)
{
    const auto quad = Quad(rect, color);
    Screen(renderer, texture, quad.data(), quad.size(), blend, alphaRef, width, height);
}

// Every command is its own batch: alternating alpha thresholds on the screen
// path never change the opaque fixture pixels.
Pixels DrawScreenBatches(ModernRenderSystem& renderer, int batches)
{
    Begin(renderer);
    for(int i = 0; i < batches; ++i)
    {
        if(i % 2)
            Screen(renderer, -1, kGreenTriangle.data(), kGreenTriangle.size(), UiBlendMode::Alpha, 0.1f);
        else
            ScreenQuad(renderer, -1, kRedQuad, 0xff0000ffu, UiBlendMode::Alpha, 0.0f);
    }
    const Pixels pixels = ReadScene(renderer);
    Require(renderer.EndFrame(kWidth, kHeight), "screen batch frame failed");
    RequireMostly(pixels, 16, 32, 0, "red screen quad missing");
    RequireMostly(pixels, 34, 32, 1, "green screen triangle missing");
    RequireBlack(pixels, 28, 32, "screen batches drew outside their geometry");
    return pixels;
}

// HUD commands alternate blend modes so that each one is its own batch.
Pixels DrawUiBatches(ModernRenderSystem& renderer, int batches)
{
    const Pixels pixels = PresentUi(renderer, [&](UiDrawList& list)
    {
        for(int i = 0; i < batches; ++i)
        {
            if(i % 2)
                list.AddTriangles(-1, kGreenTriangle.data(), kGreenTriangle.size(), UiBlendMode::Opaque);
            else
                AddQuad(list, -1, kRedQuad, 0xff0000ffu, UiBlendMode::Alpha);
        }
    });
    RequireExact(pixels, 16, 32, {255, 0, 0}, "red HUD quad missing");
    RequireExact(pixels, 34, 32, {0, 255, 0}, "green HUD triangle missing");
    RequireExact(pixels, 28, 32, {0, 0, 0}, "HUD batches drew outside their geometry");
    return pixels;
}

struct Fixture
{
    int white = -1, green = -1, translucent = -1;
};

Fixture CreateFixture(ModernRenderSystem& renderer)
{
    const unsigned char white[] = {255, 255, 255, 255}, green[] = {0, 255, 0, 255}, half[] = {255, 255, 255, 128};
    Fixture fixture;
    fixture.white = renderer.CreateUiTexture("ui-submission-white", white, 1, 1);
    fixture.green = renderer.CreateUiTexture("ui-submission-green", green, 1, 1);
    fixture.translucent = renderer.CreateUiTexture("ui-submission-half", half, 1, 1);
    Require(fixture.white >= 0 && fixture.green >= 0 && fixture.translucent >= 0, "UI fixture texture failed");
    return fixture;
}

void TestAlphaThreshold(ModernRenderSystem& renderer, const Fixture& fixture)
{
    Begin(renderer);
    ScreenQuad(renderer, fixture.translucent, {0, 0, 16, 64}, 0xff0000ffu, UiBlendMode::Opaque, 0.75f);
    // The discarded batch above is flushed with its own threshold.
    ScreenQuad(renderer, fixture.translucent, {16, 0, 16, 64}, 0xff0000ffu, UiBlendMode::Opaque, 0.25f);
    ScreenQuad(renderer, fixture.translucent, {32, 0, 16, 64}, 0xff00ff00u, UiBlendMode::Opaque, 0.75f);
    ScreenQuad(renderer, -1, {48, 0, 16, 64}, 0xffff0000u, UiBlendMode::Opaque, 0.0f);
    const Pixels pixels = ReadScene(renderer);
    Require(renderer.EndFrame(kWidth, kHeight), "alpha threshold frame failed");
    RequireBlack(pixels, 8, 32, "alpha threshold did not discard translucent texels");
    RequireMostly(pixels, 24, 32, 0, "lower alpha threshold discarded translucent texels");
    RequireBlack(pixels, 40, 32, "restored alpha threshold did not discard translucent texels");
    RequireMostly(pixels, 56, 32, 2, "solid batch after textured batches changed pixels");
}

void TestTextureSwitch(ModernRenderSystem& renderer, const Fixture& fixture)
{
    // Both batches share every constant; only the texture differs.
    const Pixels pixels = PresentUi(renderer, [&](UiDrawList& list)
    {
        AddQuad(list, fixture.white, {0, 0, 32, 64}, 0xff0000ffu, UiBlendMode::Opaque);
        AddQuad(list, fixture.green, {32, 0, 32, 64}, 0xffffffffu, UiBlendMode::Opaque);
    });
    RequireExact(pixels, 16, 32, {255, 0, 0}, "same-constant texture switch lost the first texture");
    RequireExact(pixels, 48, 32, {0, 255, 0}, "same-constant texture switch lost its texture binding");
}

void TestViewportChange(ModernRenderSystem& renderer)
{
    for(bool smallFirst : {true, false})
    {
        Begin(renderer);
        const auto quarter = [&] { ScreenQuad(renderer, -1, {0, 0, 16, 32}, 0xffffffffu, UiBlendMode::Opaque, 0, 32, 32); };
        const auto whole = [&] { ScreenQuad(renderer, -1, {40, 0, 16, 64}, 0xff00ff00u, UiBlendMode::Opaque, 0, 64, 64); };
        if(smallFirst) { quarter(); whole(); }
        else { whole(); quarter(); }
        const Pixels pixels = ReadScene(renderer);
        Require(renderer.EndFrame(kWidth, kHeight), "viewport frame failed");
        // A 32x32 pass covers the first 32 rows in the API's row order.
        const auto pixel = [&](int x) { return pixels.data() + (static_cast<std::size_t>(12) * kWidth + x) * 4; };
        Require(pixel(12)[0] > 200 && pixel(12)[1] > 200 && pixel(24)[0] < 15 && pixel(24)[1] < 15,
            "32-pixel target reused a stale projection");
        Require(pixel(48)[1] > 200 && pixel(48)[0] < 45 && pixel(36)[1] < 15 && pixel(60)[1] < 15,
            "64-pixel target reused a stale projection");
    }
}

// Opaque at 1:1 gives the texels' colour; alpha blending over black and over
// white gives c*a and c*a + 255 - a, which pins the texels' alpha.
Pixels DrawTexture(ModernRenderSystem& renderer, int texture, int width, int height,
    const std::vector<unsigned char>* update)
{
    return PresentUi(renderer, [&](UiDrawList& list)
    {
        if(update)
            Require(renderer.UpdateUiTexture(texture, update->data(), width, height), "UI texture update failed");
        const float w = static_cast<float>(width), h = static_cast<float>(height);
        AddQuad(list, texture, {0, 0, w, h}, 0xffffffffu, UiBlendMode::Opaque);
        AddQuad(list, texture, {0, 20, w, h}, 0xffffffffu, UiBlendMode::Alpha);
        AddQuad(list, -1, {0, 40, w, h}, 0xffffffffu, UiBlendMode::Opaque);
        AddQuad(list, texture, {0, 40, w, h}, 0xffffffffu, UiBlendMode::Alpha);
    });
}

void RequireTexture(ModernRenderSystem& renderer, int texture, const Pixels& pixels,
    const std::vector<unsigned char>& expected, int width, int height)
{
    int reportedWidth = 0, reportedHeight = 0;
    Require(renderer.UiTextureSize(texture, &reportedWidth, &reportedHeight) &&
        reportedWidth == width && reportedHeight == height, "UI texture dimensions incorrect");
    for(int y = 0; y < height; ++y)
        for(int x = 0; x < width; ++x)
        {
            const unsigned char* texel = expected.data() + (static_cast<std::size_t>(y) * width + x) * 4;
            const unsigned char* opaque = At(pixels, x, y);
            const unsigned char* overBlack = At(pixels, x, 20 + y);
            const unsigned char* overWhite = At(pixels, x, 40 + y);
            for(int c = 0; c < 3; ++c)
            {
                Require(opaque[c] == texel[c], "updated UI texture colour or row pitch incorrect");
                const float covered = texel[c] * texel[3] / 255.0f;
                Require(std::abs(overBlack[c] - covered) <= 1.0f &&
                    std::abs(overWhite[c] - (covered + 255.0f - texel[3])) <= 1.0f,
                    "updated UI texture alpha incorrect");
            }
        }
}

std::vector<unsigned char> Pattern(int width, int height, int seed)
{
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
    for(std::size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = static_cast<unsigned char>((i * 7 + seed) % 251);
    return pixels;
}

void TestTextureUpdates(ModernRenderSystem& renderer)
{
    std::vector<unsigned char> first(65 * 13 * 4), second(first.size());
    for(std::size_t i = 0; i < first.size(); ++i)
    {
        first[i] = static_cast<unsigned char>(i % 251);
        second[i] = static_cast<unsigned char>(255 - first[i]);
    }
    const int texture = renderer.CreateUiTexture("ui-submission-mutable", first.data(), 65, 13);
    Require(texture >= 0, "mutable UI texture creation failed");
    RequireTexture(renderer, texture, DrawTexture(renderer, texture, 65, 13, nullptr), first, 65, 13);
    RequireTexture(renderer, texture, DrawTexture(renderer, texture, 65, 13, &second), second, 65, 13);
    Require(!renderer.UpdateUiTexture(texture, nullptr, 65, 13), "invalid UI texture update accepted");
    Require(!renderer.UpdateUiTexture(texture, second.data(), 0, 13), "empty UI texture update accepted");
    Require(!renderer.UpdateUiTexture(-1, second.data(), 65, 13) &&
        !renderer.UpdateUiTexture(texture + 1000, second.data(), 65, 13), "unknown UI texture update accepted");
    RequireTexture(renderer, texture, DrawTexture(renderer, texture, 65, 13, nullptr), second, 65, 13);
    int seed = 0;
    for(const auto size : {std::array<int, 2>{131, 17}, std::array<int, 2>{3, 2}})
    {
        const auto pixels = Pattern(size[0], size[1], seed += 41);
        RequireTexture(renderer, texture, DrawTexture(renderer, texture, size[0], size[1], &pixels),
            pixels, size[0], size[1]);
    }
}

void Benchmark(ModernRenderSystem& renderer)
{
    for(int i = 0; i < 50; ++i) DrawUiBatches(renderer, 256);
    for(int sample = 0; sample < 7; ++sample)
    {
        const auto start = std::chrono::steady_clock::now();
        for(int frame = 0; frame < 100; ++frame)
        {
            Begin(renderer);
            UiDrawList list;
            for(int i = 0; i < 256; ++i)
                AddQuad(list, -1, kRedQuad, 0xff0000ffu, i % 2 ? UiBlendMode::Opaque : UiBlendMode::Alpha);
            renderer.SubmitUi(&list);
            Require(renderer.EndFrame(kWidth, kHeight), "benchmark frame failed");
        }
        const double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count() / 100;
        std::printf("sample=%d batches=256 frameMs=%.6f\n", sample, ms);
    }
}

// A list keeps its triangles in one array: triangles of one texture and state that follow each other are one
// command, and an appended list's commands keep their own vertices.
void TestSharedVertices()
{
    UiDrawList list;
    const auto a = Quad(UiRect{0, 0, 4, 4}, 0xffffffffu), b = Quad(UiRect{8, 0, 4, 4}, 0xff0000ffu);
    list.AddTriangles(3, a.data(), a.size());
    list.AddTriangles(3, b.data(), b.size());
    list.AddRect(-1, UiRect{0, 0, 2, 2}, 0xffffffffu);
    list.AddTriangles(3, a.data(), a.size());
    list.AddTriangles(4, b.data(), b.size());
    Require(list.commands.size() == 4 && list.vertices.size() == 24 && list.commands[0].vertexCount == 12 &&
        list.commands[1].vertexCount == 0 && list.commands[2].firstVertex == 12 && list.commands[3].firstVertex == 18,
        "consecutive triangles of one state did not share a command, or others did");
    UiDrawList total;
    total.AddTriangles(5, b.data(), b.size());
    total.Append(list);
    Require(total.commands.size() == 5 && total.vertices.size() == 30 && total.commands[1].firstVertex == 6 &&
        total.commands[4].firstVertex == 24 && total.vertices[24].color == b[0].color,
        "an appended list's commands lost their vertices");
}

// One quad repeating a tile (wrapped, point sampled) shows the pixels of the tiles drawn one by one.
void TestRepeatedTile(ModernRenderSystem& renderer)
{
    std::vector<unsigned char> rgba(4 * 4 * 4);
    for(int texel = 0; texel < 16; ++texel)
    {
        const unsigned char value = static_cast<unsigned char>(40 + texel * 13);
        rgba[texel * 4] = value;
        rgba[texel * 4 + 1] = static_cast<unsigned char>(255 - value);
        rgba[texel * 4 + 2] = static_cast<unsigned char>(texel * 16);
        rgba[texel * 4 + 3] = 255;
    }
    const int texture = renderer.CreateUiTexture("ui-repeated-tile", rgba.data(), 4, 4);
    Require(texture >= 0, "tile texture creation failed");
    const auto add = [&](UiDrawList& list, UiRect rect, float repeatU, float repeatV) {
        auto quad = Quad(rect, 0xffffffffu);
        for(auto& vertex : quad)
        {
            vertex.uv[0] *= repeatU;
            vertex.uv[1] *= repeatV;
        }
        list.AddTriangles(texture, quad.data(), quad.size(), UiBlendMode::Alpha, UiSamplingMode::Point,
            UiAddressMode::Wrap, UiAddressMode::Wrap);
    };
    const Pixels tiles = PresentUi(renderer, [&](UiDrawList& list) {
        for(int column = 0; column < 5; ++column)
            for(int row = 0; row < 3; ++row)
                add(list, UiRect{8.0f + 16.0f * column, 8.0f + 16.0f * row, 16, 16}, 1, 1);
    });
    const Pixels repeated = PresentUi(renderer, [&](UiDrawList& list) { add(list, UiRect{8, 8, 80, 48}, 5, 3); });
    Require(tiles == repeated, "a repeated tile differs from the tiles drawn one by one");
}

void RunSubmission(Priston::Platform::NativeWindowHandle window, bool benchmark)
{
    TestSharedVertices();
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kWidth, kHeight, false, 1), "render system initialization failed");
    const Pixels screen = DrawScreenBatches(renderer, 2);
    Require(DrawScreenBatches(renderer, 256) == screen, "screen alpha threshold transitions changed pixels");
    const Pixels ui = DrawUiBatches(renderer, 2);
    Require(DrawUiBatches(renderer, 256) == ui, "HUD batch transitions changed pixels");
    TestAlphaThreshold(renderer, CreateFixture(renderer));
    TestTextureSwitch(renderer, CreateFixture(renderer));
    TestViewportChange(renderer);
    TestTextureUpdates(renderer);
    TestRepeatedTile(renderer);

    renderer.Shutdown();
    Require(renderer.Initialize(window, kWidth, kHeight, false, 1), "render system reinitialization failed");
    Require(DrawScreenBatches(renderer, 256) == screen, "reinitialization changed screen pixels");
    Require(DrawUiBatches(renderer, 256) == ui, "reinitialization changed HUD pixels");
    const Fixture fixture = CreateFixture(renderer);
    TestAlphaThreshold(renderer, fixture);
    TestTextureSwitch(renderer, fixture);

    std::uint64_t hash = 1469598103934665603ull;
    for(auto byte : ui) hash = (hash ^ byte) * 1099511628211ull;
    std::printf("pixelHash=%llu\n", static_cast<unsigned long long>(hash));
    if(benchmark) Benchmark(renderer);
    renderer.Shutdown();
}

void RunItemAlpha(Priston::Platform::NativeWindowHandle window, const char* directory)
{
    ModernRenderBackend backend;
    Require(backend.Initialize(window, kItemSize, kItemSize, false), "backend initialization failed");
    ModernUiRenderer ui;
    Require(ui.Initialize(backend.Device()), "UI initialization failed");
    CheckItemImageAlpha(backend, ui, directory, [&]
    {
        Pixels pixels;
        int width = 0, height = 0;
        Require(backend.ReadPresentation(pixels, width, height) && width == kItemSize && height == kItemSize,
            "item alpha readback failed");
        return pixels;
    });
    ui.Shutdown();
    backend.Shutdown();
}
}

int main(int argc, char** argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    const bool benchmark = argc == 2 && std::string(argv[1]) == "--benchmark";
    const char* itemDirectory = argc == 3 && std::string(argv[1]) == "--item-alpha" ? argv[2] : nullptr;
    if(argc > 1 && !benchmark && !itemDirectory) return 2;
    if(itemDirectory)
        return RunRenderTest(L"UI item alpha", kItemSize, kItemSize,
            [&](Priston::Platform::NativeWindowHandle window) { RunItemAlpha(window, itemDirectory); });
    return RunRenderTest(L"UI submission", kWidth, kHeight,
        [&](Priston::Platform::NativeWindowHandle window) { RunSubmission(window, benchmark); });
}
