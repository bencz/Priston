// ExportGlb writes what ImportGlb reads back: geometry, winding, skin, the single
// animation timeline in game ticks, motion intervals, bounds, pivot, surface
// semantics and lamps.
#include <smLib3d/Library.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}

bool Near(double a, double b, double tolerance = 1e-4)
{
    return std::abs(a - b) <= tolerance * std::max(1.0, std::abs(a));
}

bool Near(smLib3d::Vec3 a, smLib3d::Vec3 b, double tolerance = 1e-4)
{
    return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}

smLib3d::Matrix Translation(double x, double y, double z)
{
    smLib3d::Matrix matrix;
    matrix(0, 3) = x;
    matrix(1, 3) = y;
    matrix(2, 3) = z;
    return matrix;
}

smLib3d::Matrix Rotation(double angle, smLib3d::Vec3 axis, smLib3d::Vec3 at = {})
{
    smLib3d::Transform transform;
    transform.translation = at;
    const double s = std::sin(angle / 2);
    transform.rotation = {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)};
    return smLib3d::Compose(transform);
}

smLib3d::Quaternion Turn(double angle, smLib3d::Vec3 axis)
{
    const double s = std::sin(angle / 2);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)};
}

void SkinnedTimeline()
{
    smLib3d::Asset asset;
    asset.nodes.resize(4);
    asset.nodes[0].name = "root";
    asset.nodes[1] = {"Bip01", 0, Rotation(1.2, {1, 0, 0}, {0, 10, 0}), {}, true};
    asset.nodes[2] = {"Bip01 Spine", 1, Rotation(0.5, {0, 0, 1}, {0, 5, 2}), {}, true};
    asset.nodes[3] = {"Body", 0, Translation(3, 0, 0), {}, false};
    const auto world1 = asset.nodes[1].local;
    const auto world2 = smLib3d::Multiply(world1, asset.nodes[2].local);
    asset.nodes[1].inverseBind = *smLib3d::Inverse(world1);
    asset.nodes[2].inverseBind = *smLib3d::Inverse(world2);
    smLib3d::Mesh mesh;
    mesh.name = "Body";
    mesh.node = 3;
    mesh.positions = {{-4, 0, 1}, {4, 0, 1}, {-4, 12, -1}, {4, 12, -1}, {0, 20, 0}};
    mesh.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}};
    mesh.uvSets = {{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0.5, 0.5}}};
    mesh.indices = {0, 1, 2, 1, 3, 2, 2, 3, 4};
    mesh.primitives = {{0, 9, 0}};
    for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex)
    {
        const double upper = mesh.positions[vertex].y / 20;
        mesh.skin.push_back({mesh.influences.size(), 2});
        mesh.influences.push_back({1, 1 - upper});
        mesh.influences.push_back({2, upper});
    }
    asset.meshes.push_back(mesh);
    asset.materials.resize(1);
    asset.materials[0].name = "skin";
    asset.materials[0].surfaceFlags |= smLib3d::SurfaceRenderLatter;
    smLib3d::AnimationClip clip;
    clip.name = "source";
    clip.duration = 320.0 / 4800;
    smLib3d::NodeTrack spine;
    spine.node = 2;
    spine.end = clip.duration;
    spine.rest.translation = {0, 5, 2};
    spine.rest.rotation = Turn(0.5, {0, 0, 1});
    spine.rotations = {{0, Turn(0.5, {0, 0, 1})}, {160.0 / 4800, Turn(1.4, {0, 0, 1})}, {clip.duration, Turn(-0.3, {0, 0, 1})}};
    spine.translations = {{0, {0, 5, 2}}, {clip.duration, {1, 6, 2}}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(spine));
    asset.animations.push_back(clip);
    asset.sourceMotionRanges = {{0, 160.0 / 4800}, {160.0 / 4800, clip.duration}};
    asset.authoredBounds.empty = false;
    asset.authoredBounds.minimum = {-4, 0, -3};
    asset.authoredBounds.maximum = {4, 20, 5};
    asset.hasAuthoredPivot = true;
    asset.authoredPivot = {1, 2, 3};
    const auto source = std::make_shared<const smLib3d::Model>(asset);
    const auto exported = smLib3d::ExportGlb(source);
    const auto imported = std::make_shared<const smLib3d::Model>(smLib3d::ImportGlb(exported.bytes));
    const auto &result = imported->Data();

    Require(result.nodes.size() == asset.nodes.size(), "Export added or dropped nodes");
    for (std::size_t i = 0; i < asset.nodes.size(); ++i)
        Require(result.nodes[i].name == asset.nodes[i].name && result.nodes[i].parent == asset.nodes[i].parent,
            "Export changed the node hierarchy");
    Require(result.nodes[1].joint && result.nodes[2].joint, "Skin joints are not the joints themselves");
    Require((result.materials[0].surfaceFlags & smLib3d::SurfaceRenderLatter) != 0, "A model material lost its late draw order");
    Require(result.meshes.size() == 1 && result.meshes[0].name == "Body" && result.meshes[0].node == 3,
        "The mesh lost its name or node; INX mesh groups select meshes by name");
    Require(result.meshes[0].indices.size() == mesh.indices.size(), "Export changed the triangle count");
    for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner)
        Require(Near(result.meshes[0].positions[result.meshes[0].indices[corner]], mesh.positions[mesh.indices[corner]], 1e-5),
            "Export changed a triangle corner or its winding");
    Require(std::ceil(result.animations[0].duration * 4800) == 320 && result.animations.size() == 1,
        "The timeline is not one clip of the source length in ticks");
    Require(result.sourceMotionRanges.size() == 2 && Near(result.sourceMotionRanges[1].x, 160.0 / 4800, 1e-12) &&
        Near(result.sourceMotionRanges[1].y, clip.duration, 1e-12), "Motion intervals changed");
    Require(Near(result.authoredBounds.minimum, asset.authoredBounds.minimum, 1e-12) &&
        Near(result.authoredBounds.maximum, asset.authoredBounds.maximum, 1e-12), "Authored bounds changed");
    Require(result.hasAuthoredPivot && Near(result.authoredPivot, asset.authoredPivot, 1e-12), "Authored pivot changed");

    smLib3d::Pose original(source), reloaded(imported);
    std::vector<smLib3d::Vec3> expected, actual;
    for (int tick = 0; tick < 320; tick += 8)
    {
        original.Evaluate(0, tick / 4800.0, false);
        reloaded.Evaluate(0, tick / 4800.0, false);
        original.Skin(0, expected);
        reloaded.Skin(0, actual);
        for (std::size_t vertex = 0; vertex < expected.size(); ++vertex)
            Require(Near(expected[vertex], actual[vertex], 2e-3), "Posed skin diverged on the exported timeline");
    }

    // A GLB authored in any tool reads its float key times on the game's ticks.
    auto bytes = exported.bytes;
    Require(std::ceil(smLib3d::ImportGlb(bytes).animations[0].duration * 4800) == 320, "Key times left the tick grid");
    std::puts("Skinned model: hierarchy, mesh names, winding, pose timeline, motion intervals, bounds and pivot verified");
}

