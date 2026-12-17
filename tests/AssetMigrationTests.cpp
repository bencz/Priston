#include <smLib3d/Library.h>
#include "render/resources/CaptureImage.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

template<class Function> void Reject(Function function, const char *message)
{
    try
    {
        function();
    }
    catch (const smLib3d::Error &)
    {
        return;
    }
    throw std::runtime_error(message);
}

struct TestDirectory
{
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("priston-migration-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    TestDirectory()
    {
        Require(std::filesystem::create_directory(path), "Cannot create test directory");
    }
    ~TestDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

void RigAndPersistence(const std::filesystem::path &directory)
{
    smLib3d::Asset asset;
    asset.name = "capacity-and-independent-poses";
    asset.hasAuthoredPivot = true;
    asset.authoredPivot = {-40000.25, 7.5, 91000.125};
    asset.nodes.resize(300);
    for (std::size_t i = 0; i < asset.nodes.size(); ++i)
    {
        asset.nodes[i].name = "joint-" + std::to_string(i);
        asset.nodes[i].joint = true;
    }
    smLib3d::Mesh mesh;
    mesh.node = 0;
    mesh.positions.resize(70000, {1, 0, 0});
    mesh.positions[65536] = {0, 1, 0};
    mesh.positions[69999] = {0, 0, 1};
    mesh.indices = {0, 65536, 69999};
    mesh.primitives.push_back({0, 3, smLib3d::NoIndex});
    mesh.skin.resize(mesh.positions.size(), {0, 20});
    for (smLib3d::Index joint = 280; joint < 300; ++joint)
    {
        mesh.influences.push_back({joint, 0.05});
    }
    asset.meshes.push_back(std::move(mesh));
    smLib3d::AnimationClip clip;
    clip.duration = 1;
    smLib3d::NodeTrack track;
    track.node = 299;
    track.end = 1;
    track.translations = {{0, {0, 0, 0}}, {1, {20, 0, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(track)));
    asset.animations.push_back(std::move(clip));
    const auto file = directory / "rig.smd";
    smLib3d::Save(file, asset);
    smLib3d::LoadOptions options;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    auto loaded = smLib3d::Load(file, options);
    Require(!loaded.converted && loaded.asset.nodes.size() == 300, "V2 rig changed during load");
    Require(loaded.asset.hasAuthoredPivot && loaded.asset.authoredPivot.x == -40000.25 &&
        loaded.asset.authoredPivot.y == 7.5 && loaded.asset.authoredPivot.z == 91000.125,
        "V2 authored model reference point changed during load");
    Require(loaded.asset.meshes[0].indices[2] == 69999, "Mesh indices were truncated");
    const auto serialized = smLib3d::Encode(loaded.asset);
    smLib3d::AnimationTrackCache animationTracks;
    animationTracks.Share(asset);
    animationTracks.Share(loaded.asset);
    Require(asset.animations[0].tracks[0] == loaded.asset.animations[0].tracks[0],
        "Decoded identical animation was not shared");
    Require(smLib3d::Encode(loaded.asset) == serialized,
        "Sharing animation storage changed the serialized asset");
    auto model = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
    smLib3d::Pose first(model);
    smLib3d::Pose second(model);
    first.Evaluate(0, 1, false);
    second.Evaluate(0, 0, false);
    std::vector<smLib3d::Vec3> positions;
    first.Skin(0, positions);
    Require(std::abs(positions[0].x - 2) < 1e-9, "High joint or multiple influence lost");
    second.Skin(0, positions);
    Require(std::abs(positions[0].x - 1) < 1e-9, "Instances share mutable pose state");
    auto bytes = smLib3d::Encode(model->Data());
    bytes.back() ^= 1;
    Reject([&] { smLib3d::Decode(bytes); }, "Corrupt V2 accepted");
    auto invalid = asset;
    invalid.animations[0].tracks[0].reset();
    Reject([&] { smLib3d::Encode(invalid); }, "Null animation track accepted");
    invalid = asset;
    invalid.authoredBounds.Include(smLib3d::Vec3{1, 2, 3});
    invalid.authoredBounds.maximum.x = 0;
    Reject([&] { smLib3d::Encode(invalid); }, "Inverted authored bounds accepted");
    invalid = asset;
    invalid.meshes[0].indices[2] = smLib3d::Index{1} << 40;
    Reject([&] { smLib3d::Encode(invalid); }, "Invalid 64-bit index accepted");
}

void ExternalSkeleton(const std::filesystem::path &directory)
{
    smLib3d::Asset rig;
    rig.nodes.resize(2);
    rig.nodes[0].name = "Bip01";
    rig.nodes[1].name = "Bip01 Hand";
    rig.nodes[1].parent = 0;
    for (auto &node : rig.nodes) node.joint = true;
    rig.sourceMotionRanges = {{0, 1}, {1, 2}};
    rig.animations.push_back({"source", 2, {}, {}});
    smLib3d::NodeTrack boneTrack;
    boneTrack.node = 1;
    boneTrack.end = 2;
    boneTrack.translations = {{0, {}}, {2, {4, 0, 0}}};
    rig.animations[0].tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(boneTrack));
    auto skeleton = std::make_shared<const smLib3d::Model>(rig);
    smLib3d::Asset mesh;
    mesh.nodes.resize(1);
    mesh.nodes[0].name = "body";
    mesh.nodes[0].parent = 1;
    mesh.meshes.resize(1);
    mesh.meshes[0].node = 2;
    mesh.meshes[0].positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.meshes[0].indices = {0, 1, 2};
    mesh.meshes[0].primitives = {{0, 3, smLib3d::NoIndex}};
    mesh.meshes[0].skin.assign(3, {0, 1});
    mesh.meshes[0].influences = {{1, 1}};
    auto localTrack = boneTrack;
    localTrack.node = 2;
    localTrack.translations.back().value = {0, 6, 0};
    mesh.animations.push_back({"mesh", 2, {std::make_shared<const smLib3d::NodeTrack>(localTrack)}, {}});
    auto bound = mesh;
    smLib3d::BindSkeleton(bound, skeleton, {"Bip01", "Bip01 Hand"});
    bound.skeletonPath = "motion.smb";
    const auto encoded = smLib3d::Encode(bound);
    const auto u64 = [&](std::size_t offset) {
        std::uint64_t value = 0;
        for (unsigned byte = 0; byte < 8; ++byte) value |= std::uint64_t(encoded.at(offset + byte)) << (8 * byte);
        return value;
    };
    Require(u64(u64(64 + 32 + 8)) == 1, "SMD node chunk contains SMB bones");
    Require(bound.animations[0].tracks[0] == skeleton->Data().animations[0].tracks[0] &&
        bound.localAnimations[0].tracks.size() == 1 && bound.sourceMotionRanges.size() == 2,
        "Binding lost shared channels, mesh-local animation or INX source ranges");
    Reject([&] { smLib3d::Decode(encoded); }, "Bound SMD decoded without its SMB resolver");

    // Changing the SMB's key count and values must not change any SMD byte.
    boneTrack.translations.clear();
    for (unsigned key = 0; key <= 1000; ++key)
        boneTrack.translations.push_back({key / 500.0, {key / 125.0, 0, 0}});
    rig.animations[0].tracks[0] = std::make_shared<const smLib3d::NodeTrack>(boneTrack);
    auto dense = mesh;
    smLib3d::BindSkeleton(dense, std::make_shared<const smLib3d::Model>(rig), {"Bip01", "Bip01 Hand"});
    dense.skeletonPath = bound.skeletonPath;
    Require(smLib3d::Encode(dense) == encoded, "SMD embeds animation data owned by its SMB");

    // Resolve against reordered bones: indices in the SMD are a named palette.
    std::swap(rig.nodes[0], rig.nodes[1]);
    rig.nodes[0].parent = 1;
    rig.nodes[1].parent = smLib3d::NoIndex;
    boneTrack.node = 0;
    rig.animations[0].tracks[0] = std::make_shared<const smLib3d::NodeTrack>(boneTrack);
    auto reordered = std::make_shared<const smLib3d::Model>(rig);
    auto decoded = smLib3d::Decode(encoded, {}, [&](const std::string &path) {
        Require(path == "motion.smb", "Serialized skeleton path changed");
        return reordered;
    });
    Require(decoded.meshes[0].influences[0].joint == 0 && decoded.nodes[2].parent == 0 &&
        decoded.animations[0].tracks[0] == reordered->Data().animations[0].tracks[0],
        "Bone order changed the skin binding or copied shared tracks");
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(std::move(decoded)));
    pose.Evaluate(0, 1, false);
    std::vector<smLib3d::Vec3> positions;
    pose.Skin(0, positions);
    Require(std::abs(positions[0].x - 4) < 1e-9 && pose.World()[2](1, 3) == 3,
        "External bone or mesh-local animation changed after serialization");
    rig.nodes[0].name = "another joint";
    auto incompatible = std::make_shared<const smLib3d::Model>(rig);
    Reject([&] { smLib3d::Decode(encoded, {}, [&](const std::string &) { return incompatible; }); },
        "Missing SMB joint silently changed a model binding");
    rig.nodes[0].name = "bip01";
    auto ambiguous = std::make_shared<const smLib3d::Model>(rig);
    Reject([&] { smLib3d::Asset invalid; smLib3d::BindSkeleton(invalid, ambiguous, {"Bip01"}); },
        "Ambiguous SMB node identity was accepted");

    smLib3d::Save(directory / "motion.smb", skeleton->Data());
    smLib3d::Save(directory / "bound.smd", bound);
    smLib3d::LoadOptions options;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    auto loaded = smLib3d::Load(directory / "bound.smd", options);
    Require(loaded.asset.skeleton && loaded.asset.sourceMotionRanges[1].x == 1,
        "Native load did not resolve a relative SMB dependency");
    std::filesystem::remove(directory / "motion.smb");
    Reject([&] { smLib3d::Load(directory / "bound.smd", options); }, "Missing SMB was accepted");

    std::ofstream(directory / "motion.ase") << R"(
*3DSMAX_ASCIIEXPORT 200
*SCENE { *SCENE_LASTFRAME 30 }
*GEOMOBJECT {
 *NODE_NAME "Bip01"
 *TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 0 0 0 *CONTROL_POS_SAMPLE 4800 2 0 0 } }
}
)";
    std::ofstream(directory / "body.ase") << R"(
