#include "render/scene/MeshLod.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/ShadowBatchState.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "core/AngleTables.h"
#include "core/CpuFeatures.h"
#include <smLib3d/Library.h>

#include <meshoptimizer.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

// Link-only game hooks from the legacy mesh translation unit.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

constexpr int kQuads = 48;
constexpr int kCells = 2;
constexpr int kColumns = kQuads * kCells + 1;
constexpr int kRows = kQuads + 1;
constexpr float kSpacing = 4.0f;

enum class Surface { Flat, Rolling, LightPool };

unsigned int VertexIndex(int column, int row)
{
    return static_cast<unsigned int>(row * kColumns + column);
}

// Two terrain cells of 48x48 quads that share the vertices of their seam.
StageMesh MakeTerrain(Surface surface)
{
    std::vector<WorldVertex> vertices;
    for(int row = 0; row < kRows; ++row)
        for(int column = 0; column < kColumns; ++column)
        {
            WorldVertex vertex{};
            vertex.x = column * kSpacing;
            vertex.z = row * kSpacing;
            vertex.y = surface == Surface::Rolling ? 6.0f * std::sin(vertex.x * 0.05f) * std::cos(vertex.z * 0.04f) : 0.0f;
            vertex.ny = 1.0f;
            const float dx = vertex.x - 192.0f, dz = vertex.z - 96.0f;
            const float pool = surface == Surface::LightPool ? std::max(0.0f, 1.0f - (dx * dx + dz * dz) / 10000.0f) : 0.0f;
            const short light = static_cast<short>(96 + 159 * pool);
            vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
            vertex.light[3] = 255;
            vertex.uv[0][0] = vertex.x / 64.0f;
            vertex.uv[0][1] = vertex.z / 64.0f;
            vertices.push_back(vertex);
        }
    std::vector<unsigned int> indices;
    std::vector<MeshBatch> batches;
    for(int cell = 0; cell < kCells; ++cell)
    {
        MeshBatch batch{};
        batch.materialIndex = cell;
        batch.firstIndex = static_cast<unsigned int>(indices.size());
        for(int row = 0; row < kQuads; ++row)
            for(int column = cell * kQuads; column < (cell + 1) * kQuads; ++column)
            {
                const unsigned int a = VertexIndex(column, row), b = VertexIndex(column + 1, row);
                const unsigned int c = VertexIndex(column, row + 1), d = VertexIndex(column + 1, row + 1);
                indices.insert(indices.end(), {a, c, b, b, c, d});
            }
        batch.indexCount = static_cast<unsigned int>(indices.size()) - batch.firstIndex;
        batches.push_back(batch);
    }
    UpdateBatchBounds(batches, vertices, indices);
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "Terrain fixture was rejected");
    return mesh;
}

using Edge = std::pair<unsigned int, unsigned int>;

Edge MakeEdge(unsigned int a, unsigned int b)
{
    return a < b ? Edge{a, b} : Edge{b, a};
}

std::set<Edge> Edges(const std::vector<unsigned int>& indices)
{
    std::set<Edge> edges;
    for(std::size_t triangle = 0; triangle + 2 < indices.size(); triangle += 3)
        for(int corner = 0; corner < 3; ++corner)
            edges.insert(MakeEdge(indices[triangle + corner], indices[triangle + (corner + 1) % 3]));
    return edges;
}

// Every base edge on the cell outline must survive in every level, so adjacent
// cells (and any neighbouring material) keep an identical, crack-free boundary.
std::vector<Edge> OutlineEdges(int cell)
{
    std::vector<Edge> outline;
    const int first = cell * kQuads, last = (cell + 1) * kQuads;
    for(int column = first; column < last; ++column)
    {
        outline.push_back(MakeEdge(VertexIndex(column, 0), VertexIndex(column + 1, 0)));
        outline.push_back(MakeEdge(VertexIndex(column, kQuads), VertexIndex(column + 1, kQuads)));
    }
    for(int row = 0; row < kQuads; ++row)
    {
        outline.push_back(MakeEdge(VertexIndex(first, row), VertexIndex(first, row + 1)));
        outline.push_back(MakeEdge(VertexIndex(last, row), VertexIndex(last, row + 1)));
    }
    return outline;
}

