#pragma once

#include "render/backends/vulkan/VulkanResourceBackend.h"
#include "render/shared/ActorResources.h"

namespace Priston::Render
{
using VulkanActorResources = ActorResources<VulkanResourceBackend>;
}