*3DSMAX_ASCIIEXPORT 200
*SCENE { *SCENE_LASTFRAME 30 }
*GEOMOBJECT {
 *NODE_NAME "body"
 *MESH {
  *MESH_NUMVERTEX 3 *MESH_NUMFACES 1
  *MESH_VERTEX_LIST { *MESH_VERTEX 0 0 0 0 *MESH_VERTEX 1 1 0 0 *MESH_VERTEX 2 0 1 0 }
  *MESH_FACE_LIST { *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_MTLID 0 }
 }
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 0 "Bip01"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 1 "Bip01"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 2 "Bip01"
}
)";
    options.skeleton = directory / "motion.ase";
    options.migration = smLib3d::MigrationPolicy::Upgrade;
    options.migrateTextures = false;
    auto imported = smLib3d::Load(directory / "body.ase", options);
    Require(imported.asset.skeleton && imported.asset.skeletonPath == "motion.smb" &&
        std::filesystem::is_regular_file(directory / "motion.smb"), "ASE conversion did not publish a separate SMB");
    auto cached = smLib3d::Load(directory / "body.ase", options);
    Require(!cached.converted && cached.asset.skeleton, "Authoring load did not reuse its bound SMD cache");
    options.skeleton.clear();
    auto native = smLib3d::Load(directory / "body.smd", options);
    smLib3d::Pose asePose(std::make_shared<const smLib3d::Model>(std::move(native.asset)));
    asePose.Evaluate(0, 0.5, false);
    asePose.Skin(0, positions);
    Require(std::abs(positions[0].x - 1) < 1e-9, "Separate ASE mesh/SMB lost skeletal deformation");

    smLib3d::Save(directory / "alternate.smb", imported.asset.skeleton->Data());
    options.skeleton = directory / "alternate.smb";
    auto alternate = smLib3d::Load(directory / "body.smd", options);
    Require(alternate.asset.skeletonPath == "alternate.smb", "Explicit SMB override retained the wrong publication path");
    smLib3d::Save(directory / "alternate-body.smd", alternate.asset);
    options.skeleton.clear();
    Require(smLib3d::Load(directory / "alternate-body.smd", options).asset.skeletonPath == "alternate.smb",
        "Saving an explicit SMB override lost its dependency");

    // A source edit may remove a bone from both files. Reading cache identity
    // must not require that old palette to resolve against the replacement rig.
    for (bool forced : {false, true})
    {
        for (const auto *name : {"body.ase", "motion.ase"})
        {
            std::ifstream input(directory / name, std::ios::binary);
            std::string source{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
            input.close();
            for (auto offset = source.find("Bip0"); offset != std::string::npos; offset = source.find("Bip0", offset + 5))
                source[offset + 4] = forced ? '3' : '2';
            std::ofstream(directory / name, std::ios::binary | std::ios::trunc) << source;
        }
        options.skeleton = directory / "motion.ase";
        options.forceReimport = forced;
        const auto rebuilt = smLib3d::Load(directory / "body.ase", options);
        Require(rebuilt.converted && rebuilt.asset.skeleton->FindNode(forced ? "Bip03" : "Bip02") != smLib3d::NoIndex,
            "Changed external rig could not rebuild its obsolete SMD cache");
    }
}

void TangentDeformation()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.nodes[0].joint = true;
    asset.meshes.resize(1);
    auto &mesh = asset.meshes[0];
    mesh.node = 0;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.normals.resize(3, {0, 0, 1});
    mesh.tangents.resize(3, {1, 0, 0, 1});
    mesh.indices = {0, 1, 2};
    mesh.primitives = {{0, 3, smLib3d::NoIndex}};
    for (bool weighted : {false, true})
    {
        if (weighted) { mesh.skin.resize(3, {0, 1}); mesh.influences = {{0, 1}}; }
        smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(asset));
        smLib3d::Matrix root;
        root(0, 0) = -2; root(1, 1) = 3; root(2, 2) = 4;
        root(0, 3) = 20;
        pose.SetRootTransform(root);
        std::vector<smLib3d::Vec3> positions, normals;
        std::vector<smLib3d::Vec4> tangents;
        pose.Skin(0, positions, &normals, &tangents);
        Require(positions[1].x == 18 && positions[2].y == 3, "Instance transform changed units");
        Require(normals[0].z == 1 && tangents[0].x == -1 && tangents[0].w == -1,
            "Mirrored nonuniform deformation lost the tangent frame orientation");
        std::vector<smLib3d::Vec4> tangentOnly;
        pose.Skin(0, positions, nullptr, &tangentOnly);
        Require(tangentOnly[0].x == -1 && tangentOnly[0].w == -1, "Tangent output requires an unrelated normal output buffer");
    }
}

void NodeConstraints()
{
    smLib3d::Asset asset;
    asset.nodes.resize(3);
    asset.nodes[0].local(0, 3) = 10;
    asset.nodes[1].parent = 0;
    asset.nodes[1].local(1, 3) = 2;
    asset.nodes[2].parent = 1;
    asset.nodes[2].local(2, 3) = 3;
    auto model = std::make_shared<const smLib3d::Model>(asset);
    smLib3d::Pose pose(model), independent(model);
    smLib3d::Matrix root;
    root(0, 3) = 100;
    root(0, 0) = root(1, 1) = root(2, 2) = 2;
    pose.SetRootTransform(root);
    smLib3d::Matrix target;
    target(0, 3) = 7; target(1, 3) = 11;
    pose.SetNodeWorldTransform(1, target);
    Require(pose.World()[1].values == target.values && pose.World()[2](0, 3) == 7 &&
        pose.World()[2](1, 3) == 11 && pose.World()[2](2, 3) == 3,
        "World constraint did not preserve descendant local transforms");
    Require(pose.World()[0](0, 3) == 120 && independent.World()[1](0, 3) == 10,
        "World constraint modified the ancestor or another instance");
    const auto previous = pose.World();
    target(3, 0) = 1;
    Reject([&] { pose.SetNodeWorldTransform(1, target); }, "Projective constraint accepted");
    Reject([&] { pose.SetNodeWorldTransform(smLib3d::NoIndex, {}); }, "Invalid constraint node accepted");
    Require(pose.World()[1].values == previous[1].values, "Rejected constraint changed pose");
    root(0, 0) = 0;
    pose.SetRootTransform(root);
    Reject([&] { pose.SetNodeWorldTransform(1, {}); }, "Constraint below singular parent accepted");
    pose.SetRootTransform({});
    pose.Evaluate(smLib3d::NoIndex, 0, false);
    Require(pose.World()[1](0, 3) == 10 && pose.World()[2](2, 3) == 3,
        "Animation evaluation did not restore the authored local hierarchy");
}

