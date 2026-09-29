#include <smLib3d/Library.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

// Inspects a native or original SMD/SMB: container layout, contents, load time
// and the memory its decoded model occupies.
namespace
{
template<class T> std::size_t Bytes(const std::vector<T> &values)
{
    return values.capacity() * sizeof(T);
}

std::size_t MeshBytes(const smLib3d::Mesh &mesh)
{
    std::size_t total = sizeof(mesh) + mesh.name.capacity() + Bytes(mesh.positions) + Bytes(mesh.normals) + Bytes(mesh.tangents) +
        Bytes(mesh.colors) + Bytes(mesh.uvSets) + Bytes(mesh.indices) + Bytes(mesh.primitives) + Bytes(mesh.skin) +
        Bytes(mesh.influences) + Bytes(mesh.lightingVectors) + Bytes(mesh.collisionNormals);
    for (const auto &uv : mesh.uvSets) total += Bytes(uv);
    return total;
}

std::size_t TrackBytes(const smLib3d::NodeTrack &track)
{
    std::size_t total = sizeof(track) + Bytes(track.translations) + Bytes(track.rotations) + Bytes(track.scales) +
        Bytes(track.matrixRotations);
    for (const auto &segment : track.matrixRotations) total += segment.ExtraStorageBytes();
    return total;
}

std::uint64_t Field(const std::vector<std::uint8_t> &bytes, std::size_t offset, std::size_t width)
{
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < width; ++i) value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8 * i);
    return value;
}

int Usage()
{
    std::cerr << "PristonAssetInspect <file.smd|.smb> [--skeleton file.smb] [--stage|--talk] [--content-root dir] [--repeat count]"
        " [--materials]\n";
    return 2;
}

const char *BlendName(smLib3d::BlendMode blend)
{
    static const char *names[] = {"opaque", "alpha", "color", "shadow", "lamp", "add", "inverse-shadow"};
    const auto index = static_cast<std::size_t>(blend);
    return index < std::size(names) ? names[index] : "?";
}

// Materials drawn by at least one primitive, with the rendering state that selects their pass.
void PrintMaterials(const smLib3d::Asset &asset)
{
    std::vector<std::size_t> triangles(asset.materials.size());
    for (const auto &mesh : asset.meshes)
        for (const auto &primitive : mesh.primitives)
            if (primitive.material < triangles.size()) triangles[primitive.material] += primitive.indexCount / 3;
    static const char *models[] = {"priston", "metallic-roughness", "unlit"};
    static const char *alphaModes[] = {"source", "opaque", "mask", "blend"};
    for (std::size_t index = 0; index < asset.materials.size(); ++index)
    {
        if (!triangles[index]) continue;
        const auto &material = asset.materials[index];
        std::printf("  material %zu \"%s\": %zu triangles, %s, blend %s, alpha %s, opacity %.4f, opacity map %d, enabled %d,"
            " two-sided %d, render flags 0x%x, surface flags 0x%x, texture mode %u, clip %u\n", index, material.name.c_str(),
            triangles[index], models[static_cast<std::size_t>(material.model) % 3], BlendName(material.blend),
            alphaModes[static_cast<std::size_t>(material.alphaMode) % 4], material.baseColor.w, material.opacityMap,
            material.enabled, material.doubleSided, material.renderFlags, material.surfaceFlags, material.textureMode,
            material.textureClip);
        for (const auto &binding : material.textures)
        {
            const auto &texture = asset.textures[binding.texture];
            std::printf("    texture %s%s%s, uv set %u, blend operation %u, coordinate effect %u\n", texture.path.c_str(),
                texture.opacityPath.empty() ? "" : " + opacity ", texture.opacityPath.c_str(), static_cast<unsigned>(binding.uvSet),
                binding.blendOperation, binding.coordinateEffect);
        }
        if (!material.animationTextures.empty())
            std::printf("    %zu animation frames every %.3f s, first %s\n", material.animationTextures.size(),
                material.textureFrameSeconds, asset.textures[material.animationTextures.front()].path.c_str());
    }
}
}

