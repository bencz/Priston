#pragma once

#include "core/diagnostics/Log.h"
#include "render/shared/TexturePixels.h"
#include <map>
#include <string>

namespace Priston::Render
{
// Image identity/decoding is shared; Upload and Clear stay with the GPU owner.
template <class Texture> class UiTextureStore
{
  public:
    std::size_t ResidentBytes() const
    {
        std::size_t bytes = 0;
        for(const auto& entry : textures_)
            bytes += static_cast<std::size_t>(entry.second.width) * entry.second.height * 4;
        return bytes;
    }

  protected:
    template <class Upload> const Texture *LoadImage(const char *path, Upload &&upload)
    {
        if (!path || !path[0])
            return nullptr;
        const std::string key(path);
        const auto found = textures_.find(key);
        if (found != textures_.end())
            return &found->second;
        DecodedImage image;
        if (!DecodeImageFile(path, &image, BmpAlphaMode::UiCoverage) || image.rgba.empty())
        {
            Log::getInstance()->output(LOG_ERROR, "UI image decode failed: %s", path);
            return nullptr;
        }
        return upload(key, image.rgba.data(), image.width, image.height);
    }

    template <class Upload> const Texture *LoadOpacity(const char *path, const char *opacityPath, Upload &&upload)
    {
        if (!path || !path[0] || !opacityPath || !opacityPath[0])
            return nullptr;
        const std::string key = std::string(path) + "\x1f" + opacityPath;
        const auto found = textures_.find(key);
        if (found != textures_.end())
            return &found->second;
        DecodedImage image;
        if (!DecodeUiOpacity(path, opacityPath, &image))
        {
            Log::getInstance()->output(LOG_ERROR, "UI opacity texture decode failed: color=%s opacity=%s", path,
                                       opacityPath);
            return nullptr;
        }
        return upload(key, image.rgba.data(), image.width, image.height);
    }

    template <class Upload>
    const Texture *LoadRgba(const char *key, const unsigned char *rgba, int width, int height, Upload &&upload)
    {
        if (!key || !key[0])
            return nullptr;
        const auto found = textures_.find(key);
        if (found != textures_.end())
            return &found->second;
        return upload(key, rgba, width, height);
    }
    std::map<std::string, Texture> textures_;
};
} // namespace Priston::Render
