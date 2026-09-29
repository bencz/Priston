// Converts original Priston Tale content (SMD/SMB version 1 or 2, ASE, INX model
// indexes) into GLB for authoring, through the engine's own importers. Models
// keep their SMB motion timeline as one clip, as the INX motion table addresses it.
#include "assets/models/ModelIndex.h"
#include "assets/models/ModelMetadata.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <thread>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
constexpr std::uint32_t kFirstIndexedMotion = 10;

std::string Lower(std::string text)
{
    for (auto &c : text) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return text;
}

std::string FromLegacy(const std::string &text)
{
#ifdef _WIN32
    const int wide = MultiByteToWideChar(949, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (wide <= 0) return {};
    std::wstring buffer(static_cast<std::size_t>(wide), L'\0');
    MultiByteToWideChar(949, 0, text.data(), static_cast<int>(text.size()), buffer.data(), wide);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, buffer.data(), wide, nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buffer.data(), wide, result.data(), bytes, nullptr, nullptr);
    return result;
#else
    return {};
#endif
}

std::string GamePath(const char *text)
{
    std::string path(text);
    for (auto &c : path) if (c == '\\') c = '/';
    return path;
}

bool ReadIndex(const std::filesystem::path &path, smMODELINFO &info)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    return !error && Priston::ModelIndex::Read(path.string().c_str(), static_cast<std::size_t>(size), info);
}

// INX stores indexed motion frames byte-interleaved with a validation keyword.
std::uint32_t StartFrame(const smMOTIONINFO &motion)
{
    return ((motion.StartFrame & 0xff) << 24) | (motion.StartFrame & 0xff0000) |
        ((motion.MotionKeyWord_1 & 0xff0000) >> 8) | (motion.MotionKeyWord_1 & 0xff);
}

std::uint32_t EndFrame(const smMOTIONINFO &motion)
{
    return ((motion.MotionKeyWord_2 & 0xff0000) << 8) | ((motion.MotionKeyWord_2 & 0xff) << 16) |
        ((motion.EndFrame & 0xff0000) >> 8) | (motion.EndFrame & 0xff);
}

const char *StateName(std::uint32_t state)
{
    static const std::map<std::uint32_t, const char *> names = {
        {0x40, "stand"}, {0x50, "walk"}, {0x60, "run"}, {0x80, "fall"}, {0x100, "attack"}, {0x110, "damage"},
        {0x120, "dead"}, {0x130, "sometime"}, {0x140, "eat"}, {0x150, "skill"}, {0x170, "fall_stand"},
        {0x180, "fall_damage"}, {0x200, "restart"}, {0x210, "warp"}, {0x220, "yahoo"}, {0x300, "hammer"}};
    const auto found = names.find(state);
    return found == names.end() ? "motion" : found->second;
}

// Motion table of the INX for Blender timeline markers: absolute frames (30/s)
// on the exported timeline. The INX itself stays the gameplay authority.
std::string Motions(const smMODELINFO &info, const smLib3d::Asset &asset)
{
    std::string json = "[";
    for (std::uint32_t i = kFirstIndexedMotion; i < info.MotionCount && i < MOTION_INFO_MAX; ++i)
    {
        const auto &motion = info.MotionInfo[i];
        auto start = StartFrame(motion), end = EndFrame(motion);
        if (motion.MotionFrame > 0 && static_cast<std::size_t>(motion.MotionFrame) <= asset.sourceMotionRanges.size())
        {
            const auto offset = static_cast<std::uint32_t>(std::lround(asset.sourceMotionRanges[motion.MotionFrame - 1].x * 30));
            start += offset;
            end += offset;
        }
        if (json.size() > 1) json += ",";
        json += "{\"name\":\"" + std::string(StateName(motion.State)) + "\",\"state\":" + std::to_string(motion.State) +
            ",\"start\":" + std::to_string(start) + ",\"end\":" + std::to_string(end) + "}";
    }
    return json + "]";
}