void RootedAnimationEvaluation()
{
    smLib3d::Asset asset;
    asset.nodes.resize(4);
    asset.nodes[1].parent = 3; // Evaluation order is not storage order.
    asset.nodes[2].parent = 1;
    for (std::size_t i = 0; i < asset.nodes.size(); ++i)
    {
        asset.nodes[i].local(1, 3) = double(i);
        asset.nodes[i].inverseBind(0, 3) = -double(i);
    }
    smLib3d::AnimationClip clip;
    clip.duration = 2;
    smLib3d::NodeTrack track;
    track.node = 1;
    track.end = 2;
    track.affineRotation = true;
    track.quantizedScale = true;
    track.scaleBeforeRotation = true;
    smLib3d::Matrix shear;
    shear(0, 1) = .75;
    track.matrixRotations.emplace_back(0, 2, smLib3d::Matrix{}, shear, smLib3d::Interpolation::SineSquared);
    track.translations = {{0, {}}, {2, {20, -3, 5}}};
    track.scales = {{0, {1, 1, 1}}, {2, {2, .5, 3}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    track.node = 2;
    track.affineRotation = false;
    track.matrixRotations.clear();
    track.rotations = {{0, {}}, {2, {0, 0, 1, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    asset.animations.push_back(clip);
    const auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    smLib3d::Pose separate(model), combined(model), overlay(model);
    overlay.Evaluate(0, .75, false);
    const auto compare = [&] {
        const auto matricesEqual = [](const auto &left, const auto &right) {
            if (left.size() != right.size()) return false;
            for (std::size_t i = 0; i < left.size(); ++i)
                if (std::memcmp(left[i].values.data(), right[i].values.data(), sizeof(left[i].values)) != 0) return false;
            return true;
        };
        Require(std::memcmp(separate.RootTransform().values.data(), combined.RootTransform().values.data(),
            sizeof(smLib3d::Matrix::values)) == 0 && matricesEqual(separate.World(), combined.World()) &&
            matricesEqual(separate.SkinMatrices(), combined.SkinMatrices()) &&
            matricesEqual(separate.InverseSkinMatrices(), combined.InverseSkinMatrices()),
            "Combined root/animation evaluation changed matrix bits");
    };
    for (double scale : {1., -2., 0.})
        for (const auto selectedClip : {smLib3d::NoIndex, smLib3d::Index{0}})
            for (bool loop : {false, true})
                for (double time : {-1., 0., .5, 1., 2., 5.})
                    for (const auto end : {std::optional<double>{}, std::optional<double>{1.5}, std::optional<double>{2.}})
                    {
                        smLib3d::Matrix root;
                        root(0, 0) = scale; root(1, 1) = 3; root(2, 2) = .5;
                        root(0, 3) = -17504.25; root(1, 3) = 205; root(2, 3) = -0.;
                        separate.SetRootTransform(root);
                        separate.Evaluate(selectedClip, time, loop, end);
                        combined.Evaluate(selectedClip, time, root, loop, end);
                        compare();
                        separate.ApplyOverlay(overlay, {smLib3d::NoIndex, 1, 2, smLib3d::NoIndex}, .5);
                        combined.ApplyOverlay(overlay, {smLib3d::NoIndex, 1, 2, smLib3d::NoIndex}, .5);
                        compare();
                    }
    const auto root = separate.World()[1];
    separate.SetRootTransform(root);
    separate.Evaluate(0, .5, false);
    combined.Evaluate(0, .5, combined.World()[1], false);
    compare();
    smLib3d::Matrix invalid;
    invalid(3, 0) = 1;
    Reject([&] { combined.Evaluate(0, .5, invalid, false); }, "Projective evaluation root accepted");
    invalid(3, 0) = 0;
    invalid(0, 0) = std::numeric_limits<double>::infinity();
    Reject([&] { combined.Evaluate(0, .5, invalid, false); }, "Non-finite evaluation root accepted");
    Reject([&] { combined.Evaluate(0, std::numeric_limits<double>::infinity(), root); }, "Non-finite sample time accepted");
    Reject([&] { combined.Evaluate(0, .5, root, false, -1); }, "Invalid rooted rotation boundary accepted");
    compare();
    // Recompute from local state too: rejected root/time arguments cannot change it.
    separate.SetRootTransform({});
    combined.SetRootTransform({});
    compare();
}

void Screenshots(const std::filesystem::path &directory)
{
    constexpr int width = 17;
    constexpr int height = 32;
    constexpr int stride = (width * 3 + 3) & ~3;
    std::vector<std::uint8_t> bgr(stride * height, 0xCD);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            auto *pixel = bgr.data() + y * stride + x * 3;
            pixel[0] = y < height / 2 ? 255 : 0;
            pixel[1] = 0;
            pixel[2] = y < height / 2 ? 0 : 255;
        }
    }
    const auto original = bgr;
    const auto path = directory / "capture.jpg";
    Require(Priston::Render::Capture::Save(path.string(), width, height, bgr, true), "JPEG capture failed");
    Require(bgr == original, "Capture changed source pixels");
    std::ifstream input(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    const auto image = smLib3d::DecodeImage(bytes);
    Require(image.width == width && image.height == height, "JPEG dimensions changed");
    const auto top = (4 * width + 8) * 4;
    const auto bottom = (27 * width + 8) * 4;
    Require(image.rgba[top + 2] > 230 && image.rgba[top] < 20 &&
        image.rgba[bottom] > 230 && image.rgba[bottom + 2] < 20, "JPEG channel order or orientation changed");
    Require(!Priston::Render::Capture::Save(path.string(), width, height, {}, true), "Short capture accepted");
    Require(!Priston::Render::Capture::Save((directory / "missing" / "capture.jpg").string(),
        width, height, bgr, true), "Failed capture write reported success");
    Reject([&] { smLib3d::EncodeJpeg(image, 101); }, "Invalid JPEG quality accepted");
}

void ContentPaths(const std::filesystem::path &directory)
{
    const auto content = directory / "MixedCase";
    Require(std::filesystem::create_directory(content), "Cannot create content directory");
    smLib3d::Image image;
    image.width = image.height = 1;
    image.rgba = {12, 34, 56, 255};
    const auto png = smLib3d::EncodePng(image);
    {
        std::ofstream file(content / "Color.PNG", std::ios::binary);
        file.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    }
    smLib3d::Asset asset;
    asset.name = "case-resolution";
    asset.textures.push_back({"mixedcase/color.png", {}, smLib3d::ColorSpace::Srgb, {}});
    smLib3d::Save(content / "Model.SMD", asset);
    smLib3d::LoadOptions options;
    options.contentRoot = directory;
    options.keepSourceBackup = false;
    const auto loaded = smLib3d::Load(directory / "mixedcase" / "model.smd", options);
    Require(loaded.asset.texturesMigrated && loaded.asset.textures.size() == 1,
        "Case-insensitive model or texture resolution failed");
    Require(std::filesystem::is_regular_file(loaded.output.parent_path() / loaded.asset.textures[0].path),
        "Migrated texture path does not resolve from its model");
    Require(loaded.asset.textures[0].sourcePath == "mixedcase/color.png" &&
        smLib3d::Load(content / "Model.SMD", options).asset.textures[0].sourcePath == "mixedcase/color.png",
        "PNG publication or reload lost the authored texture identity");

    // A file created after a lookup missed it resolves: the directory's folded-name index follows the directory.
    Reject([&] { smLib3d::Load(directory / "mixedcase" / "late.smd", options); }, "A missing model loaded");
    smLib3d::Save(content / "LATE.SMD", asset);
    Require(smLib3d::Load(directory / "mixedcase" / "late.smd", options).asset.name == "case-resolution",
        "A model created after a missed lookup does not resolve");

    // Coverage is authored semantics, so publishing RGBA as PNG must not erase
    // the TGA layer classification used by the Priston material passes.
    std::vector<unsigned char> tga(18, 0);
    tga[2] = 2; tga[12] = tga[14] = 1; tga[16] = 32; tga[17] = 0x28;
    tga.insert(tga.end(), {56, 34, 12, 128});
    {
        std::ofstream file(content / "Cutout.TGA", std::ios::binary);
        file.write(reinterpret_cast<const char *>(tga.data()), tga.size());
    }
    auto cutout = smLib3d::ImportAse(R"(
*3DSMAX_ASCIIEXPORT 200
*MATERIAL_LIST { *MATERIAL 0 {
    *MAP_DIFFUSE { *BITMAP "mixedcase/color.png" }
    *MAP_DIFFUSE { *BITMAP "mixedcase/cutout.tga" }
} }
)", smLib3d::AssetKind::Model);
    Require(cutout.textures.size() == 2 && !cutout.textures[0].alphaCoverage && cutout.textures[1].alphaCoverage,
        "Source bitmap and TGA coverage were conflated");
    smLib3d::Save(content / "Coverage.SMD", cutout);
    const auto migrated = smLib3d::Load(content / "Coverage.SMD", options);
    Require(migrated.asset.textures[1].alphaCoverage && migrated.asset.textures[1].opacityPath.empty(),
        "PNG publication lost the opacity layer classification");
    Require(smLib3d::Load(content / "Coverage.SMD", options).asset.textures[1].alphaCoverage,
        "Reloaded native texture lost coverage metadata");

    // The opening stage has a 128x128 TGA with its own coverage and an unused
    // 256x256 opacity map. Preserve the base alpha through migration/reload.
    smLib3d::Image mask{2, 2, std::vector<std::uint8_t>(16, 255), false};
    const auto maskBytes = smLib3d::EncodePng(mask);
    {
        std::ofstream file(content / "Mask.PNG", std::ios::binary);
        file.write(reinterpret_cast<const char *>(maskBytes.data()), maskBytes.size());
    }
    cutout.textures[1].opacityPath = "Mask.PNG";
    smLib3d::Save(content / "OpeningCoverage.SMD", cutout);
    const auto opening = smLib3d::Load(content / "OpeningCoverage.SMD", options);
    const auto &texture = opening.asset.textures[1];
    Require(opening.asset.texturesMigrated && texture.opacityPath.empty() && texture.alphaCoverage,
        "Unused opacity dimensions prevented opening texture migration");
    Require(texture.sourcePath == "mixedcase/cutout.tga" && texture.sourceOpacityPath == "Mask.PNG",
        "Texture migration discarded the authored color/opacity references");
    std::ifstream published(content / texture.path, std::ios::binary);
    const auto pixels = smLib3d::DecodeImage({std::istreambuf_iterator<char>(published), {}});
    Require(pixels.width == 1 && pixels.height == 1 && pixels.rgba == std::vector<std::uint8_t>({12, 34, 56, 128}),
        "Texture migration changed authored coverage or base dimensions");
    Require(smLib3d::Load(content / "OpeningCoverage.SMD", options).asset.textures[1].path == texture.path,
        "Reload republished the migrated opening texture");

    tga.back() = 255;
    {
        std::ofstream file(content / "OpaqueAlpha.TGA", std::ios::binary);
        file.write(reinterpret_cast<const char *>(tga.data()), tga.size());
    }
    cutout.textures[1].path = "OpaqueAlpha.TGA";
    cutout.textures[1].opacityPath = "AbsentMask.png";
    smLib3d::Save(content / "OpaqueAlpha.SMD", cutout);
    const auto opaqueAlpha = smLib3d::Load(content / "OpaqueAlpha.SMD", options);
    Require(opaqueAlpha.asset.texturesMigrated && opaqueAlpha.asset.textures[1].opacityPath.empty(),
        "An opaque authored alpha channel incorrectly required the external mask");
    std::ifstream opaquePublished(content / opaqueAlpha.asset.textures[1].path, std::ios::binary);
    Require(smLib3d::DecodeImage({std::istreambuf_iterator<char>(opaquePublished), {}}).rgba ==
        std::vector<std::uint8_t>({12, 34, 56, 255}), "Migration replaced an authored opaque alpha channel");

    // A missing image remains retryable, but a retry with no changes must not
    // republish the model or regenerate an already migrated PNG.
    asset.textures.push_back({"Later.PNG", {}, smLib3d::ColorSpace::Srgb, {}});
    smLib3d::Save(content / "Retry.SMD", asset);
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    const auto pending = smLib3d::Load(content / "Retry.SMD", options);
    Require(!pending.asset.texturesMigrated && pending.converted, "Missing image did not remain pending");
    const auto modelTime = std::filesystem::last_write_time(content / "Retry.SMD");
    const auto imageTime = std::filesystem::last_write_time(content / pending.asset.textures[0].path);
    const auto retry = smLib3d::Load(content / "Retry.SMD", options);
    Require(!retry.converted && !retry.asset.texturesMigrated &&
        std::filesystem::last_write_time(content / "Retry.SMD") == modelTime &&
        std::filesystem::last_write_time(content / pending.asset.textures[0].path) == imageTime,
        "Unchanged texture retry republished model or PNG");
    std::filesystem::copy_file(content / "Color.PNG", content / "Later.PNG");
    const auto completed = smLib3d::Load(content / "Retry.SMD", options);
    Require(completed.converted && completed.asset.texturesMigrated,
        "A texture installed after the first load was never migrated");

    // A mask that actually supplies coverage must still match, and rejection
    // must leave the base image untouched.
    const auto original = image.rgba;
    Reject([&] { smLib3d::MergeOpacity(image, mask); }, "Mismatched required opacity was accepted");
    Require(image.rgba == original, "Rejected opacity changed the base pixels");
    mask = {1, 1, {30, 60, 90, 255}, false};
    smLib3d::MergeOpacity(image, mask);
    Require(image.rgba == std::vector<std::uint8_t>({12, 34, 56, 60}) && image.hasAlpha,
        "Required opacity no longer uses integer mean RGB");
}

void MaterialTextureSelection()
{
    smLib3d::Asset asset;
    asset.textures.resize(3);
    asset.textures[0].path = "smTextures/shared.png";
    asset.textures[0].sourcePath = "weapons/bang2.bmp";
    // Identical published content does not imply the same authored material.
    asset.textures[1].path = asset.textures[0].path;
    asset.textures[1].sourcePath = "weapons/other.bmp";
    asset.textures[2].path = "weapons/unconverted.tga";
    asset.materials.resize(4);
    asset.materials[0].enabled = false;
    asset.materials[0].textures.resize(1);
    asset.materials[0].textures[0].texture = 0;
    asset.materials[1].textures.resize(1);
    asset.materials[1].textures[0].texture = 1;
    asset.materials[2].animationTextures = {0};
    asset.materials[3].textures.resize(2);
    asset.materials[3].textures[0].texture = 0;
    asset.materials[3].textures[1].texture = 2;
    const smLib3d::Model model(smLib3d::Decode(smLib3d::Encode(asset)));
    Require(model.FindMaterialByTexture("WEAPONS\\BANG2.BMP") == 2,
        "Material selection lost authored identity, first enabled match or animation frames");
    Require(model.FindMaterialByTexture("weapons/other.bmp") == 1 &&
        model.FindMaterialByTexture("weapons/unconverted.tga") == 3,
        "Unconverted or independently authored texture identity changed");
    Require(model.FindMaterialByTexture("bang2.bmp") == smLib3d::NoIndex &&
        model.FindMaterialByTexture("smTextures/shared.png") == smLib3d::NoIndex &&
        model.FindMaterialByTexture("") == smLib3d::NoIndex,
        "Material search matched a basename, published alias or empty name");
}

void CombinedAseSource(const std::filesystem::path &directory)
{
    const auto file = directory / "combined.ASE";
    std::ofstream(file) << R"(
*3DSMAX_ASCIIEXPORT 200
*SCENE { *SCENE_LASTFRAME 30 *SCENE_FRAMESPEED 30 *SCENE_TICKSPERFRAME 160 }
*HELPEROBJECT {
 *NODE_NAME "Bip01"
 *TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 0 0 0 *CONTROL_POS_SAMPLE 4800 2 0 0 } }
}
*GEOMOBJECT {
 *NODE_NAME "mesh"
 *MESH {
  *MESH_NUMVERTEX 3 *MESH_NUMFACES 1
  *MESH_VERTEX_LIST { *MESH_VERTEX 0 0 0 0 *MESH_VERTEX 1 1 0 0 *MESH_VERTEX 2 0 1 0 }
  *MESH_FACE_LIST { *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_MTLID 0 }
 }
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 0 "Bip01"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 1 "Bip01"
 *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE 2 "Bip01"
}
)";
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Model;
    options.skeleton = directory / "COMBINED.ase";
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    const auto loaded = smLib3d::Load(file, options);
    Require(loaded.asset.nodes.size() == 2 && loaded.asset.meshes.size() == 1 &&
        loaded.asset.meshes[0].skin.size() == 3 && loaded.asset.animations.size() == 1,
        "Combined ASE duplicated or lost its skeleton, mesh or animation");
    const auto persisted = smLib3d::Decode(smLib3d::Encode(loaded.asset));
    const auto &lighting = persisted.meshes[0];
    Require(lighting.vertexLighting == smLib3d::VertexLighting::PristonEndpoint &&
        lighting.lightingVectors.size() == 3 && lighting.lightingVectors[0].y == 32767.0 / 256 &&
        std::abs(smLib3d::Dot(lighting.normals[0], lighting.normals[0]) - 1) < 1e-9,
        "ASE import/publication conflated source lighting with unit shading normals");
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(loaded.asset));
    pose.Evaluate(0, 0.5, false);
    std::vector<smLib3d::Vec3> positions;
    pose.Skin(0, positions);
    Require(positions.size() == 3 && std::abs(positions[0].x - 1) < 1e-9,
        "Combined ASE no longer deforms through its authored joint");
    std::ifstream sourceFile(file, std::ios::binary);
    const std::string sourceText{std::istreambuf_iterator<char>(sourceFile), std::istreambuf_iterator<char>()};
    sourceFile.close();
    const std::string assignment = "1 \"Bip01\"";
    const auto closingQuote = sourceText.find(assignment) + assignment.size() - 1;
    for (const std::string lineEnd : {"\n", "\r\n"})
    {
        auto lineTerminated = sourceText;
        lineTerminated.replace(closingQuote, 1, lineEnd);
        const auto parsed = smLib3d::ImportAse(lineTerminated, smLib3d::AssetKind::Model);
        smLib3d::Pose linePose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(parsed))));
        linePose.Evaluate(0, 0.5, false);
        std::vector<smLib3d::Vec3> deformed;
        linePose.Skin(0, deformed);
        Require(deformed.size() == positions.size() && deformed[1].x == positions[1].x &&
            deformed[2].x == positions[2].x && parsed.meshes[0].influences.size() == 3,
            "Line-terminated ASE string consumed a following skin assignment");
    }
    Require(!std::filesystem::exists(directory / "combined.smd") &&
        !std::filesystem::exists(directory / "combined.smb"), "Read-only ASE import published files");
    options.role = smLib3d::ImportRole::Skeleton;
    Reject([&] { smLib3d::Load(file, options); }, "Skeleton self-dependency was accepted");
    options.role = smLib3d::ImportRole::Model;
    options.migration = smLib3d::MigrationPolicy::Upgrade;
    const auto upgraded = smLib3d::Load(file, options);
    Require(std::filesystem::exists(upgraded.output) && std::filesystem::exists(file),
        "Combined ASE publication lost the model or source");
    Require(smLib3d::Load(upgraded.output).asset.nodes.size() == 2,
        "Reloading combined ASE required or duplicated an external skeleton");
    auto stale = upgraded.asset;
    stale.dependencyDigest = 0; // The previous self-contained ASE recipe.
    for (auto &entry : stale.animations[0].tracks)
    {
        auto track = std::make_shared<smLib3d::NodeTrack>(*entry);
        track->endExclusive = false;
        entry = std::move(track);
    }
    smLib3d::Save(upgraded.output, stale);
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    const auto refreshed = smLib3d::Load(file, options);
    Require(refreshed.converted && refreshed.asset.dependencyDigest != 0,
        "Explicit ASE load reused a cache with obsolete animation semantics");
    smLib3d::Pose endPose(std::make_shared<const smLib3d::Model>(refreshed.asset));
    endPose.Evaluate(0, 1, false);
    endPose.Skin(0, positions);
    Require(positions[0].x == 0, "ASE final tick retained the last key instead of the source rest transform");
    stale = upgraded.asset;
    stale.name = "unchanged-source-cache";
    smLib3d::Save(upgraded.output, stale);
    Require(smLib3d::Load(file, options).asset.name == stale.name, "Ordinary source load did not reuse a matching cache");
    stale.texturesMigrated = true;
    smLib3d::Save(upgraded.output, stale);
    options.migration = smLib3d::MigrationPolicy::Upgrade;
    const auto geometryOnly = smLib3d::Load(file, options); // migrateTextures remains false.
    Require(!geometryOnly.converted && geometryOnly.asset.name == stale.name && geometryOnly.asset.texturesMigrated,
        "Disabling image migration invalidated a matching authoring cache");
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.forceReimport = true;
    const auto forced = smLib3d::Load(upgraded.output, options);
    Require(forced.converted && forced.asset.name == upgraded.asset.name && forced.output.empty(),
        "Explicit reimport reused generated data or ignored read-only publication policy");
    std::filesystem::remove(file);
    Reject([&] { smLib3d::Load(upgraded.output, options); }, "Explicit reimport silently accepted an absent authoring source");
}

