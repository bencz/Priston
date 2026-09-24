#include "game/world/StageObjects.h"
#include "platform/Platform.h"
#include "core/GameMath.h"

#include <cmath>
#include <limits>

namespace Priston::World
{
namespace
{
StageObjectDrawCallback drawCallback = nullptr;
StageObjectReleaseCallback releaseCallback = nullptr;

}

StageObject::StageObject(std::shared_ptr<const smLib3d::Model> model,
    std::filesystem::path directory, std::uint32_t now)
    : model_(std::move(model)), pose_(model_), directory_(std::move(directory)), lastUpdate_(now)
{
    const auto &asset = model_->Data();
    if (!asset.animations.empty())
    {
        const double ticks = std::ceil(asset.animations.front().duration * 4800.0);
        if (ticks > std::numeric_limits<int>::max())
            throw smLib3d::Error("Stage prop exceeds game animation range");
        durationTicks_ = static_cast<int>(ticks);
    }
    auto anchor = asset.origin + asset.authoredPivot;
    if (!asset.hasAuthoredPivot)
    {
        // Native authors and earlier schema revisions may omit a reference
        // point. External skeleton joints must not become a prop's anchor.
        anchor = asset.origin;
        for (smLib3d::Index node = 0; node < asset.nodes.size(); ++node)
            if (!asset.nodes[node].joint)
            {
                const auto &world = pose_.World()[node];
                anchor = anchor + smLib3d::Vec3{world(0, 3), world(1, 3), world(2, 3)};
                break;
            }
    }
    anchor_ = {Priston::WorldToFixed(anchor.x), Priston::WorldToFixed(anchor.y), Priston::WorldToFixed(anchor.z)};
}

StageObject::~StageObject()
{
    if (releaseCallback) releaseCallback(this);
}

void StageObject::Advance(std::uint32_t now)
{
    const std::uint32_t elapsed = now - lastUpdate_;
    lastUpdate_ = now;
    if (durationTicks_ <= 0)
    {
        frameTicks = 0;
        return;
    }
    std::int64_t frame = static_cast<std::int64_t>(frameTicks) +
        (static_cast<std::int64_t>(elapsed) << 1);
    if (frame > durationTicks_)
    {
        frame -= durationTicks_;
        if (frame >= durationTicks_) frame = 160;
        if (frame < 160) frame += 160;
    }
    if (frame > std::numeric_limits<int>::max()) frame = 160;
    frameTicks = static_cast<int>(frame);
}

const smLib3d::Pose &StageObject::Evaluate(double scale)
{
    // Source SetFixPosi reset rotation and retained each node's authored world
    // placement. Adding the first node's translation again would move the prop.
    smLib3d::Matrix root;
    root(0, 0) = root(1, 1) = root(2, 2) = scale;
    const auto origin = model_->Data().origin;
    root(0, 3) = (anchor_.x / double(fONE) - origin.x) * (1 - scale);
    root(1, 3) = (anchor_.y / double(fONE) - origin.y) * (1 - scale);
    root(2, 3) = (anchor_.z / double(fONE) - origin.z) * (1 - scale);
    if (frameTicks >= 0)
        pose_.Evaluate(model_->Data().animations.empty() ? smLib3d::NoIndex : 0,
            frameTicks / 4800.0, root, false);
    else
        pose_.SetRootTransform(root);
    return pose_;
}

void SetStageObjectRenderCallbacks(StageObjectDrawCallback draw, StageObjectReleaseCallback release)
{
    drawCallback = draw;
    releaseCallback = release;
}

bool StageObjects::Add(std::shared_ptr<const smLib3d::Model> model,
    const std::filesystem::path &directory, std::uint32_t now)
{
    if (Full() || !model) return false;
    objects_.push_back(std::make_unique<StageObject>(std::move(model), directory, now));
    return true;
}

void StageObjects::Draw(int x, int y, int z, int ax, int ay, int az)
{
    const POINT3D camera{x, y, z}, angle{ax, ay, az};
    for (auto &object : objects_)
    {
        const auto now = static_cast<std::uint32_t>(GetCurrentTime());
        object->Advance(now);
        if (drawCallback) drawCallback(object.get(), &camera, &angle, now);
    }
}
}
