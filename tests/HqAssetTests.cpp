#include <smLib3d/Library.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

std::vector<std::uint8_t> Read(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot open fixture: " + path.string());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

bool Near(double a, double b)
{
    return std::abs(a - b) <= 1e-8 * std::max({1.0, std::abs(a), std::abs(b)});
}

bool Near(smLib3d::Vec3 a, smLib3d::Vec3 b)
{
    return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z);
}

void CompareMesh(const smLib3d::Mesh &source, const smLib3d::Mesh &stored)
{
    Require(source.indices == stored.indices, "Triangle indices changed in SMD");
    Require(source.positions.size() == stored.positions.size(), "Vertex count changed in SMD");
    Require(source.normals.size() == source.positions.size() &&
        source.normals.size() == stored.normals.size(), "HQ normals are absent or incomplete");
    Require(!source.uvSets.empty() && source.uvSets.size() == stored.uvSets.size(), "HQ UV sets are absent or changed");
    Require(source.tangents.size() == stored.tangents.size(), "Tangents changed in SMD");
    Require(source.skin.size() == stored.skin.size() &&
        source.influences.size() == stored.influences.size(), "Skin streams changed in SMD");
    for (std::size_t i = 0; i < source.positions.size(); ++i)
    {
        Require(Near(source.positions[i], stored.positions[i]), "Position changed in SMD");
        Require(Near(source.normals[i], stored.normals[i]), "Normal changed in SMD");
        const auto &normal = source.normals[i];
        Require(Near(smLib3d::Dot(normal, normal), 1), "HQ normal is not normalized");
    }
    for (std::size_t set = 0; set < source.uvSets.size(); ++set)
    {
        Require(source.uvSets[set].size() == stored.uvSets[set].size(), "UV stream length changed");
        for (std::size_t i = 0; i < source.uvSets[set].size(); ++i)
            Require(Near(source.uvSets[set][i].x, stored.uvSets[set][i].x) &&
                Near(source.uvSets[set][i].y, stored.uvSets[set][i].y), "UV changed in SMD");
    }
    for (std::size_t i = 0; i < source.tangents.size(); ++i)
    {
        const auto &a = source.tangents[i];
        const auto &b = stored.tangents[i];
        Require(Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z) && Near(a.w, b.w),
            "Tangent direction or handedness changed in SMD");
    }
    for (std::size_t i = 0; i < source.skin.size(); ++i)
        Require(source.skin[i].first == stored.skin[i].first && source.skin[i].count == stored.skin[i].count,
            "Influence range changed in SMD");
    for (std::size_t i = 0; i < source.influences.size(); ++i)
        Require(source.influences[i].joint == stored.influences[i].joint &&
            Near(source.influences[i].weight, stored.influences[i].weight), "Joint or skin weight changed in SMD");
}

void CompareMaterial(const smLib3d::Material &source, const smLib3d::Material &stored)
{
    Require(source.model == stored.model && source.alphaMode == stored.alphaMode &&
        source.blend == stored.blend && source.doubleSided == stored.doubleSided, "Material policy changed in SMD");
    Require(Near(source.baseColor.x, stored.baseColor.x) && Near(source.baseColor.y, stored.baseColor.y) &&
        Near(source.baseColor.z, stored.baseColor.z) && Near(source.baseColor.w, stored.baseColor.w) &&
        Near(source.emissive, stored.emissive) && Near(source.roughness, stored.roughness) &&
        Near(source.metallic, stored.metallic) && Near(source.normalScale, stored.normalScale) &&
        Near(source.occlusionStrength, stored.occlusionStrength) && Near(source.alphaCutoff, stored.alphaCutoff),
        "PBR factors changed in SMD");
    Require(source.textures.size() == stored.textures.size(), "PBR texture binding lost");
    for (std::size_t i = 0; i < source.textures.size(); ++i)
    {
        const auto &a = source.textures[i];
        const auto &b = stored.textures[i];
        Require(a.semantic == b.semantic && a.texture == b.texture && a.uvSet == b.uvSet &&
            a.channel == b.channel && a.wrapS == b.wrapS && a.wrapT == b.wrapT &&
            a.minFilter == b.minFilter && a.magFilter == b.magFilter &&
            Near(a.offset.x, b.offset.x) && Near(a.offset.y, b.offset.y) &&
            Near(a.scale.x, b.scale.x) && Near(a.scale.y, b.scale.y) && Near(a.rotation, b.rotation),
            "Texture semantic, channel, UV transform or sampler changed in SMD");
    }
}

