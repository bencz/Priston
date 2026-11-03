#pragma once

#include "render/backends/vulkan/VulkanActorResources.h"
#include "render/backends/vulkan/VulkanAmbientOcclusion.h"
#include "render/backends/vulkan/VulkanAtmosphere.h"
#include "render/backends/vulkan/VulkanCameraDepth.h"
#include "render/backends/vulkan/VulkanDepthOfField.h"
#include "render/backends/vulkan/VulkanEnvironmentProbe.h"
#include "render/backends/vulkan/VulkanFilterEffect.h"
#include "render/backends/vulkan/VulkanGpuFrameProfiler.h"
#include "render/backends/vulkan/VulkanMotionBlur.h"
#include "render/backends/vulkan/VulkanPointShadowAtlas.h"
#include "render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h"
#include "render/backends/vulkan/VulkanRain.h"
#include "render/backends/vulkan/VulkanRayScene.h"
#include "render/backends/vulkan/VulkanRenderBackend.h"
#include "render/backends/vulkan/VulkanShadowMap.h"
#include "render/backends/vulkan/VulkanStageRenderer.h"
#include "render/backends/vulkan/VulkanStageResources.h"
#include "render/backends/vulkan/VulkanTemporalAntialiasing.h"
#include "render/backends/vulkan/VulkanTextureCache.h"
#include "render/backends/vulkan/VulkanUiRenderer.h"
#include "render/backends/vulkan/VulkanUiTextureCache.h"
#include "render/backends/vulkan/VulkanVolumetricLight.h"

namespace Priston::Render
{
using ModernRenderBackend = VulkanRenderBackend;
using ModernContext = Vulkan::Context;
using ModernGpuFrameProfiler = VulkanGpuFrameProfiler;
using ModernFilterEffect = VulkanFilterEffect;
using ModernStageRenderer = VulkanStageRenderer;
using ModernTextureCache = VulkanTextureCache;
using ModernStageResources = VulkanStageResources;
using ModernActorResources = VulkanActorResources;
using ModernUiRenderer = VulkanUiRenderer;
using ModernUiTextureCache = VulkanUiTextureCache;
using ModernProjectedPrimitiveRenderer = VulkanProjectedPrimitiveRenderer;
using ModernShadowMap = VulkanShadowMap;
using ModernRayScene = VulkanRayScene;
using ModernPointShadowAtlas = VulkanPointShadowAtlas;
using ModernEnvironmentProbe = VulkanEnvironmentProbe;
using ModernAmbientOcclusion = VulkanAmbientOcclusion;
using ModernAtmosphere = VulkanAtmosphere;
using ModernRain = VulkanRain;
using ModernCameraDepth = VulkanCameraDepth;
using ModernTemporalAntialiasing = VulkanTemporalAntialiasing;
using ModernMotionBlur = VulkanMotionBlur;
using ModernVolumetricLight = VulkanVolumetricLight;
using ModernDepthOfField = VulkanDepthOfField;
using ModernMesh = VulkanMesh;
using ModernSkinnedGeometry = VulkanSkinnedGeometry;
using ModernBatchTextureSet = VulkanBatchTextureSet;
using ModernTextureResource = VulkanTextureResource;
using ModernTextureHandle = Vulkan::Image *;
} // namespace Priston::Render
