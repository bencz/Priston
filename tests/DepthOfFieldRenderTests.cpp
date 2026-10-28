#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/shared/DepthOfField.h"
#include "render/settings/GraphicsSettings.h"
#include "RenderEvidence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Depth of field test reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Depth of field test reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Depth of field test reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
constexpr int kSize = 768;
constexpr float kFocus = 300.0f;

void Require(bool condition, const std::string &message)
{
    if(!condition) throw std::runtime_error(message);
}

// A wall facing the camera at distance z, filling the view, with vertical
// stripes about sixteen pixels wide on screen.
StageMesh MakeWall(float z)
{
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    const auto quad = [&](float x0, float x1, float depth, short light)
    {
        const auto first = static_cast<unsigned int>(vertices.size());
        for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{x0, -z}}, {{x1, -z}}, {{x0, z}}, {{x1, z}}}})
        {
            WorldVertex vertex{};
            vertex.x = corner[0]; vertex.y = corner[1]; vertex.z = depth;
            vertex.nz = -1.0f;
            vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
            vertex.light[3] = 255;
            vertices.push_back(vertex);
        }
        for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
            indices.push_back(first + offset);
    };
    quad(-z, z, z, 220);
    const float stripe = z * 0.02f;
    for(float x = -z; x < z; x += 2.0f * stripe)
        quad(x, x + stripe, z * 0.999f, 30);
    StageMesh mesh;
    std::vector<MeshBatch> batches;
    Require(mesh.SetData(vertices, indices, batches), "Wall creation failed");
    return mesh;
}

