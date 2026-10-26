#include "render/shared/StageLightField.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Priston::Render
{
namespace
{
bool FloorBatch(const MeshBatch &batch)
{
    const auto &material = batch.descriptor;
    // Classic materials default to alpha blending; transparent ones write no depth.
    return material.writesDepth && !material.mapOpacity && BlendOccludes(material.blendMode) &&
        material.alphaMode != 2;
}

float VertexLight(const WorldVertex &vertex)
{
    const auto channel = [&](int index) {
        return std::clamp(static_cast<float>(vertex.light[index]), 0.0f, 255.0f) / 255.0f;
    };
    return 0.2126f * channel(0) + 0.7152f * channel(1) + 0.0722f * channel(2);
}
}

void StageLightField::Clear()
{
    triangles_.clear();
    cellStart_.clear();
    cellTriangles_.clear();
    columns_ = rows_ = 0;
    referenceLevel_ = 0.0f;
}

void StageLightField::Build(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
    const std::vector<MeshBatch> &batches)
{
    Clear();
    std::vector<std::pair<float, float>> lightArea;
    float maximumX = 0.0f, maximumZ = 0.0f;
    for(const MeshBatch &batch : batches)
    {
        if(!FloorBatch(batch) || batch.firstIndex > indices.size() ||
            batch.indexCount > indices.size() - batch.firstIndex)
            continue;
        for(unsigned int offset = 0; offset + 2 < batch.indexCount; offset += 3)
        {
            const unsigned int *corner = &indices[batch.firstIndex + offset];
            if(corner[0] >= vertices.size() || corner[1] >= vertices.size() || corner[2] >= vertices.size())
                continue;
            Triangle triangle{};
            for(int i = 0; i < 3; ++i)
            {
                const WorldVertex &vertex = vertices[corner[i]];
                triangle.x[i] = vertex.x;
                triangle.y[i] = vertex.y;
                triangle.z[i] = vertex.z;
                triangle.light[i] = VertexLight(vertex);
            }
            const float ax = triangle.x[1] - triangle.x[0], ay = triangle.y[1] - triangle.y[0],
                az = triangle.z[1] - triangle.z[0];
            const float bx = triangle.x[2] - triangle.x[0], by = triangle.y[2] - triangle.y[0],
                bz = triangle.z[2] - triangle.z[0];
            const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
            const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
            if(length <= 1e-6f || std::fabs(ny) < kStageFloorFacing * length)
                continue;
            const float minimumX = std::min({triangle.x[0], triangle.x[1], triangle.x[2]});
            const float minimumZ = std::min({triangle.z[0], triangle.z[1], triangle.z[2]});
            const float triangleMaximumX = std::max({triangle.x[0], triangle.x[1], triangle.x[2]});
            const float triangleMaximumZ = std::max({triangle.z[0], triangle.z[1], triangle.z[2]});
            if(triangles_.empty())
            {
                minimumX_ = minimumX;
                minimumZ_ = minimumZ;
                maximumX = triangleMaximumX;
                maximumZ = triangleMaximumZ;
            }
            minimumX_ = std::min(minimumX_, minimumX);
            minimumZ_ = std::min(minimumZ_, minimumZ);
            maximumX = std::max(maximumX, triangleMaximumX);
            maximumZ = std::max(maximumZ, triangleMaximumZ);
            lightArea.emplace_back((triangle.light[0] + triangle.light[1] + triangle.light[2]) / 3.0f, 0.5f * length);
            triangles_.push_back(triangle);
        }
    }
    if(triangles_.empty())
        return;

    // The reference level: the light below which that share of the floor area lies.
    std::sort(lightArea.begin(), lightArea.end());
    float totalArea = 0.0f;
    for(const auto &entry : lightArea)
        totalArea += entry.second;
    float accumulated = 0.0f;
    referenceLevel_ = lightArea.back().first;
    for(const auto &entry : lightArea)
    {
        accumulated += entry.second;
        if(accumulated >= kStageFloorReferenceQuantile * totalArea)
        {
            referenceLevel_ = entry.first;
            break;
        }
    }

    columns_ = std::max(1, static_cast<int>(std::ceil((maximumX - minimumX_) / kStageFloorCell)) + 1);
    rows_ = std::max(1, static_cast<int>(std::ceil((maximumZ - minimumZ_) / kStageFloorCell)) + 1);
    const auto cellRange = [&](const Triangle &triangle, int *column0, int *row0, int *column1, int *row1) {
        *column0 = static_cast<int>((std::min({triangle.x[0], triangle.x[1], triangle.x[2]}) - minimumX_) / kStageFloorCell);
        *row0 = static_cast<int>((std::min({triangle.z[0], triangle.z[1], triangle.z[2]}) - minimumZ_) / kStageFloorCell);
        *column1 = std::min(columns_ - 1,
            static_cast<int>((std::max({triangle.x[0], triangle.x[1], triangle.x[2]}) - minimumX_) / kStageFloorCell));
        *row1 = std::min(rows_ - 1,
            static_cast<int>((std::max({triangle.z[0], triangle.z[1], triangle.z[2]}) - minimumZ_) / kStageFloorCell));
    };
    std::vector<std::uint32_t> counts(static_cast<std::size_t>(columns_) * rows_ + 1, 0);
    for(const Triangle &triangle : triangles_)
    {
        int column0, row0, column1, row1;
        cellRange(triangle, &column0, &row0, &column1, &row1);
        for(int row = row0; row <= row1; ++row)
            for(int column = column0; column <= column1; ++column)
                ++counts[static_cast<std::size_t>(row) * columns_ + column];
    }
    cellStart_.assign(counts.size(), 0);
    for(std::size_t cell = 1; cell < counts.size(); ++cell)
        cellStart_[cell] = cellStart_[cell - 1] + counts[cell - 1];
    cellTriangles_.assign(cellStart_.back(), 0);
    std::vector<std::uint32_t> fill(cellStart_.begin(), cellStart_.end() - 1);
    for(std::uint32_t index = 0; index < triangles_.size(); ++index)
    {
        int column0, row0, column1, row1;
        cellRange(triangles_[index], &column0, &row0, &column1, &row1);
        for(int row = row0; row <= row1; ++row)
            for(int column = column0; column <= column1; ++column)
                cellTriangles_[fill[static_cast<std::size_t>(row) * columns_ + column]++] = index;
    }
}

bool StageLightField::Sample(float x, float y, float z, float *light, float *height) const
{
    if(triangles_.empty())
        return false;
    const int column = static_cast<int>(std::floor((x - minimumX_) / kStageFloorCell));
    const int row = static_cast<int>(std::floor((z - minimumZ_) / kStageFloorCell));
    if(column < 0 || row < 0 || column >= columns_ || row >= rows_)
        return false;
    const std::size_t cell = static_cast<std::size_t>(row) * columns_ + column;
    bool found = false;
    float bestHeight = 0.0f, bestLight = 0.0f;
    for(std::uint32_t entry = cellStart_[cell]; entry < cellStart_[cell + 1]; ++entry)
    {
        const Triangle &t = triangles_[cellTriangles_[entry]];
        const float denominator = (t.z[1] - t.z[2]) * (t.x[0] - t.x[2]) + (t.x[2] - t.x[1]) * (t.z[0] - t.z[2]);
        if(std::fabs(denominator) < 1e-8f)
            continue;
        const float a = ((t.z[1] - t.z[2]) * (x - t.x[2]) + (t.x[2] - t.x[1]) * (z - t.z[2])) / denominator;
        const float b = ((t.z[2] - t.z[0]) * (x - t.x[2]) + (t.x[0] - t.x[2]) * (z - t.z[2])) / denominator;
        const float c = 1.0f - a - b;
        constexpr float kEdgeTolerance = -1e-4f;
        if(a < kEdgeTolerance || b < kEdgeTolerance || c < kEdgeTolerance)
            continue;
        const float floorHeight = a * t.y[0] + b * t.y[1] + c * t.y[2];
        if(floorHeight > y + kStageFloorAbove || floorHeight < y - kStageFloorBelow)
            continue;
        if(!found || floorHeight > bestHeight)
        {
            found = true;
            bestHeight = floorHeight;
            bestLight = a * t.light[0] + b * t.light[1] + c * t.light[2];
        }
    }
    if(found)
    {
        if(light)
            *light = bestLight;
        if(height)
            *height = bestHeight;
    }
    return found;
}

bool StageLightField::FloorLight(const float position[3], float *light) const
{
    if(!position || !light)
        return false;
    constexpr float kOffsets[5][2] = {{0.0f, 0.0f}, {kStageFloorSpread, 0.0f}, {-kStageFloorSpread, 0.0f},
        {0.0f, kStageFloorSpread}, {0.0f, -kStageFloorSpread}};
    float sum = 0.0f;
    int taps = 0;
    for(const auto &offset : kOffsets)
    {
        float light = 0.0f;
        if(Sample(position[0] + offset[0], position[1], position[2] + offset[1], &light))
        {
            sum += light;
            ++taps;
        }
    }
    if(!taps)
        return false;
    *light = sum / static_cast<float>(taps);
    return true;
}

bool StageLightField::AmbientShare(const float position[3], float *share) const
{
    float light = 0.0f;
    if(!share || referenceLevel_ <= 0.0f || !FloorLight(position, &light))
        return false;
    *share = std::clamp(light / referenceLevel_, kStageFloorMinimumShare, 1.0f);
    return true;
}
}
