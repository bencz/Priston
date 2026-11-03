#include "presentation/environment/RainPresentation.h"
#include "render/shared/Rain.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace Priston::Render;
using Priston::Presentation::RainOcclusion;
using Priston::Presentation::RainPresentation;

namespace
{
void Require(bool condition, const std::string &message)
{
    if(!condition)
        throw std::runtime_error(message);
}

// A field of flat ground at height 10 with a roof at height 200 over x in [0, 400).
float Field(float x, float)
{
    return x >= 0.0f && x < 400.0f ? 200.0f : 10.0f;
}

// The drops: four corners each, the near layer first, the same seeds on every run.
void TestDrops()
{
    const auto drops = BuildRainDrops();
    Require(drops.size() == static_cast<std::size_t>(kRainNearDrops + kRainFarDrops) * 4, "the drop buffer's size");
    Require(drops[0].corner[2] == 0.0f && drops[kRainNearDrops * 4].corner[2] == 1.0f &&
        drops[0].seed[0] == drops[3].seed[0] && drops[4].seed[0] != drops[0].seed[0], "the drops' layers and seeds");
    Require(BuildRainDrops()[123].seed[2] == drops[123].seed[2], "the drops differ between runs");
}

// The occlusion map fills over sixteen updates, reads only the cells a moving centre uncovers, holds the highest
// surface (the roofs) and starts over for a new field.
void TestOcclusion()
{
    RainOcclusion map;
    int reads = 0;
    const RainOcclusion::SurfaceQuery counted = [&reads](float x, float z) {
        ++reads;
        return Field(x, z);
    };
    int updates = 0;
    while(!map.Ready())
    {
        map.Update(100.0f, 100.0f, counted);
        Require(++updates <= 16, "the map is not full after sixteen updates");
    }
    Require(reads == kRainOcclusionCells * kRainOcclusionCells, "every cell was not read once");
    Require(map.HeightAt(10.0f, 50.0f) == 200.0f && map.HeightAt(-10.0f, 50.0f) == 10.0f &&
        map.HeightAt(5000.0f, 0.0f) == kRainNoSurface, "the map does not hold the roof, the ground and nothing beyond");
    const std::uint64_t generation = map.Generation();
    reads = 0;
    map.Update(100.0f + kRainOcclusionCellSize, 100.0f, counted);
    Require(reads == kRainOcclusionCells && map.Ready() && map.Generation() != generation,
        "a step of one cell does not read one column");
    reads = 0;
    map.Update(100.0f + kRainOcclusionCellSize, 100.0f, counted);
    Require(reads == 0 && map.Generation() == generation + 1, "a still centre reads cells again");
    map.Reset();
    Require(!map.Ready() && map.HeightAt(10.0f, 50.0f) == kRainNoSurface, "a new field keeps the old map");
}

// Splashes land on the surfaces around the player, roofs too, in proportion to the rain to the power 1.5, and end a
// splash's life after the rain stops; the drop clock runs only while it rains.
void TestSplashes()
{
    const float eye[3] = {0.0f, 300.0f, -400.0f}, player[3] = {0.0f, 10.0f, 0.0f}, right[3] = {1.0f, 0.0f, 0.0f};
    const float wind[2] = {30.0f, 0.0f}, light[3] = {0.5f, 0.5f, 0.6f};
    const auto count = [&](float rain) {
        RainPresentation presentation;
        for(int frame = 0; frame < 60; ++frame)
            presentation.Update(eye, player, right, 1.0f / 60.0f, rain, wind, light, Field);
        return presentation.Splashes();
    };
    const int full = count(1.0f), light3 = count(0.3f);
    std::printf("Rain: %d splashes in full rain, %d in a light one\n", full, light3);
    Require(full > 400 && light3 > 50 && light3 < full / 3, "the splashes do not follow the rain");

    RainPresentation presentation;
    RainFrame frame;
    for(int i = 0; i < 60; ++i)
        frame = presentation.Update(eye, player, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
    bool roof = false, ground = false;
    for(std::size_t vertex = 0; vertex < frame.splashVertices; vertex += 8)
    {
        roof = roof || std::fabs(frame.splashes[vertex].position[1] - 200.6f) < 0.01f;
        ground = ground || std::fabs(frame.splashes[vertex].position[1] - 10.6f) < 0.01f;
    }
    Require(roof && ground && frame.splashVertices == static_cast<std::size_t>(presentation.Splashes()) * 8 &&
        frame.clock > 0.9f && frame.occlusionReady && frame.wind[0] == 30.0f, "the splashes do not land on roofs and ground");
    frame = presentation.Update(eye, player, right, RainPresentation::kSplashSeconds, 0.0f, wind, light, Field);
    Require(presentation.Splashes() == 0 && frame.clock == 0.0f, "splashes outlive the rain");
}

// The camera's velocity follows the eye, smoothed over a tenth of a second.
void TestCameraVelocity()
{
    RainPresentation presentation;
    const float player[3] = {}, right[3] = {1.0f, 0.0f, 0.0f}, wind[2] = {}, light[3] = {};
    RainFrame frame;
    for(int i = 0; i < 120; ++i)
    {
        const float eye[3] = {static_cast<float>(i) * 2.0f, 0.0f, 0.0f};
        frame = presentation.Update(eye, player, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
    }
    Require(std::fabs(frame.cameraVelocity[0] - 120.0f) < 1.0f, "the camera's velocity does not follow the eye");
}
// The map reaches the renderer at most every tenth of a second while it changes; after a teleport it shows no roofs
// until its square is read again; a return to the open fields starts the camera over.
void TestPublishing()
{
    RainPresentation presentation;
    const float eye[3] = {}, right[3] = {1.0f, 0.0f, 0.0f}, wind[2] = {}, light[3] = {};
    std::uint64_t generation = ~0ull;
    int changes = 0;
    RainFrame frame;
    for(int i = 0; i < 60; ++i)
    {
        const float walker[3] = {static_cast<float>(i) * 20.0f, 0.0f, 0.0f};
        frame = presentation.Update(eye, walker, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
        changes += frame.occlusionGeneration != generation ? 1 : 0;
        generation = frame.occlusionGeneration;
    }
    Require(changes >= 8 && changes <= 11 && frame.occlusionReady, "the map does not reach the renderer ten times a second");
    const float distant[3] = {50000.0f, 0.0f, 0.0f};
    for(int i = 0; i < 8; ++i)
        frame = presentation.Update(eye, distant, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
    Require(!frame.occlusionReady, "a teleport shows the old square's roofs");
    for(int i = 0; i < 16; ++i)
        frame = presentation.Update(eye, distant, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
    Require(frame.occlusionReady && std::fabs(frame.occlusionCentre[0] - 50000.0f) < kRainOcclusionCellSize,
        "the map is not ready around the new place");
    presentation.ResetField();
    const float moved[3] = {9000.0f, 0.0f, 0.0f};
    frame = presentation.Update(moved, distant, right, 1.0f / 60.0f, 1.0f, wind, light, Field);
    Require(frame.cameraVelocity[0] == 0.0f && presentation.Splashes() == 0, "a new field keeps the old camera");
}
} // namespace

int RunRainTests()
{
    TestDrops();
    TestOcclusion();
    TestSplashes();
    TestCameraVelocity();
    TestPublishing();
    std::printf("Rain tests passed\n");
    return 0;
}