// Mean squared horizontal gradient of the composed image: the stripes'
// sharpness (a blur spreads an edge's gradient, lowering its energy).
double Sharpness(const std::vector<unsigned char> &rgba)
{
    double sum = 0.0;
    for(int y = kSize / 4; y < kSize * 3 / 4; ++y)
        for(int x = kSize / 4; x < kSize * 3 / 4; ++x)
        {
            const auto at = [&](int px) { return static_cast<int>(rgba[(static_cast<std::size_t>(y) * kSize + px) * 4 + 1]); };
            const double gradient = at(x + 1) - at(x);
            sum += gradient * gradient;
        }
    return sum / (kSize * kSize / 4.0);
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    // Ultra's option; the High preset leaves it off.
    auto graphics = Priston::Render::CurrentGraphicsSettings();
    graphics.depthOfField = true;
    Priston::Render::SetGraphicsSettings(graphics);
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "Renderer initialization failed");
    const auto frame = [&](const ModernStageResources &wall, bool focused)
    {
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Frame begin failed");
        const POINT3D focus{0, 0, static_cast<int>(kFocus * fONE)};
        renderer.SetViewFocus(focused ? &focus : nullptr);
        StageShaderConstants constants{};
        BuildWorldViewProjection(constants.worldViewProjection, POINT3D{}, focus, kSize, kSize, 0.9f, 20.0f,
            kSceneFarPlane);
        renderer.DrawMesh(wall, constants, FramePointLights{}, 0, true);
        renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        renderer.CaptureNextComposition();
        Require(renderer.EndFrame(kSize, kSize), "Frame end failed");
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.CapturedComposition(rgba, width, height) && width == kSize && height == kSize,
            "Composition capture failed");
        return rgba;
    };
    struct Case { const char *name; float depth; };
    const Case cases[] = {{"foreground", 60.0f}, {"focus", kFocus}, {"background", 12000.0f}};
    double ratios[3] = {};
    for(int index = 0; index < 3; ++index)
    {
        const auto mesh = MakeWall(cases[index].depth);
        ModernStageResources wall;
        Require(renderer.UploadStageResources(wall, mesh), "Wall upload failed");
        std::vector<unsigned char> sharp, focused;
        for(int i = 0; i < 12; ++i) sharp = frame(wall, false);
        for(int i = 0; i < 12; ++i) focused = frame(wall, true);
        SaveRenderEvidence(focused, kSize, kSize, std::string("depth-of-field-") + cases[index].name);
        ratios[index] = Sharpness(focused) / std::max(Sharpness(sharp), 1e-6);
        std::printf("Depth of field %s (radius %.1f px): sharpness %.2f of the unfocused frame\n", cases[index].name,
            DepthOfFieldRadius(cases[index].depth, kFocus, kSize), ratios[index]);
    }
    Require(ratios[1] > 0.95, "The focused wall lost sharpness");
    Require(ratios[0] < 0.5, "The foreground wall is not blurred");
    Require(ratios[2] < 0.8, "The background wall is not blurred");

    // Bokeh: a small bright square in the foreground toward the image's
    // lower-right corner spreads into the aperture, which the barrel clips into
    // a cat's eye there: narrower along the direction from the image's centre
    // than across it.
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{-0.25f, -0.25f}}, {{0.25f, -0.25f}},
        {{-0.25f, 0.25f}}, {{0.25f, 0.25f}}}})
    {
        WorldVertex vertex{};
        vertex.x = 17.0f + corner[0]; vertex.y = -17.0f + corner[1]; vertex.z = 60.0f;
        vertex.nz = -1.0f;
        vertex.light[0] = vertex.light[1] = vertex.light[2] = 255;
        vertex.light[3] = 255;
        vertices.push_back(vertex);
    }
    for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
        indices.push_back(offset);
    StageMesh pointMesh;
    std::vector<MeshBatch> pointBatches;
    Require(pointMesh.SetData(vertices, indices, pointBatches), "Point creation failed");
    ModernStageResources point;
    Require(renderer.UploadStageResources(point, pointMesh), "Point upload failed");
    std::vector<unsigned char> spot;
    for(int i = 0; i < 16; ++i) spot = frame(point, true);
    SaveRenderEvidence(spot, kSize, kSize, "depth-of-field-bokeh");
    const auto green = [&](double x, double y) {
        const int px = std::clamp(static_cast<int>(std::lround(x)), 0, kSize - 1);
        const int py = std::clamp(static_cast<int>(std::lround(y)), 0, kSize - 1);
        return static_cast<int>(spot[(static_cast<std::size_t>(py) * kSize + px) * 4 + 1]);
    };
    // The spot's centre: the centroid of its light.
    double sumX = 0.0, sumY = 0.0, total = 0.0;
    for(int y = 0; y < kSize; ++y)
        for(int x = 0; x < kSize; ++x)
        {
            const double light = green(x, y);
            if(light < 8) continue;
            sumX += x * light; sumY += y * light; total += light;
        }
    Require(total > 0.0, "The foreground highlight is missing");
    const double cx = sumX / total, cy = sumY / total;
    const double rx = cx - kSize / 2.0, ry = cy - kSize / 2.0, rl = std::sqrt(rx * rx + ry * ry);
    const double peak = green(cx, cy);
    // Second moments of its light along the direction from the image's centre
    // and across it: equal for a disc, smaller along it for a cat's eye.
    double radial = 0.0, tangential = 0.0, extent = 0.0;
    for(int y = 0; y < kSize; ++y)
        for(int x = 0; x < kSize; ++x)
        {
            const double light = green(x, y);
            if(light < 8) continue;
            const double dx = x - cx, dy = y - cy;
            const double along = (dx * rx + dy * ry) / rl, across = (dy * rx - dx * ry) / rl;
            radial += light * along * along;
            tangential += light * across * across;
            extent = std::max(extent, std::sqrt(dx * dx + dy * dy));
        }
    std::printf("Bokeh at (%.0f, %.0f): peak %.0f, extent %.0f px, radial/tangential spread %.2f\n", cx, cy, peak,
        extent, radial / tangential);
    Require(rl > kSize * 0.25 && peak > 20.0 && extent >= 8.0, "The foreground highlight did not spread");
    Require(radial < 0.93 * tangential, "The barrel did not clip the bokeh into a cat's eye toward the corner");
    renderer.Shutdown();
}
} // namespace

int main(int argc, char **argv)
{
	TakeRenderEvidenceArgument(argc, argv);
    return RunRenderTest(L"Depth of field", kSize, kSize, Run);
}
