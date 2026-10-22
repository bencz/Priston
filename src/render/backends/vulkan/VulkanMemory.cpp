// The single translation unit holding the Vulkan loader (volk, header-only so
// that it is built with this platform's surface definitions) and the memory
// allocator's implementations.
#define VOLK_IMPLEMENTATION
#define VMA_IMPLEMENTATION
#include "render/backends/vulkan/VulkanCore.h"
