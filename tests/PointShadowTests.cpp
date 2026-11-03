#include "render/scene/PointShadow.h"
#include "render/shared/PointShadowCache.h"
#include "render/shared/LampFixtures.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "presentation/environment/StageLighting.h"
#include <array>
#include <cstdio>
#include <limits>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
int smPlayWindowMessage() { return 0; }

namespace
{
void Require(bool ok, const char* message) { if(!ok) throw std::runtime_error(message); }
void Run()
{
    using namespace Priston::Render;
    using Priston::Presentation::NightLampIntensity;
    Require(NightLampIntensity(-100, 0.0f) == 0 && NightLampIntensity(24, 0.0f) == 0, "lamp lit in daylight");
    float previous = 0;
    for(int darkness = 0; darkness <= 300; ++darkness)
    {
        const float intensity = NightLampIntensity(darkness, 0.0f);
        Require(intensity >= previous && intensity <= 0.90001f, "lamp fade is not bounded/monotonic");
        Require(intensity - previous < 0.012f, "lamp intensity jumped at night boundary");
        previous = intensity;
    }
    Require(std::fabs(NightLampIntensity(144, 0.0f) - 0.9f) < 0.00001f, "full-night lamp intensity changed");
    Require(NightLampIntensity(60, 0.0f) < 0.2f, "twilight lamp remains too strong");
    // The rain lights the lamps by day too, fully in a downpour.
    Require(NightLampIntensity(0, 1.0f) == 0.9f && std::fabs(NightLampIntensity(0, 0.5f) - 0.45f) < 1e-6f &&
        NightLampIntensity(144, 0.2f) == NightLampIntensity(144, 0.0f), "the rain does not light the lamps");

    using Priston::Presentation::ResolveLampGlow;
    const auto hiddenGlow = ResolveLampGlow(0, 1);
    Require(hiddenGlow.haloAmplitude == 0 && hiddenGlow.coreAmplitude == 0,
        "Occluded lamp still draws a screen-space glow through the wall");
    const auto daylightGlow = ResolveLampGlow(1, NightLampIntensity(24, 0.0f));
    Require(daylightGlow.haloAmplitude == 0 && daylightGlow.coreAmplitude == 0,
        "Night lamp glows in daylight");
    for(int step = 0; step <= 100; ++step)
    {
        const float visible = step / 100.0f;
        const auto glow = ResolveLampGlow(visible, NightLampIntensity(144, 0.0f));
        Require(std::fabs(glow.haloAmplitude * glow.haloAmplitude - 0.18f * 0.9f * visible) < 1e-6f &&
            std::fabs(glow.coreAmplitude * glow.coreAmplitude - 0.60f * 0.9f * visible) < 1e-6f,
            "ADDCOLOR squared the lamp visibility/twilight fade");
        Require(glow.haloAmplitude * glow.haloAmplitude + glow.coreAmplitude * glow.coreAmplitude < 0.703f,
            "Lamp glow exceeded its additive brightness budget");
    }
    Require(ResolveLampGlow(-1, 2).haloAmplitude == 0 &&
        ResolveLampGlow(std::numeric_limits<float>::quiet_NaN(), 1).coreAmplitude == 0,
        "Invalid coverage created a lamp flare");
    const auto tint = Priston::Presentation::LampGlowTint(116, 108, 79);
    Require(tint[0] == 1 && std::fabs(tint[1]*tint[1] - 108.0f/116) < 1e-6f &&
        std::fabs(tint[2]*tint[2] - 79.0f/116) < 1e-6f, "Lamp tint lost authored energy ratios");
    Require(Priston::Presentation::LampGlowTint(0,0,0)[0] == 1 &&
        Priston::Presentation::LampGlowTint(-1,1,0)[0] == 0, "Lamp tint invalid-channel fallback failed");

    const float focus[3]{};
    RenderPointLight light{{40, 80, 20, 300}, {100, 80, 60, 0}, true};
    Require(PointShadowScore(light, focus) > 0, "near map light excluded");
    light.castsShadow = false;
    Require(PointShadowScore(light, focus) == 0, "effect consumed a shadow slot");
    light.castsShadow = true;
    light.positionRange[0] = 20000;
    const float distantScore = PointShadowScore(light, focus);
    Require(distantScore > 0, "distance imposed a hard cutoff on a visible lamp");
    light.positionRange[0] = 40;
    Require(PointShadowScore(light, focus) > distantScore, "distance did not rank visible lamps");
    light.color[0] = std::numeric_limits<float>::quiet_NaN();
    Require(PointShadowScore(light, focus) == 0, "nonfinite light accepted");
    light.color[0] = 100;

    const float directions[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for(unsigned face = 0; face < 6; ++face)
    {
        float matrix[16]{};
        Require(BuildPointShadowMatrix(matrix, light.positionRange, face), "point projection failed");
        for(float depth : {kPointShadowNearPlane, 100.0f, 300.0f})
        {
            float point[4] = {light.positionRange[0], light.positionRange[1], light.positionRange[2], 1};
            float projected[4]{};
            for(int axis = 0; axis < 3; ++axis) point[axis] += directions[face][axis] * depth;
            for(int col = 0; col < 4; ++col)
                for(int row = 0; row < 4; ++row) projected[col] += point[row] * matrix[row * 4 + col];
            Require(std::fabs(projected[0]) < 0.001f && std::fabs(projected[1]) < 0.001f,
                "face axis did not project to center");
            Require(std::fabs(projected[3] - depth) < 0.001f, "point projection lost perspective depth");
            const float expected = 300.0f / (300.0f - kPointShadowNearPlane) * (1 - kPointShadowNearPlane / depth);
            Require(std::fabs(projected[2] / projected[3] - expected) < 0.00001f,
                "point receiver projection differs from caster");
        }
    }
    float matrix[16]{};
    Require(!BuildPointShadowMatrix(matrix, light.positionRange, 6), "invalid face accepted");
    light.positionRange[3] = kPointShadowNearPlane;
    Require(!BuildPointShadowMatrix(matrix, light.positionRange, 0), "empty depth interval accepted");
    light.positionRange[3] = 300;
    FramePointLights lights{};
    lights.count = 1; lights.lights[0] = light;
    StageShaderConstants constants{};
    constants.pointShadowParameters[0] = 2;
    std::copy_n(light.positionRange, 4, constants.pointShadowPositionRange[1]);
    Require(SelectBatchPointLights(lights, nullptr, focus, &constants) == 1 &&
        constants.pointLightShadowSlots[0] == 1 && constants.pointLightParameters[2] == 1,
        "batch lost its matching shadow slot/provenance");
    constants.pointLightParameters[3] = 255;
    SelectBatchPointLights(lights, nullptr, focus, &constants);
    Require(constants.pointLightParameters[3] == 0,
        "reserved point-light parameter was not cleared");
    lights.lights[0].castsShadow = false;
    SelectBatchPointLights(lights, nullptr, focus, &constants);
    Require(constants.pointLightShadowSlots[0] == -1, "effect inherited a map shadow slot");
    lights.count = 0;
    SelectBatchPointLights(lights, nullptr, focus, &constants);
    for(float slot : constants.pointLightShadowSlots) Require(slot == -1, "stale shadow slot survived reset");
    Require(constants.pointLightParameters[3] == 0, "reserved point-light parameter survived reset");

    FramePointLights candidates{};
    candidates.count = kPointShadowLightCount;
    for(unsigned i = 0; i < candidates.count; ++i)
        candidates.lights[i] = {{float(i * 70), 100, 0, 250}, {100, 80, 40, 0}, true};
    // One frame of the renderer's schedule: every face never drawn or whose
    // casters changed is redrawn. Returns the faces drawn.
    const PointShadowCache::FaceKeys noCasters{};
    const auto runFrame = [](PointShadowCache& cache) {
        unsigned faces = 0;
        for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot)
        {
            const unsigned mask = cache.ComposeMask(slot);
            for(unsigned face = 0; face < kPointShadowFaceCount; ++face) faces += (mask >> face) & 1u;
            cache.MarkComposed(slot, mask);
        }
        return faces;
    };
    PointShadowCache cache;
    for(unsigned frame = 0; frame < 4; ++frame)
    {
        cache.Select(candidates, focus, 1.0f / 60);
        for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot) cache.SetKeys(slot, noCasters);
        Require(runFrame(cache) == (frame == 0 ? kPointShadowLightCount * kPointShadowFaceCount : 0u),
            "new maps were not drawn whole at once, or unchanged faces were redrawn");
        for(const auto& slot : cache.Slots())
            Require(slot.valid && slot.strength == 1, "the scene's first maps did not appear at once");
    }
    cache.Select(candidates, focus, 1.0f / 60);
    PointShadowCache::FaceKeys oneFace{};
    oneFace[4] = 99;
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot) cache.SetKeys(slot, slot == 1 ? oneFace : noCasters);
    Require(cache.ComposeMask(1) == 1u << 4, "a caster change rebuilt more than its own face");
    Require(runFrame(cache) == 1, "a caster change redrew other maps");
    cache.Select(candidates, focus, 1.0f / 60);
    for(unsigned slot = 0; slot < kPointShadowLightCount; ++slot) cache.SetKeys(slot, noCasters);
    Require(cache.ComposeMask(1) == 1u << 4, "a removed caster left its silhouette in the face");
    runFrame(cache);
    const auto stable = cache.Slots();
    const float farFocus[3]{1800, 0, 0};
    cache.Select(candidates, farFocus, 1.0f / 60);
    for(unsigned i = 0; i < stable.size(); ++i)
        Require(cache.Slots()[i].valid && cache.Slots()[i].strength == 1 &&
            SamePointShadowLight(cache.Slots()[i].light.positionRange, stable[i].light.positionRange),
            "moving the player reassigned a still-visible lamp");

    candidates.lights[candidates.count++] = {{0, 120, 0, 400}, {10000, 80, 40, 0}, true};
    cache.Select(candidates, focus, 0.02f);
    unsigned retiring = 0;
    for(const auto& slot : cache.Slots())
        if(!slot.desired)
        {
            ++retiring;
            Require(slot.valid && slot.strength > 0.85f && slot.strength < 1,
                "budget eviction discarded the old shadow instead of fading");
        }
    Require(retiring == 1, "over-budget fixture did not retire exactly one lamp");
    for(unsigned frame = 0; frame < 12; ++frame) cache.Select(candidates, focus, 0.02f);
    bool admitted = false;
    for(const auto& slot : cache.Slots())
        if(slot.light.color[0] == 10000)
        {
            admitted = true;
            Require(!slot.valid && slot.strength == 0, "new light inherited cached depth or strength");
        }
    Require(admitted, "faded slot was never reusable");

    PointShadowCache animatedCache;
    candidates.count = kPointShadowLightCount;
    PointShadowCache::FaceKeys oldPose{}, movedPose{};
    oldPose.fill(42);
    movedPose.fill(43);
    for(unsigned frame = 0; frame < 4; ++frame)
    {
        animatedCache.Select(candidates, focus, 1.0f / 60);
        for(unsigned i = 0; i < candidates.count; ++i) animatedCache.SetKeys(i, oldPose);
        runFrame(animatedCache);
    }
    animatedCache.Select(candidates, focus, 1.0f / 60);
    for(unsigned i = 0; i < candidates.count; ++i) animatedCache.SetKeys(i, movedPose);
    Require(runFrame(animatedCache) == kPointShadowLightCount * kPointShadowFaceCount,
        "changed poses remained stale");
    FramePointLights noCandidates{};
    animatedCache.Select(noCandidates, focus, 1.0f / 60);
    animatedCache.SetKeys(0, noCasters);
    Require(animatedCache.ComposeMask(0) == PointShadowCache::kAllFaces, "a retiring map skipped its changed casters");
    const float retiringStrength = animatedCache.Slots()[0].strength;
    animatedCache.MarkComposed(0, PointShadowCache::kAllFaces);
    Require(animatedCache.Slots()[0].strength == retiringStrength,
        "pose refresh restarted a retiring lamp's fade");

    MeshBatch influence{};
    influence.hasBounds = true;
    influence.boundsMin[0] = 10000;
    influence.boundsMax[0] = 10001;
    Require(!PointShadowInfluenceIntersects(candidates.lights[0].positionRange, influence),
        "distant animated geometry dirtied a local lamp");
    influence.boundsMin[0] = -10000;
    Require(PointShadowInfluenceIntersects(candidates.lights[0].positionRange, influence),
        "off-center geometry was rejected by its pivot instead of bounds");
    influence.hasBounds = false;
    Require(PointShadowInfluenceIntersects(candidates.lights[0].positionRange, influence),
        "missing caster bounds did not fail open");
    StageShaderConstants source{}, destination{};
    source.shadowParameters[3] = 3;
    source.pointShadowParameters[0] = kPointShadowLightCount;
    for(auto blend : {BlendMode::Shadow, BlendMode::InverseShadow})
    {
        ConfigureShadowReceiver(blend, source, destination);
        Require(destination.shadowParameters[3] == 0 && destination.pointShadowParameters[0] == 0,
            "multiplicative mask received shadows twice");
    }
    ConfigureShadowReceiver(BlendMode::Opaque, source, destination);
    Require(destination.shadowParameters[3] == 3 && destination.pointShadowParameters[0] == kPointShadowLightCount,
        "opaque receiver failed to restore shadow sources");

    // A small bar near a lamp is its fixture; a wall is not.
    const float bar[2][3] = {{0, 0, 0}, {4, 40, 4}};
    const float closeLamp[3] = {2, 50, 2}, distantLamp[3] = {2, 120, 2};
    Require(IsLampFixture(closeLamp, bar[0], bar[1]) && !IsLampFixture(distantLamp, bar[0], bar[1]),
        "a caster's distance to its lamp did not decide whether it is the lamp's fixture");
    const float wall[2][3] = {{-200, 0, 0}, {200, 300, 4}};
    Require(!IsLampFixture(closeLamp, wall[0], wall[1]), "a large caster was taken for a lamp fixture");
}
}

int main()
{
    try { Run(); }
    catch(const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
    return 0;
}