void TestGeneration()
{
    const StageMesh mesh = MakeTerrain(Surface::Rolling);
    const MeshLodInput input = mesh.LodInput();
    Require(input.batches.size() == 2 && !input.batches[0].empty() && !input.batches[1].empty(),
        "Eligible terrain cells were not captured");
    const MeshLodLevels serial = BuildMeshLods(input, nullptr, 1);
    const MeshLodLevels parallel = BuildMeshLods(input, nullptr, 4);
    Require(serial.batches.size() == 2 && parallel.batches.size() == 2, "Level generation lost batches");
    for(std::size_t batch = 0; batch < 2; ++batch)
    {
        const auto& levels = serial.batches[batch];
        Require(levels.count >= 1, "A rolling 4608-triangle cell produced no coarser level");
        Require(levels.count == parallel.batches[batch].count, "Worker count changed the level count");
        std::set<unsigned int> base(input.batches[batch].begin(), input.batches[batch].end());
        std::size_t previous = input.batches[batch].size();
        float previousError = 0.0f;
        for(unsigned int level = 0; level < levels.count; ++level)
        {
            const auto& indices = levels.indices[level];
            Require(indices == parallel.batches[batch].indices[level] &&
                levels.error[level] == parallel.batches[batch].error[level], "Worker count changed a level");
            Require(!indices.empty() && indices.size() % 3 == 0, "A level is not a triangle list");
            Require(static_cast<float>(indices.size()) <= static_cast<float>(previous) * 0.85f,
                "A level did not reduce its predecessor");
            Require(levels.error[level] >= previousError && levels.error[level] <= kMaxLodError,
                "Level errors are not cumulative and bounded");
            for(const unsigned int vertex : indices)
                Require(base.count(vertex) != 0, "A level references a vertex outside its base range");
            const auto edges = Edges(indices);
            for(const Edge& edge : OutlineEdges(static_cast<int>(batch)))
                Require(edges.count(edge) != 0, "A level moved or removed a cell border edge");
            previous = indices.size();
            previousError = levels.error[level];
        }
    }
}

void TestAttributesLimitSimplification()
{
    const auto flat = BuildMeshLods(MakeTerrain(Surface::Flat).LodInput(), nullptr, 2);
    const auto pool = BuildMeshLods(MakeTerrain(Surface::LightPool).LodInput(), nullptr, 2);
    Require(flat.batches[0].count == kMaxBatchLodLevels && flat.batches[0].error[kMaxBatchLodLevels - 1] < 0.25f,
        "A flat, uniformly lit cell was not simplified at negligible error");
    // The pool spans the seam; baked light must make its levels measurably costlier.
    const unsigned int level = std::min(pool.batches[0].count, pool.batches[1].count);
    Require(level >= 1, "The lit cell produced no level");
    Require(pool.batches[0].error[level - 1] > flat.batches[0].error[level - 1] + 0.25f,
        "Baked light did not contribute to the simplification error");
}

void TestApplyAndCancel()
{
    StageMesh mesh = MakeTerrain(Surface::Rolling);
    const unsigned int baseIndices = static_cast<unsigned int>(mesh.Indices().size());
    const auto levels = BuildMeshLods(mesh.LodInput(), nullptr, 2);
    Require(mesh.ApplyLods(levels), "Generated levels were rejected");
    unsigned int expected = baseIndices;
    for(unsigned int level = 0; level < kMaxBatchLodLevels; ++level)
        for(std::size_t batch = 0; batch < mesh.Batches().size(); ++batch)
        {
            const MeshBatch& target = mesh.Batches()[batch];
            if(level >= levels.batches[batch].count)
                continue;
            Require(target.lodCount >= level + 1 && target.lods[level].firstIndex == expected,
                "Levels were not appended level-major in batch order");
            Require(std::equal(levels.batches[batch].indices[level].begin(), levels.batches[batch].indices[level].end(),
                mesh.Indices().begin() + target.lods[level].firstIndex), "A published range lost its indices");
            expected += target.lods[level].indexCount;
        }
    Require(expected == mesh.Indices().size(), "Published index count differs from the levels");
    Require(!mesh.ApplyLods(levels), "Levels were applied twice");
    StageMesh other = MakeTerrain(Surface::Flat);
    MeshLodLevels foreign = levels;
    foreign.vertexCount += 1;
    Require(!other.ApplyLods(foreign), "Levels of a different vertex set were accepted");

    const std::atomic<bool> cancelled{true};
    Require(BuildMeshLods(other.LodInput(), &cancelled, 2).batches.empty(),
        "A cancelled generation produced levels");
}

