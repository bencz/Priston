#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include "game/world/Stage.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderMath.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { return 0; }
#endif

namespace
{
void Require(bool ok, const char* message)
{
    if(!ok) throw std::runtime_error(message);
}

void MaterialVisibilityAndCells()
{
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    asset.materials.resize(2);
    for (auto &material : asset.materials)
    {
        material.model = smLib3d::MaterialModel::Priston;
        material.blend = smLib3d::BlendMode::Alpha;
    }
    asset.meshes.resize(1);
    auto &source = asset.meshes[0];
    for (int offset : {0, 2048})
    {
        source.positions.push_back({double(offset), 0, 0});
        source.positions.push_back({double(offset + 32), 0, 0});
        source.positions.push_back({double(offset), 0, 32});
    }
    source.indices = {0,1,2,3,4,5};
    source.primitives = {{0,6,0}};
    auto model = std::make_shared<const smLib3d::Model>(asset);
    Priston::Render::StageMesh mesh;
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches().size() == 2,
        "solid alpha-coded terrain still groups distant torch receivers together");
    Require(mesh.Batches()[0].boundsMax[0] == 32 && mesh.Batches()[1].boundsMin[0] == 2048,
        "Spatial terrain batches retained map-wide bounds for light selection");
    asset.materials[0].baseColor.w = 1 - double(0.2f);
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches()[0].descriptor.writesDepth,
        "Authored float transparency at 0.2 changed the depth-write boundary");
    asset.materials[0].baseColor.w = 1;
    asset.materials[0].surfaceFlags |= smLib3d::SurfaceRenderLatter;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Batches().size() == 1 &&
        mesh.Batches()[0].descriptor.renderLatter,
        "Late terrain surfaces lost their surface flag or were regrouped into local opaque cells");
    asset.materials[0].surfaceFlags &= ~smLib3d::SurfaceRenderLatter;
    // Pilai's light column is a lamp surface over black: writing depth erased the
    // scenery drawn behind it afterwards, leaving the sky visible through it.
    for (const auto blend : {smLib3d::BlendMode::Color, smLib3d::BlendMode::Shadow, smLib3d::BlendMode::Lamp,
        smLib3d::BlendMode::Add, smLib3d::BlendMode::InverseShadow})
    {
        asset.materials[0].blend = blend;
        model = std::make_shared<const smLib3d::Model>(asset);
        Require(mesh.BuildFromAsset(model, {}) && mesh.Batches().size() == 1 &&
            !mesh.Batches()[0].descriptor.writesDepth && mesh.Batches()[0].descriptor.latePass &&
            !Priston::Render::BatchCastsShadow(mesh.Batches()[0]),
            "A glow or mask surface writes depth and can erase the scenery behind it");
    }
    asset.materials[0].blend = smLib3d::BlendMode::Alpha;
    source.primitives = {{0,3,0},{3,3,1}};
    asset.materials[1].renderFlags = sMATS_SCRIPT_NOTVIEW;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) && mesh.Indices().size() == 3,
        "collision-only wall entered color/shadow geometry");
    Priston::World::Stage collision(model, {});
    Require(collision.GetFloorHeight(2052*fONE,0,4*fONE,64*fONE) == 0,
        "render filtering removed the hidden wall's collision data");
    Require(mesh.BuildFromAsset(model, {}, 0) && mesh.Indices().size() == 6,
        "explicit collision debug visibility did not restore hidden geometry");
    asset.textures.resize(1);
    asset.textures[0].path = "field/forever-fall/";
    source.uvSets.resize(1);
    source.uvSets[0].resize(source.positions.size());
    asset.materials[0].textures.resize(1);
    asset.materials[0].textures[0].texture = 0;
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) &&
        Priston::Render::ResolveAssetBatchTexture(mesh.Batches()[0], 0, 0) == nullptr,
        "Directory-only terrain placeholder became a drawable missing-texture surface");
    asset.textures[0].path += "missing.bmp";
    model = std::make_shared<const smLib3d::Model>(asset);
    Require(mesh.BuildFromAsset(model, {}) &&
        Priston::Render::ResolveAssetBatchTexture(mesh.Batches()[0], 0, 0) != nullptr,
        "An ordinary unresolved image lost the existing missing-texture policy");
}

// Sparse native cells merge into 2048-unit cells; classic cells stay separate.
void SparseNativeCellsMerge()
{
    const auto cells = [](smLib3d::MaterialModel model) {
        smLib3d::Asset asset;
        asset.kind = smLib3d::AssetKind::Stage;
        asset.materials.resize(1);
        asset.materials[0].model = model;
        asset.materials[0].alphaMode = smLib3d::AlphaMode::Opaque;
        asset.meshes.resize(1);
        auto &mesh = asset.meshes[0];
        for (int cell = 0; cell < 4; ++cell)
        {
            const auto base = static_cast<smLib3d::Index>(mesh.positions.size());
            const double x = cell * 512.0 + 100;
            mesh.positions.insert(mesh.positions.end(), {{x, 0, 100}, {x + 32, 0, 100}, {x, 0, 132}});
            mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2});
        }
        mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
        Priston::Render::StageMesh stage;
        Require(stage.BuildFromAsset(std::make_shared<const smLib3d::Model>(asset), {}), "Stage build failed");
        return stage.Batches().size();
    };
    Require(cells(smLib3d::MaterialModel::MetallicRoughness) == 1, "Sparse native cells were not merged");
    Require(cells(smLib3d::MaterialModel::Priston) == 4, "Classic stage cells changed");
    std::cout << "Sparse native stage cells merge; classic cells are unchanged" << std::endl;
}