void StageSemantics()
{
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    const auto material = [&](const char *name, std::uint32_t surface, std::uint32_t render, double transparency) {
        smLib3d::Material value;
        value.name = name;
        value.model = smLib3d::MaterialModel::Priston;
        value.surfaceFlags = surface;
        value.renderFlags = render;
        value.baseColor.w = 1 - transparency;
        asset.materials.push_back(value);
    };
    material("ground", smLib3d::SurfaceSolid, 0, 0);
    material("grass", 0, 0, 0);
    material("water", smLib3d::SurfaceRenderLatter, 0, 0.5);
    material("wall", smLib3d::SurfaceSolid, smLib3d::RenderHidden, 0);
    material("ice", smLib3d::SurfaceSolid | smLib3d::SurfaceIce, 0, 0);
    material("unused", smLib3d::SurfaceSolid, 0, 0);
    smLib3d::Mesh mesh;
    mesh.name = "stage";
    for (int quad = 0; quad < 5; ++quad)
    {
        const auto base = mesh.positions.size();
        for (const auto [dx, dz] : {std::pair{0, 0}, {256, 0}, {0, 256}, {256, 256}})
        {
            mesh.positions.push_back({quad * 512.0 + dx, 10.0 * quad, -20000.0 + dz});
            mesh.normals.push_back({0, 1, 0});
            mesh.colors.push_back({0.5, 0.75, 1.2, 0.25});
        }
        mesh.primitives.push_back({mesh.indices.size(), 6, static_cast<smLib3d::Index>(quad)});
        for (const auto corner : {0, 2, 1, 1, 2, 3}) mesh.indices.push_back(base + corner);
    }
    asset.meshes.push_back(mesh);
    asset.lights = {{"lamp", {100, 50, -19900}, {0.5, 0.4, 0.3}, 1.5, smLib3d::LightDynamic | smLib3d::LightNight | smLib3d::LightPulse},
        {"bright", {900, 60, -19800}, {1.6, 1.2, 0.4}, 0.75, smLib3d::LightDynamic | smLib3d::LightLens | smLib3d::LightObject},
        {"static", {0, 0, 0}, {1, 1, 1}, 1, smLib3d::LightNight}};
    asset.authoredBounds.empty = false;
    asset.authoredBounds.minimum = {0, 0, -20000};
    asset.authoredBounds.maximum = {2304, 40, -19744};
    const auto exported = smLib3d::ExportGlb(std::make_shared<const smLib3d::Model>(asset));
    const auto result = smLib3d::ImportGlb(exported.bytes, {}, smLib3d::ImportRole::Stage);

    Require(result.materials.size() == 5, "Unused materials were exported");
    const auto flags = [&](const char *name) {
        for (const auto &value : result.materials)
            if (value.name == name) return std::pair{value.surfaceFlags, value.renderFlags};
        throw std::runtime_error(std::string("Material missing: ") + name);
    };
    Require(flags("ground") == std::pair{std::uint32_t(smLib3d::SurfaceSolid), 0u}, "Solid ground changed");
    Require(flags("grass").first == 0, "Passable surface became solid");
    Require(flags("water").first == (smLib3d::SurfaceWater | smLib3d::SurfaceRenderLatter),
        "A translucent classic surface is not late, passable water");
    Require(flags("wall") == std::pair{std::uint32_t(smLib3d::SurfaceSolid), std::uint32_t(smLib3d::RenderHidden)},
        "Hidden wall lost its collision or visibility");
    Require(flags("ice").first == (smLib3d::SurfaceSolid | smLib3d::SurfaceIce), "Ice changed");
    Require(result.lights.size() == 2, "Only the game's dynamic lamps are exported");
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto &a = asset.lights[i];
        const auto &b = result.lights[i];
        Require(Near(a.position, b.position, 1e-6) && Near(a.range, b.range, 1e-9) && Near(a.color, b.color, 1e-6) &&
            a.flags == b.flags, "A lamp lost its position, range, color or flags");
    }
    Require(Near(result.authoredBounds.minimum, asset.authoredBounds.minimum, 1e-12) &&
        Near(result.authoredBounds.maximum, asset.authoredBounds.maximum, 1e-12), "Stage bounds changed");
    std::size_t corners = 0;
    for (const auto &value : result.meshes)
        for (std::size_t corner = 0; corner < value.indices.size(); ++corner, ++corners)
            Require(Near(value.positions[value.indices[corner]], mesh.positions[mesh.indices[corners]], 1e-6),
                "A stage triangle corner or its winding changed");
    const auto &color = result.meshes[0].colors.front();
    Require(Near(color.x, std::pow((0.5 + 0.055) / 1.055, 2.4), 1e-5) && color.z == 1 && color.w == 1,
        "Baked stage light is not linear COLOR_0, clamped, with opaque alpha");
    std::puts("Stage: surface semantics, used materials, dynamic lamps, bounds, winding and linear baked light verified");
}