// Camera at the origin looking along +z with a symmetric perspective scale.
void Perspective(float matrix[16], float scale)
{
    std::fill(matrix, matrix + 16, 0.0f);
    matrix[0] = scale;
    matrix[5] = scale;
    matrix[10] = 1.0f;
    matrix[11] = 1.0f;
    matrix[14] = -1.0f;
}

WorldBatchState LodBatch(float nearZ)
{
    WorldBatchState state;
    MeshBatch& batch = state.geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = -10.0f; batch.boundsMin[1] = -10.0f; batch.boundsMin[2] = nearZ;
    batch.boundsMax[0] = 10.0f; batch.boundsMax[1] = 10.0f; batch.boundsMax[2] = nearZ + 20.0f;
    batch.firstIndex = 0;
    batch.indexCount = 600;
    batch.lods[0] = {600, 300, 0.5f};
    batch.lods[1] = {900, 150, 2.0f};
    batch.lods[2] = {1050, 75, 8.0f};
    batch.lodCount = 3;
    return state;
}

void TestSelection()
{
    float matrix[16];
    Perspective(matrix, 2.0f);
    // 0.5 * 2 * 1000 / 4000 = 0.25 pixels per unit.
    std::vector<WorldBatchState> batches{LodBatch(4000.0f)};
    Require(std::fabs(BatchPixelsPerUnit(batches[0].geometry, matrix, 1000, 800) - 0.25f) < 1.0e-5f,
        "Projected error scale is wrong");
    Require(std::isinf(BatchPixelsPerUnit(LodBatch(0.5f).geometry, matrix, 1000, 800)),
        "A batch reaching the camera plane was given a finite error scale");
    Require(SelectBatchLod(batches[0].geometry, 2.0f) == 2 && SelectBatchLod(batches[0].geometry, 0.1f) == 0,
        "Level selection by error limit is wrong");

    BatchLodState state;
    state.Apply(batches, matrix, 1000, 800, 0.0f);
    // Errors project to 0.125, 0.5 and 2 pixels; only 0.75 px and below may be entered.
    Require(batches[0].lodDrawCount == 2 && batches[0].lodDraws[0].firstIndex == 900 &&
        batches[0].lodDraws[0].dither > 0.0f && batches[0].lodDraws[1].firstIndex == 0 &&
        batches[0].lodDraws[1].dither < 0.0f, "Entering a level did not start a cross-fade from the base");
    unsigned int first = 0, count = 0;
    Require(state.ShadowRange(0, &first, &count) && first == 0 && count == 600,
        "Casters did not keep the finer level during a cross-fade");
    for(int step = 0; step < 3; ++step)
        state.Apply(batches, matrix, 1000, 800, 0.1f);
    Require(batches[0].lodDrawCount == 1 && batches[0].lodDraws[0].firstIndex == 900 &&
        batches[0].lodDraws[0].dither == 0.0f, "A completed cross-fade still dithers");
    Require(state.ShadowRange(0, &first, &count) && first == 900 && count == 150,
        "Casters did not follow the settled level");

    // 1.8 px for level 2 exceeds the budget: level 1 fades in over the settled level 2.
    batches = {LodBatch(1111.0f)};
    state.Apply(batches, matrix, 1000, 800, 1.0f);
    Require(batches[0].lodDrawCount == 2 && batches[0].lodDraws[0].firstIndex == 600 &&
        batches[0].lodDraws[1].firstIndex == 900, "An over-budget level was retained");
    // Level 2 now projects to 0.9 px: within budget, but above the coarsening threshold.
    batches = {LodBatch(2222.0f)};
    state.Apply(batches, matrix, 1000, 800, 1.0f);
    Require(batches[0].lodDraws[0].firstIndex == 600, "Hysteresis did not hold the current level");

    std::vector<WorldBatchState> plain(1);
    plain[0].geometry.indexCount = 30;
    state.Apply(plain, matrix, 1000, 800, 0.0f);
    Require(plain[0].lodDrawCount == 0, "A batch without levels received LOD draws");
}