std::string Groups(const smMODELINFO &info)
{
    const auto group = [](const _MODELGROUP &source) {
        std::string list = "[";
        for (int i = 0; i < source.ModelNameCnt && i < 4; ++i)
        {
            char name[17] = {};
            std::memcpy(name, source.szModelName[i], 16);
            list += (i ? ",\"" : "\"") + std::string(name) + "\"";
        }
        return list + "]";
    };
    return "{\"high\":" + group(info.HighModel) + ",\"default\":" + group(info.DefaultModel) + ",\"low\":" + group(info.LowModel) + "}";
}

struct Deviation
{
    double maximum = 0;
    double mean = 0;
    std::size_t frames = 0;
    // Source triangles without a counterpart at the same place.
    std::size_t unpaired = 0;
    // Game frames (30/s) where some vertex moved more than one world unit.
    std::vector<std::pair<std::size_t, double>> outliers;
};

// Posed triangle corners of every mesh, world space.
std::vector<smLib3d::Vec3> PosedCorners(const smLib3d::Pose &pose, const smLib3d::Asset &asset)
{
    std::vector<smLib3d::Vec3> corners, positions;
    // A rig without meshes is compared by its joints, three to a "triangle".
    if (asset.meshes.empty())
    {
        for (const auto &world : pose.World()) corners.push_back({world(0, 3), world(1, 3), world(2, 3)});
        while (corners.size() % 3) corners.push_back(corners.back());
        return corners;
    }
    for (smLib3d::Index m = 0; m < asset.meshes.size(); ++m)
    {
        pose.Skin(m, positions);
        for (const auto index : asset.meshes[m].indices) corners.push_back(positions[index]);
    }
    return corners;
}

