#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

namespace Priston::Render
{
// GPU destruction belongs to Resource. Cache ownership, frame pins and memory
// accounting are independent of the API used to upload that resource.
template <class Resource, class Handle, Handle Resource::*Id> class TextureResidency
{
  public:
    void ReleaseOwner(const void *owner)
    {
        if (!owner)
            return;
        for (auto lease = owners_.begin(); lease != owners_.end();)
        {
            lease->second.erase(owner);
            if (!lease->second.empty())
            {
                ++lease;
                continue;
            }
            const auto entry = textures_.find(lease->first);
            if (entry != textures_.end())
            {
                pinnedTextures_.erase(entry->second.get()->*Id);
                textures_.erase(entry);
                residentBytesDirty_ = true;
            }
            failedTextures_.erase(lease->first);
            lease = owners_.erase(lease);
        }
    }

    std::shared_ptr<const Resource> Pin(Handle handle) const
    {
        const auto found = pinnedTextures_.find(handle);
        return found == pinnedTextures_.end() ? std::shared_ptr<const Resource>{} : found->second.lock();
    }

    std::size_t ResidentBytes() const
    {
        if (!residentBytesDirty_)
            return residentBytes_;
        std::size_t bytes = 0;
        for (const auto &entry : textures_)
            bytes += entry.second->bytes;
        residentBytes_ = bytes;
        residentBytesDirty_ = false;
        return bytes;
    }

    // Bytes of a complete RGBA8 mip chain.
    static std::size_t RgbaChainBytes(int width, int height)
    {
        std::size_t bytes = 0;
        while (width > 0 && height > 0)
        {
            bytes += static_cast<std::size_t>(width) * height * 4;
            if (width == 1 && height == 1)
                break;
            width = width > 1 ? width / 2 : 1;
            height = height > 1 ? height / 2 : 1;
        }
        return bytes;
    }

  protected:
    void ClearResidency()
    {
        textures_.clear();
        residentBytes_ = 0;
        residentBytesDirty_ = false;
        pinnedTextures_.clear();
        owners_.clear();
        failedTextures_.clear();
    }
    std::map<std::string, std::shared_ptr<Resource>> textures_;
    std::unordered_map<Handle, std::weak_ptr<const Resource>> pinnedTextures_;
    mutable std::size_t residentBytes_ = 0;
    mutable bool residentBytesDirty_ = false;
    std::set<std::string> failedTextures_;
    std::map<std::string, std::set<const void *>> owners_;
};
} // namespace Priston::Render
