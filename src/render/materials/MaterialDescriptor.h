#pragma once

#include <cstdint>

namespace Priston
{
namespace Render
{
	constexpr unsigned int kMaxMaterialTextureStages = 8;

	// Backend-neutral material state consumed by the modern renderer. Legacy
	// smMATERIAL values are translated once while a mesh is built; OpenGL and
	// D3D11 never interpret Direct3D 7/8 blend or texture-operation constants in
	// the draw loop.
	enum class BlendMode : std::uint8_t
	{
		Opaque,
		Alpha,
		Color,
		Shadow,
		Additive,
		AdditiveColor,
		InverseShadow,
		Count
	};

	enum class TextureOperation : std::uint8_t
	{
		Modulate,
		SelectTexture,
		SelectCurrent,
		Modulate2X,
		Modulate4X,
		Add,
		AddSigned,
		AddSigned2X,
		Subtract
	};

	enum class CullMode : std::uint8_t
	{
		Back,
		None
	};

	struct MaterialDescriptor
	{
		unsigned int textureCount = 0;
		unsigned int textureFormState[kMaxMaterialTextureStages] = {};
		TextureOperation textureOperation[kMaxMaterialTextureStages] = {};
		BlendMode blendMode = BlendMode::Opaque;
		CullMode cullMode = CullMode::Back;
		bool mapOpacity = false;
		bool animatedTexture = false;
		bool latePass = false;
		bool writesDepth = true;
		bool renderLatter = false;
	};

}
}