// Floors built from triangles smaller than a 64-unit collision cell stay
// walkable when a step crosses into the next cell.
void FineCollisionAcrossCells()
{
    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Stage;
    asset.materials.resize(1);
    asset.materials[0].model = smLib3d::MaterialModel::Priston;
    asset.meshes.resize(1);
    auto &mesh = asset.meshes[0];
    for (const auto [left, right] : {std::pair{140.0, 191.0}, {192.0, 240.0}})
    {
        const auto base = static_cast<smLib3d::Index>(mesh.positions.size());
        mesh.positions.insert(mesh.positions.end(), {{left, 0, -20}, {right, 0, -20}, {left, 0, 20}, {right, 0, 20}});
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base + 1, base + 3, base + 2});
    }
    mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
    Priston::World::Stage collision(std::make_shared<const smLib3d::Model>(asset), {});
    POINT3D position{185 * fONE, 0, 0}, angle{0, ANGLE_90, 0}, destination{};
    Require(collision.CheckNextMove(&position, &angle, &destination, 16 * fONE, 8 * fONE, 48 * fONE) > 0 &&
        destination.x > 192 * fONE, "A step onto a floor beyond the next 64-unit cell border found no floor");
    std::cout << "Collision queries cover every cell around the character" << std::endl;
}

// A GLB stage of 256-unit quads with every authored surface kind and a lamp.
struct GlbStage
{
    struct Quad { double x, y; int material; };
    std::vector<Quad> quads = {{0, 0, 0}, {0, 60, 2}, {2048, 0, 1}, {4096, 0, 3}, {6144, 0, 4}, {8192, 0, 0}, {8192, 60, 5}};
    std::vector<std::string> materials = {
        R"({"name":"ground"})",
        R"({"name":"grass","extras":{"priston_collision":"none","notes":{"list":[1,2.5e1,{"text":"a\"b\u00e9"}],"none":null},"other":true}})",
        R"({"name":"water","alphaMode":"BLEND","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.4,0.8,0.5]},"extras":{"priston_surface":"water","priston_render":"late"}})",
        R"({"name":"wall","extras":{"priston_render":"hidden"}})",
        R"({"name":"ice","extras":{"priston_surface":"ice"}})",
        R"({"name":"glass","alphaMode":"BLEND","pbrMetallicRoughness":{"baseColorFactor":[1,1,1,0.5]},"extras":{"priston_collision":"none"}})"};
    std::string light = R"({"type":"point","color":[1,0.5,0.25],"intensity":2,"range":300})";
    std::string lampExtras = R"({"priston_lamp_night":true,"priston_lamp_flare":true})";
    std::string groundNodeExtras = R"({"blender_note":"kept"})";
    std::string groundNodeTransform;
    std::string extensionsUsed = R"("KHR_lights_punctual")";
    bool textured = false;

    std::vector<std::uint8_t> Bytes() const
    {
        std::vector<std::uint8_t> bin;
        const auto append = [&bin](const void *data, std::size_t size) {
            bin.insert(bin.end(), static_cast<const std::uint8_t *>(data), static_cast<const std::uint8_t *>(data) + size);
        };
        const std::uint16_t indices[] = {0, 1, 2, 1, 3, 2};
        append(indices, sizeof(indices));
        const float uvs[] = {0, 0, 1, 0, 0, 1, 1, 1};
        const auto uvOffset = bin.size();
        append(uvs, sizeof(uvs));
        const auto png = smLib3d::EncodePng(smLib3d::Image{4, 4, std::vector<std::uint8_t>(64, 188), false});
        const auto pngOffset = bin.size();
        if (textured) append(png.data(), png.size());
        while (bin.size() % 4) bin.push_back(0);
        std::string nodes, meshes, accessors = R"({"bufferView":0,"componentType":5123,"count":6,"type":"SCALAR"})",
            views = R"({"buffer":0,"byteOffset":0,"byteLength":12})", roots;
        const auto uvAccessor = std::to_string(quads.size() + 1);
        for (std::size_t i = 0; i < quads.size(); ++i)
        {
            const auto &quad = quads[i];
            const auto offset = bin.size();
            for (const auto [dx, dz] : {std::pair{0, 0}, {256, 0}, {0, 256}, {256, 256}})
            {
                // glTF +Z is game -Z: the quads cover game z 0..256.
                const float position[] = {float(quad.x + dx), float(quad.y), float(-dz)};
                append(position, sizeof(position));
            }
            const auto n = std::to_string(i);
            nodes += R"({"mesh":)" + n + (i == 0 ? groundNodeTransform + R"(,"extras":)" + groundNodeExtras : "") + "},";
            meshes += (i ? "," : "") + std::string(R"({"primitives":[{"attributes":{"POSITION":)") + std::to_string(i + 1) +
                (textured ? ",\"TEXCOORD_0\":" + uvAccessor + ",\"TEXCOORD_1\":" + uvAccessor : std::string()) +
                R"(},"indices":0,"material":)" + std::to_string(quad.material) + "}]}";
            accessors += R"(,{"bufferView":)" + std::to_string(i + 1) + R"(,"componentType":5126,"count":4,"type":"VEC3","min":[)" +
                std::to_string(quad.x) + "," + std::to_string(quad.y) + ",-256],\"max\":[" + std::to_string(quad.x + 256) + "," +
                std::to_string(quad.y) + ",0]}";
            views += R"(,{"buffer":0,"byteOffset":)" + std::to_string(offset) + R"(,"byteLength":48})";
            roots += n + ",";
        }
        accessors += R"(,{"bufferView":)" + std::to_string(quads.size() + 1) + R"(,"componentType":5126,"count":4,"type":"VEC2"})";
        views += R"(,{"buffer":0,"byteOffset":)" + std::to_string(uvOffset) + R"(,"byteLength":32})";
        std::string images;
        if (textured)
        {
            views += R"(,{"buffer":0,"byteOffset":)" + std::to_string(pngOffset) + R"(,"byteLength":)" + std::to_string(png.size()) + "}";
            images = R"("images":[{"bufferView":)" + std::to_string(quads.size() + 2) +
                R"(,"mimeType":"image/png"}],"textures":[{"source":0}],)";
        }
        const auto lamps = std::to_string(quads.size());
        nodes += R"({"name":"lamps","translation":[1000,0,0],"children":[)" + std::to_string(quads.size() + 1) + "]}," +
            R"({"name":"lamp","translation":[100,50,-30],"extensions":{"KHR_lights_punctual":{"light":0}},"extras":)" + lampExtras + "}";
        std::string materialList;
        for (std::size_t i = 0; i < materials.size(); ++i) materialList += (i ? "," : "") + materials[i];
        std::string json = R"({"asset":{"version":"2.0"},"extensionsUsed":[)" + extensionsUsed + "],"
            R"("extensions":{"KHR_lights_punctual":{"lights":[)" + light + "]}},"
            R"("scene":0,"scenes":[{"nodes":[)" + roots + lamps + "]}],"
            R"("nodes":[)" + nodes + "],\"meshes\":[" + meshes + "],\"materials\":[" + materialList + "]," + images +
            R"("accessors":[)" + accessors + "],\"bufferViews\":[" + views + "],"
            R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + "}]}";
        while (json.size() % 4) json += ' ';
        std::vector<std::uint8_t> glb;
        const auto word = [&glb](std::uint32_t value) { for (int shift = 0; shift < 32; shift += 8) glb.push_back(std::uint8_t(value >> shift)); };
        word(0x46546C67); word(2); word(std::uint32_t(28 + json.size() + bin.size()));
        word(std::uint32_t(json.size())); word(0x4E4F534A);
        glb.insert(glb.end(), json.begin(), json.end());
        word(std::uint32_t(bin.size())); word(0x004E4942);
        glb.insert(glb.end(), bin.begin(), bin.end());
        return glb;
    }
};