void AseUvFaceCounts()
{
    const std::string geometry = R"(
*3DSMAX_ASCIIEXPORT 200
*GEOMOBJECT {
 *NODE_NAME "edited-mesh"
 *MESH {
  *MESH_NUMVERTEX 3 *MESH_NUMFACES 2
  *MESH_VERTEX_LIST { *MESH_VERTEX 0 0 0 0 *MESH_VERTEX 1 1 0 0 *MESH_VERTEX 2 0 1 0 }
  *MESH_FACE_LIST {
   *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_MTLID 0
   *MESH_FACE 1: A: 0 B: 2 C: 1 AB: 1 BC: 1 CA: 1 *MESH_MTLID 0
  }
  *MESH_NUMTVERTEX 3
  *MESH_TVERTLIST { *MESH_TVERT 0 .25 .5 0 *MESH_TVERT 1 .75 .5 0 *MESH_TVERT 2 .25 .75 0 }
)";
    const auto source = [&](int count, const std::string &faces) {
        return geometry + "*MESH_NUMTVFACES " + std::to_string(count) +
            "\n*MESH_TFACELIST { " + faces + " }\n}\n}\n";
    };
    const std::string first = "*MESH_TFACE 0 0 1 2\n";
    const std::string second = "*MESH_TFACE 1 2 1 0\n";
    for (int count : {1, 2, 3})
    {
        auto asset = smLib3d::ImportAse(source(count, first + (count > 1 ? second : "") +
            (count > 2 ? "*MESH_TFACE 2 1 2 0\n" : "")), smLib3d::AssetKind::Model);
        const auto persisted = smLib3d::Decode(smLib3d::Encode(asset));
        const auto &mesh = persisted.meshes.at(0);
        // Corners that share every attribute share a vertex; read them by index.
        Require(mesh.indices.size() == 6 && mesh.positions.size() <= 6,
            "UV face count changed geometric topology");
        std::vector<smLib3d::Vec2> uv;
        for (const auto index : mesh.indices) uv.push_back(mesh.uvSets.at(0).at(index));
        Require(uv[0].x == .25 && uv[1].x == .75 && uv[2].y == .25,
            "Declared UV faces changed corner assignment or V orientation");
        Require(uv[3].x == .25 && uv[3].y == (count == 1 ? .5 : .25) &&
            uv[4].x == (count == 1 ? .25 : .75) && uv[5].y == .5,
            "Short UV stream did not retain the source TVERT-zero default");
    }
    Reject([&] { smLib3d::ImportAse(source(2, first), smLib3d::AssetKind::Model); },
        "Truncated declared UV stream accepted");
    Reject([&] { smLib3d::ImportAse(source(1, first + first), smLib3d::AssetKind::Model); },
        "Duplicate UV face accepted");
    Reject([&] { smLib3d::ImportAse(source(3, first + second + "*MESH_TFACE 2 3 0 1"), smLib3d::AssetKind::Model); },
        "Invalid UV vertex in an excess UV face accepted");
    Reject([&] { smLib3d::ImportAse(source(1, second), smLib3d::AssetKind::Model); },
        "UV face outside its declared stream accepted");
}

void MotionBoundaries()
{
    // A Priston source rotation keeps its start matrix and quaternion in single
    // precision and ends on their float product; any other segment keeps both
    // complete matrices (signed zero included) bit for bit.
    smLib3d::Matrix sourceStart;
    sourceStart(0, 1) = 0.5;
    sourceStart(2, 0) = -0.25;
    const auto half = smLib3d::MatrixSegment::SourceRotation(0, 2, sourceStart, {0, 0, 1, 0}, smLib3d::Interpolation::SineSquared);
    Require(half.ExtraStorageBytes() == 0 && half.SourceDelta() && half.SourceDelta()->z == 1,
        "A single-precision source rotation was not kept compact");
    smLib3d::Matrix flip;
    flip(0, 0) = -1;
    flip(2, 2) = -1;
    const auto flipped = smLib3d::Multiply(flip, sourceStart);
    Require(std::memcmp(half.From().values.data(), sourceStart.values.data(), sizeof(sourceStart.values)) == 0 &&
        std::memcmp(half.To().values.data(), flipped.values.data(), sizeof(flipped.values)) == 0,
        "A source rotation does not end on its quaternion times its start");
    smLib3d::Matrix preciseStart;
    preciseStart(0, 1) = 0.1;
    Require(smLib3d::MatrixSegment::SourceRotation(0, 2, preciseStart, {0, 0, 1, 0}, smLib3d::Interpolation::SineSquared)
        .ExtraStorageBytes() == smLib3d::MatrixSegment::CompleteStorageBytes, "A double-precision start lost precision");
    const smLib3d::Matrix identity;
    smLib3d::Matrix unusual = identity;
    unusual(0, 3) = 7;
    unusual(3, 1) = 0.125;
    unusual(3, 3) = 2;
    unusual(3, 0) = -0.0;
    smLib3d::Matrix unusualEnd;
    unusualEnd(2, 3) = -5;
    unusualEnd(1, 0) = 0.375;
    smLib3d::Matrix signedZero;
    signedZero(0, 3) = -0.0;
    const smLib3d::MatrixSegment compact{0, 2, identity, identity, smLib3d::Interpolation::Linear};
    const smLib3d::MatrixSegment full{0, 2, unusual, unusualEnd, smLib3d::Interpolation::SineSquared};
    Require(compact.ExtraStorageBytes() == smLib3d::MatrixSegment::CompleteStorageBytes &&
        full.ExtraStorageBytes() == smLib3d::MatrixSegment::CompleteStorageBytes,
        "A segment that is not a source rotation lost its complete matrices");
    const auto expanded = full.From();
    const auto expandedEnd = full.To();
    Require(std::memcmp(expanded.values.data(), unusual.values.data(), sizeof(unusual.values)) == 0 &&
        std::memcmp(expandedEnd.values.data(), unusualEnd.values.data(), sizeof(unusualEnd.values)) == 0,
        "Compact rotation storage changed an authored coefficient");
    const auto signedEndpoint = smLib3d::MatrixSegment{0, 2, identity, signedZero,
        smLib3d::Interpolation::Linear}.To();
    Require(std::signbit(signedEndpoint(0, 3)), "Signed zero alone must retain exceptional matrix storage");
    smLib3d::Asset source;
    source.nodes.resize(1);
    source.nodes[0].name = "joint";
    source.nodes[0].joint = true;
    smLib3d::AnimationClip clip;
    clip.duration = 2;
    smLib3d::NodeTrack track;
    track.node = 0;
    track.end = 2;
    track.affineRotation = true;
    smLib3d::Matrix rotationEnd;
    rotationEnd(0, 1) = 1;
    track.matrixRotations.emplace_back(0, 2, smLib3d::Matrix{}, rotationEnd, smLib3d::Interpolation::SineSquared);
    track.translations = {{0, {}}, {2, {20, 0, 0}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    source.animations.push_back(clip);
    auto model = std::make_shared<const smLib3d::Model>(source);
    smLib3d::Pose pose(model);
    pose.Evaluate(0, 1, false);
    Require(std::abs(pose.World()[0](0, 1) - 0.5) < 1e-12, "Affine rotation sampling changed");
    pose.Evaluate(0, 1, false, 1.5);
    Require(pose.World()[0](0, 1) == 0 && pose.World()[0](0, 3) == 10,
        "Motion end must hold only rotation when its next key crosses the boundary");
    pose.Evaluate(0, 1, false, 2.0);
    Require(std::abs(pose.World()[0](0, 1) - 0.5) < 1e-12, "Key exactly at motion end was incorrectly held");
    Reject([&] { pose.Evaluate(0, 1, false, -1); }, "Invalid rotation boundary accepted");

    auto unusualAsset = source;
    auto unusualTrack = track;
    unusualTrack.matrixRotations = {full};
    unusualAsset.animations[0].tracks = {std::make_shared<const smLib3d::NodeTrack>(unusualTrack)};
    const auto encoded = smLib3d::Encode(unusualAsset);
    const auto decoded = smLib3d::Decode(encoded);
    const auto decodedFrom = decoded.animations[0].tracks[0]->matrixRotations[0].From();
    Require(smLib3d::Encode(decoded) == encoded &&
        std::memcmp(decodedFrom.values.data(), unusual.values.data(), sizeof(unusual.values)) == 0,
        "Matrix storage changed the explicit binary layout or signed-zero coefficients");

    auto second = source;
    second.animations.push_back(clip);
    auto merged = smLib3d::MergeSkeletons({source, second});
    Require(merged.sourceMotionRanges.size() == 2 && merged.sourceMotionRanges[0].x == 0 &&
        merged.sourceMotionRanges[0].y == 2 && merged.sourceMotionRanges[1].x == 2 &&
        merged.sourceMotionRanges[1].y == 6, "INX source-file motion ranges lost during merge");
    merged = smLib3d::Decode(smLib3d::Encode(merged));
    Require(merged.sourceMotionRanges[1].x == 2, "Motion range lost during persistence");
    smLib3d::Pose mergedPose(std::make_shared<const smLib3d::Model>(std::move(merged)));
    mergedPose.Evaluate(0, 3, false, 3.5);
    Require(mergedPose.World()[0](0, 1) == 0 && mergedPose.World()[0](0, 3) == 10,
        "Merged motion boundary did not use the absolute timeline");
}

void SkeletonComposition()
{
    const auto object = [](const std::string &name, const std::string &parent, int bind, int rest,
        const std::string &animation) {
        return "*GEOMOBJECT { *NODE_NAME \"" + name + "\" " +
            (parent.empty() ? "" : "*NODE_PARENT \"" + parent + "\" ") +
            "*NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 " +
            std::to_string(bind) + " 0 0 *TM_POS " + std::to_string(rest) +
            " 0 0 *TM_ROTAXIS 0 0 1 *TM_ROTANGLE 0 *TM_SCALE 1 1 1 } " + animation + " }\n";
    };
    const std::string scene = "*3DSMAX_ASCIIEXPORT 200\n*SCENE { *SCENE_LASTFRAME 30 }\n";
    const auto base = smLib3d::ImportAse(scene + object("Bip root", "", 10, 10, "") +
        object("Bip rotation", "Bip root", 20, 7, "") + object("Bip scale", "Bip root", 30, 11, "") +
        object("body mesh", "", 0, 0, ""), smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton);
    auto motion = smLib3d::ImportAse(scene + object("Bip root", "", 100, 100,
        "*TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 1 0 0 *CONTROL_POS_SAMPLE 4800 5 0 0 } }") +
        object("Bip rotation", "", 200, 200,
        "*TM_ANIMATION { *CONTROL_ROT_TRACK { *CONTROL_ROT_SAMPLE 0 0 0 1 0 *CONTROL_ROT_SAMPLE 4800 0 0 1 0 } }") +
        object("Bip scale", "Bip root", 300, 300,
        "*TM_ANIMATION { *CONTROL_SCALE_TRACK { *CONTROL_SCALE_SAMPLE 0 1 1 1 *CONTROL_SCALE_SAMPLE 4800 2 2 2 } }"),
        smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton);
    Require(base.nodes.size() == 3 && base.skeletonReferences.size() == 3,
        "Skeleton import included drawable geometry or lost composition references");
    auto incompatible = base;
    incompatible.nodes[0].inverseBind(0, 3) += 1;
    Reject([&] { smLib3d::MergeSkeletons({base, incompatible}); }, "Different inverse binds silently merged");
    incompatible = base;
    incompatible.nodes[0].local(1, 3) += 1;
    Reject([&] { smLib3d::MergeSkeletons({base, incompatible}); }, "Different local binds silently merged");
    Reject([&] { smLib3d::MergeSkeletons({base, motion}); }, "Changed hierarchy silently merged");
    auto absent = base;
    absent.skeletonReferences.clear();
    Reject([&] { smLib3d::MergeSkeletons({absent}, {}, smLib3d::SkeletonMergePolicy::FirstSourceReference); },
        "First-source composition guessed absent authoring references");
    motion = smLib3d::Decode(smLib3d::Encode(motion));
    auto merged = smLib3d::MergeSkeletons({smLib3d::Decode(smLib3d::Encode(base)), motion, motion}, {},
        smLib3d::SkeletonMergePolicy::FirstSourceReference);
    Require(merged.sourceMotionRanges.size() == 3 && merged.sourceMotionRanges[0].y == 0 &&
        merged.sourceMotionRanges[1].x == 0 && merged.sourceMotionRanges[1].y == 1 &&
        merged.sourceMotionRanges[2].x == 1 && merged.sourceMotionRanges[2].y == 2,
        "Static reference inserted scene duration or duplicate motion was omitted");
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(merged))));
    const auto root = pose.Source().FindNode("Bip root"), rotation = pose.Source().FindNode("Bip rotation"),
        scale = pose.Source().FindNode("Bip scale");
    Require(pose.Source().Data().nodes[rotation].parent == root, "First-source parent was replaced");
    pose.Evaluate(0, .5, false);
    Require(pose.World()[root](0, 3) == 3 && pose.World()[rotation](0, 3) == 10 &&
        pose.World()[scale](0, 3) == 23 && pose.World()[scale](0, 0) == 1,
        "Missing channel defaults or first scale-only range differ from source composition");
    pose.Evaluate(0, 1.5, false);
    Require(pose.World()[rotation](0, 3) == 10 && pose.World()[scale](0, 3) == 14 && pose.World()[scale](0, 0) == 1.5,
        "Later scale-only range lost its first-source defaults or scale stream offset");
    pose.Evaluate(0, 2, false);
    Require(pose.World()[root](0, 3) == 10 && pose.World()[rotation](0, 3) == 20 && pose.World()[scale](0, 3) == 30,
        "Final exclusive boundary did not restore the canonical static reference");

    const auto shortSource = scene + object("Bip root", "", 100, 100,
        "*TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 1 0 0 *CONTROL_POS_SAMPLE 4800 5 0 0 } }") +
        object("Bip rotation", "Bip root", 200, 200,
        "*TM_ANIMATION { *CONTROL_ROT_TRACK { *CONTROL_ROT_SAMPLE 0 0 0 1 1 *CONTROL_ROT_SAMPLE 4800 0 0 1 0 } }") +
        object("Bip clock", "", 0, 0,
        "*TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 0 0 0 *CONTROL_POS_SAMPLE 9600 0 0 0 } }");
    const auto followingSource = scene + object("Bip root", "", 100, 100,
        "*TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 9 0 0 *CONTROL_POS_SAMPLE 4800 13 0 0 } }") +
        object("Bip rotation", "Bip root", 200, 200,
        "*TM_ANIMATION { *CONTROL_ROT_TRACK { *CONTROL_ROT_SAMPLE 0 0 0 1 .5 *CONTROL_ROT_SAMPLE 4800 0 0 1 0 } }");
    const auto shortChannels = smLib3d::ImportAse(shortSource, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton);
    const auto following = smLib3d::ImportAse(followingSource, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Skeleton);
    auto tail = smLib3d::MergeSkeletons({base, shortChannels, following}, {}, smLib3d::SkeletonMergePolicy::FirstSourceReference);
    smLib3d::Pose tailPose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(tail))));
    tailPose.Evaluate(0, 1.5, false);
    Require(tailPose.World()[tailPose.Source().FindNode("Bip root")](0, 3) == 7 &&
        std::abs(tailPose.World()[tailPose.Source().FindNode("Bip rotation")](0, 0) - (std::cos(1.0) + std::cos(1.5)) * .5) < 1e-12,
        "Composed short channels lost interpolation into the following source's first key");
    auto speech = smLib3d::MergeSkeletons({
        smLib3d::ImportAse(shortSource, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Talk),
        smLib3d::ImportAse(followingSource, smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Talk)}, {},
        smLib3d::SkeletonMergePolicy::FirstSourceReference);
    smLib3d::Pose speechPose(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(speech))));
    speechPose.Evaluate(1, 1.5, false);
    Require(speechPose.World()[speechPose.Source().FindNode("Bip root")](0, 3) == 7 &&
        std::abs(speechPose.World()[speechPose.Source().FindNode("Bip rotation")](0, 0) - (std::cos(1.0) + std::cos(1.5)) * .5) < 1e-12,
        "Merged speech lost the completed cross-source channel brackets");
}


