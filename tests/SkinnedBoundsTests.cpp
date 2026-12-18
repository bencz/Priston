#include "render/scene/SkinnedBounds.h"
#include "render/scene/ClipVolume.h"
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash"); }
DWORD dwPlayTime = 0;

namespace
{
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}
}

int main()
{
    using namespace Priston::Render;
    try
    {
        std::mt19937 random(713);
        std::uniform_real_distribution<float> coordinate(-1000, 1000), coefficient(-12, 12);
        std::vector<SkinnedVertex> vertices(400);
        std::vector<unsigned> indices(600);
        for(std::size_t i = 0; i < vertices.size(); ++i)
        {
            for(float& v : vertices[i].position) v = coordinate(random);
            // Include single and blended influences, and near-unit weight sums
            // accepted by asset validation. Bounds must not assume exact unity.
            for(unsigned influence = 0; influence < 4; ++influence)
            {
                vertices[i].joints[influence] = static_cast<float>((i + influence) % 16);
                vertices[i].weights[influence] = i % 2 ? (influence + 1) * 0.10000005f :
                    (influence == 0 ? 0.9999995f : 0.f);
            }
        }
        for(auto& index : indices) index = random() % vertices.size();
        std::vector<MeshBatch> batches(3);
        for(unsigned i = 0; i < 3; ++i) { batches[i].firstIndex = i * 200; batches[i].indexCount = 200; }
        SkinnedBounds bounds;
        bounds.Build(vertices, indices, batches);
        std::vector<float> palette(16 * 16);
        // Rotations, reflections, shear, nonuniform/zero scale and large world
        // translations are all affine combinations. Check actual transformed
        // vertices independently, with both sequential and fused float math.
        for(unsigned pose = 0; pose < 500; ++pose)
        {
            for(float& value : palette) value = coefficient(random);
            for(int bone = 0; bone < 16; ++bone)
                for(int axis = 0; axis < 3; ++axis)
                    palette[bone * 16 + 12 + axis] = coordinate(random) * 100;
            if(pose == 0) std::fill(palette.begin(), palette.end(), 0.0f);
            const float origin[] = {13.25f, -178.5f, 37.125f};
            bounds.Update(palette, batches, origin);
            for(const auto& batch : batches)
            {
                Require(batch.hasBounds, "valid affine pose lost bounds");
                for(unsigned i = batch.firstIndex; i < batch.firstIndex + batch.indexCount; ++i)
                {
                    const auto& vertex = vertices[indices[i]];
                    for(int axis = 0; axis < 3; ++axis)
                    {
                        float sequential = 0, fused = 0;
                        for(unsigned influence = 0; influence < 4; ++influence)
                        {
                            const auto* matrix = palette.data() + static_cast<unsigned>(vertex.joints[influence]) * 16;
                            float transformed = matrix[12 + axis], transformedFma = transformed;
                            for(int component = 0; component < 3; ++component)
                            {
                                transformed += matrix[component * 4 + axis] * vertex.position[component];
                                transformedFma = std::fma(matrix[component * 4 + axis], vertex.position[component], transformedFma);
                            }
                            sequential += transformed * vertex.weights[influence];
                            fused = std::fma(transformedFma, vertex.weights[influence], fused);
                        }
                        sequential += origin[axis]; fused += origin[axis];
                        Require(sequential >= batch.boundsMin[axis] && sequential <= batch.boundsMax[axis] &&
                            fused >= batch.boundsMin[axis] && fused <= batch.boundsMax[axis],
                            "animated bound excluded a transformed vertex");
                    }
                }
            }
        }
        // Malformed geometry/palettes must fail open. Rebuilds discard stale boxes.
        palette.clear(); bounds.Update(palette, batches);
        for(const auto& batch : batches) Require(!batch.hasBounds, "short palette retained stale bounds");
        palette.assign(256, 0);
        palette[0] = std::numeric_limits<float>::quiet_NaN();
        bounds.Update(palette, batches);
        for(const auto& batch : batches) Require(!batch.hasBounds, "NaN pose was culled");
        indices[0] = 900;
        bounds.Build(vertices, indices, batches);
        palette[0] = 0;
        bounds.Update(palette, batches);
        Require(!batches[0].hasBounds && batches[1].hasBounds, "invalid range contaminated another batch");
        indices[0] = 0;
        vertices[0].joints[0] = 0.5f;
        bounds.Build(vertices, indices, batches); bounds.Update(palette, batches);
        Require(!batches[0].hasBounds, "unsupported bone weights/indices acquired bounds");
        vertices[0].joints[0] = 0;
        bounds.Build(vertices, indices, batches);
        ++batches[0].firstIndex;
        bounds.Update(palette, batches);
        Require(!batches[0].hasBounds, "changed topology reused stale bounds");
        bounds.Clear(); bounds.Update(palette, batches);
        for(const auto& batch : batches) Require(!batch.hasBounds, "Clear retained bounds");
        std::puts("500 affine poses: all sequential/FMA transformed vertices enclosed; invalid inputs fail open");
    }
    catch(const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