void RequireRejected(const GlbStage &stage, const char *expected, smLib3d::ImportRole role = smLib3d::ImportRole::Stage)
{
    try
    {
        smLib3d::ImportGlb(stage.Bytes(), {}, role);
    }
    catch (const smLib3d::Error &error)
    {
        if (std::string(error.what()).find(expected) != std::string::npos) return;
        throw std::runtime_error(std::string("GLB rejected for another reason: ") + error.what());
    }
    throw std::runtime_error(std::string("GLB was not rejected: ") + expected);
}

// Collision, water, ice, hidden walls and draw order come from typed material
// extras; point lights are the stage's dynamic lamps.
void GlbStageSemantics()
{
    const GlbStage stage;
    const auto asset = smLib3d::ImportGlb(stage.Bytes(), {}, smLib3d::ImportRole::Stage);
    const auto &materials = asset.materials;
    Require(materials.size() == 6 && materials[0].surfaceFlags == smLib3d::SurfaceSolid && materials[0].renderFlags == 0,
        "An unmarked GLB material is not solid ground");
    Require(materials[1].surfaceFlags == 0, "priston_collision none kept collision");
    Require(materials[2].surfaceFlags == (smLib3d::SurfaceWater | smLib3d::SurfaceRenderLatter),
        "A GLB water surface is not passable, late water");
    Require(materials[3].surfaceFlags == smLib3d::SurfaceSolid && materials[3].renderFlags == smLib3d::RenderHidden,
        "A hidden GLB surface is not a solid invisible wall");
    Require(materials[4].surfaceFlags == (smLib3d::SurfaceSolid | smLib3d::SurfaceIce), "A GLB ice surface is not solid ice");
    Require(asset.lights.size() == 1, "The GLB lamp was not imported");
    const auto &lamp = asset.lights.front();
    Require(lamp.flags == (smLib3d::LightDynamic | smLib3d::LightNight | smLib3d::LightLens) &&
        lamp.position.x == 1100 && lamp.position.y == 50 && lamp.position.z == 30 &&
        lamp.color.x == 2 && lamp.color.y == 1 && lamp.color.z == 0.5 && lamp.range * 256 == 300,
        "The GLB lamp lost its world position, color, range or flags");
    Require(lamp.radius == 0, "A GLB lamp without priston_lamp_radius is not a point");

    // A photometric lamp keeps glTF's candela and its emitting sphere through
    // the native format and GLB export.
    GlbStage photometric;
    photometric.lampExtras = R"({"priston_lamp_photometric":true,"priston_lamp_radius":12})";
    const auto bright = smLib3d::ImportGlb(photometric.Bytes(), {}, smLib3d::ImportRole::Stage);
    const auto lampMatches = [](const smLib3d::Light &light) {
        return light.flags == (smLib3d::LightDynamic | smLib3d::LightPhotometric) && light.radius == 12 &&
            light.color.x == 2 && light.color.y == 1 && light.color.z == 0.5 && light.range * 256 == 300;
    };
    Require(bright.lights.size() == 1 && lampMatches(bright.lights.front()),
        "The photometric GLB lamp lost its flag, candela or radius");
    const auto stored = smLib3d::Decode(smLib3d::Encode(bright));
    Require(stored.lights.size() == 1 && lampMatches(stored.lights.front()),
        "The native format lost a photometric lamp's flag or radius");
    const auto exportedLamp = smLib3d::ImportGlb(
        smLib3d::ExportGlb(std::make_shared<const smLib3d::Model>(bright)).bytes, {}, smLib3d::ImportRole::Stage);
    Require(exportedLamp.lights.size() == 1 && lampMatches(exportedLamp.lights.front()),
        "GLB export did not write back a photometric lamp's flag or radius");

    // glTF winds front faces counter-clockwise under a positive determinant.
    // The Z reflection into the game world makes them the game's clockwise
    // front faces without reordering; a mirrored placement is reordered.
    Require(asset.meshes[0].indices == std::vector<smLib3d::Index>{0, 1, 2, 1, 3, 2},
        "An unmirrored GLB changed the order of its front faces");
    Require(asset.meshes[0].normals[0].y == 1 && asset.meshes[0].positions[2].z == 256,
        "Generated flat normals do not face the glTF counter-clockwise front, or Z was not reflected");
    // Vertices are numbered by first use, so compare which way each triangle
    // faces: the mirrored node keeps its positions and reverses every triangle.
    const auto facing = [](const smLib3d::Mesh &mesh) {
        std::vector<bool> up;
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3)
        {
            const auto &a = mesh.positions[mesh.indices[i]];
            const auto &b = mesh.positions[mesh.indices[i + 1]];
            const auto &c = mesh.positions[mesh.indices[i + 2]];
            up.push_back(smLib3d::Cross(b - a, c - a).y > 0);
        }
        return up;
    };
    auto mirrored = stage;
    mirrored.groundNodeTransform = R"(,"scale":[1,1,-1])";
    auto reversed = facing(asset.meshes[0]);
    reversed.flip();
    Require(facing(smLib3d::ImportGlb(mirrored.Bytes(), {}, smLib3d::ImportRole::Stage).meshes[0]) == reversed,
        "A mirrored GLB node kept its counter-clockwise front faces");

    const auto model = std::make_shared<const smLib3d::Model>(asset);
    Priston::World::Stage collision(model, {});
    Require(collision.GetFloorHeight(64*fONE, 0, 64*fONE, 64*fONE) == 0, "Solid GLB ground has no floor");
    Require(collision.GetFloorHeight((2048+64)*fONE, 0, 64*fONE, 64*fONE) == Priston::World::Stage::noHeight,
        "Passable GLB grass became a floor");
    Require(collision.GetFloorHeight((4096+64)*fONE, 0, 64*fONE, 64*fONE) == 0, "A hidden GLB wall lost its collision");
    Require(collision.GetFloorHeight((6144+64)*fONE, 0, 64*fONE, 64*fONE) == 0, "GLB ice is not walkable");
    const auto waterAt = [&collision](int x) {
        POINT3D position{(x + 128)*fONE, 0, 128*fONE}, angle{}, destination{};
        Require(collision.CheckNextMove(&position, &angle, &destination, 4*fONE, 8*fONE, 48*fONE) > 0,
            "Movement across GLB ground failed");
        return collision.WaterHeight();
    };
    Require(waterAt(0) == 60*fONE, "Movement did not report the GLB water surface");
    Require(waterAt(8192) == Priston::World::Stage::noHeight, "Translucent passable GLB glass became water");
    Priston::Render::StageMesh mesh;
    Require(mesh.BuildFromAsset(model, {}) && mesh.Indices().size() == 6 * 6,
        "A hidden GLB wall entered color/shadow geometry");

    auto variant = stage;
    variant.materials[0] = R"({"name":"ground","extras":{"priston_colision":"none"}})";
    RequireRejected(variant, "priston_colision is not a material property");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_collision":"maybe"}})";
    RequireRejected(variant, "priston_collision must be one of \"solid\", \"none\"");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_surface":"water","priston_collision":"solid"}})";
    RequireRejected(variant, "a water surface cannot be solid");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_render":"hidden","priston_collision":"none"}})";
    RequireRejected(variant, "a hidden surface must be solid");
    variant = stage;
    variant.groundNodeExtras = R"({"priston_collision":"none"})";
    RequireRejected(variant, "priston_collision is not a node property");
    variant = stage;
    variant.lampExtras = R"({"priston_lamp_night":"yes"})";
    RequireRejected(variant, "priston_lamp_night must be true or false");
    variant = stage;
    variant.light = R"({"type":"spot","range":300})";
    RequireRejected(variant, "must be a point light");
    variant.light = R"({"type":"point"})";
    RequireRejected(variant, "needs a finite range");
    variant = stage;
    variant.lampExtras = R"({"priston_lamp_radius":300})";
    RequireRejected(variant, "needs a priston_lamp_radius from zero to below its range");
    variant.lampExtras = R"({"priston_lamp_radius":-1})";
    RequireRejected(variant, "needs a priston_lamp_radius from zero to below its range");
    RequireRejected(stage, "belongs in a stage file", smLib3d::ImportRole::Model);
    variant = stage;
    variant.materials[0] = R"({"name":"ground","extras":{"priston_lightmap":0}})";
    RequireRejected(variant, "priston_lightmap names a missing texture");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_lightmap_texcoord":1}})";
    RequireRejected(variant, "priston_lightmap_texcoord needs priston_lightmap");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_lightmap":"0"}})";
    variant.textured = true;
    RequireRejected(variant, "priston_lightmap must be a non-negative integer");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_lightmap":0}})";
    const auto lit = smLib3d::ImportGlb(variant.Bytes(), {}, smLib3d::ImportRole::Stage);
    const auto &binding = lit.materials[0].textures.front();
    Require(lit.materials[0].textures.size() == 1 && binding.semantic == smLib3d::TextureSemantic::Lightmap &&
        binding.uvSet == 1 && lit.textures[binding.texture].colorSpace == smLib3d::ColorSpace::Srgb,
        "A GLB lightmap is not an sRGB binding on the second UV set");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_height":0}})";
    RequireRejected(variant, "priston_height needs a positive priston_height_scale");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_height_scale":0.05}})";
    RequireRejected(variant, "priston_height_scale and priston_height_channel need priston_height");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_height":0,"priston_height_scale":0.05,"priston_height_channel":4}})";
    RequireRejected(variant, "priston_height_channel must be 0..3");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_height":0,"priston_height_scale":0.75}})";
    RequireRejected(variant, "Invalid height map depth");
    variant.materials[0] = R"({"name":"ground","pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":1}},)"
        R"("extras":{"priston_height":0,"priston_height_scale":0.05,"priston_height_channel":2}})";
    auto relief = smLib3d::ImportGlb(variant.Bytes(), {}, smLib3d::ImportRole::Stage);
    const auto &height = relief.materials[0].textures.back();
    Require(relief.materials[0].textures.size() == 2 && height.semantic == smLib3d::TextureSemantic::Height &&
        height.uvSet == 1 && height.channel == 2 && relief.textures[height.texture].colorSpace == smLib3d::ColorSpace::Linear &&
        relief.materials[0].heightScale == 0.05,
        "A GLB height map is not a linear binding through the base color's coordinates with its channel and depth");
    relief.materials[0].textures.front().scale = {2, 2};
    bool rejected = false;
    try { smLib3d::Model model(relief); }
    catch (const smLib3d::Error &error)
    {
        rejected = std::string(error.what()).find("must share its texture transform") != std::string::npos;
    }
    Require(rejected, "Parallax accepted maps on the height map's UV set with another texture transform");
    relief.materials[0].textures.front().scale = {1, 1};
    const auto exported = smLib3d::ExportGlb(std::make_shared<const smLib3d::Model>(relief));
    const auto reimported = smLib3d::ImportGlb(exported.bytes, {}, smLib3d::ImportRole::Stage);
    const auto ground = std::find_if(reimported.materials.begin(), reimported.materials.end(),
        [](const smLib3d::Material &material) { return material.name == "ground"; });
    Require(ground != reimported.materials.end() && std::abs(ground->heightScale - 0.05) < 1e-8 &&
        ground->textures.back().semantic == smLib3d::TextureSemantic::Height && ground->textures.back().channel == 2 &&
        ground->textures.back().uvSet == 1, "GLB export did not write back the height map, its channel or its depth");

    // Material layers: clearcoat, sheen and diffuse transmission with their
    // maps and channels, and subsurface scattering from the extras; they
    // survive GLB export and the binary codec.
    variant = stage;
    variant.textured = true;
    variant.extensionsUsed = R"("KHR_lights_punctual","KHR_materials_clearcoat","KHR_materials_sheen",)"
        R"("KHR_materials_diffuse_transmission")";
    variant.materials[0] = R"({"name":"ground","pbrMetallicRoughness":{"baseColorTexture":{"index":0}},"extensions":{)"
        R"("KHR_materials_clearcoat":{"clearcoatFactor":0.8,"clearcoatRoughnessFactor":0.1,"clearcoatTexture":{"index":0},)"
        R"("clearcoatNormalTexture":{"index":0,"scale":0.5}},)"
        R"("KHR_materials_sheen":{"sheenColorFactor":[0.5,0.2,0.1],"sheenRoughnessFactor":0.6,)"
        R"("sheenRoughnessTexture":{"index":0}},)"
        R"("KHR_materials_diffuse_transmission":{"diffuseTransmissionFactor":0.3,)"
        R"("diffuseTransmissionColorFactor":[1,0.5,0.25],"diffuseTransmissionColorTexture":{"index":0}}},)"
        R"("extras":{"priston_subsurface":[0.4,0.15,0.1]}})";
    const auto checkLayers = [](const smLib3d::Asset &asset, const char *message) {
        const auto ground = std::find_if(asset.materials.begin(), asset.materials.end(),
            [](const smLib3d::Material &material) { return material.name == "ground"; });
        Require(ground != asset.materials.end(), message);
        const auto &layers = ground->layers;
        const auto same = [](double a, double b) { return std::abs(a - b) < 1e-6; };
        Require(same(layers.clearcoat, 0.8) && same(layers.clearcoatRoughness, 0.1) &&
            same(layers.clearcoatNormalScale, 0.5) && same(layers.sheenColor.x, 0.5) && same(layers.sheenColor.z, 0.1) &&
            same(layers.sheenRoughness, 0.6) && same(layers.diffuseTransmission, 0.3) &&
            same(layers.diffuseTransmissionColor.y, 0.5) && same(layers.subsurface.x, 0.4) &&
            same(layers.subsurface.z, 0.1), message);
        const auto find = [&](smLib3d::TextureSemantic semantic) {
            return std::find_if(ground->textures.begin(), ground->textures.end(),
                [&](const smLib3d::TextureBinding &binding) { return binding.semantic == semantic; });
        };
        const auto coat = find(smLib3d::TextureSemantic::Clearcoat);
        const auto coatNormal = find(smLib3d::TextureSemantic::ClearcoatNormal);
        const auto sheen = find(smLib3d::TextureSemantic::SheenRoughness);
        const auto color = find(smLib3d::TextureSemantic::DiffuseTransmissionColor);
        Require(coat != ground->textures.end() && coat->channel == 0 && coatNormal != ground->textures.end() &&
            sheen != ground->textures.end() && sheen->channel == 3 && color != ground->textures.end() &&
            asset.textures[color->texture].colorSpace == smLib3d::ColorSpace::Srgb &&
            asset.textures[sheen->texture].colorSpace == smLib3d::ColorSpace::Linear, message);
    };
    const auto layered = smLib3d::ImportGlb(variant.Bytes(), {}, smLib3d::ImportRole::Stage);
    checkLayers(layered, "GLB material layers were not imported with their maps and channels");
    const auto layeredModel = std::make_shared<const smLib3d::Model>(layered);
    checkLayers(smLib3d::ImportGlb(smLib3d::ExportGlb(layeredModel).bytes, {}, smLib3d::ImportRole::Stage),
        "GLB export did not write back the material layers");
    checkLayers(smLib3d::Decode(smLib3d::Encode(layered)), "The binary codec lost the material layers");
    // Layer maps take the stages the core maps leave free.
    Priston::Render::StageMesh layeredMesh;
    Require(layeredMesh.BuildFromAsset(layeredModel, {}), "The layered stage mesh failed");
    const auto batch = std::find_if(layeredMesh.Batches().begin(), layeredMesh.Batches().end(),
        [](const Priston::Render::MeshBatch &candidate) { return candidate.descriptor.clearcoat > 0.0f; });
    Require(batch != layeredMesh.Batches().end() && batch->descriptor.layerStages[0] == 1 &&
        batch->descriptor.layerStages[2] == 2 && batch->descriptor.layerStages[4] == 3 &&
        batch->descriptor.layerStages[6] == 4 && batch->descriptor.layerStages[1] == -1 &&
        batch->descriptor.subsurface[0] == 0.4f, "Layer maps did not take the free stages in binding order");
    auto unlit = variant;
    unlit.extensionsUsed += R"(,"KHR_materials_unlit")";
    unlit.materials[0] = R"({"name":"ground","extensions":{"KHR_materials_unlit":{},)"
        R"("KHR_materials_clearcoat":{"clearcoatFactor":1}}})";
    RequireRejected(unlit, "is unlit and has clearcoat, sheen or diffuse transmission");
    variant.materials[0] = R"({"name":"ground","extras":{"priston_subsurface":[0.4,0.1]}})";
    RequireRejected(variant, "priston_subsurface must be an array of numbers in groups of 3");
    variant.materials[0] = R"({"name":"ground","extensions":{"KHR_materials_sheen":{"sheenColorFactor":[2,0,0]}}})";
    RequireRejected(variant, "Invalid material layer parameters");
    std::cout << "GLB stages: typed surface extras, lamps, lightmaps, height maps and material layers verified\n";
}

