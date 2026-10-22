#pragma once
#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/UiTextureStore.h"

#include <map>
#include <memory>
#include <string>

namespace Priston::Render
{
// A GPU texture for the UI plus its pixel size (widgets need the size to map
// atlas sub-rects to UVs).
struct UiTexture
{
    std::shared_ptr<Vulkan::Image> image;
    int width = 0;
    int height = 0;
};

// Loads UI images by path (cached) into single-mip RGBA textures, and uploads raw
// RGBA (the decoded font atlas). Separate from the 3D texture cache so it can key
// on path and skip mip generation; owned by ModernRenderSystem.
class VulkanUiTextureCache : private UiTextureStore<UiTexture>
{
  public:
    using UiTextureStore<UiTexture>::ResidentBytes;
    const UiTexture *Load(Vulkan::Device *device, const char *path);
    const UiTexture *LoadWithOpacity(Vulkan::Device *device, const char *path, const char *opacityPath);
    const UiTexture *CreateFromRgba(Vulkan::Device *device, const char *key, const unsigned char *rgba, int width,
        int height);
    // Rewrites the texture in command order: earlier draws keep the old pixels.
    bool UpdateFromRgba(Vulkan::Device *device, Vulkan::Context *context, UiTexture *texture, const unsigned char *rgba,
        int width, int height);
    void Clear();

  private:
    static std::shared_ptr<Vulkan::Image> CreateImage(Vulkan::Device &device, const char *name,
        const unsigned char *rgba, int width, int height);
    const UiTexture *Upload(Vulkan::Device *device, const std::string &key, const unsigned char *rgba, int width,
        int height);
};
} // namespace Priston::Render
