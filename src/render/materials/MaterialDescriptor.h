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

	// Frozen SMD/SMB material codes are decoded at mesh/CPU-material preparation,
	// never interpreted as API state by a backend. Code 1 is a disabled layer in
	// the CPU path; retained world meshes preserve their existing Modulate fallback.
	inline TextureOperation DecodeAssetTextureOperation(std::uint32_t code)
	{
		switch(code)
		{
		case 2: return TextureOperation::SelectTexture;
		case 3: return TextureOperation::SelectCurrent;
		case 5: return TextureOperation::Modulate2X;
		case 6: return TextureOperation::Modulate4X;
		case 7: return TextureOperation::Add;
		case 8: return TextureOperation::AddSigned;
		case 9: return TextureOperation::AddSigned2X;
		case 10: return TextureOperation::Subtract;
		default: return TextureOperation::Modulate;
		}
	}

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
