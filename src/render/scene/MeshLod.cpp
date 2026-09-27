#include "render/scene/MeshLod.h"

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <exception>
#include <limits>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace Priston::Render
{
namespace
{
constexpr float kLevelRatios[kMaxBatchLodLevels] = {0.5f, 0.25f, 0.125f};
// A level must remove at least this share of its predecessor's triangles.
constexpr float kMinimumReduction = 0.15f;
// World units of error per unit of normal, baked-light and UV change.
constexpr float kAttributeWeights[kMeshLodAttributeCount] = {8, 8, 8, 16, 16, 16, 2, 2};
constexpr unsigned char kDitherRank[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

float Finite(float value)
{
    return std::isfinite(value) ? value : 0.0f;
}

void BuildBatch(const MeshLodInput &input, const std::vector<unsigned int> &base, MeshLodLevels::Batch &result)
{
    if(base.size() < kMinLodTriangles * 3 || base.size() % 3)
        return;
    const unsigned char *locks = input.locks.empty() ? nullptr : input.locks.data();
    std::vector<unsigned int> source = base, destination(base.size());
    float total = 0.0f;
    for(unsigned int level = 0; level < kMaxBatchLodLevels; ++level)
    {
        const std::size_t target = std::max<std::size_t>(1,
            static_cast<std::size_t>(static_cast<float>(base.size() / 3) * kLevelRatios[level])) * 3;
        if(target >= source.size())
            break;
        float error = 0.0f;
        const std::size_t count = meshopt_simplifyWithAttributes(destination.data(), source.data(), source.size(),
            input.positions.data(), input.vertexCount, sizeof(float) * 3,
            input.attributes.data(), sizeof(float) * kMeshLodAttributeCount, kAttributeWeights,
            kMeshLodAttributeCount, locks, target, kMaxLodError - total,
            meshopt_SimplifyLockBorder | meshopt_SimplifySparse | meshopt_SimplifyErrorAbsolute, &error);
        if(count == 0 || static_cast<float>(count) > static_cast<float>(source.size()) * (1.0f - kMinimumReduction))
            break;
        total += std::max(error, 0.0f);
        if(!(total <= kMaxLodError))
            break;
        result.indices[level].assign(destination.begin(), destination.begin() + static_cast<std::ptrdiff_t>(count));
        result.error[level] = total;
        result.count = level + 1;
        source = result.indices[level];
    }
}

// Simplifies a group's triangles together and returns each triangle to the
// batch owning its vertices. Batches sharing a vertex are simplified alone.
void BuildGroup(const MeshLodInput &input, const std::vector<std::size_t> &group, MeshLodLevels &levels)
{
    if(group.size() == 1)
    {
        BuildBatch(input, input.batches[group.front()], levels.batches[group.front()]);
        return;
    }
    std::unordered_map<unsigned int, std::size_t> owner;
    std::vector<unsigned int> base;
    bool shared = false;
    for(const std::size_t batch : group)
        for(const unsigned int vertex : input.batches[batch])
        {
            const auto found = owner.emplace(vertex, batch);
            shared = shared || found.first->second != batch;
            base.push_back(vertex);
        }
    if(shared)
    {
        for(const std::size_t batch : group)
            BuildBatch(input, input.batches[batch], levels.batches[batch]);
        return;
    }
    MeshLodLevels::Batch combined;
    BuildBatch(input, base, combined);
    for(unsigned int level = 0; level < combined.count; ++level)
    {
        std::unordered_map<std::size_t, std::vector<unsigned int>> parts;
        const auto &lod = combined.indices[level];
        for(std::size_t corner = 0; corner + 2 < lod.size(); corner += 3)
        {
            auto &part = parts[owner.at(lod[corner])];
            part.insert(part.end(), lod.begin() + static_cast<std::ptrdiff_t>(corner),
                lod.begin() + static_cast<std::ptrdiff_t>(corner) + 3);
        }
        for(const std::size_t batch : group)
        {
            auto &result = levels.batches[batch];
            const auto found = parts.find(batch);
            if(result.count != level || found == parts.end())
                continue;
            result.indices[level] = std::move(found->second);
            result.error[level] = combined.error[level];
            result.count = level + 1;
        }
    }
}
}

class MeshLodQueue
{
public:
    static MeshLodQueue &Instance()
    {
        static MeshLodQueue queue;
        return queue;
    }

    void Push(const std::shared_ptr<MeshLodJob> &job)
    {
        try
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if(!worker_.joinable())
                worker_ = std::thread([this] { Run(); });
            jobs_.push_back(job);
        }
        catch(const std::exception &)
        {
            job->ready_.store(true, std::memory_order_release);
            return;
        }
        wake_.notify_one();
    }

    ~MeshLodQueue()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            for(const auto &job : jobs_)
                job->Cancel();
        }
        wake_.notify_all();
        if(worker_.joinable())
            worker_.join();
    }

