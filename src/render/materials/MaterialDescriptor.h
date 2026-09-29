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

	// Source material/Lua blend codes are decoded before native submission.
	inline BlendMode DecodeAssetBlendMode(std::uint32_t code)
	{
		switch(code)
		{
		case 1: return BlendMode::Alpha;
		case 2: return BlendMode::Color;
		case 3: return BlendMode::Shadow;
		case 4: return BlendMode::Additive;
		case 5: return BlendMode::AdditiveColor;
		case 6: return BlendMode::InverseShadow;
		default: return BlendMode::Opaque;
		}
	}

	// Only these blends can hide what lies behind them. A glow texel over black or
	// a shadow-mask texel over white leaves the destination unchanged, so the other
	// blends are drawn after occluding geometry and never write depth: writing it
	// would erase the scenery drawn behind them afterwards.
	inline bool BlendOccludes(BlendMode blend)
	{
		return blend == BlendMode::Opaque || blend == BlendMode::Alpha;
	}

	enum class CullMode : std::uint8_t
	{
		Back,
		None
	};

	enum class ShadingModel : std::uint8_t { Priston, MetallicRoughness, Unlit };
	// Priston modulation consumes display-encoded bytes; PBR consumes linear light.
	// ScalarR..ScalarA hold the single channel their bindings read, moved to R.
	enum class AssetTextureUsage : std::uint8_t { Source, Normal, PristonColor, ScalarR, ScalarG, ScalarB, ScalarA };
	inline bool IsScalarUsage(AssetTextureUsage usage)
	{
		return usage >= AssetTextureUsage::ScalarR && usage <= AssetTextureUsage::ScalarA;
	}
	inline unsigned ScalarUsageChannel(AssetTextureUsage usage)
	{
		return static_cast<unsigned>(usage) - static_cast<unsigned>(AssetTextureUsage::ScalarR);
	}
	enum class TextureAddress : std::uint8_t { Repeat, Clamp, Mirror };
	enum class MipFilter : std::uint8_t { None, Nearest, Linear };
	struct TextureSampling
	{
		TextureAddress u = TextureAddress::Repeat, v = TextureAddress::Repeat;
		bool minLinear = true, magLinear = true;
		MipFilter mip = MipFilter::Linear;
		unsigned Key() const noexcept
		{
			return static_cast<unsigned>(u) | (static_cast<unsigned>(v) << 2) |
				(static_cast<unsigned>(minLinear) << 4) | (static_cast<unsigned>(magLinear) << 5) |
				(static_cast<unsigned>(mip) << 6);
		}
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
		ShadingModel shadingModel = ShadingModel::Priston;
		float baseColor[4] = {1, 1, 1, 1};
		float emissive[3] = {};
		float roughness = 1, metallic = 0, normalScale = 1, occlusionStrength = 1;
		// Parallax: depth of the height map in stage 6 (0 disables it) and the
		// stages read through its coordinates, which parallax displaces.
		float heightScale = 0;
		unsigned int parallaxStages = 0;
		float alphaCutoff = 0.5f;
		bool derivativeNormalFrame = false;
		// 0=source policy, 1=opaque, 2=mask, 3=blend (native AlphaMode).
		unsigned int alphaMode = 0;
		unsigned int textureSemantic[kMaxMaterialTextureStages] = {};
		unsigned int textureChannel[kMaxMaterialTextureStages] = {};
		AssetTextureUsage textureUsage[kMaxMaterialTextureStages] = {};
		int textureBindingIndex[kMaxMaterialTextureStages] = {-1, -1, -1, -1, -1, -1, -1, -1};
		TextureSampling textureSampling[kMaxMaterialTextureStages];
	};

}
}
