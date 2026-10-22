#include "render/shared/StageLightField.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

WorldVertex Vertex(float x, float y, float z, short light)
{
    WorldVertex vertex{};
    vertex.x = x;
    vertex.y = y;
    vertex.z = z;
    vertex.ny = 1.0f;
    vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
    vertex.light[3] = 255;
    return vertex;
}

// A horizontal quad from (x0, z0) to (x1, z1) at height y, as its own batch.
void Quad(std::vector<WorldVertex>& vertices, std::vector<unsigned int>& indices, std::vector<MeshBatch>& batches,
    float x0, float z0, float x1, float z1, float y, short light, const MaterialDescriptor& material = {})
{
    const unsigned int base = static_cast<unsigned int>(vertices.size());
    vertices.push_back(Vertex(x0, y, z0, light));
    vertices.push_back(Vertex(x1, y, z0, light));
    vertices.push_back(Vertex(x1, y, z1, light));
    vertices.push_back(Vertex(x0, y, z1, light));
    MeshBatch batch{};
    batch.materialIndex = 0;
    batch.firstIndex = static_cast<unsigned int>(indices.size());
    batch.indexCount = 6;
    batch.descriptor = material;
    batches.push_back(batch);
    for(unsigned int corner : {0u, 1u, 2u, 0u, 2u, 3u})
        indices.push_back(base + corner);
}
}

int main()
{
    try
    {
        std::vector<WorldVertex> vertices;
        std::vector<unsigned int> indices;
        std::vector<MeshBatch> batches;
        // An open square, a dark alley beside it and a dark roof above the
        // square's corner.
        Quad(vertices, indices, batches, 0.0f, 0.0f, 1000.0f, 1000.0f, 0.0f, 200);
        // Classic materials default to alpha blending and still count.
        MaterialDescriptor classic;
        classic.blendMode = BlendMode::Alpha;
        Quad(vertices, indices, batches, 1000.0f, 0.0f, 1100.0f, 1000.0f, 0.0f, 50, classic);
        Quad(vertices, indices, batches, 0.0f, 0.0f, 200.0f, 200.0f, 300.0f, 20);
        // A wall, a cut-out and an additive layer never count as floors.
        const unsigned int wall = static_cast<unsigned int>(vertices.size());
        vertices.push_back(Vertex(500.0f, 0.0f, 500.0f, 0));
        vertices.push_back(Vertex(600.0f, 0.0f, 500.0f, 0));
        vertices.push_back(Vertex(600.0f, 400.0f, 500.0f, 0));
        MeshBatch wallBatch{};
        wallBatch.firstIndex = static_cast<unsigned int>(indices.size());
        wallBatch.indexCount = 3;
        batches.push_back(wallBatch);
        indices.insert(indices.end(), {wall, wall + 1, wall + 2});
        MaterialDescriptor cutout;
        cutout.mapOpacity = true;
        Quad(vertices, indices, batches, 400.0f, 400.0f, 600.0f, 600.0f, 10.0f, 0, cutout);
        MaterialDescriptor additive;
        additive.blendMode = BlendMode::Additive;
        additive.writesDepth = false;
        Quad(vertices, indices, batches, 400.0f, 400.0f, 600.0f, 600.0f, 20.0f, 0, additive);

        StageLightField field;
        field.Build(vertices, indices, batches);
        Require(!field.Empty(), "no floor was found");
        const float open = 200.0f / 255.0f;
        Require(std::fabs(field.ReferenceLevel() - open) < 1e-5f, "the reference level is not the typical floor's light");

        float light = 0.0f, height = 0.0f;
        Require(field.Sample(500.0f, 0.0f, 500.0f, &light, &height) && std::fabs(light - open) < 1e-5f &&
            height == 0.0f, "a cut-out, an additive layer or a wall changed the floor light");
        Require(field.Sample(100.0f, 300.0f, 100.0f, &light, &height) && height == 300.0f &&
            std::fabs(light - 20.0f / 255.0f) < 1e-5f, "an actor on the roof did not take the roof");
        Require(field.Sample(100.0f, 0.0f, 100.0f, &light, &height) && height == 0.0f,
            "an actor under the roof took the roof above it");
        Require(!field.Sample(5000.0f, 0.0f, 5000.0f, &light), "a point off the stage found a floor");
        Require(!field.Sample(500.0f, -1000.0f, 500.0f, &light), "a floor far above the actor was taken");

        float share = 0.0f;
        const float square[3] = {500.0f, 0.0f, 500.0f};
        Require(field.AmbientShare(square, &share) && share > 0.9999f, "the open square was darkened");
        const float alley[3] = {1050.0f, 0.0f, 500.0f};
        Require(field.AmbientShare(alley, &share) && std::fabs(share - 50.0f / 200.0f) < 1e-5f,
            "the alley's share is not its light relative to the typical floor");
        const float roof[3] = {100.0f, 300.0f, 100.0f};
        Require(field.AmbientShare(roof, &share) && share == kStageFloorMinimumShare,
            "a very dark floor was not limited to the minimum share");
        const float edge[3] = {1000.0f, 0.0f, 500.0f};
        Require(field.AmbientShare(edge, &share) && share > 0.25f && share < 1.0f,
            "the taps around an edge did not blend both floors");
        const float outside[3] = {5000.0f, 0.0f, 5000.0f};
        Require(!field.AmbientShare(outside, &share), "a share was reported without a floor");

        field.Clear();
        Require(field.Empty() && !field.AmbientShare(square, &share), "clearing kept floors");
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