// Posed vertex positions of both models on every game frame of clip 0. Triangles
// are paired once, on the first frame, by position: authoring tools reorder and
// split primitives, and the winding convention may rotate corners.
Deviation SkinDeviation(const std::shared_ptr<const smLib3d::Model> &a, const std::shared_ptr<const smLib3d::Model> &b)
{
    Deviation result;
    const auto &left = a->Data();
    const auto &right = b->Data();
    const bool animated = !left.animations.empty() && !right.animations.empty();
    const double duration = animated ? left.animations[0].duration : 0;
    // Pair in the rest pose: animated frames may collapse geometry (zero scale).
    const smLib3d::Pose poseA(a), poseB(b);
    const auto firstA = PosedCorners(poseA, left), firstB = PosedCorners(poseB, right);
    // Pair each source corner with a result corner of a triangle at the same place.
    std::map<std::array<long long, 3>, std::vector<std::size_t>> cells;
    const auto cell = [](const smLib3d::Vec3 &point) {
        return std::array<long long, 3>{std::llround(point.x), std::llround(point.y), std::llround(point.z)};
    };
    const auto centroid = [](const std::vector<smLib3d::Vec3> &corners, std::size_t triangle) {
        return (corners[triangle * 3] + corners[triangle * 3 + 1] + corners[triangle * 3 + 2]) * (1.0 / 3);
    };
    for (std::size_t t = 0; t < firstB.size() / 3; ++t) cells[cell(centroid(firstB, t))].push_back(t);
    std::vector<std::size_t> pairing(firstA.size(), SIZE_MAX);
    for (std::size_t t = 0; t < firstA.size() / 3; ++t)
    {
        const auto home = cell(centroid(firstA, t));
        double best = 1e30;
        for (long long dx = -1; dx <= 1; ++dx)
            for (long long dy = -1; dy <= 1; ++dy)
                for (long long dz = -1; dz <= 1; ++dz)
                {
                    const auto found = cells.find({home[0] + dx, home[1] + dy, home[2] + dz});
                    if (found == cells.end()) continue;
                    for (const auto candidate : found->second)
                        for (std::size_t rotation = 0; rotation < 3; ++rotation)
                            for (const bool mirrored : {false, true})
                            {
                                double error = 0;
                                std::size_t map[3];
                                for (std::size_t k = 0; k < 3; ++k)
                                {
                                    map[k] = candidate * 3 + (mirrored ? (rotation + 3 - k) % 3 : (rotation + k) % 3);
                                    const auto d = firstA[t * 3 + k] - firstB[map[k]];
                                    error = std::max(error, std::sqrt(smLib3d::Dot(d, d)));
                                }
                                if (error < best)
                                {
                                    best = error;
                                    for (std::size_t k = 0; k < 3; ++k) pairing[t * 3 + k] = map[k];
                                }
                            }
                }
    }
    for (const auto corner : pairing) result.unpaired += corner == SIZE_MAX;
    result.unpaired /= 3;
    const auto frames = animated ? static_cast<std::size_t>(std::ceil(duration * 30 - 1e-9)) + 1 : 1;
    // Frames are independent; each worker poses its own copies.
    struct Partial
    {
        double maximum = 0, total = 0;
        std::size_t count = 0;
        std::vector<std::pair<std::size_t, double>> outliers;
    };
    const auto workers = std::max<std::size_t>(1, std::min<std::size_t>(std::thread::hardware_concurrency(), 16));
    std::vector<Partial> partials(workers);
    std::atomic<std::size_t> next{0};
    const auto work = [&](Partial &partial) {
        smLib3d::Pose localA(a), localB(b);
        for (std::size_t frame = next++; frame < frames; frame = next++)
        {
            // The source's last tick shows the bind pose of exclusive track ends;
            // exports end on the pose the timeline reaches.
            const double time = std::min(frame * 160.0 / 4800, std::nextafter(duration, 0.0));
            if (animated)
            {
                localA.Evaluate(0, time, false);
                localB.Evaluate(0, time, false);
            }
            const auto cornersA = PosedCorners(localA, left);
            const auto cornersB = PosedCorners(localB, right);
            double worst = 0;
            for (std::size_t corner = 0; corner < cornersA.size(); ++corner)
            {
                if (pairing[corner] == SIZE_MAX) continue;
                const auto d = cornersA[corner] - cornersB[pairing[corner]];
                const double error = std::sqrt(smLib3d::Dot(d, d));
                worst = std::max(worst, error);
                partial.total += error;
                ++partial.count;
            }
            partial.maximum = std::max(partial.maximum, worst);
            if (worst > 1) partial.outliers.push_back({frame, worst});
        }
    };
    std::vector<std::thread> threads;
    for (std::size_t worker = 1; worker < workers; ++worker) threads.emplace_back(work, std::ref(partials[worker]));
    work(partials[0]);
    for (auto &thread : threads) thread.join();
    double total = 0;
    std::size_t count = 0;
    for (auto &partial : partials)
    {
        result.maximum = std::max(result.maximum, partial.maximum);
        total += partial.total;
        count += partial.count;
        result.outliers.insert(result.outliers.end(), partial.outliers.begin(), partial.outliers.end());
    }
    std::sort(result.outliers.begin(), result.outliers.end());
    result.frames = frames;
    result.mean = count ? total / count : 0;
    return result;
}

// Gameplay surface of a material: solid, water, ice, drawn late, hidden wall.
// Only stages collide; other assets keep their draw order.
std::string Surface(const smLib3d::Material &material, bool stage)
{
    if (!stage) return (material.surfaceFlags & smLib3d::SurfaceRenderLatter) ? "l" : "-";
    const bool solid = (material.surfaceFlags & smLib3d::SurfaceSolid) != 0;
    const bool water = (material.surfaceFlags & smLib3d::SurfaceWater) != 0 ||
        (material.model == smLib3d::MaterialModel::Priston && 1 - material.baseColor.w > 0.1);
    std::string text;
    text += solid ? 's' : '-';
    text += water && !solid ? 'w' : '-';
    text += (material.surfaceFlags & smLib3d::SurfaceIce) && solid ? 'i' : '-';
    text += (material.surfaceFlags & smLib3d::SurfaceRenderLatter) ? 'l' : '-';
    text += (material.renderFlags & smLib3d::RenderHidden) && solid ? 'h' : '-';
    return text;
}