private:
    void Run()
    {
        for(;;)
        {
            std::shared_ptr<MeshLodJob> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [&] { return stop_ || !jobs_.empty(); });
                if(jobs_.empty())
                    return;
                job = std::move(jobs_.front());
                jobs_.pop_front();
            }
            if(!job->cancel_.load(std::memory_order_relaxed))
            {
                try
                {
                    job->result_ = BuildMeshLods(*job->input_, &job->cancel_);
                }
                catch(const std::exception &)
                {
                    job->result_ = {};
                }
            }
            job->input_.reset();
            job->ready_.store(true, std::memory_order_release);
        }
    }

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::shared_ptr<MeshLodJob>> jobs_;
    std::thread worker_;
    bool stop_ = false;
};

namespace
{
bool BatchCanSimplify(const MeshBatch &batch)
{
    return BatchBlendMode(batch) == BlendMode::Opaque && BatchWritesDepth(batch) && !BatchUsesRenderLatter(batch) &&
        batch.indexCount && batch.indexCount % 3 == 0;
}
}

bool BatchSupportsLod(const MeshBatch &batch)
{
    return BatchCanSimplify(batch) && batch.indexCount >= kMinLodTriangles * 3;
}

MeshLodInput CaptureMeshLodInput(const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
    const std::vector<MeshBatch> &batches, const std::vector<std::uint32_t> *regions, bool groupByCell)
{
    MeshLodInput input;
    if(regions && regions->size() != vertices.size())
        return input;
    input.vertexCount = vertices.size();
    input.positions.reserve(vertices.size() * 3);
    input.attributes.reserve(vertices.size() * kMeshLodAttributeCount);
    for(const WorldVertex &vertex : vertices)
    {
        if(!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z))
            return {};
        input.positions.insert(input.positions.end(), {vertex.x, vertex.y, vertex.z});
        input.attributes.insert(input.attributes.end(), {Finite(vertex.nx), Finite(vertex.ny), Finite(vertex.nz),
            vertex.light[0] / 255.0f, vertex.light[1] / 255.0f, vertex.light[2] / 255.0f,
            Finite(vertex.uv[0][0]), Finite(vertex.uv[0][1])});
    }
    bool locked = false;
    if(regions)
        input.locks.assign(vertices.size(), 0);
    input.batches.resize(batches.size());
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        const MeshBatch &batch = batches[index];
        if(!(groupByCell && batch.hasBounds ? BatchCanSimplify(batch) : BatchSupportsLod(batch)) || batch.lodCount ||
            batch.firstIndex > indices.size() || batch.indexCount > indices.size() - batch.firstIndex)
            continue;
        auto &target = input.batches[index];
        target.assign(indices.begin() + batch.firstIndex, indices.begin() + batch.firstIndex + batch.indexCount);
        for(const unsigned int vertex : target)
            if(vertex >= vertices.size())
                return {};
        if(!regions)
            continue;
        for(std::size_t corner = 0; corner + 2 < target.size(); corner += 3)
        {
            const std::uint32_t region = (*regions)[target[corner]];
            if((*regions)[target[corner + 1]] == region && (*regions)[target[corner + 2]] == region)
                continue;
            for(unsigned int offset = 0; offset < 3; ++offset)
                input.locks[target[corner + offset]] = meshopt_SimplifyVertex_Lock;
            locked = true;
        }
    }
    if(!locked)
        input.locks.clear();
    if(groupByCell)
    {
        std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> cells;
        std::vector<std::size_t> triangles;
        for(std::size_t index = 0; index < input.batches.size(); ++index)
        {
            if(input.batches[index].empty())
                continue;
            const MeshBatch &batch = batches[index];
            const auto cell = [](float low, float high) {
                return static_cast<std::int64_t>(std::floor((low + high) * 0.5f / kLodCellSize));
            };
            const auto key = std::make_pair(cell(batch.boundsMin[0], batch.boundsMax[0]),
                cell(batch.boundsMin[2], batch.boundsMax[2]));
            const auto found = cells.emplace(key, input.groups.size());
            if(found.second)
            {
                input.groups.emplace_back();
                triangles.push_back(0);
            }
            input.groups[found.first->second].push_back(index);
            triangles[found.first->second] += input.batches[index].size() / 3;
        }
        for(std::size_t group = 0; group < input.groups.size(); ++group)
            if(triangles[group] < kMinLodTriangles)
                for(const std::size_t index : input.groups[group])
                    input.batches[index].clear();
    }
    return input;
}