int main(int argc, char **argv)
{
    try
    {
        if (argc < 2) return Usage();
        std::filesystem::path input = argv[1], skeleton, contentRoot;
        auto role = smLib3d::ImportRole::Automatic;
        int repeat = 5;
        bool materials = false;
        for (int i = 2; i < argc; ++i)
        {
            const std::string option = argv[i];
            if (option == "--materials") { materials = true; continue; }
            if (option == "--skeleton" && i + 1 < argc) skeleton = argv[++i];
            else if (option == "--content-root" && i + 1 < argc) contentRoot = argv[++i];
            else if (option == "--stage") role = smLib3d::ImportRole::Stage;
            else if (option == "--talk") role = smLib3d::ImportRole::Talk;
            else if (option == "--repeat" && i + 1 < argc) repeat = std::max(1, std::stoi(argv[++i]));
            else return Usage();
        }
        std::ifstream file(input, std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (bytes.empty()) throw smLib3d::Error("Cannot read " + input.string());
        std::printf("%s: %zu bytes\n", input.string().c_str(), bytes.size());
        if (smLib3d::IsVersion2(bytes) && bytes.size() >= 64 + 9 * 32)
        {
            static const char *names[] = {"metadata", "nodes", "meshes", "materials", "textures", "animation", "instances", "lights", "cameras"};
            for (std::size_t i = 0; i < 9; ++i)
            {
                const auto entry = 64 + i * 32;
                std::printf("  chunk %-10s version %llu, %llu bytes%s\n", names[i], static_cast<unsigned long long>(Field(bytes, entry + 4, 4)),
                    static_cast<unsigned long long>(Field(bytes, entry + 16, 8)), Field(bytes, entry + 28, 4) & 1 ? ", zstd" : "");
            }
        }
        else std::printf("  original (version 1) source\n");

        smLib3d::LoadOptions options;
        options.role = role;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.migrateTextures = false;
        options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
        options.contentRoot = contentRoot.empty() ? input.parent_path() : contentRoot;
        options.skeleton = skeleton;
        std::shared_ptr<const smLib3d::Model> rig;
        options.loadSkeleton = [&](const std::filesystem::path &path) {
            if (!rig)
            {
                smLib3d::LoadOptions rigOptions = options;
                rigOptions.skeleton.clear();
                rigOptions.loadSkeleton = nullptr;
                rigOptions.role = smLib3d::ImportRole::Skeleton;
                rig = std::make_shared<const smLib3d::Model>(smLib3d::Load(path, rigOptions).asset);
            }
            return rig;
        };
        std::vector<double> times;
        smLib3d::Asset asset;
        for (int i = 0; i < repeat; ++i)
        {
            const auto started = std::chrono::steady_clock::now();
            asset = smLib3d::Load(input, options).asset;
            times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
        }
        std::sort(times.begin(), times.end());

        std::size_t vertices = 0, triangles = 0, meshBytes = 0, tracks = 0, keys = 0, segments = 0, sourceSegments = 0, animationBytes = 0;
        for (const auto &mesh : asset.meshes)
        {
            vertices += mesh.positions.size();
            triangles += mesh.indices.size() / 3;
            meshBytes += MeshBytes(mesh);
        }
        // A bound model shares its SMB's tracks; count only what it owns.
        const auto &clips = asset.skeleton ? asset.localAnimations : asset.animations;
        for (const auto &clip : clips)
            for (const auto &track : clip.tracks)
            {
                ++tracks;
                keys += track->translations.size() + track->rotations.size() + track->scales.size();
                segments += track->matrixRotations.size();
                for (const auto &segment : track->matrixRotations) sourceSegments += segment.SourceDelta() ? 1 : 0;
                animationBytes += TrackBytes(*track);
            }
        std::printf("  %zu nodes, %zu meshes, %zu vertices, %zu triangles, %zu materials, %zu textures\n", asset.nodes.size(),
            asset.meshes.size(), vertices, triangles, asset.materials.size(), asset.textures.size());
        std::printf("  %zu clips, %zu tracks, %zu keys, %zu rotation segments (%zu source rotations)\n", clips.size(), tracks, keys,
            segments, sourceSegments);
        std::printf("  memory: meshes %.2f MB, animation %.2f MB\n", meshBytes / 1048576.0, animationBytes / 1048576.0);
        std::printf("  load: %.2f ms median, %.2f ms best of %d\n", times[times.size() / 2], times.front(), repeat);
        if (materials) PrintMaterials(asset);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "PristonAssetInspect: " << error.what() << '\n';
        return 1;
    }
}
