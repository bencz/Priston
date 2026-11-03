#pragma once

#include "render/shared/Rain.h"

#include <cstdint>
#include <functional>
#include <random>
#include <vector>

namespace Priston::Presentation
{
// Where rain stops (after Etervale's PristonRainOcclusion): the highest surface of every cell of
// Render::kRainOcclusionCellSize units in a square of Render::kRainOcclusionCells^2 around a centre, the roofs included,
// read from the field's collision. The cells are kept toroidally, so a moving centre reads only the cells it uncovers,
// at most kCellsPerUpdate each update. A cell with nothing under it holds Render::kRainNoSurface.
class RainOcclusion
{
  public:
    static constexpr int kCellsPerUpdate = Render::kRainOcclusionCells * Render::kRainOcclusionCells / 16;
    // The highest surface over a world point (x, z), or Render::kRainNoSurface.
    using SurfaceQuery = std::function<float(float x, float z)>;

    RainOcclusion();
    // A new field's collision; every cell is read again.
    void Reset();
    void Update(float centreX, float centreZ, const SurfaceQuery &surface);
    // The surface rain falls on at a point; Render::kRainNoSurface outside the map or where nothing is under it.
    float HeightAt(float x, float z) const;

    const std::vector<float> &Heights() const { return heights_; }
    // The world point the map is centred on, once Update read every cell around it.
    const float *Centre() const { return centre_; }
    bool Ready() const { return ready_; }
    // Ready only while every cell of the square around the centre is read. Changes whenever a cell does.
    std::uint64_t Generation() const { return generation_; }

  private:
    std::vector<float> heights_;
    std::vector<std::int64_t> keys_;
    float centre_[2] = {};
    bool ready_ = false;
    std::uint64_t generation_ = 0;
};

// A frame's rain (after Etervale's PristonRain): the occlusion map around the player, the splashes landing on its
// surfaces near the player, the drops' clock and the camera's smoothed velocity. The splashes draw from their own
// generator, never the game's.
class RainPresentation
{
  public:
    // A splash lasts kSplashSeconds; kSplashRadius units around the player; a lighter rain lands fewer (the rain's
    // share to the power kSplashCountPower), smaller and fainter ones.
    static constexpr float kSplashRadius = 460.0f;
    static constexpr float kSplashSeconds = 0.3f;
    static constexpr float kSplashCountPower = 1.5f;
    static constexpr float kRingSize = 3.5f;
    static constexpr float kSpraySize = 1.8f;
    static constexpr float kLightSplashSize = 0.5f;
    static constexpr float kLightSplashOpacity = 0.35f;
    // The drop clock starts over after kClockPeriod seconds of rain, so float precision holds in the wrap.
    static constexpr float kClockPeriod = 3600.0f;
    static constexpr float kCameraVelocitySmoothing = 10.0f;
    // The occlusion map reaches the renderer at most every kUploadSeconds while its cells change, with the centre and
    // readiness of the cells it holds then.
    static constexpr float kUploadSeconds = 0.1f;

    explicit RainPresentation(std::uint32_t seed = 0x5241494Eu);

    // A new field, or a return to the open fields: the occlusion map is read again, the splashes end and the camera
    // starts over.
    void ResetField();
    // Before the frame's draw: the eye and the player (world units), the seconds since the last update, the rain
    // (0..1), the wind (units per second along x and z), a lit drop's radiance and the field's surfaces. right is the
    // camera's unit right vector, which the splashes' spray faces.
    const Render::RainFrame &Update(const float eye[3], const float player[3], const float right[3], float seconds,
        float rain, const float wind[2], const float radiance[3], const RainOcclusion::SurfaceQuery &surface);

    int Splashes() const { return static_cast<int>(splashes_.size()); }

    static float SplashesPerSecond(float rain);
    static float SplashSize(float rain);
    static float SplashOpacity(float rain);

  private:
    struct Splash
    {
        float position[3];
        float age;
        float opacity;
        float size;
    };
    void StepSplashes(const float player[3], float seconds, float rain);
    void BuildSplashVertices(const float right[3]);

    struct Published
    {
        std::uint64_t generation = ~0ull;
        float centre[2] = {};
        bool ready = false;
    };
    RainOcclusion occlusion_;
    Published published_;
    float sinceUpload_ = kUploadSeconds;
    std::mt19937 random_;
    std::vector<Splash> splashes_;
    std::vector<Render::RainSplashVertex> vertices_;
    float spawnDebt_ = 0.0f;
    float clock_ = 0.0f;
    float lastEye_[3] = {};
    float cameraVelocity_[3] = {};
    bool hasCamera_ = false;
    Render::RainFrame frame_;
};
} // namespace Priston::Presentation
