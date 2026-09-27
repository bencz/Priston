#pragma once

#include "assets/textures/CompressedTextureFile.h"
#include "render/materials/MaterialDescriptor.h"

#include <smLib3d/Asset.h>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace Priston::Render
{
struct BlockFormatSupport
{
    bool bc4 = false, bc5 = false, bc7 = false;
};

// Encoded textures are content-addressed files shared by every asset that uses
// the same image for the same usage. Default: <working directory>/cache/textures.
void SetCompressedTextureCacheDirectory(const std::filesystem::path &directory);
std::filesystem::path CompressedTextureCacheDirectory();

// Decodes, builds the mip chain and block-compresses one physically based or
// unlit texture (BC7 color, BC5 normal, BC4 scalar), using and filling the cache.
// Stays RGBA8 when the device lacks the format or the base level is not a
// multiple of four texels. False when the image cannot be read or decoded.
bool PrepareAssetTexture(const smLib3d::Texture &texture, const std::filesystem::path &directory,
    AssetTextureUsage usage, const BlockFormatSupport &support, EncodedTexture *out);

// Worker threads preparing asset textures; the render thread takes the results.
class AssetTexturePreparation
{
  public:
    struct Result
    {
        std::string key;
        bool ok = false;
        EncodedTexture texture;
    };

    AssetTexturePreparation() = default;
    AssetTexturePreparation(const AssetTexturePreparation &) = delete;
    AssetTexturePreparation &operator=(const AssetTexturePreparation &) = delete;
    ~AssetTexturePreparation();

    void Submit(std::string key, smLib3d::Texture texture, std::filesystem::path directory,
        AssetTextureUsage usage, BlockFormatSupport support);
    // Completed results; with wait, blocks while work is outstanding and none is done.
    std::vector<Result> Take(bool wait);
    // Drops queued jobs; results of running ones are discarded.
    void Cancel();

  private:
    struct Job
    {
        std::string key;
        smLib3d::Texture texture;
        std::filesystem::path directory;
        AssetTextureUsage usage = AssetTextureUsage::Source;
        BlockFormatSupport support;
        std::uint64_t generation = 0;
    };
    void Work();

    std::mutex mutex_;
    std::condition_variable work_, done_;
    std::deque<Job> queue_;
    std::vector<Result> completed_;
    std::vector<std::thread> workers_;
    std::size_t running_ = 0;
    std::uint64_t generation_ = 0;
    bool stopping_ = false;
};

template <class Handle> struct AssetTextureTicket
{
    Handle handle{};
    bool done = false;
};

// Outstanding asset texture requests of one texture cache, one ticket per key.
// Tickets are written on the render thread only.
template <class Handle> class PreparedAssetTextures
{
  public:
    using Ticket = AssetTextureTicket<Handle>;

    std::shared_ptr<const Ticket> Request(const std::string &key, const smLib3d::Texture &texture,
        const std::filesystem::path &directory, AssetTextureUsage usage, const BlockFormatSupport &support)
    {
        auto &ticket = pending_[key];
        if (!ticket)
        {
            ticket = std::make_shared<Ticket>();
            preparation_.Submit(key, texture, directory, usage, support);
        }
        return ticket;
    }

    bool Empty() const
    {
        return pending_.empty();
    }

    // upload(key, ok, texture) returns the resident handle, or none when the
    // texture failed or no owner remains. Stops after the budget, at least one.
    template <class Upload> void Deliver(Upload &&upload, std::chrono::steady_clock::duration budget)
    {
        for (auto &result : preparation_.Take(false))
            ready_.push_back(std::move(result));
        const auto deadline = std::chrono::steady_clock::now() + budget;
        while (!ready_.empty())
        {
            DeliverOne(upload);
            if (std::chrono::steady_clock::now() >= deadline) break;
        }
    }

    template <class Upload> void Finish(Upload &&upload)
    {
        while (!pending_.empty())
        {
            if (ready_.empty())
            {
                auto results = preparation_.Take(true);
                if (results.empty()) break;
                for (auto &result : results)
                    ready_.push_back(std::move(result));
            }
            while (!ready_.empty())
                DeliverOne(upload);
        }
    }

    void Clear()
    {
        preparation_.Cancel();
        for (auto &entry : pending_)
            entry.second->done = true;
        pending_.clear();
        ready_.clear();
    }

  private:
    template <class Upload> void DeliverOne(Upload &upload)
    {
        auto result = std::move(ready_.front());
        ready_.pop_front();
        const auto found = pending_.find(result.key);
        if (found == pending_.end()) return;
        found->second->handle = upload(result.key, result.ok, result.texture);
        found->second->done = true;
        pending_.erase(found);
    }

    AssetTexturePreparation preparation_;
    std::unordered_map<std::string, std::shared_ptr<Ticket>> pending_;
    std::deque<AssetTexturePreparation::Result> ready_;
};
} // namespace Priston::Render
