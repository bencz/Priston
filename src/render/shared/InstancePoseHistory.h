#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace Priston::Render
{
// The skinned poses each drawn instance (its resource and game object) had in this and the previous generation (a
// temporal resolve), so that motion vectors can take the previous pose. An instance keeps its entry, and its
// palettes their storage, while it is drawn.
class InstancePoseHistory
{
  public:
    struct Previous
    {
        const std::vector<float> *palette = nullptr;
        std::uint64_t poseRevision = 0;
        const float *origin = nullptr;
    };

    // Records the instance's pose of this generation. Returns true with its pose of the previous generation when it
    // was drawn once in each and its root (the palette's translation plus the origin) moved less than maxJump: a
    // larger jump is a teleport or another instance. An instance drawn twice in one generation has no pose then.
    bool Record(const void *resource, const void *instance, const float *palette, std::size_t count,
        std::uint64_t poseRevision, const float origin[4], float maxJump, Previous *previous)
    {
        History &history = entries_[Key{resource, instance}];
        const unsigned slot = static_cast<unsigned>(generation_ & 1u);
        Pose &current = history.poses[slot];
        if(history.generations[slot] == generation_)
        {
            current.ambiguous = true;
            return false;
        }
        history.generations[slot] = generation_;
        current.ambiguous = false;
        current.palette.assign(palette, palette + count);
        current.poseRevision = poseRevision;
        for(int axis = 0; axis < 4; ++axis)
            current.origin[axis] = origin[axis];
        const Pose &before = history.poses[slot ^ 1u];
        if(history.generations[slot ^ 1u] != generation_ - 1 || before.ambiguous || before.palette.size() != count ||
            count < 12)
            return false;
        const float dx = palette[3] - before.palette[3] + origin[0] - before.origin[0];
        const float dy = palette[7] - before.palette[7] + origin[1] - before.origin[1];
        const float dz = palette[11] - before.palette[11] + origin[2] - before.origin[2];
        if(!(dx * dx + dy * dy + dz * dz < maxJump * maxJump))
            return false;
        if(previous)
            *previous = {&before.palette, before.poseRevision, before.origin};
        return true;
    }

    // Ends the generation; instances drawn in neither it nor the one before go.
    void Advance()
    {
        for(auto entry = entries_.begin(); entry != entries_.end();)
        {
            const std::uint64_t newest = entry->second.generations[0] > entry->second.generations[1] ?
                entry->second.generations[0] : entry->second.generations[1];
            entry = newest + 1 < generation_ ? entries_.erase(entry) : std::next(entry);
        }
        ++generation_;
    }

    void Clear()
    {
        entries_.clear();
        generation_ = 1;
    }

    std::size_t Size() const { return entries_.size(); }

  private:
    struct Key
    {
        const void *resource = nullptr;
        const void *instance = nullptr;
        bool operator==(const Key &other) const { return resource == other.resource && instance == other.instance; }
    };
    struct KeyHash
    {
        std::size_t operator()(const Key &key) const noexcept
        {
            return std::hash<const void *>()(key.resource) * 31u ^ std::hash<const void *>()(key.instance);
        }
    };
    struct Pose
    {
        std::vector<float> palette;
        std::uint64_t poseRevision = 0;
        float origin[4] = {};
        bool ambiguous = false;
    };
    struct History
    {
        Pose poses[2];
        std::uint64_t generations[2] = {};
    };
    std::unordered_map<Key, History, KeyHash> entries_;
    // Zero marks a slot never written.
    std::uint64_t generation_ = 1;
};
} // namespace Priston::Render
