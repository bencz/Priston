#include "render/shared/AssetTexturePreparation.h"

#include "core/diagnostics/Log.h"
#include "render/shared/TexturePixels.h"

#include <smLib3d/Library.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace Priston::Render
{
namespace
{
// Part of every cache digest; change it whenever decoding, mip generation or
// block encoding changes the stored bytes.
constexpr std::uint64_t kEncoderRevision = 3;

std::mutex cacheDirectoryMutex;
std::filesystem::path cacheDirectory;

bool ReadBytes(const std::filesystem::path &path, std::vector<std::uint8_t> &bytes)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    return !bytes.empty();
}

bool ReadReference(const std::string &reference, const std::filesystem::path &directory, std::vector<std::uint8_t> &bytes)
{
    const auto path = smLib3d::ResolveTexturePath(reference, directory, std::filesystem::current_path());
    return !path.empty() && ReadBytes(path, bytes);
}
} // namespace

void SetCompressedTextureCacheDirectory(const std::filesystem::path &directory)
{
    std::lock_guard<std::mutex> lock(cacheDirectoryMutex);
    cacheDirectory = directory;
}

std::filesystem::path CompressedTextureCacheDirectory()
{
    std::lock_guard<std::mutex> lock(cacheDirectoryMutex);
    if (cacheDirectory.empty())
        cacheDirectory = std::filesystem::current_path() / "cache" / "textures";
    return cacheDirectory;
}

bool PrepareAssetTexture(const smLib3d::Texture &texture, const std::filesystem::path &directory,
    AssetTextureUsage usage, const BlockFormatSupport &support, EncodedTexture *out)
{
    if (!out) return false;
    const bool pristonColor = usage == AssetTextureUsage::PristonColor;
    try
    {
        smLib3d::Texture source = texture;
        if (source.encodedImage.empty() && !ReadReference(texture.path, directory, source.encodedImage))
        {
            Log::getInstance()->output(LOG_ERROR, "Asset texture cannot be read: %s", texture.path.c_str());
            return false;
        }
        std::vector<std::uint8_t> opacity;
        // A Priston color texture without its opacity image keeps its color image, as the classic renderer did.
        if (!texture.opacityPath.empty() && !ReadReference(texture.opacityPath, directory, opacity) && !pristonColor)
        {
            Log::getInstance()->output(LOG_ERROR, "Asset opacity cannot be read: %s", texture.opacityPath.c_str());
            return false;
        }
        const bool srgb = usage == AssetTextureUsage::Source && texture.colorSpace == smLib3d::ColorSpace::Srgb;
        const BlockFormat format = usage == AssetTextureUsage::Normal ? BlockFormat::BC5 :
            IsScalarUsage(usage) ? BlockFormat::BC4 : BlockFormat::BC7;
        const bool supported = !pristonColor &&
            (format == BlockFormat::BC4 ? support.bc4 : format == BlockFormat::BC5 ? support.bc5 : support.bc7);

        std::uint64_t digest = HashBytes(source.encodedImage.data(), source.encodedImage.size());
        digest = HashBytes(opacity.data(), opacity.size(), digest);
        const std::uint8_t parameters[] = {static_cast<std::uint8_t>(usage), static_cast<std::uint8_t>(texture.colorSpace),
            static_cast<std::uint8_t>(format), static_cast<std::uint8_t>(kEncoderRevision)};
        digest = HashBytes(parameters, sizeof(parameters), digest);
        char name[32];
        std::snprintf(name, sizeof(name), "%016llx.dds", static_cast<unsigned long long>(digest));
        const auto cachePath = CompressedTextureCacheDirectory() / name;
        if (supported && ReadCompressedTexture(cachePath, digest, out) && out->compressed && out->format == format &&
            out->srgb == srgb)
            return true;
        // A Priston color texture keeps its decoded RGBA8 chain, as the classic renderer sampled it.
        if (pristonColor && ReadCompressedTexture(cachePath, digest, out) && !out->compressed && !out->srgb)
            return true;

        std::vector<DecodedImage> levels;
        if (!DecodeAssetTexture(source, directory, usage, levels) || levels.empty()) return false;
        EncodedTexture result;
        result.srgb = srgb;
        result.compressed = supported && levels.front().width % 4 == 0 && levels.front().height % 4 == 0;
        result.format = format;
        result.levels.reserve(levels.size());
        for (auto &level : levels)
        {
            EncodedTextureLevel encoded{level.width, level.height, {}};
            encoded.bytes = result.compressed ? CompressBlocks(level.rgba.data(), level.width, level.height, format) :
                std::move(level.rgba);
            result.levels.push_back(std::move(encoded));
        }
        if ((result.compressed || pristonColor) && !WriteCompressedTexture(cachePath, result, digest))
            Log::getInstance()->output(LOG_ERROR, "Compressed texture cache write failed: %s", cachePath.u8string().c_str());
        *out = std::move(result);
        return true;
    }
    catch (const std::exception &error)
    {
        Log::getInstance()->output(LOG_ERROR, "Asset texture preparation failed: %s: %s", texture.path.c_str(), error.what());
        return false;
    }
}

AssetTexturePreparation::~AssetTexturePreparation()
{
    Cancel();
    std::vector<Jobs::JobHandle> jobs;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        jobs.swap(jobs_);
    }
    if (Jobs::JobSystem::Alive())
        for (const auto &job : jobs)
            Jobs::JobSystem::Instance().Wait(job);
}

void AssetTexturePreparation::Submit(std::string key, smLib3d::Texture texture, std::filesystem::path directory,
    AssetTextureUsage usage, BlockFormatSupport support)
{
    std::lock_guard<std::mutex> lock(mutex_);
    jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(), [](const auto &job) { return job.Done(); }), jobs_.end());
    ++outstanding_;
    const std::uint64_t generation = generation_;
    jobs_.push_back(Jobs::JobSystem::Instance().Submit(
        [this, generation, key = std::move(key), texture = std::move(texture), directory = std::move(directory), usage,
            support]() mutable {
            Result result;
            bool current;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                current = generation == generation_;
            }
            if (current)
            {
                result.key = std::move(key);
                result.ok = PrepareAssetTexture(texture, directory, usage, support, &result.texture);
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (generation == generation_)
                {
                    completed_.push_back(std::move(result));
                    --outstanding_;
                }
            }
            done_.notify_all();
        },
        Jobs::Priority::Normal));
}

std::vector<AssetTexturePreparation::Result> AssetTexturePreparation::Take(bool wait)
{
    std::unique_lock<std::mutex> lock(mutex_);
    if (wait)
        done_.wait(lock, [this] { return !completed_.empty() || outstanding_ == 0; });
    std::vector<Result> results;
    results.swap(completed_);
    return results;
}

void AssetTexturePreparation::Cancel()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        completed_.clear();
        outstanding_ = 0;
        ++generation_;
    }
    done_.notify_all();
}
} // namespace Priston::Render