MeshLodLevels BuildMeshLods(const MeshLodInput &input, const std::atomic<bool> *cancel, unsigned int workers)
{
    MeshLodLevels levels;
    if(input.positions.size() != input.vertexCount * 3 ||
        input.attributes.size() != input.vertexCount * kMeshLodAttributeCount ||
        (!input.locks.empty() && input.locks.size() != input.vertexCount))
        return levels;
    for(const auto &batch : input.batches)
        for(const unsigned int index : batch)
            if(index >= input.vertexCount)
                return levels;
    levels.vertexCount = input.vertexCount;
    levels.batches.resize(input.batches.size());
    if(!workers)
        workers = std::max(1u, std::thread::hardware_concurrency() > 1 ? std::thread::hardware_concurrency() - 1 : 1u);
    std::vector<std::vector<std::size_t>> groups = input.groups;
    if(groups.empty())
        for(std::size_t index = 0; index < input.batches.size(); ++index)
            groups.push_back({index});
    std::atomic<std::size_t> next{0};
    std::atomic<bool> failed{false};
    const auto work = [&] {
        for(;;)
        {
            if(failed.load(std::memory_order_relaxed) || (cancel && cancel->load(std::memory_order_relaxed)))
                return;
            const std::size_t index = next.fetch_add(1, std::memory_order_relaxed);
            if(index >= groups.size())
                return;
            try
            {
                BuildGroup(input, groups[index], levels);
            }
            catch(const std::exception &)
            {
                failed.store(true, std::memory_order_relaxed);
            }
        }
    };
    std::vector<std::thread> threads;
    const unsigned int extra = static_cast<unsigned int>(std::min<std::size_t>(workers - 1, groups.size()));
    try
    {
        for(unsigned int thread = 0; thread < extra; ++thread)
            threads.emplace_back(work);
    }
    catch(const std::exception &)
    {
    }
    work();
    for(auto &thread : threads)
        thread.join();
    if(failed.load() || (cancel && cancel->load()))
        return {};
    return levels;
}

bool AppendLodLevels(std::vector<unsigned int> &indices, std::vector<MeshBatch> &batches, std::size_t vertexCount,
    const MeshLodLevels &levels)
{
    if(levels.batches.size() != batches.size() || levels.vertexCount != vertexCount)
        return false;
    for(std::size_t index = 0; index < levels.batches.size(); ++index)
    {
        const auto &source = levels.batches[index];
        if(batches[index].lodCount || source.count > kMaxBatchLodLevels)
            return false;
        for(unsigned int level = 0; level < source.count; ++level)
        {
            const auto &lod = source.indices[level];
            if(lod.empty() || lod.size() % 3 || !(source.error[level] >= (level ? source.error[level - 1] : 0.0f)))
                return false;
            for(const unsigned int vertex : lod)
                if(vertex >= vertexCount)
                    return false;
        }
    }
    std::vector<unsigned int> extended = indices;
    std::vector<MeshBatch> described = batches;
    for(unsigned int level = 0; level < kMaxBatchLodLevels; ++level)
        for(std::size_t index = 0; index < levels.batches.size(); ++index)
        {
            const auto &source = levels.batches[index];
            if(level >= source.count)
                continue;
            const auto &lod = source.indices[level];
            if(lod.size() > std::numeric_limits<unsigned int>::max() - extended.size())
                return false;
            described[index].lods[level] = {static_cast<unsigned int>(extended.size()),
                static_cast<unsigned int>(lod.size()), source.error[level]};
            described[index].lodCount = level + 1;
            extended.insert(extended.end(), lod.begin(), lod.end());
        }
    indices = std::move(extended);
    batches = std::move(described);
    return true;
}

std::shared_ptr<MeshLodJob> SubmitMeshLods(MeshLodInput input)
{
    if(std::none_of(input.batches.begin(), input.batches.end(), [](const auto &batch) { return !batch.empty(); }))
        return nullptr;
    auto job = std::make_shared<MeshLodJob>();
    job->input_ = std::make_shared<const MeshLodInput>(std::move(input));
    MeshLodQueue::Instance().Push(job);
    return job;
}