void StageSourceBaking(const std::filesystem::path &directory)
{
    const std::string source = R"ASE(*3DSMAX_ASCIIEXPORT 200
*MATERIAL_LIST {
 *MATERIAL_COUNT 2
 *MATERIAL 0 {
  *MATERIAL_NAME "solid ice:"
  *MATERIAL_CLASS "Standard"
  *MATERIAL_DIFFUSE 1 1 1
  *MATERIAL_TRANSPARENCY 0
 }
 *MATERIAL 1 {
  *MATERIAL_NAME "water: pass:"
  *MATERIAL_CLASS "Standard"
  *MATERIAL_DIFFUSE 1 1 1
  *MATERIAL_TRANSPARENCY 0.35
 }
}
*GEOMOBJECT {
 *NODE_NAME "BipTerrain"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 5 7 9 }
 *MESH {
  *MESH_NUMVERTEX 5
  *MESH_NUMFACES 3
  *MESH_VERTEX_LIST {
   *MESH_VERTEX 0 -10.3 -20.8 0.2
   *MESH_VERTEX 1 70.4 -20.8 0.2
   *MESH_VERTEX 2 -10.3 40.7 5.1
   *MESH_VERTEX 3 70.4 40.7 13.4
   *MESH_VERTEX 4 180.25 150.1 -12.03
  }
  *MESH_FACE_LIST {
   *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0
   *MESH_FACE 1: A: 2 B: 1 C: 3 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0
   *MESH_FACE 2: A: 2 B: 3 C: 4 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0
  }
  *MESH_NUMTVERTEX 3
  *MESH_TVERTLIST {
   *MESH_TVERT 0 0 0 0
   *MESH_TVERT 1 1 0 0
   *MESH_TVERT 2 0 1 0
  }
  *MESH_NUMTVFACES 3
  *MESH_TFACELIST {
   *MESH_TFACE 0 0 1 2
   *MESH_TFACE 1 0 1 2
   *MESH_TFACE 2 0 1 2
  }
  *MESH_NUMCVERTEX 3
  *MESH_CVERTLIST {
   *MESH_VERTCOL 0 0.2 0.4 0.8
   *MESH_VERTCOL 1 0.7 0.1 0.2
   *MESH_VERTCOL 2 0.5 0.9 0.1
  }
  *MESH_NUMCVFACES 3
  *MESH_CFACELIST {
   *MESH_CFACE 0 0 1 2
   *MESH_CFACE 1 0 1 2
   *MESH_CFACE 2 0 1 2
  }
 }
 *MATERIAL_REF 1
}
*LIGHTOBJECT {
 *NODE_NAME "static"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS 1
  *LIGHT_MAPRANGE 4
 }
}
*LIGHTOBJECT {
 *NODE_NAME "dark"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS -0.1
  *LIGHT_MAPRANGE 8
 }
}
*LIGHTOBJECT {
 *NODE_NAME "dynamic:night:lens:obj:"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS 0.1
  *LIGHT_MAPRANGE 10
 }
}
*LIGHTOBJECT {
 *NODE_NAME "dynamic:zero"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS 0
  *LIGHT_ATTNEND 40
 }
}
*LIGHTOBJECT {
 *NODE_NAME "dynamic:negative"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS -0.5
  *LIGHT_ATTNEND 100
 }
}
*LIGHTOBJECT {
 *NODE_NAME "01234567890123456789012345678901dynamic:"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 12.3 17.2 8.7 *TM_POS 12.3 17.2 8.7 }
 *LIGHT_SETTINGS {
  *LIGHT_COLOR 0.4 0.8 0.6
  *LIGHT_INTENS 1
  *LIGHT_ATTNEND 30
 }
}
)ASE";
    const auto path = directory / "terrain.ase";
    { std::ofstream file(path); file << source; }
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Stage;
    options.migrateTextures = false;
    options.migration = smLib3d::MigrationPolicy::Upgrade;
    auto loaded = smLib3d::Load(path, options);
    const auto &asset = loaded.asset;
    Require(asset.meshes.size() == 1 && asset.meshes[0].node == smLib3d::NoIndex,
        "ASE field geometry was filtered by model joint naming or retained a second placement transform");
    const auto &mesh = asset.meshes[0];
    Require(mesh.positions[0].x == -2636/256.0 && mesh.positions[0].y == 51/256.0 &&
        mesh.positions[0].z == -5324/256.0 && mesh.collisionNormals.size() == 3,
        "ASE stage Q8 coordinates or collision planes were lost");
    // Reference values from the original stage importer, before render clamping.
    const int expected[9][3] = {{235,309,321},{295,256,238},{199,309,289},
        {199,309,289},{295,256,238},{270,309,224},{199,309,289},{270,309,224},{191,242,140}};
    for (unsigned vertex = 0; vertex < 9; ++vertex)
    {
        const auto c = mesh.colors[vertex];
        Require(std::lround(c.x*255) == expected[vertex][0] && std::lround(c.y*255) == expected[vertex][1] &&
            std::lround(c.z*255) == expected[vertex][2] && std::lround(c.w*255) == 166,
            "ASE baked color, static point light, signed intensity or material alpha differs from source");
    }
    Require(asset.lights.size() == 3 && asset.lights[0].flags == (smLib3d::LightDynamic |
        smLib3d::LightNight | smLib3d::LightLens | smLib3d::LightObject) && asset.lights[0].range == 2.5 &&
        std::lround(asset.lights[0].color.x*255) == 25 && std::lround(asset.lights[1].color.x*255) == 102 &&
        std::lround(asset.lights[2].color.x*255) == -51 && asset.lights[1].range == 40/256.0,
        "ASE runtime lights lost source flags, zero/negative intensity, range units or static-light filtering");
    auto cached = smLib3d::Load(path, options);
    Require(!cached.converted && cached.asset.meshes[0].colors[0].x == mesh.colors[0].x,
        "Native stage cache changed baked lighting");
    options.stageLighting.direction = {-13, -187, 45};
    options.stageLighting.brightness = 143;
    options.stageLighting.contrast = 287;
    const auto relit = smLib3d::Load(path, options);
    const auto color = relit.asset.meshes[0].colors[0];
    Require(relit.converted && std::lround(color.x*255) == 207 && std::lround(color.y*255) == 302 &&
        std::lround(color.z*255) == 311 && relit.asset.dependencyDigest != asset.dependencyDigest,
        "ASE stage cache ignored the configured bake inputs");
    options.stageLighting.contrast = 0;
    Reject([&] { smLib3d::Load(path, options); }, "Invalid ASE stage contrast was accepted");

    auto withoutUv = source;
    const auto uvStart = withoutUv.find("  *MESH_NUMTVERTEX");
    const auto uvEnd = withoutUv.find("  *MESH_NUMCVERTEX", uvStart);
    withoutUv.erase(uvStart, uvEnd - uvStart);
    const auto noUv = smLib3d::ImportAse(withoutUv, smLib3d::AssetKind::Stage);
    const auto &noUvMesh = noUv.meshes[0];
    Require(noUvMesh.primitives.size() == 1 && noUvMesh.primitives[0].material == 0 &&
        (noUv.materials[0].surfaceFlags & smLib3d::SurfaceSolid),
        "Stage without base UVs lost the source material-zero collision rule");
    for (const auto &uv : noUvMesh.uvSets[0])
        Require(uv.x == 0 && uv.y == 0, "Stage without base UVs acquired a material UV transform");
    for (const auto &color : noUvMesh.colors)
        Require(color.w == 1, "Stage without base UVs baked transparency from the ignored material reference");
}

