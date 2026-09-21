#pragma once

#include <cstdint>

#include "render/materials/MaterialDescriptor.h"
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

	// smMATERIAL::TextureStageState is a frozen SMD/SMB uint32 field. Decode
	// asset codes here only; runtime enumerators need not match disk IDs.
	inline ProjectedTextureOperation DecodeAssetTextureOperation(std::uint32_t code)
	{
		switch(code)
		{
		case 1: return ProjectedTextureOperation::Disable;
		case 2: return ProjectedTextureOperation::SelectArgument1;
		case 3: return ProjectedTextureOperation::SelectArgument2;
		case 5: return ProjectedTextureOperation::Modulate2X;
		case 6: return ProjectedTextureOperation::Modulate4X;
		case 7: return ProjectedTextureOperation::Add;
		case 8: return ProjectedTextureOperation::AddSigned;
		case 9: return ProjectedTextureOperation::AddSigned2X;
		case 10: return ProjectedTextureOperation::Subtract;
		case 0: case 4: default: return ProjectedTextureOperation::Modulate;
		}
	}

	struct ProjectedTextureArgument
	{
		ProjectedTextureArgumentSource source = ProjectedTextureArgumentSource::Current;
		bool complement = false;
		bool alphaReplicate = false;
	};

	// Backend-neutral representation of a projected primitive. smRender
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
