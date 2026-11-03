#pragma once

#include "render/backends/vulkan/VulkanCore.h"
#include "render/shared/PassConstants.h"
#include "render/shared/Rain.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Rain in the scene (render/shared/Rain.h): the drops' fixed vertex buffer and the quads' index buffer, made at
// Initialize; the occlusion map in host-visible copies read as a texel buffer (a copy the GPU may still read is never
// written); the splashes streamed through the frame's upload ring. Draws test the bound scene's depth and do not write
// it.
class VulkanRain
{
  public:
    VulkanRain() = default;
    ~VulkanRain();

    bool Initialize(Vulkan::Device *device);
    void Shutdown();
    bool Ready() const { return drops_.Valid(); }
    // Keeps the occlusion map of this generation in a copy the GPU may read from now on (once per generation).
    void SetOcclusion(const float *heights, std::uint64_t generation);
    // Draws dropCounts[0] near and dropCounts[1] far drops and the splash quads into the bound scene.
    void Draw(Vulkan::Context &context, const RainShaderConstants &constants, const int dropCounts[2],
        const RainSplashVertex *splashes, std::size_t splashVertices, float width, float height);

  private:
    struct OcclusionCopy
    {
        Vulkan::Buffer buffer;
        VkBufferView view = VK_NULL_HANDLE;
        std::uint64_t retireSerial = 0;
    };

    Vulkan::Device *device_ = nullptr;
    Vulkan::Program drops_;
    Vulkan::Program splashes_;
    Vulkan::Buffer dropVertices_;
    Vulkan::Buffer indices_;
    std::vector<OcclusionCopy> occlusion_;
    int currentOcclusion_ = -1;
    std::uint64_t occlusionGeneration_ = ~0ull;
};
} // namespace Priston::Render
