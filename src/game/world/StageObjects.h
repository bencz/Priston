#pragma once

#include "core/GameUnits.h"
#include <smLib3d/Library.h>
#include <filesystem>
#include <memory>
#include <vector>

namespace Priston::World
{
// A prop retains its authored world-space hierarchy. Animation belongs to this
// instance; immutable model data may be shared with other props and actors.
class StageObject
{
public:
    StageObject(std::shared_ptr<const smLib3d::Model> model,
        std::filesystem::path directory, std::uint32_t now);
    ~StageObject();
    StageObject(const StageObject &) = delete;
    StageObject &operator=(const StageObject &) = delete;

    void Advance(std::uint32_t now);
    const smLib3d::Pose &Evaluate(double scale = 1);
    const std::shared_ptr<const smLib3d::Model> &Model() const { return model_; }
    const std::filesystem::path &Directory() const { return directory_; }
    const POINT3D &Anchor() const { return anchor_; }
    int DurationTicks() const { return durationTicks_; }
    int frameTicks = 0;

private:
    std::shared_ptr<const smLib3d::Model> model_;
    smLib3d::Pose pose_;
    std::filesystem::path directory_;
    POINT3D anchor_{};
    int durationTicks_ = 0;
    std::uint32_t lastUpdate_ = 0;
};

using StageObjectDrawCallback = int (*)(StageObject *, const POINT3D *, const POINT3D *, std::uint32_t);
using StageObjectReleaseCallback = void (*)(StageObject *);
void SetStageObjectRenderCallbacks(StageObjectDrawCallback draw, StageObjectReleaseCallback release);

class StageObjects
{
public:
    static constexpr std::size_t capacity = 1024;
    bool Add(std::shared_ptr<const smLib3d::Model> model, const std::filesystem::path &directory,
        std::uint32_t now);
    bool Full() const { return objects_.size() >= capacity; }
    const std::vector<std::unique_ptr<StageObject>> &Objects() const { return objects_; }
    void Draw(int x, int y, int z, int ax, int ay, int az);

private:
    std::vector<std::unique_ptr<StageObject>> objects_;
};

// Field loading owns file policy and the shared asset cache. The runtime prop
// container and renderer do not depend on character metadata/configuration.
bool LoadStageObject(StageObjects &objects, const char *path, const char *skeleton = nullptr);
}
