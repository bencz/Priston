#pragma once

#include <cstdint>

#include "Render/RenderMesh.h"
#include "Render/UiDrawList.h"

namespace Priston
{
namespace Render
{
	// Backend-neutral representation of a D3D7 pre-transformed primitive. smRender
	// supplies screen position, reciprocal W, vertex colours and up to eight UV
	// sets; the backend reproduces the authored fixed-function texture combiner.
	struct ProjectedPrimitiveVertex
	{
		float position[3];
		float uv[kMaxMaterialTextureStages][2];
		std::uint32_t diffuse;
		std::uint32_t specular;
		std::uint32_t fogColor;
		float fogAmount;
		float rhw;
	};

	struct ProjectedTextureStage
	{
		bool enabled = false;
		std::uint32_t colorOperation = 1;
		std::uint32_t colorArgument1 = 2;
		std::uint32_t colorArgument2 = 1;
		std::uint32_t alphaOperation = 1;
		std::uint32_t alphaArgument1 = 2;
		std::uint32_t alphaArgument2 = 1;
		UiSamplingMode sampling = UiSamplingMode::Point;
		UiAddressMode addressU = UiAddressMode::Wrap;
		UiAddressMode addressV = UiAddressMode::Wrap;
	};

	struct ProjectedPrimitiveState
	{
		ProjectedTextureStage textureStages[kMaxMaterialTextureStages];
		std::uint32_t textureFactor = 0xffffffffu;
		bool twoSided = false;
	};
}
}