void AuthoredModelLighting()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.nodes[0].joint = true;
    asset.materials.resize(1);
    asset.materials[0].model = smLib3d::MaterialModel::Priston;
    asset.meshes.resize(1);
    auto &source = asset.meshes[0];
    source.node = 0;
    source.positions = {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}};
    source.normals.assign(3, {0, 1, 0});
    source.colors.assign(3, {0.2, 0.4, 0.6, 1});
    source.indices = {0, 1, 2};
    source.primitives = {{0, 3, 0}};
    source.skin.assign(3, {0, 1});
    source.influences = {{0, 1}};
    source.vertexLighting = smLib3d::VertexLighting::PristonEndpoint;
    source.lightingVectors.assign(3, {0, 70, 0});
    const POINT3D light = {0, 256, 0};
    auto model = std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset)));
    smLib3d::Pose pose(model);
    Priston::Render::ActorFrameMesh mesh;
    mesh.InitializeAsset(model, {});
    mesh.UpdateAssetPose(pose, &light);
    const auto first = mesh.Vertices()[0];
    Require(first.light[0] == 238 && first.light[1] == 229 && first.light[2] == 217 && first.light[3] == 255,
        "Authored vector magnitude, RGB order or endpoint lighting was lost");
    const auto root = Priston::Render::BuildModelTransform({10000, 20000, 30000}, {}, 2);
    pose.SetRootTransform(root);
    mesh.UpdateAssetPose(pose, &light, 2);
    Require(std::equal(std::begin(first.light), std::end(first.light), mesh.Vertices()[0].light) &&
        mesh.Vertices()[0].ny == 1,
        "Presentation scale/translation changed base lighting or normalized shading normals");
    auto deformation = root;
    deformation(1, 1) *= 2;
    pose.SetNodeWorldTransform(0, deformation);
    mesh.UpdateAssetPose(pose, &light, 2);
    Require(mesh.Vertices()[0].light[0] == 366 && mesh.Vertices()[0].light[1] == 348 &&
        mesh.Vertices()[0].light[2] == 325,
        "Animated scale or authored light overflow was discarded");
    source.vertexLighting = smLib3d::VertexLighting::PristonVector;
    model = std::make_shared<const smLib3d::Model>(asset);
    smLib3d::Pose vectorPose(model);
    vectorPose.SetRootTransform(root);
    vectorPose.SetNodeWorldTransform(0, deformation);
    mesh.InitializeAsset(model, {});
    mesh.UpdateAssetPose(vectorPose, &light, 2);
    Require(mesh.Vertices()[0].light[0] == 257 && mesh.Vertices()[0].light[1] == 257 &&
        mesh.Vertices()[0].light[2] == 257,
        "Ordinary source vectors incorrectly followed the bone deformation");
    for (const auto material : {smLib3d::MaterialModel::MetallicRoughness, smLib3d::MaterialModel::Unlit})
    {
        asset.materials[0].model = material;
        model = std::make_shared<const smLib3d::Model>(asset);
        mesh.InitializeAsset(model, {});
        mesh.UpdateAssetPose(smLib3d::Pose(model), &light);
        Require(mesh.Vertices()[0].light[0] == 51 && mesh.Vertices()[0].light[1] == 102 &&
            mesh.Vertices()[0].light[2] == 153,
            "Priston authored lighting overwrote PBR/unlit vertex colors");
    }
}