void TalkSourceFiltering()
{
    const auto talk = smLib3d::ImportAse(R"(
*3DSMAX_ASCIIEXPORT 200
*SCENE { *SCENE_LASTFRAME 30 }
*GEOMOBJECT { *NODE_NAME "Bip01" }
*GEOMOBJECT {
    *NODE_NAME "Bip01 Head"
    *NODE_PARENT "Bip01"
    *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 0 0 17 }
}
*GEOMOBJECT {
    *NODE_NAME "Bip01 Mouth"
    *NODE_PARENT "Bip01 Head"
    *TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 0 0 2 *CONTROL_POS_SAMPLE 4800 0 0 4 } }
}
*GEOMOBJECT {
    *NODE_NAME "mesh"
    *TM_ANIMATION { *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE 0 0 0 0 } }
}
*HELPEROBJECT { *NODE_NAME "Bip helper" }
)", smLib3d::AssetKind::Model, nullptr, {}, smLib3d::ImportRole::Talk);
    auto model = std::make_shared<const smLib3d::Model>(talk);
    Require(talk.nodes.size() == 2 && model->FindNode("Bip01") == smLib3d::NoIndex &&
        model->FindNode("mesh") == smLib3d::NoIndex && model->FindNode("Bip helper") == smLib3d::NoIndex,
        "Speech import retained nodes that would replace unrelated body joints");
    smLib3d::Pose pose(model);
    const auto head = model->FindNode("Head"), mouth = model->FindNode("Bip01 Mouth");
    pose.Evaluate(0, 0.5, false);
    Require(head != smLib3d::NoIndex && mouth != smLib3d::NoIndex && pose.World()[head](1, 3) == 17,
        "Static portrait head was omitted or remained attached to its omitted parent");
    pose.Evaluate(1, 0.5, false);
    Require(pose.World()[mouth](1, 3) == 0, "Unmerged ASE unexpectedly supplied a speech range");
    auto merged = smLib3d::MergeSkeletons({talk, talk});
    smLib3d::Pose mergedPose(std::make_shared<const smLib3d::Model>(std::move(merged)));
    mergedPose.Evaluate(1, 1.5, false);
    Require(mergedPose.World()[mouth](1, 3) == 3 && mergedPose.World()[head](1, 3) == 0,
        "Merged ASE speech did not activate its authored local track");
}
}