// A player armor or head is a mesh bound to the class rig the model index names.
// Its GLB carries no animation and must load over that SMB exactly as the SMD did.
void SwappedMeshOnExternalRig()
{
    const auto directory = std::filesystem::temp_directory_path() /
        ("priston-glb-rig-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    std::filesystem::create_directories(directory);

    smLib3d::Asset rig;
    rig.nodes.resize(3);
    rig.nodes[0] = {"Bip01", smLib3d::NoIndex, Rotation(0.3, {0, 1, 0}, {0, 20, 0}), {}, true};
    rig.nodes[1] = {"Bip01 Spine", 0, Rotation(0.4, {1, 0, 0}, {0, 8, 0}), {}, true};
    rig.nodes[2] = {"Bip01 Head", 1, Translation(0, 12, 1), {}, true};
    const auto world0 = rig.nodes[0].local;
    const auto world1 = smLib3d::Multiply(world0, rig.nodes[1].local);
    const auto world2 = smLib3d::Multiply(world1, rig.nodes[2].local);
    rig.nodes[0].inverseBind = *smLib3d::Inverse(world0);
    rig.nodes[1].inverseBind = *smLib3d::Inverse(world1);
    rig.nodes[2].inverseBind = *smLib3d::Inverse(world2);
    smLib3d::AnimationClip clip;
    clip.name = "source";
    clip.duration = 480.0 / 4800;
    smLib3d::NodeTrack spine;
    spine.node = 1;
    spine.end = clip.duration;
    spine.rest.translation = {0, 8, 0};
    spine.rest.rotation = Turn(0.4, {1, 0, 0});
    spine.rotations = {{0, Turn(0.4, {1, 0, 0})}, {240.0 / 4800, Turn(-0.6, {1, 0, 0})}, {clip.duration, Turn(0.2, {1, 0, 0})}};
    clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(spine));
    rig.animations.push_back(clip);
    rig.sourceMotionRanges = {{0, 240.0 / 4800}, {240.0 / 4800, clip.duration}};
    smLib3d::Save(directory / "class.smb", rig);
    const auto rigModel = std::make_shared<const smLib3d::Model>(rig);

    // Palette indices address the rig first, then the mesh's own nodes, as SMD bodies do.
    smLib3d::Asset body;
    body.nodes.push_back({"Body", 0, smLib3d::Matrix{}, {}, false});
    smLib3d::Mesh mesh;
    mesh.name = "Body";
    mesh.node = 3;
    mesh.positions = {{-5, 18, 0}, {5, 18, 0}, {-4, 34, 2}, {4, 34, 2}, {0, 42, 0}};
    mesh.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}};
    mesh.indices = {0, 1, 2, 1, 3, 2, 2, 3, 4};
    mesh.primitives = {{0, 9, 0}};
    const smLib3d::Index joints[][2] = {{0, 1}, {0, 1}, {1, 2}, {1, 2}, {2, 2}};
    for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex)
    {
        mesh.skin.push_back({mesh.influences.size(), 2});
        mesh.influences.push_back({joints[vertex][0], 0.6});
        mesh.influences.push_back({joints[vertex][1], 0.4});
    }
    body.meshes.push_back(mesh);
    body.materials.resize(1);
    body.materials[0].name = "armor";
    smLib3d::BindSkeleton(body, rigModel, {"Bip01", "Bip01 Spine", "Bip01 Head"});
    const auto original = std::make_shared<const smLib3d::Model>(body);

    smLib3d::GlbExportOptions options;
    options.animations = false;
    const auto exported = smLib3d::ExportGlb(original, options);
    Require(smLib3d::ImportGlb(exported.bytes).animations.empty(), "A swappable mesh carried animation");
    {
        std::ofstream file(directory / "body.glb", std::ios::binary);
        file.write(reinterpret_cast<const char *>(exported.bytes.data()), static_cast<std::streamsize>(exported.bytes.size()));
    }

    const auto load = [&] {
        smLib3d::LoadOptions load;
        load.skeleton = directory / "class.smb";
        load.keepSourceBackup = false;
        load.migrateTextures = false;
        return smLib3d::Load(directory / "body.glb", load);
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        auto loaded = load();
        Require(pass == 0 ? loaded.converted : !loaded.converted, "The bound GLB conversion was not reused from its cache");
        Require(loaded.asset.skeleton && loaded.asset.sourceMotionRanges.size() == 2,
            "The GLB mesh is not bound to the class rig and its motion intervals");
        Require(loaded.asset.meshes.size() == 1 && loaded.asset.meshes[0].name == "Body", "The swapped mesh lost its name");
        const auto swapped = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
        smLib3d::Pose a(original), b(swapped);
        std::vector<smLib3d::Vec3> expected, actual;
        for (int tick = 0; tick <= 480; tick += 16)
        {
            a.Evaluate(0, tick / 4800.0, false);
            b.Evaluate(0, tick / 4800.0, false);
            a.Skin(0, expected);
            b.Skin(0, actual);
            for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner)
            {
                bool found = false;
                const auto base = corner - corner % 3;
                for (std::size_t k = base; k < base + 3 && !found; ++k)
                    found = Near(expected[mesh.indices[corner]], actual[swapped->Data().meshes[0].indices[k]], 1e-3);
                Require(found, "The GLB mesh does not follow the class rig's animation");
            }
        }
    }
    // A mesh joint the rig does not have cannot bind.
    auto foreign = smLib3d::ImportGlb(exported.bytes);
    for (auto &node : foreign.nodes)
        if (node.name == "Bip01 Head") node.name = "Bip01 Tail";
    bool rejected = false;
    try { smLib3d::BindSkeletonByName(foreign, rigModel); }
    catch (const smLib3d::Error &) { rejected = true; }
    Require(rejected, "A mesh bound to a joint the skeleton lacks");
    std::puts("Swappable mesh: GLB without animation binds to the external class rig and follows its timeline");
}

