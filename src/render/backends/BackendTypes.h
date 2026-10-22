#pragma once

#if defined(PRISTON_RENDER_OPENGL)

#include "render/backends/opengl/OpenGLActorResources.h"
#include "render/backends/opengl/OpenGLAmbientOcclusion.h"
#include "render/backends/opengl/OpenGLCameraDepth.h"
#include "render/backends/opengl/OpenGLMotionBlur.h"
#include "render/backends/opengl/OpenGLVolumetricLight.h"
#include "render/backends/opengl/OpenGLDepthOfField.h"
#include "render/backends/opengl/OpenGLEnvironmentProbe.h"
#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "render/backends/opengl/OpenGLGpuFrameProfiler.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLPointShadowAtlas.h"
#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLStageResources.h"
#include "render/backends/opengl/OpenGLTemporalAntialiasing.h"
#include "render/backends/opengl/OpenGLTextureCache.h"
#include "render/backends/opengl/OpenGLUiRenderer.h"
#include "render/backends/opengl/OpenGLUiTextureCache.h"

namespace Priston
{
namespace Render
{
	typedef OpenGLRenderBackend ModernRenderBackend;
	using ModernGpuFrameProfiler = OpenGLGpuFrameProfiler;
	typedef OpenGLFilterEffect ModernFilterEffect;
	typedef OpenGLStageRenderer ModernStageRenderer;
	typedef OpenGLTextureCache ModernTextureCache;
	typedef OpenGLStageResources ModernStageResources;
	typedef OpenGLActorResources ModernActorResources;
	typedef OpenGLUiRenderer ModernUiRenderer;
	typedef OpenGLUiTextureCache ModernUiTextureCache;
	typedef OpenGLProjectedPrimitiveRenderer ModernProjectedPrimitiveRenderer;
	typedef OpenGLShadowMap ModernShadowMap;
	using ModernPointShadowAtlas = OpenGLPointShadowAtlas;
	using ModernEnvironmentProbe = OpenGLEnvironmentProbe;
	using ModernAmbientOcclusion = OpenGLAmbientOcclusion;
	using ModernCameraDepth = OpenGLCameraDepth;
	using ModernTemporalAntialiasing = OpenGLTemporalAntialiasing;
	using ModernMotionBlur = OpenGLMotionBlur;
	using ModernVolumetricLight = OpenGLVolumetricLight;
	using ModernDepthOfField = OpenGLDepthOfField;
	using ModernMesh = OpenGLMesh;
	using ModernSkinnedGeometry = OpenGLSkinnedGeometry;
	using ModernBatchTextureSet = OpenGLBatchTextureSet;
	using ModernTextureResource = OpenGLTextureResource;
	using ModernTextureHandle = GLuint;
}
}

#elif defined(PRISTON_RENDER_D3D11)

#include "render/backends/d3d11/D3D11ActorResources.h"
#include "render/backends/d3d11/D3D11AmbientOcclusion.h"
#include "render/backends/d3d11/D3D11CameraDepth.h"
#include "render/backends/d3d11/D3D11MotionBlur.h"
#include "render/backends/d3d11/D3D11VolumetricLight.h"
#include "render/backends/d3d11/D3D11DepthOfField.h"
#include "render/backends/d3d11/D3D11EnvironmentProbe.h"
#include "render/backends/d3d11/D3D11FilterEffect.h"
#include "render/backends/d3d11/D3D11GpuFrameProfiler.h"
#include "render/backends/d3d11/D3D11RenderBackend.h"
#include "render/backends/d3d11/D3D11ShadowMap.h"
#include "render/backends/d3d11/D3D11PointShadowAtlas.h"
#include "render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h"
#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "render/backends/d3d11/D3D11StageResources.h"
#include "render/backends/d3d11/D3D11TemporalAntialiasing.h"
#include "render/backends/d3d11/D3D11TextureCache.h"
#include "render/backends/d3d11/D3D11UiRenderer.h"
#include "render/backends/d3d11/D3D11UiTextureCache.h"

namespace Priston
{
namespace Render
{
	typedef D3D11RenderBackend ModernRenderBackend;
	using ModernGpuFrameProfiler = D3D11GpuFrameProfiler;
	typedef D3D11FilterEffect ModernFilterEffect;
	typedef D3D11StageRenderer ModernStageRenderer;
	typedef D3D11TextureCache ModernTextureCache;
	typedef D3D11StageResources ModernStageResources;
	typedef D3D11ActorResources ModernActorResources;
	typedef D3D11UiRenderer ModernUiRenderer;
	typedef D3D11UiTextureCache ModernUiTextureCache;
	typedef D3D11ProjectedPrimitiveRenderer ModernProjectedPrimitiveRenderer;
	typedef D3D11ShadowMap ModernShadowMap;
	using ModernPointShadowAtlas = D3D11PointShadowAtlas;
	using ModernEnvironmentProbe = D3D11EnvironmentProbe;
	using ModernAmbientOcclusion = D3D11AmbientOcclusion;
	using ModernCameraDepth = D3D11CameraDepth;
	using ModernTemporalAntialiasing = D3D11TemporalAntialiasing;
	using ModernMotionBlur = D3D11MotionBlur;
	using ModernVolumetricLight = D3D11VolumetricLight;
	using ModernDepthOfField = D3D11DepthOfField;
	using ModernMesh = D3D11Mesh;
	using ModernSkinnedGeometry = D3D11SkinnedGeometry;
	using ModernBatchTextureSet = D3D11BatchTextureSet;
	using ModernTextureResource = D3D11TextureResource;
	using ModernTextureHandle = ID3D11ShaderResourceView*;
	}
	}

#elif defined(PRISTON_RENDER_VULKAN)

#include "render/backends/vulkan/VulkanActorResources.h"
#include "render/backends/vulkan/VulkanAmbientOcclusion.h"
#include "render/backends/vulkan/VulkanCameraDepth.h"
#include "render/backends/vulkan/VulkanDepthOfField.h"
#include "render/backends/vulkan/VulkanEnvironmentProbe.h"
#include "render/backends/vulkan/VulkanFilterEffect.h"
#include "render/backends/vulkan/VulkanGpuFrameProfiler.h"
#include "render/backends/vulkan/VulkanMotionBlur.h"
#include "render/backends/vulkan/VulkanPointShadowAtlas.h"
#include "render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h"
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
using ModernPointShadowAtlas = VulkanPointShadowAtlas;
using ModernEnvironmentProbe = VulkanEnvironmentProbe;
using ModernAmbientOcclusion = VulkanAmbientOcclusion;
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

#else

#error "Select PRISTON_RENDER_OPENGL, PRISTON_RENDER_D3D11 or PRISTON_RENDER_VULKAN through CMake."

#endif