template<class V> bool SameStream(const std::vector<V> &a, const std::vector<V> &b)
{
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(V)) == 0);
}

std::uint32_t Crc32(const std::uint8_t *data, std::size_t size)
{
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}

void Put32(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
}

// Every stream takes the narrowest encoding that reproduces its values bit for
// bit (byte colors, Q8/Q15 fixed point, 4800 Hz ticks, float32); any other value
// keeps binary64. Earlier chunk layouts are refused, never decoded.
void CompactStorage()
{
    const auto asset = [](bool exact) {
        smLib3d::Asset result;
        result.nodes.resize(2);
        result.nodes[1].joint = true;
        result.meshes.resize(1);
        auto &mesh = result.meshes[0];
        mesh.node = 0;
        // Pseudo-random values: chunk compression must not hide the stream widths.
        const double odd = exact ? 0 : std::sqrt(2.0) / 1000;
        std::uint32_t state = 12345;
        const auto next = [&state] { return state = state * 1664525u + 1013904223u; };
        for (int vertex = 0; vertex < 300; ++vertex)
        {
            const auto single = [&] { return static_cast<double>(static_cast<float>(next() % 1000000) / 7.0f); };
            mesh.positions.push_back({single() + odd, vertex == 0 ? -0.0 : single() + odd, single() + odd});
            mesh.normals.push_back({0, 1, 0});
            mesh.colors.push_back({next() % 256 / 255.0 + odd, next() % 256 / 255.0 + odd, next() % 256 / 255.0 + odd, 1});
            mesh.skin.push_back({mesh.influences.size(), 1});
            mesh.influences.push_back({1, 1.0});
        }
        mesh.uvSets.resize(1);
        for (int vertex = 0; vertex < 300; ++vertex) mesh.uvSets[0].push_back({vertex / 4.0, 0.125});
        for (int triangle = 0; triangle < 100; ++triangle)
            mesh.indices.insert(mesh.indices.end(), {smLib3d::Index(triangle * 3), smLib3d::Index(triangle * 3 + 1), smLib3d::Index(triangle * 3 + 2)});
        mesh.primitives = {{0, mesh.indices.size(), smLib3d::NoIndex}};
        return result;
    };
    const auto exact = asset(true), precise = asset(false);
    const auto compact = smLib3d::Encode(exact), wide = smLib3d::Encode(precise);
    Require(compact.size() < 12000, "Byte colors, unit normals, UVs, indices or skin took more than their exact width");
    // A mesh below the compression threshold shows the stream widths: single
    // precision positions take 4 bytes in both, byte colors 1 instead of 4.
    auto small = [&](const smLib3d::Asset &source) {
        auto result = source;
        auto &mesh = result.meshes[0];
        mesh.positions.resize(3);
        mesh.normals.resize(3);
        mesh.colors.resize(3);
        mesh.uvSets[0].resize(3);
        mesh.skin.resize(3);
        mesh.influences.resize(3);
        mesh.indices = {0, 1, 2};
        mesh.primitives = {{0, 3, smLib3d::NoIndex}};
        const auto bytes = smLib3d::Encode(result);
        std::uint64_t meshChunk = 0;
        for (int i = 0; i < 8; ++i) meshChunk |= std::uint64_t(bytes[64 + 2 * 32 + 16 + i]) << (8 * i);
        return meshChunk;
    };
    Require(small(exact) + 3 * 4 * 3 == small(precise), "Exact mesh streams were not stored compactly");
    for (const auto *source : {&exact, &precise})
    {
        const auto decoded = smLib3d::Decode(source == &exact ? compact : wide);
        const auto &a = source->meshes[0], &b = decoded.meshes[0];
        Require(SameStream(a.positions, b.positions) && SameStream(a.normals, b.normals) && SameStream(a.colors, b.colors) &&
            SameStream(a.uvSets[0], b.uvSets[0]) && a.indices == b.indices, "Compact mesh streams changed a value");
        Require(b.skin.size() == 300 && b.influences.size() == 300 && b.skin[7].first == 7 && b.skin[7].count == 1 &&
            b.influences[7].joint == 1 && b.influences[7].weight == 1, "Compact skin changed an influence");
    }
    Require(std::signbit(smLib3d::Decode(compact).meshes[0].positions[0].y), "A signed zero lost its sign");

    // Stage normals are their triangle's reversed collision plane. The file keeps
    // the vertices without them and the reader splits each shared corner again.
    const auto stage = [](bool authored) {
        smLib3d::Asset result;
        result.kind = smLib3d::AssetKind::Stage;
        result.meshes.resize(1);
        auto &mesh = result.meshes[0];
        const smLib3d::Vec3 planes[] = {{0, -1, 0}, {0.1, -0.9, 0.2}};
        const smLib3d::Vec3 corners[] = {{0, 0, 0}, {256, 0, 0}, {0, 0, 256}, {0, 0, 256}, {256, 0, 0}, {256, 0, 256}};
        for (int corner = 0; corner < 6; ++corner)
        {
            const auto n = smLib3d::Normalize(planes[corner / 3] * -1);
            mesh.positions.push_back(corners[corner]);
            mesh.normals.push_back({static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z)});
            mesh.indices.push_back(corner);
        }
        if (authored) mesh.normals[5].x += 0.25;
        mesh.collisionNormals = {planes[0], planes[1]};
        mesh.primitives = {{0, 6, smLib3d::NoIndex}};
        return result;
    };
    const auto planar = stage(false), authored = stage(true);
    const auto planarBytes = smLib3d::Encode(planar), authoredBytes = smLib3d::Encode(authored);
    Require(planarBytes.size() + 6 * 3 * 4 <= authoredBytes.size(), "Plane-derived stage normals were stored");
    for (const auto *source : {&planar, &authored})
    {
        const auto &a = source->meshes[0];
        const auto b = smLib3d::Decode(source == &planar ? planarBytes : authoredBytes).meshes[0];
        Require(SameStream(a.positions, b.positions) && SameStream(a.normals, b.normals) && a.indices == b.indices &&
            SameStream(a.collisionNormals, b.collisionNormals), "Stage corners changed through plane-derived normals");
    }

    // Mark the mesh chunk as the previous layout, with valid checksums.
    auto obsolete = compact;
    constexpr std::size_t meshEntry = 64 + 2 * 32;
    Put32(obsolete, meshEntry + 4, 4);
    Put32(obsolete, 56, Crc32(obsolete.data() + 64, 9 * 32));
    Put32(obsolete, 60, Crc32(obsolete.data(), 60));
    try
    {
        smLib3d::Decode(obsolete);
        throw std::runtime_error("A mesh chunk of an earlier layout was decoded");
    }
    catch (const smLib3d::Error &error)
    {
        Require(std::string(error.what()).find("earlier converter") != std::string::npos,
            "An earlier layout was not reported as needing its original source");
    }
}

