#include <smLib3d/Library.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <stdexcept>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

bool SameBits(const smLib3d::Matrix &left, const smLib3d::Matrix &right)
{
    return std::memcmp(left.values.data(), right.values.data(), sizeof(double) * 16) == 0;
}
} // namespace

// A model's linear quaternion tracks sample with their keys normalized once: the pose is the one the keys normalized
// at every sample gave, bit for bit.
int main()
{
    try
    {
        std::mt19937_64 random(17);
        std::uniform_real_distribution<double> any(-3.0, 3.0);
        smLib3d::Asset asset;
        asset.nodes.resize(2);
        asset.nodes[0].name = "root";
        asset.nodes[1].name = "arm";
        asset.nodes[1].parent = 0;
        smLib3d::AnimationClip clip;
        clip.duration = 4;
        smLib3d::NodeTrack track;
        track.node = 1;
        track.end = 4;
        track.translations = {{0, {1, 2, 3}}, {4, {5, 6, 7}}};
        for (int key = 0; key <= 4; ++key)
            track.rotations.push_back({double(key), {any(random), any(random), any(random), any(random)}});
        clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
        asset.animations.push_back(clip);
        const auto model = std::make_shared<const smLib3d::Model>(asset);
        Require(model->NormalizedRotations(0, 0) != nullptr, "a linear quaternion track kept no normalized keys");

        smLib3d::Pose pose(model);
        for (int step = 0; step <= 400; ++step)
        {
            const double seconds = step * 0.01;
            pose.Evaluate(0, seconds, false);
            const auto next = static_cast<std::size_t>(std::min(3.0, std::floor(seconds))) + 1;
            const auto &previous = track.rotations[next - 1];
            smLib3d::Transform transform = track.rest;
            transform.translation = track.translations[0].value +
                (track.translations[1].value - track.translations[0].value) * (seconds / 4);
            transform.rotation = smLib3d::Slerp(previous.value, track.rotations[next].value,
                (seconds - previous.time) / (track.rotations[next].time - previous.time));
            const auto expected = smLib3d::Multiply(pose.World()[0], smLib3d::Compose(transform));
            Require(SameBits(expected, pose.World()[1]), "a pose with normalized keys differs from the keys' slerp");
            Require(SameBits(pose.World()[1], smLib3d::Pose::EvaluateNodeWorld(*model, 1, 0, seconds,
                pose.RootTransform(), false)), "a node's chain differs from its pose");
        }

        // A zero key: the model is refused, as before, so a sample never meets one.
        track.rotations[2].value = {0, 0, 0, 0};
        smLib3d::Asset broken = asset;
        broken.animations[0].tracks[0] = std::make_shared<const smLib3d::NodeTrack>(track);
        bool refused = false;
        try { smLib3d::Model rejected(broken); }
        catch (const smLib3d::Error &) { refused = true; }
        Require(refused, "a model with a zero rotation key was accepted");
        std::puts("Normalized rotation keys give the slerp of the raw keys bit for bit.");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
