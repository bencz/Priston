#include "presentation/environment/RainPresentation.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace Priston::Presentation
{
namespace
{
using Render::kRainNoSurface;
using Render::kRainOcclusionCells;
using Render::kRainOcclusionCellSize;

constexpr float kTau = 6.28318530718f;

int CellOf(float coordinate)
{
    return static_cast<int>(std::floor(coordinate / kRainOcclusionCellSize));
}

std::size_t IndexOf(int cellX, int cellZ)
{
    constexpr int kMask = kRainOcclusionCells - 1;
    return static_cast<std::size_t>(cellZ & kMask) * kRainOcclusionCells + static_cast<std::size_t>(cellX & kMask);
}

std::int64_t KeyOf(int cellX, int cellZ)
{
    return (static_cast<std::int64_t>(cellX) << 32) | static_cast<std::uint32_t>(cellZ);
}

// A key no cell has.
constexpr std::int64_t kNoKey = std::numeric_limits<std::int64_t>::min();
} // namespace

RainOcclusion::RainOcclusion()
    : heights_(static_cast<std::size_t>(kRainOcclusionCells) * kRainOcclusionCells, kRainNoSurface),
      keys_(heights_.size(), kNoKey)
{
}

void RainOcclusion::Reset()
{
    std::fill(heights_.begin(), heights_.end(), kRainNoSurface);
    std::fill(keys_.begin(), keys_.end(), kNoKey);
    ready_ = false;
    ++generation_;
}

void RainOcclusion::Update(float centreX, float centreZ, const SurfaceQuery &surface)
{
    const int originX = CellOf(centreX) - kRainOcclusionCells / 2;
    const int originZ = CellOf(centreZ) - kRainOcclusionCells / 2;
    int budget = kCellsPerUpdate;
    bool complete = true;
    bool changed = false;
    for(int row = 0; row < kRainOcclusionCells && complete; ++row)
    {
        const int cellZ = originZ + row;
        for(int column = 0; column < kRainOcclusionCells; ++column)
        {
            const int cellX = originX + column;
            const std::size_t index = IndexOf(cellX, cellZ);
            const std::int64_t key = KeyOf(cellX, cellZ);
            if(keys_[index] == key)
                continue;
            if(budget-- == 0)
            {
                complete = false;
                break;
            }
            keys_[index] = key;
            heights_[index] = surface ? surface((static_cast<float>(cellX) + 0.5f) * kRainOcclusionCellSize,
                (static_cast<float>(cellZ) + 0.5f) * kRainOcclusionCellSize) : kRainNoSurface;
            changed = true;
        }
    }
    if(changed)
        ++generation_;
    // While cells of the old square remain, their slots no longer match a centre: no surface is shown.
    ready_ = complete;
    if(complete)
    {
        centre_[0] = static_cast<float>(originX + kRainOcclusionCells / 2) * kRainOcclusionCellSize;
        centre_[1] = static_cast<float>(originZ + kRainOcclusionCells / 2) * kRainOcclusionCellSize;
    }
}

float RainOcclusion::HeightAt(float x, float z) const
{
    const int cellX = CellOf(x), cellZ = CellOf(z);
    const std::size_t index = IndexOf(cellX, cellZ);
    return keys_[index] == KeyOf(cellX, cellZ) ? heights_[index] : kRainNoSurface;
}

RainPresentation::RainPresentation(std::uint32_t seed) : random_(seed)
{
    splashes_.reserve(Render::kRainMaxSplashes);
    vertices_.reserve(static_cast<std::size_t>(Render::kRainMaxSplashes) * 8);
}

void RainPresentation::ResetField()
{
    occlusion_.Reset();
    published_ = {};
    sinceUpload_ = kUploadSeconds;
    splashes_.clear();
    spawnDebt_ = 0.0f;
    clock_ = 0.0f;
    hasCamera_ = false;
    std::fill(std::begin(cameraVelocity_), std::end(cameraVelocity_), 0.0f);
}

float RainPresentation::SplashesPerSecond(float rain)
{
    return std::pow(std::clamp(rain, 0.0f, 1.0f), kSplashCountPower) * Render::kRainMaxSplashes / kSplashSeconds;
}

float RainPresentation::SplashSize(float rain)
{
    return kLightSplashSize + (1.0f - kLightSplashSize) * std::clamp(rain, 0.0f, 1.0f);
}

float RainPresentation::SplashOpacity(float rain)
{
    return kLightSplashOpacity + (1.0f - kLightSplashOpacity) * std::clamp(rain, 0.0f, 1.0f);
}

const Render::RainFrame &RainPresentation::Update(const float eye[3], const float player[3], const float right[3],
    float seconds, float rain, const float wind[2], const float radiance[3], const RainOcclusion::SurfaceQuery &surface)
{
    seconds = std::isfinite(seconds) ? std::max(seconds, 0.0f) : 0.0f;
    rain = std::clamp(rain, 0.0f, 1.0f);
    if(hasCamera_ && seconds > 0.0f)
    {
        const float follow = 1.0f - std::exp(-kCameraVelocitySmoothing * seconds);
        for(int axis = 0; axis < 3; ++axis)
            cameraVelocity_[axis] += ((eye[axis] - lastEye_[axis]) / seconds - cameraVelocity_[axis]) * follow;
    }
    std::copy_n(eye, 3, lastEye_);
    hasCamera_ = true;
    occlusion_.Update(player[0], player[2], surface);
    sinceUpload_ += seconds;
    if(occlusion_.Generation() != published_.generation && sinceUpload_ >= kUploadSeconds)
    {
        published_.generation = occlusion_.Generation();
        std::copy_n(occlusion_.Centre(), 2, published_.centre);
        published_.ready = occlusion_.Ready();
        sinceUpload_ = 0.0f;
    }
    StepSplashes(player, seconds, rain);
    clock_ = rain > 0.0f ? std::fmod(clock_ + seconds, kClockPeriod) : 0.0f;
    BuildSplashVertices(right);

    frame_ = {};
    frame_.rain = rain;
    frame_.clock = clock_;
    std::copy_n(wind, 2, frame_.wind);
    std::copy_n(cameraVelocity_, 3, frame_.cameraVelocity);
    std::copy_n(radiance, 3, frame_.radiance);
    frame_.occlusion = occlusion_.Heights().data();
    std::copy_n(published_.centre, 2, frame_.occlusionCentre);
    frame_.occlusionReady = published_.ready;
    frame_.occlusionGeneration = published_.generation;
    frame_.splashes = vertices_.empty() ? nullptr : vertices_.data();
    frame_.splashVertices = vertices_.size();
    return frame_;
}

// Splashes age and new ones land at random points of the disc around the player, on the surface the map holds there.
void RainPresentation::StepSplashes(const float player[3], float seconds, float rain)
{
    for(std::size_t index = 0; index < splashes_.size();)
    {
        splashes_[index].age += seconds / kSplashSeconds;
        if(splashes_[index].age >= 1.0f)
        {
            splashes_[index] = splashes_.back();
            splashes_.pop_back();
            continue;
        }
        ++index;
    }
    if(!occlusion_.Ready() || rain <= 0.0f)
    {
        spawnDebt_ = 0.0f;
        return;
    }
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    spawnDebt_ += SplashesPerSecond(rain) * seconds;
    const float size = SplashSize(rain);
    const float opacity = SplashOpacity(rain);
    for(; spawnDebt_ >= 1.0f && splashes_.size() < static_cast<std::size_t>(Render::kRainMaxSplashes); spawnDebt_ -= 1.0f)
    {
        const float angle = unit(random_) * kTau;
        const float distance = std::sqrt(unit(random_)) * kSplashRadius;
        const float x = player[0] + std::cos(angle) * distance;
        const float z = player[2] + std::sin(angle) * distance;
        const float height = occlusion_.HeightAt(x, z);
        if(height > kRainNoSurface)
            splashes_.push_back({{x, height, z}, 0.0f, (0.5f + 0.5f * unit(random_)) * opacity, size});
    }
    spawnDebt_ = std::min(spawnDebt_, 1.0f);
}

// Each splash is a flat ring and a spray facing the camera.
void RainPresentation::BuildSplashVertices(const float right[3])
{
    vertices_.clear();
    static constexpr float kCorners[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    const auto quad = [&](const float centre[3], const float u[3], const float v[3], const Splash &splash, float kind) {
        for(const auto &corner : kCorners)
        {
            Render::RainSplashVertex vertex{};
            for(int axis = 0; axis < 3; ++axis)
                vertex.position[axis] = centre[axis] + u[axis] * corner[0] + v[axis] * corner[1];
            vertex.position[3] = splash.age;
            vertex.shape[0] = corner[0];
            vertex.shape[1] = corner[1];
            vertex.shape[2] = kind;
            vertex.shape[3] = splash.opacity;
            vertices_.push_back(vertex);
        }
    };
    for(const Splash &splash : splashes_)
    {
        const float ring = kRingSize * splash.size;
        const float spray = kSpraySize * splash.size;
        const float ground[3] = {splash.position[0], splash.position[1] + 0.6f, splash.position[2]};
        const float ringU[3] = {ring, 0.0f, 0.0f}, ringV[3] = {0.0f, 0.0f, ring};
        const float lifted[3] = {ground[0], ground[1] + spray, ground[2]};
        const float sprayU[3] = {right[0] * spray, right[1] * spray, right[2] * spray}, sprayV[3] = {0.0f, spray, 0.0f};
        quad(ground, ringU, ringV, splash, 0.0f);
        quad(lifted, sprayU, sprayV, splash, 1.0f);
    }
}
} // namespace Priston::Presentation