void TestFacetedTerrainNormals()
{
    // Two slopes folded by 30 degrees share an edge and a wall rises 90 degrees
    // from it; a copy of the edge from a mesh with authored normals is ineligible.
    const float s = std::sin(0.2617994f), c = std::cos(0.2617994f);
    const auto vertex = [](float x, float y, float z, float nx, float ny, float nz) {
        WorldVertex v{};
        v.x = x; v.y = y; v.z = z; v.nx = nx; v.ny = ny; v.nz = nz;
        return v;
    };
    std::vector<WorldVertex> vertices = {
        vertex(0, 0, 0, -s, c, 0), vertex(0, 0, 1, -s, c, 0), vertex(-1, s / c, 0, -s, c, 0),
        vertex(0, 0, 0, s, c, 0), vertex(0, 0, 1, s, c, 0), vertex(1, s / c, 0, s, c, 0),
        vertex(0, 0, 0, 0, 0, -1), vertex(0, 0, 1, 0, 0, -1), vertex(0, -1, 0, 0, 0, -1),
        vertex(0, 0, 0, 0.6f, 0.8f, 0)};
    const std::vector<unsigned int> indices = {0, 1, 2, 3, 5, 4, 6, 8, 7};
    std::vector<bool> eligible(vertices.size(), true);
    eligible[9] = false;
    SmoothFacetedNormals(vertices, indices, eligible);
    for (unsigned index : {0u, 1u, 3u, 4u})
        Require(std::fabs(vertices[index].nx) < 1.0e-5f && std::fabs(vertices[index].ny - 1.0f) < 1.0e-5f,
            "A gentle terrain fold kept its facet");
    Require(std::fabs(vertices[2].nx + s) < 1.0e-6f && std::fabs(vertices[5].nx - s) < 1.0e-6f,
        "A vertex off the shared edge changed");
    for (unsigned index : {6u, 7u, 8u})
        Require(vertices[index].nz == -1 && vertices[index].ny == 0, "A wall was smoothed into the slopes");
    Require(vertices[9].nx == 0.6f && vertices[9].ny == 0.8f, "An authored normal changed");

    smLib3d::Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}};
    mesh.indices = {0, 1, 2};
    mesh.collisionNormals = {{0, -2, 0}};
    mesh.normals = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
    Require(smLib3d::HasPlaneShadingNormals(mesh), "Plane-derived terrain normals were not recognised");
    mesh.normals[1] = {0.6f, 0.8f, 0};
    Require(!smLib3d::HasPlaneShadingNormals(mesh), "Authored normals were taken for plane-derived ones");
}

