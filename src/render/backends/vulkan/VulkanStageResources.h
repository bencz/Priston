#pragma once
#include "render/backends/vulkan/VulkanResourceBackend.h"
#include "render/shared/StageResources.h"

namespace Priston::Render
{
using VulkanStageResources = StageResources<VulkanResourceBackend>;
}