int propDraws = 0;
int DrawProp(Priston::World::StageObject* object, const POINT3D* camera, const POINT3D*, std::uint32_t)
{
    Require(object && object->Model() && camera->x == -15000 * fONE,
        "stage prop draw lost its object/camera");
    ++propDraws;
    return TRUE;
}

void PropSubmission()
{
    Priston::World::StageObjects objects;
    smLib3d::Asset asset;
    asset.animations.push_back({"prop", 8000 / 4800.0, {}, {}});
    auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    Require(objects.Add(model, {}, 1000),
        "prop fixture could not be inserted");
    Priston::World::SetStageObjectRenderCallbacks(&DrawProp, nullptr);
    struct ResetCallback { ~ResetCallback() { Priston::World::SetStageObjectRenderCallbacks(nullptr, nullptr); } } reset;
    objects.Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    objects.Draw(-15000 * fONE, 0, -25000 * fONE, 0, 0, 0);
    Require(propDraws == 2, "stage props still depend on stale software map scanlines");
    Priston::World::StageObject object(model, {}, 1000);
    object.frameTicks = 160;
    object.Advance(1050);
    Require(object.frameTicks == 260, "stage prop animation cadence changed");
    object.frameTicks = 7998;
    object.Advance(1051);
    Require(object.frameTicks == 8000, "stage prop wraps at its inclusive endpoint");
    object.Advance(1052);
    Require(object.frameTicks == 162, "stage prop lost its wrap offset");
    object.Advance(10000);
    Require(object.frameTicks == 160, "stage prop long-gap recovery changed");
    Priston::World::StageObject wrap(model, {}, 0xfffffff0u);
    wrap.frameTicks = 160;
    wrap.Advance(0x10u);
    Require(wrap.frameTicks == 224 && object.frameTicks == 160,
        "clock wrap or shared-model instance clocks changed");
    Priston::World::StageObject fixed(std::make_shared<const smLib3d::Model>(smLib3d::Asset{}), {}, 1000);
    fixed.frameTicks = 160;
    fixed.Advance(1100);
    Require(fixed.frameTicks == 0, "static stage prop invalidates deformation every frame");
}

