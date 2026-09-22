#pragma once

#include <cstdint>

#include "render/materials/MaterialDescriptor.h"
#include "presentation/ui/UiDrawList.h"

namespace Priston
{
namespace Render
{
	// Backend-neutral representation of a projected primitive. smRender
	// supplies screen position, reciprocal W, vertex colours and up to eight UV
	// sets. Materials use the same authored texture operations as retained meshes.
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
		TextureOperation colorOperation = TextureOperation::Modulate;
		UiSamplingMode sampling = UiSamplingMode::Point;
		UiAddressMode addressU = UiAddressMode::Wrap;
		UiAddressMode addressV = UiAddressMode::Wrap;
	};

	struct ProjectedPrimitiveState
	{
		ProjectedTextureStage textureStages[kMaxMaterialTextureStages];
		float outlineColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
		bool outline = false;
		CullMode cullMode = CullMode::Back;
	};
}
}