// Collision/render semantics per drawn material (matched by name) and lamps.
// Returns whether every gameplay semantic survived.
bool CompareSemantics(const smLib3d::Asset &source, const smLib3d::Asset &result)
{
    const bool stage = source.kind == smLib3d::AssetKind::Stage;
    std::map<std::string, std::string> expected;
    for (const auto &mesh : source.meshes)
        for (const auto &primitive : mesh.primitives)
            if (primitive.indexCount && primitive.material < source.materials.size())
                expected[source.materials[primitive.material].name] = Surface(source.materials[primitive.material], stage);
    std::size_t matched = 0, differing = 0;
    for (const auto &material : result.materials)
    {
        const auto found = expected.find(material.name);
        if (found == expected.end()) continue;
        ++matched;
        if (found->second != Surface(material, stage))
        {
            ++differing;
            std::printf("surface differs: %s %s -> %s\n", material.name.c_str(), found->second.c_str(), Surface(material, stage).c_str());
        }
    }
    std::size_t dynamic = 0;
    for (const auto &light : source.lights) dynamic += (light.flags & smLib3d::LightDynamic) != 0;
    double lamp = 0;
    std::size_t flags = 0;
    std::size_t index = 0;
    for (const auto &light : source.lights)
    {
        if (!(light.flags & smLib3d::LightDynamic)) continue;
        if (index >= result.lights.size()) break;
        const auto &other = result.lights[index++];
        const auto d = light.position - other.position;
        lamp = std::max(lamp, std::sqrt(smLib3d::Dot(d, d)) + std::abs(light.range - other.range) * 256);
        const auto known = smLib3d::LightNight | smLib3d::LightLens | smLib3d::LightPulse | smLib3d::LightObject | smLib3d::LightDynamic;
        flags += (light.flags & known) != (other.flags & known);
    }
    std::printf("materials: %zu of %zu matched, %zu surface differences; lamps: %zu of %zu, max position/range error %.4f, %zu flag differences\n",
        matched, expected.size(), differing, result.lights.size(), dynamic, lamp, flags);
    return matched == expected.size() && !differing && result.lights.size() == dynamic && lamp <= 1e-3 && !flags;
}

int Usage()
{
    std::cerr << "PristonGlbExport <input.inx|.smd|.smb|.ase> [--content-root dir] [--skeleton file.smb]\n"
                 "                 [--stage|--stage-object|--talk] [--no-animation] [--index motions.inx]\n"
                 "                 [--output file.glb | --native file.smd]\n"
                 "                 [--compare edited.glb] [--check max-vertex-deviation] [--no-verify]\n";
    return 2;
}
}

