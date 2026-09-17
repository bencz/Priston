#pragma once

#include <cstdint>

#include "render/scene/RenderMesh.h"
#include "presentation/ui/UiDrawList.h"

namespace Priston
{
namespace Render
{
	enum class ProjectedTextureOperation : std::uint8_t
	{
		Disable,
		SelectArgument1,
		SelectArgument2,
		Modulate,
		Modulate2X,
		Modulate4X,
		Add,
		AddSigned,
		AddSigned2X,
		Subtract
	};

	enum class ProjectedTextureArgumentSource : std::uint8_t
	{
		Diffuse,
		Current,
		Texture,
		TextureFactor
	};

	struct ProjectedTextureArgument
	{
		ProjectedTextureArgumentSource source = ProjectedTextureArgumentSource::Current;
		bool complement = false;
		bool alphaReplicate = false;
	};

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
		ProjectedTextureOperation colorOperation = ProjectedTextureOperation::Disable;
		ProjectedTextureArgument colorArgument1{
			ProjectedTextureArgumentSource::Texture, false, false};
		ProjectedTextureArgument colorArgument2{
			ProjectedTextureArgumentSource::Current, false, false};
		ProjectedTextureOperation alphaOperation = ProjectedTextureOperation::Disable;
		ProjectedTextureArgument alphaArgument1{
			ProjectedTextureArgumentSource::Texture, false, false};
		ProjectedTextureArgument alphaArgument2{
			ProjectedTextureArgumentSource::Current, false, false};
		UiSamplingMode sampling = UiSamplingMode::Point;
		UiAddressMode addressU = UiAddressMode::Wrap;
		UiAddressMode addressV = UiAddressMode::Wrap;
	};

	struct ProjectedPrimitiveState
	{
		ProjectedTextureStage textureStages[kMaxMaterialTextureStages];
		float textureFactor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
		CullMode cullMode = CullMode::Back;
	};
}
}