// The original Mechanician body, converted to GLB, loaded as the game loads an
// armor over m1.smb, against the original SMD over the same SMB.
void OriginalArmorOnClassRig(const std::filesystem::path &client)
{
    const auto rig = client / "char/tmABCD/m1.smb";
    smLib3d::LoadOptions read;
    read.skeleton = rig;
    read.migration = smLib3d::MigrationPolicy::ReadOnly;
    read.migrateTextures = false;
    read.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    read.contentRoot = client;
    const auto original = std::make_shared<const smLib3d::Model>(smLib3d::Load(client / "char/tmABCD/tmbA01.smd", read).asset);
    smLib3d::GlbExportOptions options;
    options.animations = false;
    options.directory = client / "char/tmABCD";
    options.contentRoot = client;
    const auto exported = smLib3d::ExportGlb(original, options);

    const auto directory = std::filesystem::temp_directory_path() /
        ("priston-glb-armor-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    std::filesystem::create_directories(directory);
    {
        std::ofstream file(directory / "tmbA01.glb", std::ios::binary);
        file.write(reinterpret_cast<const char *>(exported.bytes.data()), static_cast<std::streamsize>(exported.bytes.size()));
    }
    // Installed meshes name their SMB by a path relative to themselves.
    std::filesystem::copy_file(rig, directory / "m1.smb");
    smLib3d::LoadOptions game;
    game.skeleton = directory / "m1.smb";
    game.keepSourceBackup = false;
    game.migrateTextures = false;
    const auto swapped = std::make_shared<const smLib3d::Model>(smLib3d::Load(directory / "tmbA01.glb", game).asset);
    Require(swapped->Data().sourceMotionRanges.size() == original->Data().sourceMotionRanges.size(),
        "The armor GLB lost the class motion intervals");
    Require(swapped->Data().meshes.size() == original->Data().meshes.size(), "The armor GLB changed its meshes");
    smLib3d::Pose a(original), b(swapped);
    std::vector<smLib3d::Vec3> expected, actual;
    double worst = 0;
    const auto frames = static_cast<int>(original->Data().animations[0].duration * 30);
    for (int frame = 0; frame < frames; frame += 7)
    {
        a.Evaluate(0, frame * 160 / 4800.0, false);
        b.Evaluate(0, frame * 160 / 4800.0, false);
        for (smLib3d::Index m = 0; m < original->Data().meshes.size(); ++m)
        {
            smLib3d::Index n = 0;
            while (swapped->Data().meshes[n].name != original->Data().meshes[m].name) ++n;
            a.Skin(m, expected);
            b.Skin(n, actual);
            const auto &left = original->Data().meshes[m].indices;
            const auto &right = swapped->Data().meshes[n].indices;
            for (std::size_t corner = 0; corner < left.size(); ++corner)
            {
                double best = 1e30;
                const auto base = corner - corner % 3;
                for (std::size_t k = base; k < base + 3; ++k)
                {
                    const auto d = expected[left[corner]] - actual[right[k]];
                    best = std::min(best, std::sqrt(smLib3d::Dot(d, d)));
                }
                worst = std::max(worst, best);
            }
        }
    }
    Require(worst < 0.01, "The armor GLB over m1.smb does not pose like the original armor");
    std::printf("Original armor tmbA01 as GLB over m1.smb: worst vertex difference %.5f over %d frames\n", worst, frames / 7);
}
}

int main(int argc, char **argv)
{
    try
    {
        SkinnedTimeline();
        StageSemantics();
        SwappedMeshOnExternalRig();
        if (argc > 1) OriginalArmorOnClassRig(argv[1]);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