// Spline tangents live beside the keys of cubic channels only; linear channels
// carry none in memory or on disk.
void SplineTangents()
{
    smLib3d::Asset source;
    source.nodes.resize(1);
    source.nodes[0].name = "joint";
    smLib3d::AnimationClip clip;
    clip.duration = 1;
    smLib3d::NodeTrack track;
    track.node = 0;
    track.end = 1;
    track.translations = {{0, {0, 0, 0}}, {1, {1, 0, 0}}};
    track.translationTangents = {{{0, 0, 0}, {2, 0, 0}}, {{0, 0, 0}, {0, 0, 0}}};
    track.translationInterpolation = smLib3d::Interpolation::CubicSpline;
    track.scales = {{0, {1, 1, 1}}, {1, {2, 2, 2}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(track));
    source.animations.push_back(clip);
    const auto decoded = smLib3d::Decode(smLib3d::Encode(source));
    const auto &stored = *decoded.animations.at(0).tracks.at(0);
    Require(stored.translationTangents.size() == 2 && stored.translationTangents[0].out.x == 2 && stored.scaleTangents.empty(),
        "Spline tangents were lost, or a linear channel gained tangents");
    smLib3d::Pose pose(std::make_shared<const smLib3d::Model>(decoded));
    pose.Evaluate(0, 0.5, false);
    // Hermite at t = 0.5 with start slope 2 and end slope 0: 0.25 + 0.5 = 0.75, not the linear 0.5.
    Require(std::abs(pose.World()[0](0, 3) - 0.75) < 1e-12, "Cubic-spline sampling ignored its tangents");
    auto mismatched = source;
    auto broken = track;
    broken.translationTangents.pop_back();
    mismatched.animations[0].tracks = {std::make_shared<const smLib3d::NodeTrack>(broken)};
    Reject([&] { smLib3d::Encode(mismatched); }, "Spline tangents that differ in count from their keys were accepted");
}

// Importers share one last step: materials no mesh uses are dropped (the first
// keeps its index), tangents exist only under normal/height maps and follow
// MikkTSpace, and corners equal in every attribute share one vertex.
void StoragePreparation()
{
    const auto source = [](int reference) {
        return std::string(R"ASE(*3DSMAX_ASCIIEXPORT 200
*MATERIAL_LIST {
 *MATERIAL_COUNT 3
 *MATERIAL 0 { *MATERIAL_NAME "plain" *MATERIAL_CLASS "Standard" *MATERIAL_DIFFUSE 1 1 1
  *MAP_DIFFUSE { *MAP_NAME "plain" *BITMAP "plain.bmp" } }
 *MATERIAL 1 { *MATERIAL_NAME "unused" *MATERIAL_CLASS "Standard" *MATERIAL_DIFFUSE 1 1 1
  *MAP_DIFFUSE { *MAP_NAME "unused" *BITMAP "unused.bmp" } }
 *MATERIAL 2 { *MATERIAL_NAME "relief" *MATERIAL_CLASS "Standard" *MATERIAL_DIFFUSE 1 1 1
  *MAP_DIFFUSE { *MAP_NAME "relief" *BITMAP "relief.bmp" }
  *MAP_NORMAL { *MAP_NAME "relief_n" *BITMAP "relief_n.png" } }
}
*GEOMOBJECT {
 *NODE_NAME "quad"
 *NODE_TM { *TM_ROW0 1 0 0 *TM_ROW1 0 1 0 *TM_ROW2 0 0 1 *TM_ROW3 0 0 0 }
 *MESH {
  *MESH_NUMVERTEX 4 *MESH_NUMFACES 2
  *MESH_VERTEX_LIST { *MESH_VERTEX 0 0 0 0 *MESH_VERTEX 1 10 0 0 *MESH_VERTEX 2 0 10 0 *MESH_VERTEX 3 10 10 0 }
  *MESH_FACE_LIST {
   *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0
   *MESH_FACE 1: A: 2 B: 1 C: 3 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0
  }
  *MESH_NUMTVERTEX 4
  *MESH_TVERTLIST { *MESH_TVERT 0 0 0 0 *MESH_TVERT 1 1 0 0 *MESH_TVERT 2 0 1 0 *MESH_TVERT 3 1 1 0 }
  *MESH_NUMTVFACES 2
  *MESH_TFACELIST { *MESH_TFACE 0 0 1 2 *MESH_TFACE 1 2 1 3 }
 }
 *MATERIAL_REF )ASE") + std::to_string(reference) + "\n}\n";
    };
    const auto plain = smLib3d::ImportAse(source(0), smLib3d::AssetKind::Model);
    const auto &flat = plain.meshes.at(0);
    Require(flat.indices.size() == 6 && flat.positions.size() == 4, "Corners with equal attributes were not welded");
    Require(flat.tangents.empty(), "A mesh without normal or height maps kept tangents");
    Require(plain.materials.size() == 1 && plain.textures.size() == 1 && plain.materials[0].name == "plain",
        "Materials no mesh uses were stored");

    const auto relief = smLib3d::ImportAse(source(2), smLib3d::AssetKind::Model);
    const auto &mapped = relief.meshes.at(0);
    Require(relief.materials.size() == 2 && relief.materials[0].name == "plain" && relief.materials[1].name == "relief" &&
        mapped.primitives.at(0).material == 1, "Pruning moved the first material or lost the used one");
    Require(mapped.positions.size() == 4 && mapped.tangents.size() == 4, "A normal-mapped quad lost its shared vertices");
    for (const auto &tangent : mapped.tangents)
    {
        Require(std::abs(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z - 1) < 1e-6 &&
            std::abs(tangent.w) == 1, "A MikkTSpace tangent is not a unit vector with a sign");
        Require(std::abs(tangent.x - mapped.tangents[0].x) < 1e-6 && tangent.w == mapped.tangents[0].w,
            "A flat quad with continuous UVs has differing tangents");
    }
}

int main()
{
    try
    {
        TestDirectory directory;
        RigAndPersistence(directory.path);
        ExternalSkeleton(directory.path);
        Screenshots(directory.path);
        ContentPaths(directory.path);
        MaterialTextureSelection();
        CombinedAseSource(directory.path);
        AseUvFaceCounts();
        MotionBoundaries();
        SkeletonComposition();
        TalkSourceFiltering();
        StageSourceBaking(directory.path);
        TangentDeformation();
        NodeConstraints();
        RootedAnimationEvaluation();
        CompactStorage();
        SplineTangents();
        StoragePreparation();
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