void TestClassicModelNormals()
{
    const auto same = [](smLib3d::Vec3 a, smLib3d::Vec3 b) {
        return std::fabs(a.x - b.x) < 1e-6 && std::fabs(a.y - b.y) < 1e-6 && std::fabs(a.z - b.z) < 1e-6;
    };
    // A box corner whose two perpendicular faces share vertices 0 and 1; classic
    // geometry winds clockwise.
    const auto boxCorner = [](std::vector<smLib3d::Vec3> normals) {
        smLib3d::Mesh mesh;
        mesh.positions = {{0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}};
        mesh.indices = {0, 2, 1, 0, 1, 3};
        mesh.normals.assign(normals.begin(), normals.end());
        mesh.lightingVectors = {{1, 0, 0}, {2, 0, 0}, {3, 0, 0}, {4, 0, 0}};
        mesh.uvSets = {{{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
        mesh.primitives = {{0, 6, smLib3d::NoIndex}};
        smLib3d::RepairShadingNormals(mesh);
        return mesh;
    };
    const auto averaged = smLib3d::Normalize(smLib3d::Vec3{1, 1, 0});
    for (const double sign : {1.0, -1.0})
    {
        // Authored smoothing stays, also on a mirrored mesh (every normal opposite).
        const auto smooth = boxCorner(std::vector<smLib3d::Vec3>(4, averaged * sign));
        for (std::size_t vertex = 0; vertex < 4; ++vertex)
            Require(same(smooth.normals[vertex], averaged * sign), "A valid authored normal was replaced");
    }
    // A reversed and a missing normal take the surface normal at their position.
    const auto repaired = boxCorner({averaged, averaged, {0, 0, 0}, {-1, 0, 0}});
    Require(same(repaired.normals[0], averaged) && same(repaired.normals[1], averaged),
        "A valid authored normal was replaced");
    Require(same(repaired.normals[2], smLib3d::Vec3{0, 1, 0}), "A missing normal was not repaired");
    Require(same(repaired.normals[3], smLib3d::Vec3{1, 0, 0}), "A reversed normal was not repaired");
    Require(repaired.positions.size() == 4 && repaired.indices.size() == 6, "Repair changed the topology");
    for (std::size_t vertex = 0; vertex < 4; ++vertex)
        Require(same(repaired.lightingVectors[vertex], smLib3d::Vec3{double(vertex + 1), 0, 0}),
            "A repaired normal changed the authored lighting vector");

    smLib3d::Asset asset;
    asset.kind = smLib3d::AssetKind::Model;
    smLib3d::Mesh classic = repaired;
    classic.vertexLighting = smLib3d::VertexLighting::PristonVector;
    Require(smLib3d::UsesRebuiltNormals(asset, classic), "A classic model mesh keeps its authored normals");
    classic.vertexLighting = smLib3d::VertexLighting::Color;
    Require(!smLib3d::UsesRebuiltNormals(asset, classic), "An authored-normal mesh would be repaired");
}

void TestDither()
{
    for(const float threshold : {1.0e-6f, 0.25f, 0.5f, 0.8f, 0.999f})
    {
        unsigned int kept = 0;
        for(unsigned int y = 0; y < 8; ++y)
            for(unsigned int x = 0; x < 8; ++x)
            {
                const bool incoming = LodDitherKeeps(x, y, threshold);
                Require(incoming != LodDitherKeeps(x, y, -threshold), "Cross-fade dither masks overlap or leave holes");
                kept += incoming;
            }
        Require(std::fabs(static_cast<float>(kept) / 64.0f - std::round(threshold * 16.0f) / 16.0f) < 1.0e-6f,
            "Dither coverage does not follow the threshold");
        Require(LodDitherKeeps(3, 5, 0.0f), "An undithered draw rejected a pixel");
    }
}

void TestShadowViewRanges()
{
    std::vector<ShadowBatchState> batches(2);
    std::vector<BatchTextureSet<unsigned>> textures(2);
    for(unsigned int index = 0; index < 2; ++index)
    {
        auto& batch = batches[index].geometry;
        batch.firstIndex = index * 600;
        batch.indexCount = 600;
        batch.descriptor.writesDepth = true;
        batches[index].hasBaseTexture = true;
        textures[index].stages[0] = 1;
    }
    batches[0].viewFirstIndex = 1200;
    batches[0].viewIndexCount = 150;
    batches[1].viewFirstIndex = 1350;
    batches[1].viewIndexCount = 90;
    StageShaderConstants constants{};
    Perspective(constants.worldViewProjection, 0.0f);
    std::fill(std::begin(constants.worldViewProjection), std::end(constants.worldViewProjection), 0.0f);
    constants.worldViewProjection[15] = 1.0f;
    for(const bool viewLod : {false, true})
    {
        ShadowCascadeReplay replay;
        replay.viewLod = viewLod;
        std::vector<std::pair<unsigned, unsigned>> draws;
        DrawStatistics statistics{};
        Require(ReplayShadowBatches(batches, &textures, constants, statistics, false, [] { return true; },
            [&](unsigned first, unsigned count, const StageShaderConstants&, unsigned) {
                draws.push_back({first, count});
                return true;
            }, nullptr, nullptr, ShadowBatchFilter::All, &replay), "Shadow replay failed");
        const auto expected = viewLod ? std::pair<unsigned, unsigned>{1200, 240} : std::pair<unsigned, unsigned>{0, 1200};
        Require(draws.size() == 1 && draws[0] == expected,
            "Directional casters did not use (and merge) the main view's contiguous level ranges");
    }
}

// A 64x16 skinned strip: columns 0..31 follow joint 0 and 32..64 joint 1.
std::shared_ptr<const smLib3d::Model> MakeSkinnedStrip()
{
    constexpr int columns = 64, rows = 16;
    smLib3d::Asset asset;
    asset.nodes.resize(2);
    asset.nodes[0].joint = asset.nodes[1].joint = true;
    asset.materials.resize(1);
    asset.meshes.resize(1);
    auto& source = asset.meshes[0];
    source.node = 0;
    source.uvSets.resize(1);
    for(int row = 0; row <= rows; ++row)
        for(int column = 0; column <= columns; ++column)
        {
            source.positions.push_back({column * 2.0, 0, row * 2.0});
            source.normals.push_back({0, 1, 0});
            source.uvSets[0].push_back({column / 8.0, row / 8.0});
            source.skin.push_back({static_cast<smLib3d::Index>(source.influences.size()), 1});
            source.influences.push_back({column < 32 ? 0u : 1u, 1});
        }
    const auto vertex = [&](int column, int row) { return static_cast<smLib3d::Index>(row * (columns + 1) + column); };
    for(int row = 0; row < rows; ++row)
        for(int column = 0; column < columns; ++column)
            source.indices.insert(source.indices.end(), {vertex(column, row), vertex(column, row + 1),
                vertex(column + 1, row), vertex(column + 1, row), vertex(column, row + 1), vertex(column + 1, row + 1)});
    source.primitives = {{0, static_cast<smLib3d::Index>(source.indices.size()), 0}};
    return std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset)));
}