void AuthoredPropPlacement()
{
    smLib3d::Asset asset;
    asset.origin = {10000, 50, -5000};
    for (double x : {25.0, -70.0})
    {
        smLib3d::Node node;
        node.name = std::to_string(x);
        node.local(0, 3) = x;
        smLib3d::Mesh mesh;
        mesh.node = asset.nodes.size();
        mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        mesh.indices = {0, 1, 2};
        mesh.primitives = {{0, 3, smLib3d::NoIndex}};
        asset.nodes.push_back(node);
        asset.meshes.push_back(mesh);
    }
    Priston::World::StageObject object(std::make_shared<const smLib3d::Model>(std::move(asset)), {}, 0);
    std::vector<smLib3d::Vec3> positions;
    object.Evaluate().Skin(1, positions);
    Require(positions[0].x == 9930 && positions[0].y == 50 && positions[0].z == -5000,
        "stage prop applied its first node's translation to the other meshes");
    object.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9835 && positions[0].y == 50 && positions[0].z == -5000,
        "stage prop scale lost its first-node anchor or double-scaled asset origin");
    auto authored = object.Model()->Data();
    authored.hasAuthoredPivot = true;
    authored.authoredPivot = {-10, 0, 0};
    Priston::World::StageObject explicitPivot(std::make_shared<const smLib3d::Model>(
        smLib3d::Decode(smLib3d::Encode(authored))), {}, 0);
    explicitPivot.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9870 && explicitPivot.Anchor().x == 9990 * fONE,
        "serialized prop reference point was replaced by the first drawable node");

    smLib3d::NodeTrack track;
    track.node = 1;
    track.end = 1;
    track.translations = {{0, {-70, 0, 0}}, {1, {-50, 0, 0}}};
    authored.animations.push_back({"prop", 1,
        {std::make_shared<const smLib3d::NodeTrack>(std::move(track))}, {}});
    Priston::World::StageObject animated(std::make_shared<const smLib3d::Model>(authored), {}, 0);
    animated.frameTicks = 2400;
    animated.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9890 && animated.frameTicks == 2400,
        "prop evaluation changed the game frame or its scaled animation placement");
    animated.frameTicks = -1;
    animated.Evaluate(1).Skin(1, positions);
    Require(positions[0].x == 9940 && animated.frameTicks == -1,
        "negative prop frame resampled animation instead of retaining the current pose");
    animated.frameTicks = 4800;
    animated.Evaluate(2).Skin(1, positions);
    Require(positions[0].x == 9910,
        "explicit prop endpoint looped instead of sampling the final animation pose");
}