int main(int argc, char **argv)
{
    try
    {
        if (argc < 2) return Usage();
        std::filesystem::path input = argv[1], contentRoot, skeleton, output, compare, index, native;
        auto role = smLib3d::ImportRole::Model;
        bool animations = true, verify = true, guessedSkeleton = false;
        std::optional<double> check;
        for (int i = 2; i < argc; ++i)
        {
            const std::string option = argv[i];
            if (option == "--content-root" && i + 1 < argc) contentRoot = argv[++i];
            else if (option == "--skeleton" && i + 1 < argc) skeleton = argv[++i];
            else if (option == "--index" && i + 1 < argc) index = argv[++i];
            else if (option == "--output" && i + 1 < argc) output = argv[++i];
            else if (option == "--native" && i + 1 < argc) native = argv[++i];
            else if (option == "--stage") role = smLib3d::ImportRole::Stage;
            else if (option == "--stage-object") role = smLib3d::ImportRole::Model;
            else if (option == "--talk") role = smLib3d::ImportRole::Talk;
            else if (option == "--no-animation") animations = false;
            else if (option == "--compare" && i + 1 < argc) compare = argv[++i];
            else if (option == "--no-verify") verify = false;
            else if (option == "--check" && i + 1 < argc) check = std::stod(argv[++i]);
            else return Usage();
        }
        input = std::filesystem::absolute(input);
        if (contentRoot.empty()) contentRoot = input.parent_path();
        contentRoot = std::filesystem::absolute(contentRoot);
        smMODELINFO info{};
        bool indexed = false;
        // The motion table comes from the index, or from its link file when the
        // index shares a class rig.
        const auto readIndex = [&](const std::filesystem::path &path) {
            if (!ReadIndex(path, info)) throw smLib3d::Error("Cannot read model index: " + path.string());
            indexed = true;
            if (info.szLinkFile[0] && !info.szMotionFile[0])
            {
                smMODELINFO link{};
                const auto linked = (contentRoot / GamePath(info.szLinkFile)).replace_extension(".inx");
                if (!ReadIndex(linked, link)) throw smLib3d::Error("Cannot read linked model index: " + linked.string());
                std::memcpy(info.szMotionFile, link.szMotionFile, sizeof(info.szMotionFile));
                std::memcpy(info.MotionInfo, link.MotionInfo, sizeof(info.MotionInfo));
                info.MotionCount = link.MotionCount;
            }
        };
        if (!index.empty()) readIndex(std::filesystem::absolute(index));
        auto model = input;
        if (Lower(input.extension().string()) == ".inx")
        {
            readIndex(input);
            model = contentRoot / GamePath(info.szModelFile);
            if (info.szMotionFile[0] && skeleton.empty())
                skeleton = (contentRoot / GamePath(info.szMotionFile)).replace_extension(".smb");
            if (Lower(model.extension().string()) == ".ase") model.replace_extension(".smd");
        }
        else if (Lower(input.extension().string()) == ".smb" && role == smLib3d::ImportRole::Model)
            role = smLib3d::ImportRole::Skeleton;
        else if (skeleton.empty() && role == smLib3d::ImportRole::Model)
        {
            auto sibling = input;
            sibling.replace_extension(".smb");
            if (std::filesystem::exists(sibling))
            {
                skeleton = sibling;
                guessedSkeleton = true;
            }
        }

        smLib3d::LoadOptions options;
        options.role = role;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
        options.migrateTextures = false;
        options.contentRoot = contentRoot;
        options.skeleton = skeleton;
        options.loadSkeleton = [&](const std::filesystem::path &dependency) {
            smLib3d::LoadOptions rig;
            rig.role = smLib3d::ImportRole::Skeleton;
            rig.migration = smLib3d::MigrationPolicy::ReadOnly;
            rig.migrateTextures = false;
            rig.contentRoot = contentRoot;
            return std::make_shared<const smLib3d::Model>(smLib3d::Load(dependency, rig).asset);
        };
        smLib3d::LoadResult loaded;
        try
        {
            loaded = smLib3d::Load(model, options);
        }
        catch (const smLib3d::Error &error)
        {
            // A same-stem SMB is only a guess; some meshes are rigid or use another rig.
            if (!guessedSkeleton) throw;
            std::cerr << "load: " << skeleton.filename().string() << " is not this model's skeleton (" << error.what()
                      << "); converted without it\n";
            options.skeleton.clear();
            loaded = smLib3d::Load(model, options);
        }
        for (const auto &diagnostic : loaded.diagnostics) std::cerr << "load: " << diagnostic << "\n";
        if (!native.empty())
        {
            // The game's native SMD/SMB of this source; a bound mesh names its SMB relative to itself.
            native = std::filesystem::absolute(native);
            if (loaded.asset.skeleton)
                loaded.asset.skeletonPath = std::filesystem::absolute(options.skeleton).lexically_relative(native.parent_path()).generic_u8string();
            const auto bytes = smLib3d::Encode(loaded.asset);
            std::ofstream file(native, std::ios::binary);
            file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!file) throw smLib3d::Error("Cannot write " + native.string());
            std::printf("%s: %zu bytes\n", native.string().c_str(), bytes.size());
            return 0;
        }
        const auto source = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));

        smLib3d::GlbExportOptions exportOptions;
        exportOptions.directory = model.parent_path();
        exportOptions.contentRoot = contentRoot;
        exportOptions.toUtf8 = FromLegacy;
        exportOptions.animations = animations;
        if (indexed && animations && !source->Data().animations.empty())
            exportOptions.sceneExtras.push_back({"source_motions", Motions(info, source->Data())});
        if (indexed && !source->Data().meshes.empty())
            exportOptions.sceneExtras.push_back({"source_mesh_groups", Groups(info)});
        if (!animations && !options.skeleton.empty())
        {
            // The mesh binds to this rig by joint names, as the game binds it.
            auto rig = std::filesystem::relative(options.skeleton, contentRoot).generic_string();
            std::string quoted = "\"";
            for (const char c : rig) quoted += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
            exportOptions.sceneExtras.push_back({"source_skeleton", quoted + "\""});
        }
        const auto exported = smLib3d::ExportGlb(source, exportOptions);
        for (const auto &diagnostic : exported.diagnostics) std::cerr << "export: " << diagnostic << "\n";
        if (output.empty()) output = std::filesystem::path(input).replace_extension(".glb").filename();
        std::ofstream file(output, std::ios::binary);
        file.write(reinterpret_cast<const char *>(exported.bytes.data()), static_cast<std::streamsize>(exported.bytes.size()));
        if (!file) throw smLib3d::Error("Cannot write " + output.string());

        if (!verify && compare.empty() && !check)
        {
            std::printf("%s: %zu bytes\n", output.string().c_str(), exported.bytes.size());
            return 0;
        }
        // The export must re-import without loss of gameplay data; --compare checks
        // a GLB re-exported by an authoring tool instead.
        std::vector<std::uint8_t> candidate = exported.bytes;
        if (!compare.empty())
        {
            std::ifstream edited(compare, std::ios::binary);
            candidate.assign(std::istreambuf_iterator<char>(edited), std::istreambuf_iterator<char>());
            if (candidate.empty()) throw smLib3d::Error("Cannot read " + compare.string());
        }
        const auto reimported = std::make_shared<const smLib3d::Model>(smLib3d::ImportGlb(candidate, {}, role));
        const auto &a = source->Data();
        const auto &b = reimported->Data();
        std::size_t triangles = 0;
        for (const auto &mesh : a.meshes) triangles += mesh.indices.size() / 3;
        std::printf("%s: %zu nodes, %zu meshes, %zu triangles, %zu materials, %zu lights, %zu clips",
            output.string().c_str(), a.nodes.size(), a.meshes.size(), triangles, a.materials.size(), b.lights.size(), a.animations.size());
        if (!a.animations.empty() && !b.animations.empty())
            std::printf(", timeline %.0f ticks (re-import %.0f)", std::ceil(a.animations[0].duration * 4800),
                std::ceil(b.animations[0].duration * 4800));
        std::printf(", %zu motion ranges, %zu bytes\n", b.sourceMotionRanges.size(), exported.bytes.size());
        const auto deviation = SkinDeviation(source, reimported);
        std::printf("skinned vertex deviation: max %.4f, mean %.4f world units over %zu frames; %zu frames above 1 unit, %zu unpaired triangles",
            deviation.maximum, deviation.mean, deviation.frames, deviation.outliers.size(), deviation.unpaired);
        for (std::size_t i = 0; i < deviation.outliers.size() && i < 12; ++i)
            std::printf("%s%zu (%.2f)", i ? ", " : ": ", deviation.outliers[i].first, deviation.outliers[i].second);
        std::printf("\n");
        const bool semantics = CompareSemantics(a, b);
        if (check)
        {
            const bool timeline = a.animations.empty() || !animations ||
                (!b.animations.empty() && std::ceil(a.animations[0].duration * 4800) == std::ceil(b.animations[0].duration * 4800));
            const bool ranges = !animations || a.sourceMotionRanges.size() == b.sourceMotionRanges.size();
            if (!semantics || !timeline || !ranges || deviation.unpaired || deviation.maximum > *check)
            {
                std::fprintf(stderr, "PristonGlbExport: check failed (semantics %d, timeline %d, motion ranges %d, deviation %.4f > %.4f or unpaired)\n",
                    semantics, timeline, ranges, deviation.maximum, *check);
                return 1;
            }
        }
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "PristonGlbExport: " << error.what() << "\n";
        return 1;
    }
}