void TestActorJointBands()
{
    ActorFrameMesh mesh;
    mesh.InitializeAsset(MakeSkinnedStrip(), {});
    const MeshLodInput input = mesh.LodInput();
    Require(input.locks.size() == mesh.Vertices().size(), "The joint boundary locked no vertex");
    std::vector<unsigned int> band;
    for(unsigned int index = 0; index < mesh.Vertices().size(); ++index)
    {
        const float x = mesh.Vertices()[index].x;
        const bool boundary = x == 62.0f || x == 64.0f;
        Require((input.locks[index] != 0) == boundary, "Locks do not follow the triangles spanning both joints");
        if(boundary)
            band.push_back(index);
    }
    const auto levels = BuildMeshLods(input, nullptr, 2);
    Require(levels.batches.size() == 1 && levels.batches[0].count >= 1, "The skinned strip produced no level");
    for(unsigned int level = 0; level < levels.batches[0].count; ++level)
    {
        const std::set<unsigned int> used(levels.batches[0].indices[level].begin(), levels.batches[0].indices[level].end());
        for(const unsigned int vertex : band)
            Require(used.count(vertex) != 0, "A level collapsed the joint band");
    }
    const auto revision = mesh.AssetTopologyRevision();
    Require(mesh.ApplyLods(levels) && mesh.AssetTopologyRevision() != revision,
        "Publishing actor levels did not start a new topology revision");
    Require(!mesh.ApplyLods(levels), "Actor levels were applied twice");
}