float BatchPixelsPerUnit(const MeshBatch &batch, const float m[16], int width, int height)
{
    constexpr float kInfinite = std::numeric_limits<float>::infinity();
    if(!batch.hasBounds || width <= 0 || height <= 0)
        return kInfinite;
    float nearest = kInfinite;
    for(unsigned int corner = 0; corner < 8; ++corner)
    {
        const float x = corner & 1 ? batch.boundsMax[0] : batch.boundsMin[0];
        const float y = corner & 2 ? batch.boundsMax[1] : batch.boundsMin[1];
        const float z = corner & 4 ? batch.boundsMax[2] : batch.boundsMin[2];
        nearest = std::min(nearest, x * m[3] + y * m[7] + z * m[11] + m[15]);
    }
    if(!(nearest > 1.0f))
        return kInfinite;
    const float horizontal = std::sqrt(m[0] * m[0] + m[4] * m[4] + m[8] * m[8]) * static_cast<float>(width);
    const float vertical = std::sqrt(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]) * static_cast<float>(height);
    const float pixels = 0.5f * std::max(horizontal, vertical) / nearest;
    return std::isfinite(pixels) ? pixels : kInfinite;
}

bool LodDitherKeeps(unsigned int x, unsigned int y, float dither)
{
    if(dither == 0.0f)
        return true;
    const float rank = (static_cast<float>(kDitherRank[(y & 3u) * 4u + (x & 3u)]) + 0.5f) / 16.0f;
    return dither > 0.0f ? rank < dither : rank >= -dither;
}

void BatchLodState::Apply(std::vector<WorldBatchState> &batches, const float worldViewProjection[16], int width,
    int height, float elapsedSeconds)
{
    if(entries_.size() != batches.size())
        entries_.assign(batches.size(), Entry{});
    const float step = (std::isfinite(elapsedSeconds) ? std::clamp(elapsedSeconds, 0.0f, 0.1f) : 0.0f) /
        kLodFadeSeconds;
    for(std::size_t index = 0; index < batches.size(); ++index)
    {
        WorldBatchState &state = batches[index];
        const MeshBatch &batch = state.geometry;
        Entry &entry = entries_[index];
        state.lodDrawCount = 0;
        if(!batch.lodCount)
        {
            entry = {};
            entry.shadowFirst = batch.firstIndex;
            entry.shadowCount = batch.indexCount;
            continue;
        }
        const auto error = [&](unsigned int level) { return level ? batch.lods[level - 1].error : 0.0f; };
        const float pixels = BatchPixelsPerUnit(batch, worldViewProjection, width, height);
        unsigned int level = std::min<unsigned int>(entry.level, batch.lodCount);
        while(level > 0 && !(error(level) * pixels <= kLodPixelError))
            --level;
        while(level < batch.lodCount && error(level + 1) * pixels <= kLodPixelError * kLodCoarsenFraction)
            ++level;
        if(level != entry.level)
        {
            entry.previous = std::min<unsigned char>(entry.level, static_cast<unsigned char>(batch.lodCount));
            entry.level = static_cast<unsigned char>(level);
            entry.fade = 0.0f;
        }
        entry.fade = entry.fade + step >= 1.0f - 1.0e-4f ? 1.0f : entry.fade + step;
        unsigned int first = 0, count = 0;
        BatchLodRange(batch, entry.level, &first, &count);
        if(entry.fade < 1.0f)
        {
            unsigned int previousFirst = 0, previousCount = 0;
            BatchLodRange(batch, entry.previous, &previousFirst, &previousCount);
            const float threshold = std::max(entry.fade, 1.0e-6f);
            state.lodDraws[0] = {first, count, threshold};
            state.lodDraws[1] = {previousFirst, previousCount, -threshold};
            state.lodDrawCount = 2;
            BatchLodRange(batch, std::min(entry.level, entry.previous), &entry.shadowFirst, &entry.shadowCount);
        }
        else
        {
            state.lodDraws[0] = {first, count, 0.0f};
            state.lodDrawCount = 1;
            entry.shadowFirst = first;
            entry.shadowCount = count;
        }
    }
}

bool BatchLodState::ShadowRange(std::size_t batch, unsigned int *firstIndex, unsigned int *indexCount) const
{
    if(batch >= entries_.size() || !entries_[batch].shadowCount)
        return false;
    *firstIndex = entries_[batch].shadowFirst;
    *indexCount = entries_[batch].shadowCount;
    return true;
}
}
