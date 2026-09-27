#pragma once

#if defined(PRISTON_RENDER_OPENGL)

#include "render/backends/opengl/OpenGLActorResources.h"
#include "render/backends/opengl/OpenGLEnvironmentProbe.h"
#include "render/backends/opengl/OpenGLFilterEffect.h"
#include "render/backends/opengl/OpenGLGpuFrameProfiler.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLShadowMap.h"
#include "render/backends/opengl/OpenGLPointShadowAtlas.h"
#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/backends/opengl/OpenGLStageResources.h"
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
	using ModernMesh = OpenGLMesh;
	using ModernSkinnedGeometry = OpenGLSkinnedGeometry;
	using ModernBatchTextureSet = OpenGLBatchTextureSet;
	using ModernTextureResource = OpenGLTextureResource;
	using ModernTextureHandle = GLuint;
}
}

#elif defined(PRISTON_RENDER_D3D11)

#include "render/backends/d3d11/D3D11ActorResources.h"
#include "render/backends/d3d11/D3D11EnvironmentProbe.h"
#include "render/backends/d3d11/D3D11FilterEffect.h"
#include "render/backends/d3d11/D3D11GpuFrameProfiler.h"
#include "render/backends/d3d11/D3D11RenderBackend.h"
#include "render/backends/d3d11/D3D11ShadowMap.h"
#include "render/backends/d3d11/D3D11PointShadowAtlas.h"
#include "render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h"
#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "render/backends/d3d11/D3D11StageResources.h"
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
	using ModernMesh = D3D11Mesh;
	using ModernSkinnedGeometry = D3D11SkinnedGeometry;
	using ModernBatchTextureSet = D3D11BatchTextureSet;
	using ModernTextureResource = D3D11TextureResource;
	using ModernTextureHandle = ID3D11ShaderResourceView*;
	}
	}

#else

#error "Select PRISTON_RENDER_OPENGL or PRISTON_RENDER_D3D11 through CMake."

#endif