void Assets(const std::filesystem::path& root)
{
    std::filesystem::current_path(root);
    for(const char* path : {"field/dungeon/dun-1.smd", "field/dungeon/dun-5.smd",
        "field/castle/castle.smd", "field/Boss/Boss.smd"})
    {
        smLib3d::LoadOptions options;
        options.role = smLib3d::ImportRole::Stage;
        options.migration = smLib3d::MigrationPolicy::ReadOnly;
        options.migrateTextures = false;
        options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
        auto model = std::make_shared<const smLib3d::Model>(smLib3d::Load(path, options).asset);
        unsigned visibleFaces = 0, totalFaces = 0;
        for (const auto &source : model->Data().meshes)
            for (const auto &run : source.primitives)
            {
                totalFaces += static_cast<unsigned>(run.indexCount / 3);
                const auto *material = run.material == smLib3d::NoIndex ? nullptr : &model->Data().materials[run.material];
                if (!material || (material->enabled && !(material->renderFlags & sMATS_SCRIPT_NOTVIEW)))
                    visibleFaces += static_cast<unsigned>(run.indexCount / 3);
            }
        Priston::Render::StageMesh mesh;
        Require(mesh.BuildFromAsset(model, std::filesystem::path(path).parent_path()) && mesh.Indices().size() == visibleFaces * 3,
            "field render mesh does not match its authored visible faces");
        std::cout << path << ": " << visibleFaces << " visible faces, "
            << totalFaces - visibleFaces << " collision-only faces, " << model->Data().lights.size() << " lights\n";
    }
    const char wheel[] = "field/dungeon/dun-1-wheel.ase";
    smLib3d::LoadOptions options;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    auto loaded = smLib3d::Load(wheel, options);
    auto model = std::make_shared<const smLib3d::Model>(std::move(loaded.asset));
    Priston::World::StageObject object(model, "field/dungeon", 0);
    Priston::Render::ActorFrameMesh mesh;
    mesh.InitializeAsset(model, object.Directory());
    object.frameTicks = 160;
    mesh.UpdateAssetPose(object.Evaluate());
    Require(!mesh.Empty(), "dungeon wheel produces no geometry");
    const auto first = mesh.Vertices();
    object.frameTicks = 1600;
    mesh.UpdateAssetPose(object.Evaluate());
    Require(first.size() == mesh.Vertices().size(),
        "dungeon wheel animation changed topology");
    bool moved = false;
    for(std::size_t i = 0; i < first.size(); ++i)
        moved |= first[i].x != mesh.Vertices()[i].x || first[i].y != mesh.Vertices()[i].y ||
            first[i].z != mesh.Vertices()[i].z;
    Require(moved, "dungeon wheel animation is frozen");
    std::cout << wheel << ": loaded, " << first.size() << " animated vertices\n";
}
}

int main(int argc, char** argv)
{
    try
    {
        Priston::InitializeCpuFeatures();
        initSinCos();
        MaterialVisibilityAndCells();
        GlbStageSemantics();
        FineCollisionAcrossCells();
        SparseNativeCellsMerge();
        AuthoredModelLighting();
        PropSubmission();
        AuthoredPropPlacement();
        if(argc == 2) Assets(argv[1]);
    }
    catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    return 0;
}