// An actor's opaque batch is drawn in the post-transform vertex cache's order (meshoptimizer), its levels too; a
// blended batch keeps the triangle order its blending shows.
void TestVertexCacheOrder()
{
    constexpr int columns = 32, rows = 32;
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(2);
    asset.materials[1].blend = smLib3d::BlendMode::Alpha;
    asset.meshes.resize(1);
    auto& source = asset.meshes[0];
    source.node = 0;
    source.uvSets.resize(1);
    for(int row = 0; row <= rows; ++row)
        for(int column = 0; column <= columns; ++column)
        {
            source.positions.push_back({column * 2.0, std::sin(column * 0.7) * std::cos(row * 0.5) * 3.0, row * 2.0});
            source.normals.push_back({0, 1, 0});
            source.uvSets[0].push_back({column / 8.0, row / 8.0});
        }
    const auto vertex = [&](int column, int row) { return static_cast<smLib3d::Index>(row * (columns + 1) + column); };
    std::vector<std::array<smLib3d::Index, 3>> triangles;
    for(int row = 0; row < rows; ++row)
        for(int column = 0; column < columns; ++column)
        {
            triangles.push_back({vertex(column, row), vertex(column, row + 1), vertex(column + 1, row)});
            triangles.push_back({vertex(column + 1, row), vertex(column, row + 1), vertex(column + 1, row + 1)});
        }
    // A scattered order, the same in both materials.
    std::vector<std::array<smLib3d::Index, 3>> scattered;
    for(std::size_t step = 0; step < triangles.size(); ++step)
        scattered.push_back(triangles[(step * 769) % triangles.size()]);
    for(int material = 0; material < 2; ++material)
        for(const auto& triangle : scattered)
            source.indices.insert(source.indices.end(), triangle.begin(), triangle.end());
    const auto half = static_cast<smLib3d::Index>(scattered.size() * 3);
    source.primitives = {{0, half, 0}, {half, half, 1}};
    ActorFrameMesh mesh;
    mesh.InitializeAsset(std::make_shared<const smLib3d::Model>(smLib3d::Decode(smLib3d::Encode(asset))), {});
    Require(mesh.Batches().size() == 2, "The test mesh lost a material");
    const auto missRatio = [&](const unsigned int* indices, std::size_t count) {
        return meshopt_analyzeVertexCache(indices, count, mesh.Vertices().size(), 16, 0, 0).acmr;
    };
    const auto& opaque = mesh.Batches()[0];
    const auto& blended = mesh.Batches()[1];
    const float ordered = missRatio(mesh.Indices().data() + opaque.firstIndex, opaque.indexCount);
    const float kept = missRatio(mesh.Indices().data() + blended.firstIndex, blended.indexCount);
    std::printf("vertex cache: %.3f vertices a triangle in the opaque batch, %.3f in the blended one\n", ordered, kept);
    Require(ordered < 0.8f && kept > 1.5f, "The opaque batch is not in the vertex cache's order");
    // The blended batch keeps the authored triangles in their order (its own vertex slots).
    std::vector<smLib3d::Index> authored;
    for(std::size_t index = 0; index < blended.indexCount; ++index)
        authored.push_back(static_cast<smLib3d::Index>(mesh.Indices()[blended.firstIndex + index]));
    for(std::size_t triangle = 1; triangle < scattered.size(); ++triangle)
        Require(mesh.Vertices()[authored[triangle * 3]].x == static_cast<float>(source.positions[scattered[triangle][0]].x) &&
            mesh.Vertices()[authored[triangle * 3]].z == static_cast<float>(source.positions[scattered[triangle][0]].z),
            "The blended batch's triangles were reordered");
    const auto levels = BuildMeshLods(mesh.LodInput(), nullptr, 1);
    Require(!levels.batches.empty() && levels.batches[0].count >= 1, "The opaque grid produced no level");
    for(unsigned int level = 0; level < levels.batches[0].count; ++level)
    {
        const auto& indices = levels.batches[0].indices[level];
        Require(missRatio(indices.data(), indices.size()) < 1.0f, "A level is not in the vertex cache's order");
    }
}

// Two materials of one cell, each below the threshold, simplify together; each
// batch keeps only its own triangles.
void TestCellGroups()
{
    std::vector<WorldVertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<MeshBatch> batches;
    for(int patch = 0; patch < 2; ++patch)
    {
        const auto base = static_cast<unsigned int>(vertices.size());
        for(int row = 0; row <= 8; ++row)
            for(int column = 0; column <= 8; ++column)
            {
                WorldVertex vertex{};
                vertex.x = patch * 80.0f + column * 8.0f;
                vertex.z = row * 8.0f;
                vertex.ny = 1.0f;
                vertex.light[0] = vertex.light[1] = vertex.light[2] = 128;
                vertex.light[3] = 255;
                vertices.push_back(vertex);
            }
        MeshBatch batch{};
        batch.materialIndex = static_cast<unsigned int>(patch);
        batch.firstIndex = static_cast<unsigned int>(indices.size());
        for(int row = 0; row < 8; ++row)
            for(int column = 0; column < 8; ++column)
            {
                const unsigned int a = base + row * 9 + column, b = a + 1, c = a + 9, d = c + 1;
                indices.insert(indices.end(), {a, c, b, b, c, d});
            }
        batch.indexCount = static_cast<unsigned int>(indices.size()) - batch.firstIndex;
        batches.push_back(batch);
    }
    UpdateBatchBounds(batches, vertices, indices);
    const auto alone = BuildMeshLods(CaptureMeshLodInput(vertices, indices, batches));
    Require(alone.batches.empty() || (alone.batches[0].count == 0 && alone.batches[1].count == 0),
        "Batches below the threshold were simplified alone");
    const auto grouped = BuildMeshLods(CaptureMeshLodInput(vertices, indices, batches, nullptr, true));
    Require(grouped.batches.size() == 2 && grouped.batches[0].count >= 1 && grouped.batches[1].count >= 1,
        "Batches of one cell were not simplified together");
    for(std::size_t batch = 0; batch < 2; ++batch)
        for(const unsigned int vertex : grouped.batches[batch].indices[0])
            Require(vertex / 81 == batch, "A grouped level moved a triangle to another batch");
}