void Check(const std::filesystem::path &path, bool pbr, std::size_t clipCount)
{
    // Import directly: Load(GLB) may legitimately reuse a neighboring SMD cache.
    auto imported = smLib3d::ImportGlb(Read(path));
    auto smdPath = path;
    smdPath.replace_extension(".smd");
    auto persisted = smLib3d::Decode(Read(smdPath));
    Require(imported.meshes.size() == persisted.meshes.size() && !imported.meshes.empty(), "Mesh count changed");
    Require(imported.nodes.size() == persisted.nodes.size(), "Hierarchy count changed");
    Require(imported.materials.size() == persisted.materials.size(), "Material count changed");
    Require(imported.textures.size() == persisted.textures.size(), "Texture count changed");
    for (std::size_t i = 0; i < imported.meshes.size(); ++i)
        CompareMesh(imported.meshes[i], persisted.meshes[i]);
    for (std::size_t i = 0; i < imported.materials.size(); ++i)
        CompareMaterial(imported.materials[i], persisted.materials[i]);
    for (std::size_t i = 0; i < imported.textures.size(); ++i)
    {
        const auto &source = imported.textures[i];
        const auto &stored = persisted.textures[i];
        Require(source.colorSpace == stored.colorSpace, "Texture color space changed");
        const auto a = smLib3d::DecodeImage(source.encodedImage);
        const auto b = smLib3d::DecodeImage(Read(smdPath.parent_path() / stored.path));
        Require(a.width == b.width && a.height == b.height && a.rgba == b.rgba,
            "Migrated PNG pixels differ from embedded GLB image");
    }
    if (pbr)
    {
        bool normal = false, roughness = false, metallic = false;
        for (const auto &material : imported.materials)
            for (const auto &binding : material.textures)
            {
                normal |= binding.semantic == smLib3d::TextureSemantic::Normal;
                roughness |= binding.semantic == smLib3d::TextureSemantic::Roughness && binding.channel == 1;
                metallic |= binding.semantic == smLib3d::TextureSemantic::Metallic && binding.channel == 2;
            }
        Require(normal && roughness && metallic, "PBR fixture must exercise normal and packed G/B roughness/metallic");
        Require(!imported.meshes.front().tangents.empty(), "Normal mapped mesh has no tangent basis");
    }
    Require(imported.animations.size() == clipCount && persisted.animations.size() == clipCount,
        "HQ fixture animation count changed");
    if (clipCount)
    {
        Require(std::any_of(imported.meshes.begin(), imported.meshes.end(), [](const auto &mesh) {
            return std::any_of(mesh.skin.begin(), mesh.skin.end(),
                [](const auto &range) { return range.count > 1; });
        }), "HQ fixture must exercise weighted skinning");
        auto model = std::make_shared<const smLib3d::Model>(std::move(imported));
        auto stored = std::make_shared<const smLib3d::Model>(std::move(persisted));
        auto smbPath = path;
        smbPath.replace_extension(".smb");
        auto skeleton = std::make_shared<const smLib3d::Model>(smLib3d::Decode(Read(smbPath)));
        Require(skeleton->Data().meshes.empty(), "SMB fixture contains mesh data");
        smLib3d::Pose direct(model), converted(stored), bones(skeleton), independent(model);
        const auto rest = independent.World();
        bool moved = false;
        for (std::size_t clip = 0; clip < model->Data().animations.size(); ++clip)
        {
            for (const double fraction : {0.0, 0.25, 0.5, 0.75, 1.0})
            {
                const double time = model->Data().animations[clip].duration * fraction;
                direct.Evaluate(clip, time, false);
                converted.Evaluate(clip, time, false);
                bones.Evaluate(clip, time, false);
                for (std::size_t node = 0; node < model->Data().nodes.size(); ++node)
                {
                    const auto name = model->Data().nodes[node].name;
                    const auto bone = skeleton->FindNode(name);
                    Require(bone != smLib3d::NoIndex, "SMB lost a hierarchy node");
                    for (std::size_t value = 0; value < 16; ++value)
                    {
                        const auto expected = direct.World()[node].values[value];
                        Require(Near(expected, converted.World()[node].values[value]) &&
                            Near(expected, bones.World()[bone].values[value]), "SMD/SMB animated pose diverged from GLB");
                        Require(independent.World()[node].values[value] == rest[node].values[value],
                            "Animation changed another instance");
                        moved |= !Near(expected, rest[node].values[value]);
                    }
                }
                for (std::size_t mesh = 0; mesh < model->Data().meshes.size(); ++mesh)
                {
                    std::vector<smLib3d::Vec3> a, b, na, nb;
                    std::vector<smLib3d::Vec4> ta, tb;
                    direct.Skin(mesh, a, &na, &ta);
                    converted.Skin(mesh, b, &nb, &tb);
                    Require(a.size() == b.size() && na.size() == nb.size() && ta.size() == tb.size(),
                        "Deformed stream sizes differ");
                    for (std::size_t vertex = 0; vertex < a.size(); ++vertex)
                        Require(Near(a[vertex], b[vertex]) && Near(na[vertex], nb[vertex]),
                            "Weighted vertex or animated normal changed after persistence");
                    for (std::size_t vertex = 0; vertex < ta.size(); ++vertex)
                        Require(Near(ta[vertex].x, tb[vertex].x) && Near(ta[vertex].y, tb[vertex].y) &&
                            Near(ta[vertex].z, tb[vertex].z) && Near(ta[vertex].w, tb[vertex].w),
                            "Animated tangent or handedness changed after persistence");
                }
            }
        }
        Require(moved, "HQ animations did not move any node");
    }
    std::cout << path.filename().string() << ": geometry, materials, textures and poses verified\n";
}
}

int main(int argc, char **argv)
{
    try
    {
        Require(argc == 2, "Expected HQ fixture directory");
        const std::filesystem::path root(argv[1]);
        Check(root / "glb/base_basic_pbr.glb", true, 0);
        Check(root / "glb/base_basic_shaded.glb", false, 0);
        Check(root / "animated/Meshy_AI_Frostfang_Orc_Shaman_Stand_Talking_Angry.glb", false, 2);
        const auto knight = root / "Solus_the_knight/Solus_the_knight.glb";
        if (std::filesystem::exists(knight))
            Check(knight, true, 21);
        const auto creature = root / "Mythcreature_round_4/Mythcreature_round_4.glb";
        if (std::filesystem::exists(creature))
            Check(creature, true, 1);
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