void TestBackgroundQueue()
{
    auto job = SubmitMeshLods(MakeTerrain(Surface::Rolling).LodInput());
    Require(job != nullptr, "An eligible mesh was not queued");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while(!job->Ready() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Require(job->Ready(), "The background job did not finish");
    const auto levels = job->Take();
    Require(levels.batches.size() == 2 && levels.batches[0].count >= 1, "The background job lost its levels");
    std::vector<WorldVertex> vertices(3);
    std::vector<unsigned int> indices{0, 1, 2};
    std::vector<MeshBatch> small(1);
    small[0].indexCount = 3;
    Require(SubmitMeshLods(CaptureMeshLodInput(vertices, indices, small)) == nullptr,
        "A mesh without eligible batches was queued");
}
}

// Diagnostic: level statistics and generation time for real stage files.
void ReportStage(const char* file)
{
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Stage;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    auto model = std::make_shared<const smLib3d::Model>(smLib3d::Load(file, options).asset);
    StageMesh mesh;
    Require(mesh.BuildFromAsset(model, std::filesystem::path(file).parent_path()), "Stage mesh failed");
    const auto start = std::chrono::steady_clock::now();
    const auto input = mesh.LodInput();
    const auto levels = BuildMeshLods(input);
    const double milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::size_t eligible = 0, eligibleTriangles = 0, levelTriangles[kMaxBatchLodLevels] = {}, levelBatches[kMaxBatchLodLevels] = {};
    float maximumError[kMaxBatchLodLevels] = {};
    for(std::size_t index = 0; index < input.batches.size(); ++index)
    {
        if(input.batches[index].empty()) continue;
        ++eligible;
        eligibleTriangles += input.batches[index].size() / 3;
        for(unsigned int level = 0; level < levels.batches[index].count; ++level)
        {
            ++levelBatches[level];
            levelTriangles[level] += levels.batches[index].indices[level].size() / 3;
            maximumError[level] = std::max(maximumError[level], levels.batches[index].error[level]);
        }
    }
    std::size_t planarMeshes = 0;
    for(const auto &source : model->Data().meshes)
        planarMeshes += smLib3d::HasPlaneShadingNormals(source);
    std::printf("%s: vertices=%zu triangles=%zu batches=%zu eligible=%zu eligibleTriangles=%zu generationMs=%.1f "
        "planeShadedMeshes=%zu/%zu\n",
        file, mesh.Vertices().size(), mesh.Indices().size() / 3, mesh.Batches().size(), eligible, eligibleTriangles,
        milliseconds, planarMeshes, model->Data().meshes.size());
    for(unsigned int level = 0; level < kMaxBatchLodLevels; ++level)
        std::printf("  level %u: batches=%zu triangles=%zu maxError=%.3f\n", level + 1, levelBatches[level],
            levelTriangles[level], maximumError[level]);
}

int main(int argc, char** argv)
{
    try
    {
        if(argc >= 3 && std::string(argv[1]) == "--stage")
        {
            Priston::InitializeCpuFeatures();
            initSinCos();
            for(int index = 2; index < argc; ++index)
                ReportStage(argv[index]);
            return 0;
        }
        TestGeneration();
        TestAttributesLimitSimplification();
        TestApplyAndCancel();
        TestSelection();
        TestDither();
        TestFacetedTerrainNormals();
        TestClassicModelNormals();
        TestShadowViewRanges();
        TestActorJointBands();
        TestCellGroups();
        TestVertexCacheOrder();
        TestBackgroundQueue();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
