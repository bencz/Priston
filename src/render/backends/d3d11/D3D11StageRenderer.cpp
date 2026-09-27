#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "priston_render_shaders.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/shared/WorldMaterialStages.h"
#include "render/shared/WorldBatchOrder.h"

#include <cstddef>
#include <d3dcompiler.h>
#include <string.h>
#include <string>

#include "core/diagnostics/Log.h"

namespace
{
	// The constant-buffer layout mirrors StageShaderConstants exactly. smLib3d
	// supplies vertex colour, while this shader preserves authored
	// texture modulation and signed Color_R/G/B/A adjustment.
const std::string kStageShaderText =
    std::string(Priston::Render::EmbeddedShaders::d3d11_stage_constants) +
    Priston::Render::EmbeddedShaders::d3d11_world_interface +
    Priston::Render::EmbeddedShaders::d3d11_stage +
    Priston::Render::EmbeddedShaders::d3d11_shadow_receiver +
    Priston::Render::EmbeddedShaders::d3d11_point_shadow +
    Priston::Render::EmbeddedShaders::d3d11_material +
    Priston::Render::EmbeddedShaders::d3d11_pbr +
    Priston::Render::EmbeddedShaders::d3d11_stage_fragment;
const char *kStageShaderSource = kStageShaderText.c_str();

// Both actor color and shadow programs share the native deformation contract.
const std::string kSkinnedShaderText =
    std::string(Priston::Render::EmbeddedShaders::d3d11_stage_constants) +
    Priston::Render::EmbeddedShaders::d3d11_actor_interface +
    Priston::Render::EmbeddedShaders::d3d11_world_interface +
    Priston::Render::EmbeddedShaders::d3d11_stage_skinned;
const char *kSkinnedShaderSource = kSkinnedShaderText.c_str();

const std::string kShadowShaderText =
    std::string(Priston::Render::EmbeddedShaders::d3d11_stage_constants) +
    Priston::Render::EmbeddedShaders::d3d11_actor_interface +
    Priston::Render::EmbeddedShaders::d3d11_shadow;
const char *kShadowShaderSource = kShadowShaderText.c_str();

template <typename T> void SafeRelease(T **value)
{
	if (value && *value)
	{
		(*value)->Release();
		*value = 0;
	}
	}

	bool CompileShader(const char *source, const char *entryPoint, const char *target, ID3DBlob **shaderBlob)
	{
		UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR;
#ifdef NDEBUG
		flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
		flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
		ID3DBlob *errorBlob = 0;
		HRESULT hr = D3DCompile(
			source,
			strlen(source),
			"StageShader",
			NULL,
			NULL,
			entryPoint,
			target,
			flags,
			0,
			shaderBlob,
			&errorBlob);

		if(FAILED(hr))
		{
			if(errorBlob)
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile %s failed: %s", entryPoint, (const char *)errorBlob->GetBufferPointer());
				errorBlob->Release();
			}
			else
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile %s failed: 0x%08X", entryPoint, hr);
			}
			return false;
		}

		SafeRelease(&errorBlob);
		return true;
	}

	bool CreateBlendState(
		ID3D11Device *device,
		BOOL enable,
		D3D11_BLEND source,
		D3D11_BLEND destination,
		ID3D11BlendState **state)
	{
		auto alphaFactor = [](D3D11_BLEND factor) {
			switch(factor)
			{
			case D3D11_BLEND_SRC_COLOR: return D3D11_BLEND_SRC_ALPHA;
			case D3D11_BLEND_INV_SRC_COLOR: return D3D11_BLEND_INV_SRC_ALPHA;
			case D3D11_BLEND_DEST_COLOR: return D3D11_BLEND_DEST_ALPHA;
			case D3D11_BLEND_INV_DEST_COLOR: return D3D11_BLEND_INV_DEST_ALPHA;
			default: return factor;
			}
		};

		D3D11_BLEND_DESC blendDesc = {};
		blendDesc.RenderTarget[0].BlendEnable = enable;
		blendDesc.RenderTarget[0].SrcBlend = source;
		blendDesc.RenderTarget[0].DestBlend = destination;
		blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
		// D3D11 separates RGB and alpha factors. Legacy D3D and glBlendFunc apply
		// the selected color factor component-wise, so map color factors to their
		// alpha equivalents to keep intermediate-target alpha identical.
		blendDesc.RenderTarget[0].SrcBlendAlpha = alphaFactor(source);
		blendDesc.RenderTarget[0].DestBlendAlpha = alphaFactor(destination);
		blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

		HRESULT hr = device->CreateBlendState(&blendDesc, state);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBlendState failed: 0x%08X", hr);
			return false;
		}

		return true;
	}

	bool CreateDepthState(ID3D11Device *device, D3D11_DEPTH_WRITE_MASK writeMask, ID3D11DepthStencilState **state)
	{
		D3D11_DEPTH_STENCIL_DESC depthDesc = {};
		depthDesc.DepthEnable = TRUE;
		depthDesc.DepthWriteMask = writeMask;
		depthDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

		HRESULT hr = device->CreateDepthStencilState(&depthDesc, state);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateDepthStencilState failed: 0x%08X", hr);
			return false;
		}

		return true;
	}

}

namespace Priston
{
namespace Render
{
	bool D3D11StageRenderer::BindAssetSamplers(ID3D11DeviceContext *context, const MaterialDescriptor &material)
	{
		if(material.shadingModel == ShadingModel::Priston) return true;
		ID3D11SamplerState *samplers[kMaxMaterialTextureStages]{};
		for(unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const auto &source = material.textureSampling[stage];
			auto found = assetSamplers_.find(source.Key());
			if(found == assetSamplers_.end())
			{
				D3D11_SAMPLER_DESC desc{};
				const D3D11_TEXTURE_ADDRESS_MODE addresses[] = {D3D11_TEXTURE_ADDRESS_WRAP,
					D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_MIRROR};
				desc.AddressU = addresses[static_cast<unsigned>(source.u)];
				desc.AddressV = addresses[static_cast<unsigned>(source.v)];
				desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
				desc.Filter = static_cast<D3D11_FILTER>((source.minLinear ? 0x10 : 0) |
					(source.magLinear ? 0x4 : 0) | (source.mip == MipFilter::Linear ? 1 : 0));
				// Trilinear world textures keep their detail at grazing angles.
				if(source.minLinear && source.magLinear && source.mip == MipFilter::Linear)
				{
					desc.Filter = D3D11_FILTER_ANISOTROPIC;
					desc.MaxAnisotropy = 16;
				}
				desc.MaxLOD = source.mip == MipFilter::None ? 0.0f : D3D11_FLOAT32_MAX;
				ID3D11Device *device = nullptr;
				context->GetDevice(&device);
				ID3D11SamplerState *sampler = nullptr;
				const auto result = device->CreateSamplerState(&desc, &sampler);
				device->Release();
				if(FAILED(result))
				{
					Log::getInstance()->output(LOG_ERROR, "Asset sampler creation failed: 0x%08X", result);
					return false;
				}
				found = assetSamplers_.emplace(source.Key(), sampler).first;
			}
			samplers[stage] = found->second;
		}
		context->PSSetSamplers(2, kMaxMaterialTextureStages, samplers);
		return true;
	}

	D3D11StageRenderer::D3D11StageRenderer() :
		vertexShader_(0),
		pixelShader_(0),
		inputLayout_(0),
		constantBuffer_(0),
		sampler_(0),
		singleSidedRasterizerState_(0),
		twoSidedRasterizerState_(0),
		depthWriteState_(0),
		depthReadState_(0),
		skinnedVertexShader_(0),
		skinnedInputLayout_(0),
		paletteBuffer_(0),
		actorNormalsBuffer_(0),
		shadowSampler_(0),
		shadowVertexShader_(0),
		skinnedShadowVertexShader_(0),
		shadowPixelShader_(0),
		shadowInputLayout_(0),
		skinnedShadowInputLayout_(0),
		shadowRasterizerState_(0),
		shadowBlendState_(0)
	{
		memset(blendStates_, 0, sizeof(blendStates_));
		memset(shadowViews_, 0, sizeof(shadowViews_));
	}

	D3D11StageRenderer::~D3D11StageRenderer()
	{
		Shutdown();
	}

	bool D3D11StageRenderer::Initialize(ID3D11Device *device)
	{
		if(!device)
			return false;

		Shutdown();

		ID3DBlob *vertexBlob = 0;
		ID3DBlob *pixelBlob = 0;
		const bool shadowGather = device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_10_1;
		const std::string pixelSource = (shadowGather ? "#define PRISTON_SHADOW_GATHER 1\n" : "") +
			kStageShaderText;
		if(!CompileShader(kStageShaderSource, "VSMain", "vs_4_0", &vertexBlob) ||
			!CompileShader(pixelSource.c_str(), "PSMain", shadowGather ? "ps_4_1" : "ps_4_0", &pixelBlob))
		{
			SafeRelease(&pixelBlob);
			SafeRelease(&vertexBlob);
			return false;
		}

		HRESULT hr = device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), NULL, &vertexShader_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateVertexShader failed: 0x%08X", hr);
			SafeRelease(&pixelBlob);
			SafeRelease(&vertexBlob);
			Shutdown();
			return false;
		}

		hr = device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), NULL, &pixelShader_);
		SafeRelease(&pixelBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreatePixelShader failed: 0x%08X", hr);
			SafeRelease(&vertexBlob);
			Shutdown();
			return false;
		}

		D3D11_INPUT_ELEMENT_DESC elements[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, x)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, nx)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, tangent)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0, static_cast<UINT>(offsetof(WorldVertex, light)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 0 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 1 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 2 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 3, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 3 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 4, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 4 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 5, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 5 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 7, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(WorldVertex, uv) + 7 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};

		hr = device->CreateInputLayout(elements, sizeof(elements) / sizeof(elements[0]), vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), &inputLayout_);
		SafeRelease(&vertexBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateInputLayout failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC constantDesc = {};
		// Changed payloads use WRITE_DISCARD so queued draws retain their previous
		// contents. Byte-identical payloads keep the last successful upload.
		constantDesc.Usage = D3D11_USAGE_DYNAMIC;
		constantDesc.ByteWidth = sizeof(StageShaderConstants);
		constantDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		constantDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&constantDesc, NULL, &constantBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer constants failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_SAMPLER_DESC samplerDesc = {};
		samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
		samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		samplerDesc.MaxAnisotropy = 16;
		samplerDesc.MipLODBias = 0.0f; // Match the OpenGL texture footprint without sharpening aliasing.
		samplerDesc.MinLOD = 0.0f;
		samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&samplerDesc, &sampler_);
		if(SUCCEEDED(hr))
		{
			D3D11_SAMPLER_DESC alphaDesc = samplerDesc;
			alphaDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
			alphaDesc.MaxAnisotropy = 1;
			hr = device->CreateSamplerState(&alphaDesc, &shadowAlphaSampler_);
		}
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateSamplerState failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		D3D11_SAMPLER_DESC shadowSamplerDesc = {};
		// Receiver-plane comparisons use the depth of each texel independently.
		shadowSamplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
		shadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		shadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
		shadowSamplerDesc.MinLOD = 0.0f;
		shadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&shadowSamplerDesc, &shadowSampler_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateSamplerState shadow comparison failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC rasterizerDesc = {};
		rasterizerDesc.FillMode = D3D11_FILL_SOLID;
		rasterizerDesc.CullMode = D3D11_CULL_BACK;
		// Back-face culling preserves the authored counter-clockwise faces.
		rasterizerDesc.FrontCounterClockwise = TRUE;
		rasterizerDesc.DepthClipEnable = TRUE;
		rasterizerDesc.ScissorEnable = TRUE;
		hr = device->CreateRasterizerState(&rasterizerDesc, &singleSidedRasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		rasterizerDesc.FrontCounterClockwise = FALSE;
		hr = device->CreateRasterizerState(&rasterizerDesc, &mirroredRasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState (mirrored) failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		rasterizerDesc.FrontCounterClockwise = TRUE;
		rasterizerDesc.CullMode = D3D11_CULL_NONE;
		hr = device->CreateRasterizerState(&rasterizerDesc, &twoSidedRasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState (two-sided) failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		if(!CreateBlendState(device, FALSE, D3D11_BLEND_ONE, D3D11_BLEND_ZERO, &blendStates_[static_cast<int>(BlendMode::Opaque)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, &blendStates_[static_cast<int>(BlendMode::Alpha)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_INV_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::Color)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_ZERO, D3D11_BLEND_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::Shadow)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE, &blendStates_[static_cast<int>(BlendMode::Additive)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_ONE, &blendStates_[static_cast<int>(BlendMode::AdditiveColor)]) ||
			!CreateBlendState(device, TRUE, D3D11_BLEND_ZERO, D3D11_BLEND_INV_SRC_COLOR, &blendStates_[static_cast<int>(BlendMode::InverseShadow)]) ||
			!CreateDepthState(device, D3D11_DEPTH_WRITE_MASK_ALL, &depthWriteState_) ||
			!CreateDepthState(device, D3D11_DEPTH_WRITE_MASK_ZERO, &depthReadState_))
		{
			Shutdown();
			return false;
		}

		// GPU skinning pipeline: skinned vertex shader, its input layout, and the
		// per-frame bone palette constant buffer (bound at b1).
		ID3DBlob *skinnedBlob = 0;
		if(!CompileShader(kSkinnedShaderSource, "VSMain", "vs_4_0", &skinnedBlob))
		{
			Shutdown();
			return false;
		}
		hr = device->CreateVertexShader(skinnedBlob->GetBufferPointer(), skinnedBlob->GetBufferSize(), NULL, &skinnedVertexShader_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateVertexShader (skinned) failed: 0x%08X", hr);
			SafeRelease(&skinnedBlob);
			Shutdown();
			return false;
		}

		D3D11_INPUT_ELEMENT_DESC skinnedElements[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, normal)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, tangent)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0, static_cast<UINT>(offsetof(SkinnedVertex, light)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, joints)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "BLENDWEIGHT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, weights)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 1, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, lightingVector)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 1, DXGI_FORMAT_R32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, lightingMode)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 0 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 1 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 2 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 3, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 3 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 4, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 4 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 5, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 5 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 7, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SkinnedVertex, uv) + 7 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};
		hr = device->CreateInputLayout(skinnedElements, sizeof(skinnedElements) / sizeof(skinnedElements[0]), skinnedBlob->GetBufferPointer(), skinnedBlob->GetBufferSize(), &skinnedInputLayout_);
		SafeRelease(&skinnedBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateInputLayout (skinned) failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC paletteDesc = {};
		paletteDesc.Usage = D3D11_USAGE_DYNAMIC;
		paletteDesc.ByteWidth = kMaxSkinningBones * 16 * sizeof(float);
		paletteDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		paletteDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&paletteDesc, NULL, &paletteBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer bone palette failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC normalsDesc = {};
		normalsDesc.Usage = D3D11_USAGE_DYNAMIC;
		normalsDesc.ByteWidth = kMaxSkinningBones * sizeof(ActorNormalMatrix);
		normalsDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		normalsDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&normalsDesc, NULL, &actorNormalsBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateBuffer actor lighting failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		ID3DBlob *shadowVertexBlob = nullptr;
		ID3DBlob *skinnedShadowVertexBlob = nullptr;
		ID3DBlob *shadowPixelBlob = nullptr;
		if(!CompileShader(kShadowShaderSource, "VSStatic", "vs_4_0", &shadowVertexBlob) ||
			!CompileShader(kShadowShaderSource, "VSSkinned", "vs_4_0", &skinnedShadowVertexBlob) ||
			!CompileShader(kShadowShaderSource, "PSShadow", "ps_4_0", &shadowPixelBlob))
		{
			SafeRelease(&shadowVertexBlob);
			SafeRelease(&skinnedShadowVertexBlob);
			SafeRelease(&shadowPixelBlob);
			Shutdown();
			return false;
		}
		hr = device->CreateVertexShader(shadowVertexBlob->GetBufferPointer(),
			shadowVertexBlob->GetBufferSize(), nullptr, &shadowVertexShader_);
		if(SUCCEEDED(hr))
			hr = device->CreateVertexShader(skinnedShadowVertexBlob->GetBufferPointer(),
				skinnedShadowVertexBlob->GetBufferSize(), nullptr, &skinnedShadowVertexShader_);
		if(SUCCEEDED(hr))
			hr = device->CreatePixelShader(shadowPixelBlob->GetBufferPointer(),
				shadowPixelBlob->GetBufferSize(), nullptr, &shadowPixelShader_);
		SafeRelease(&shadowPixelBlob);
		if(FAILED(hr))
		{
			SafeRelease(&shadowVertexBlob);
			SafeRelease(&skinnedShadowVertexBlob);
			Log::getInstance()->output(LOG_ERROR,
				"CreateShader directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		const D3D11_INPUT_ELEMENT_DESC shadowElements[] = {
			{"COLOR", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0,
				static_cast<UINT>(offsetof(WorldVertex, light)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(WorldVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,
				static_cast<UINT>(offsetof(WorldVertex, x)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(WorldVertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0}};
		hr = device->CreateInputLayout(shadowElements,
			static_cast<UINT>(sizeof(shadowElements) / sizeof(shadowElements[0])),
			shadowVertexBlob->GetBufferPointer(), shadowVertexBlob->GetBufferSize(),
			&shadowInputLayout_);
		SafeRelease(&shadowVertexBlob);
		const D3D11_INPUT_ELEMENT_DESC skinnedShadowElements[] = {
			{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, joints)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"BLENDWEIGHT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, weights)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"COLOR", 0, DXGI_FORMAT_R16G16B16A16_SINT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, light)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"COLOR", 1, DXGI_FORMAT_R32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, lightingMode)), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 6, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, uv) + 6 * sizeof(float) * 2), D3D11_INPUT_PER_VERTEX_DATA, 0},
			{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				static_cast<UINT>(offsetof(SkinnedVertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0}};
		if(SUCCEEDED(hr))
			hr = device->CreateInputLayout(skinnedShadowElements,
				static_cast<UINT>(sizeof(skinnedShadowElements) / sizeof(skinnedShadowElements[0])),
				skinnedShadowVertexBlob->GetBufferPointer(),
				skinnedShadowVertexBlob->GetBufferSize(), &skinnedShadowInputLayout_);
		SafeRelease(&skinnedShadowVertexBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateInputLayout directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC shadowRasterizer = {};
		shadowRasterizer.FillMode = D3D11_FILL_SOLID;
		shadowRasterizer.CullMode = D3D11_CULL_NONE;
		shadowRasterizer.DepthBias = 30;
		// Receiver-plane comparisons already account for slope at each texel.
		// A slope-sized caster offset detaches nearby shadows at grazing angles.
		shadowRasterizer.SlopeScaledDepthBias = 0.0f;
		shadowRasterizer.DepthBiasClamp = 0.0f;
		shadowRasterizer.DepthClipEnable = TRUE;
		hr = device->CreateRasterizerState(&shadowRasterizer, &shadowRasterizerState_);
		D3D11_BLEND_DESC shadowBlend = {};
		shadowBlend.RenderTarget[0].RenderTargetWriteMask = 0;
		if(SUCCEEDED(hr))
			hr = device->CreateBlendState(&shadowBlend, &shadowBlendState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"CreateState directional shadow failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		return true;
	}

	void D3D11StageRenderer::Shutdown()
	{
		shadowBindings_ = {};
		constantCache_.Invalidate();
		paletteCache_.BeginFrame();
		for(auto& buffer : framePaletteBuffers_) SafeRelease(&buffer);
		SafeRelease(&shadowBlendState_);
		SafeRelease(&shadowRasterizerState_);
		SafeRelease(&skinnedShadowInputLayout_);
		SafeRelease(&shadowInputLayout_);
		SafeRelease(&shadowPixelShader_);
		SafeRelease(&skinnedShadowVertexShader_);
		SafeRelease(&shadowVertexShader_);
		SafeRelease(&shadowSampler_);
		SafeRelease(&shadowAlphaSampler_);
		pointShadowView_ = nullptr;
		memset(shadowViews_, 0, sizeof(shadowViews_));
		SafeRelease(&actorNormalsBuffer_);
		SafeRelease(&paletteBuffer_);
		SafeRelease(&skinnedInputLayout_);
		SafeRelease(&skinnedVertexShader_);
		SafeRelease(&depthReadState_);
		SafeRelease(&depthWriteState_);
		for(int i = 0; i < static_cast<int>(BlendMode::Count); ++i)
			SafeRelease(&blendStates_[i]);
		SafeRelease(&twoSidedRasterizerState_);
		SafeRelease(&mirroredRasterizerState_);
		for(auto &view : lightClusterViews_) SafeRelease(&view);
		for(auto &buffer : lightClusterBuffers_) SafeRelease(&buffer);
		lightClusterGenerations_ = {};
		lightClusters_.Clear();
		SafeRelease(&singleSidedRasterizerState_);
		SafeRelease(&sampler_);
		for(auto &entry : assetSamplers_) SafeRelease(&entry.second);
		assetSamplers_.clear();
		SafeRelease(&constantBuffer_);
		SafeRelease(&inputLayout_);
		SafeRelease(&pixelShader_);
		SafeRelease(&vertexShader_);
	}

	bool D3D11StageRenderer::UpdateStageConstants(ID3D11DeviceContext *context,
		const StageShaderConstants &data)
	{
		if(constantCache_.Matches(data))
			return true;
		D3D11_MAPPED_SUBRESOURCE mapped;
		const HRESULT result = context->Map(constantBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(result))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 stage constant-buffer map failed: 0x%08X", result);
			return false;
		}
		memcpy(mapped.pData, &data, sizeof(StageShaderConstants));
		context->Unmap(constantBuffer_, 0);
		constantCache_.Commit(data);
		++statistics_.constantBufferUpdates;
		statistics_.constantBufferBytes += sizeof(StageShaderConstants);
		return true;
	}

	ID3D11Buffer* D3D11StageRenderer::PrepareSkinningPalette(ID3D11DeviceContext* context,
		const float* palette, int boneCount, std::uint64_t poseRevision)
	{
		auto* entry = paletteCache_.Acquire(poseRevision, boneCount);
		ID3D11Buffer*& buffer = entry ? framePaletteBuffers_[entry->slot] : paletteBuffer_;
		if(entry && entry->uploaded) return buffer;
		if(!buffer)
		{
			D3D11_BUFFER_DESC description{};
			paletteBuffer_->GetDesc(&description);
			ID3D11Device* device = nullptr;
			context->GetDevice(&device);
			const HRESULT result = device->CreateBuffer(&description, nullptr, &buffer);
			device->Release();
			if(FAILED(result))
			{
				Log::getInstance()->output(LOG_ERROR,
					"D3D11 frame bone-palette allocation failed: 0x%08X", result);
				return nullptr;
			}
		}
		D3D11_MAPPED_SUBRESOURCE mapped{};
		const HRESULT result = context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(result))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 bone-palette map failed: 0x%08X", result);
			return nullptr;
		}
		const auto bytes = static_cast<std::size_t>(boneCount) * 16 * sizeof(float);
		memcpy(mapped.pData, palette, bytes);
		context->Unmap(buffer, 0);
		if(entry) entry->uploaded = true;
		++statistics_.actorPaletteUpdates;
		statistics_.actorPaletteBytes += bytes;
		return buffer;
	}

	bool D3D11StageRenderer::BindLightClusters(ID3D11DeviceContext *context, const FramePointLights &lights,
		StageShaderConstants &constants)
	{
		std::fill(std::begin(constants.lightClusterParameters), std::end(constants.lightClusterParameters), 0.0f);
		ID3D11ShaderResourceView *none = nullptr;
		if(constants.pointLightParameters[1] <= 0.5f)
		{
			context->PSSetShaderResources(15, 1, &none);
			return false;
		}
		UINT viewports = 1;
		D3D11_VIEWPORT viewport{};
		context->RSGetViewports(&viewports, &viewport);
		const auto resolved = lightClusters_.Resolve(lights, constants, viewports ? viewport.Width : 0.0f,
			viewports ? viewport.Height : 0.0f);
		const unsigned slot = resolved.slot;
		if(!lightClusterBuffers_[slot])
		{
			ID3D11Device *device = nullptr;
			context->GetDevice(&device);
			constexpr UINT capacity = kLightClusterCount + kMaxFramePointLights * kLightClusterWords + kLightClusterIndexCapacity;
			D3D11_BUFFER_DESC description{};
			description.ByteWidth = capacity * sizeof(std::uint32_t);
			description.Usage = D3D11_USAGE_DYNAMIC;
			description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			D3D11_SHADER_RESOURCE_VIEW_DESC view{};
			view.Format = DXGI_FORMAT_R32_UINT;
			view.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
			view.Buffer.NumElements = capacity;
			const bool created = device && SUCCEEDED(device->CreateBuffer(&description, nullptr, &lightClusterBuffers_[slot])) &&
				SUCCEEDED(device->CreateShaderResourceView(lightClusterBuffers_[slot], &view, &lightClusterViews_[slot]));
			SafeRelease(&device);
			if(!created)
			{
				Log::getInstance()->output(LOG_ERROR, "D3D11 light cluster buffer creation failed");
				SafeRelease(&lightClusterViews_[slot]);
				SafeRelease(&lightClusterBuffers_[slot]);
				context->PSSetShaderResources(15, 1, &none);
				return false;
			}
			lightClusterGenerations_[slot] = 0;
		}
		if(lightClusterGenerations_[slot] != resolved.generation)
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if(FAILED(context->Map(lightClusterBuffers_[slot], 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				context->PSSetShaderResources(15, 1, &none);
				return false;
			}
			memcpy(mapped.pData, resolved.data->words.data(), resolved.data->words.size() * sizeof(std::uint32_t));
			context->Unmap(lightClusterBuffers_[slot], 0);
			lightClusterGenerations_[slot] = resolved.generation;
		}
		context->PSSetShaderResources(15, 1, &lightClusterViews_[slot]);
		std::copy(std::begin(resolved.data->parameters), std::end(resolved.data->parameters), constants.lightClusterParameters);
		return constants.lightClusterParameters[0] > 0.0f;
	}

	void D3D11StageRenderer::Draw(
		ID3D11DeviceContext *context,
		const D3D11Mesh &mesh,
		const StageShaderConstants &viewConstants,
		const FramePointLights &frameLights,
		const std::vector<WorldBatchState> &batches,
		bool depthWriteEnabled,
		const std::vector<D3D11BatchTextureSet> *batchTextures)
	{
		if(!context || mesh.Empty() || !vertexShader_ || !pixelShader_ || !inputLayout_ || !constantBuffer_)
			return;
		shadowBindings_.Forget();
		StageShaderConstants constants = viewConstants;
		const bool clustered = BindLightClusters(context, frameLights, constants);

		UINT stride = mesh.VertexStride();
		UINT offset = 0;
		ID3D11Buffer *vertexBuffer = mesh.VertexBuffer();
		ID3D11Buffer *indexBuffer = mesh.IndexBuffer();
		context->IASetInputLayout(inputLayout_);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);

		context->VSSetShader(vertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->PSSetSamplers(1, 1, &shadowSampler_);
		context->PSSetShaderResources(8, kDirectionalShadowCascadeCount, shadowViews_);
		context->PSSetShaderResources(11, 1, &pointShadowView_);
		context->PSSetShaderResources(12, 3, environmentViews_);
		context->PSSetSamplers(10, 1, &environmentSampler_);
		context->RSSetState(SingleSided());
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		if(batches.empty())
		{
			StageShaderConstants drawConstants = constants;
			if(!clustered)
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, nullptr, nullptr, &drawConstants);
			drawConstants.alphaRef = 0.0f;
			memset(drawConstants.textureStages, 0, sizeof(drawConstants.textureStages));
			ID3D11ShaderResourceView *nullViews[kMaxMaterialTextureStages] = {};
			context->OMSetDepthStencilState(depthWriteEnabled ? depthWriteState_ : depthReadState_, 0);
			context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Opaque)], blendFactor, 0xFFFFFFFF);
			context->PSSetShaderResources(0, kMaxMaterialTextureStages, nullViews);
			if(!UpdateStageConstants(context, drawConstants))
				return;
			++statistics_.submittedDraws;
			statistics_.submittedTriangles += mesh.IndexCount() / 3;
			context->DrawIndexed(mesh.IndexCount(), 0, 0);
			return;
		}

		// Track the last bound pipeline state so consecutive batches that share it
		// skip the redundant API calls (a major D3D11 CPU cost). The sentinels force
		// the first batch to bind.
		ID3D11DepthStencilState *lastDepth = 0;
		ID3D11BlendState *lastBlend = 0;
		ID3D11ShaderResourceView *lastViews[kMaxMaterialTextureStages];
		for(auto &view : lastViews) view = reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		ID3D11RasterizerState *lastRasterizer = 0;
		bool stateBound = false;

		// Match smRENDER3D's material-list order exactly: normal front, normal
		// rear (reverse registration), render_latter front, render_latter rear.
		const ClipVolume clipVolume(constants.worldViewProjection, true);
		for(const std::size_t i : WorldBatchOrder(batches, constants.cameraPosition))
		{
			const WorldBatchState &batchState = batches[i];
			const MeshBatch &batch = batchState.geometry;

			const D3D11BatchTextureSet *textures = batchTextures && i < batchTextures->size()
				? &(*batchTextures)[i] : nullptr;

			// Missing authored or resident base textures must not become opaque
			// vertex-colored surfaces, including when image decoding failed.
			if(batch.descriptor.shadingModel == ShadingModel::Priston &&
				(!batchState.texturePresent[0] || !textures || !textures->stages[0]))
				continue;

			const bool alphaTest = batchState.alphaTest;
			if (!VisibleBatch(batch, clipVolume))
			{
				continue;
			}

			const int blendIndex = static_cast<int>(BatchBlendMode(batch));

			StageShaderConstants drawConstants = constants;
			if(!clustered)
			{
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, nullptr, &drawConstants);
			}
			drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
			ConfigureShadowReceiver(BatchBlendMode(batch), constants, drawConstants, BatchSelfIlluminated(batch));
			ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
			if(!ConfigureTextureStages(batchState, textures, &drawConstants, views))
				continue;
			if(!BindAssetSamplers(context, batch.descriptor)) return;

			ID3D11DepthStencilState *depthState = depthWriteEnabled && BatchWritesDepth(batch)
				? depthWriteState_ : depthReadState_;
			ID3D11BlendState *blendState = blendStates_[blendIndex];
			ID3D11RasterizerState *rasterizerState = batch.descriptor.cullMode == CullMode::None ? twoSidedRasterizerState_ : SingleSided();
			if(!stateBound || depthState != lastDepth)
			{
				context->OMSetDepthStencilState(depthState, 0);
				lastDepth = depthState;
				++statistics_.pipelineStateChanges;
			}
			if(!stateBound || blendState != lastBlend)
			{
				context->OMSetBlendState(blendState, blendFactor, 0xFFFFFFFF);
				lastBlend = blendState;
				++statistics_.pipelineStateChanges;
			}
			if(!stateBound || memcmp(views, lastViews, sizeof(views)) != 0)
			{
				context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
				memcpy(lastViews, views, sizeof(views));
				++statistics_.textureBindings;
			}
			if(!stateBound || rasterizerState != lastRasterizer)
			{
				context->RSSetState(rasterizerState);
				lastRasterizer = rasterizerState;
				++statistics_.pipelineStateChanges;
			}
			stateBound = true;

			LodDraw draws[2];
			const unsigned int drawCount = WorldBatchDraws(batchState, draws);
			const auto submit = [&] {
				for(unsigned int draw = 0; draw < drawCount; ++draw)
				{
					drawConstants.lodParameters[0] = draws[draw].dither;
					if(!UpdateStageConstants(context, drawConstants))
						return false;
					++statistics_.submittedDraws;
					statistics_.submittedTriangles += draws[draw].indexCount / 3;
					context->DrawIndexed(draws[draw].indexCount, draws[draw].firstIndex, 0);
				}
				return true;
			};
			if(!submit())
				return;

			const int opacityStage = batchState.opacityStage;
			if(opacityStage >= 0 && ConfigureTextureStages(batchState, textures,
				&drawConstants, views, opacityStage))
			{
				context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Alpha)], blendFactor, 0xFFFFFFFF);
				lastBlend = blendStates_[static_cast<int>(BlendMode::Alpha)];
				++statistics_.pipelineStateChanges;
				context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
				memcpy(lastViews, views, sizeof(views));
				++statistics_.textureBindings;
				ConfigureShadowReceiver(BlendMode::Alpha, constants, drawConstants);
				if(!submit())
					return;
			}
		}
	}

	void D3D11StageRenderer::DrawSkinned(
		ID3D11DeviceContext *context,
		ID3D11Buffer *vertexBuffer,
		ID3D11Buffer *indexBuffer,
		const std::vector<WorldBatchState> &batches,
		const float *palette,
		const ActorNormalMatrix *normalMatrices,
		int boneCount,
		const StageShaderConstants &constants,
		const FramePointLights &frameLights,
		const float worldAnchor[3],
		bool depthWriteEnabled,
		const std::vector<D3D11BatchTextureSet> *batchTextures,
		std::uint64_t poseRevision)
	{
		if(!context || !vertexBuffer || !indexBuffer || !palette || !normalMatrices ||
			!skinnedVertexShader_ || !pixelShader_ || !skinnedInputLayout_ || !constantBuffer_ ||
			!paletteBuffer_ || !actorNormalsBuffer_ || batches.empty() || boneCount <= 0)
			return;
		shadowBindings_.Forget();

		// The first accepted batch prepares the palette; later passes can reuse it.
		if(boneCount > static_cast<int>(kMaxSkinningBones))
			boneCount = static_cast<int>(kMaxSkinningBones);
		StageShaderConstants actorConstants = constants;
		const bool clustered = BindLightClusters(context, frameLights, actorConstants);
		float blendFactor[4] = {};
		bool prepared = false;
		auto prepare = [&]() -> bool
		{
			auto* paletteBuffer = PrepareSkinningPalette(context, palette, boneCount, poseRevision);
			if(!paletteBuffer) return false;

			D3D11_MAPPED_SUBRESOURCE mappedNormals;
			const HRESULT lightingMap = context->Map(actorNormalsBuffer_, 0,
				D3D11_MAP_WRITE_DISCARD, 0, &mappedNormals);
			if(FAILED(lightingMap))
			{
				Log::getInstance()->output(LOG_ERROR,
					"D3D11 actor-lighting map failed: 0x%08X", lightingMap);
				return false;
			}
			memcpy(mappedNormals.pData, normalMatrices,
				(size_t)boneCount * sizeof(ActorNormalMatrix));
			context->Unmap(actorNormalsBuffer_, 0);
			++statistics_.actorPaletteUpdates;
			statistics_.actorPaletteBytes += static_cast<std::uint64_t>(boneCount) * sizeof(ActorNormalMatrix);

			UINT stride = sizeof(SkinnedVertex);
			UINT offset = 0;
			context->IASetInputLayout(skinnedInputLayout_);
			context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
			context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);

			context->VSSetShader(skinnedVertexShader_, NULL, 0);
			context->PSSetShader(pixelShader_, NULL, 0);
			context->VSSetConstantBuffers(0, 1, &constantBuffer_);
			context->VSSetConstantBuffers(1, 1, &paletteBuffer);
			context->VSSetConstantBuffers(2, 1, &actorNormalsBuffer_);
			context->PSSetConstantBuffers(0, 1, &constantBuffer_);
			context->PSSetSamplers(0, 1, &sampler_);
			context->PSSetSamplers(1, 1, &shadowSampler_);
			context->PSSetShaderResources(8, kDirectionalShadowCascadeCount, shadowViews_);
			context->PSSetShaderResources(11, 1, &pointShadowView_);
			context->PSSetShaderResources(12, 3, environmentViews_);
			context->PSSetSamplers(10, 1, &environmentSampler_);
			context->RSSetState(SingleSided());

			return true;
		};

		ID3D11DepthStencilState *lastDepth = 0;
		ID3D11BlendState *lastBlend = 0;
		ID3D11ShaderResourceView *lastViews[kMaxMaterialTextureStages];
		for(auto &view : lastViews) view = reinterpret_cast<ID3D11ShaderResourceView *>(~uintptr_t(0));
		ID3D11RasterizerState *lastRasterizer = 0;
		bool stateBound = false;

		const ClipVolume clipVolume(constants.worldViewProjection, true);
		for(const std::size_t i : WorldBatchOrder(batches, constants.cameraPosition))
		{
			const WorldBatchState &batchState = batches[i];
			const MeshBatch &batch = batchState.geometry;

			const D3D11BatchTextureSet *textures = batchTextures && i < batchTextures->size()
				? &(*batchTextures)[i] : nullptr;

			// Missing authored or resident base textures must not become opaque
			// vertex-colored surfaces, including when image decoding failed.
			if(batch.descriptor.shadingModel == ShadingModel::Priston &&
				(!batchState.texturePresent[0] || !textures || !textures->stages[0]))
				continue;

			const bool alphaTest = batchState.alphaTest;
			if (!VisibleBatch(batch, clipVolume))
			{
				continue;
			}

			if(!prepared)
			{
				if(!prepare()) return;
				prepared = true;
			}

			const int blendIndex = static_cast<int>(BatchBlendMode(batch));

			StageShaderConstants drawConstants = actorConstants;
			if(!clustered)
			{
				statistics_.pointLightsTested += std::min(frameLights.count, kMaxFramePointLights);
				statistics_.pointLightsSelected += SelectBatchPointLights(
					frameLights, &batch, worldAnchor, &drawConstants);
			}
			drawConstants.alphaRef = alphaTest ? constants.alphaRef : 0.0f;
			ConfigureShadowReceiver(BatchBlendMode(batch), actorConstants, drawConstants, BatchSelfIlluminated(batch));
			ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
			if(!ConfigureTextureStages(batchState, textures, &drawConstants, views))
				continue;
			if(!BindAssetSamplers(context, batch.descriptor)) return;

			ID3D11DepthStencilState *depthState = depthWriteEnabled && BatchWritesDepth(batch)
				? depthWriteState_ : depthReadState_;
			ID3D11BlendState *blendState = blendStates_[blendIndex];
			ID3D11RasterizerState *rasterizerState = batch.descriptor.cullMode == CullMode::None ? twoSidedRasterizerState_ : SingleSided();
			if(!stateBound || depthState != lastDepth)
			{
				context->OMSetDepthStencilState(depthState, 0);
				lastDepth = depthState;
				++statistics_.pipelineStateChanges;
			}
			if(!stateBound || blendState != lastBlend)
			{
				context->OMSetBlendState(blendState, blendFactor, 0xFFFFFFFF);
				lastBlend = blendState;
				++statistics_.pipelineStateChanges;
			}
			if(!stateBound || memcmp(views, lastViews, sizeof(views)) != 0)
			{
				context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
				memcpy(lastViews, views, sizeof(views));
				++statistics_.textureBindings;
			}
			if(!stateBound || rasterizerState != lastRasterizer)
			{
				context->RSSetState(rasterizerState);
				lastRasterizer = rasterizerState;
				++statistics_.pipelineStateChanges;
			}
			stateBound = true;

			LodDraw draws[2];
			const unsigned int drawCount = WorldBatchDraws(batchState, draws);
			const auto submit = [&] {
				for(unsigned int draw = 0; draw < drawCount; ++draw)
				{
					drawConstants.lodParameters[0] = draws[draw].dither;
					if(!UpdateStageConstants(context, drawConstants))
						return false;
					++statistics_.submittedDraws;
					++statistics_.skinnedDraws;
					statistics_.submittedTriangles += draws[draw].indexCount / 3;
					context->DrawIndexed(draws[draw].indexCount, draws[draw].firstIndex, 0);
				}
				return true;
			};
			if(!submit())
				return;

			const int opacityStage = batchState.opacityStage;
			if(opacityStage >= 0 && ConfigureTextureStages(batchState, textures,
				&drawConstants, views, opacityStage))
			{
				context->OMSetBlendState(blendStates_[static_cast<int>(BlendMode::Alpha)], blendFactor, 0xFFFFFFFF);
				lastBlend = blendStates_[static_cast<int>(BlendMode::Alpha)];
				++statistics_.pipelineStateChanges;
				context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
				memcpy(lastViews, views, sizeof(views));
				++statistics_.textureBindings;
				ConfigureShadowReceiver(BlendMode::Alpha, actorConstants, drawConstants);
				if(!submit())
					return;
			}
		}
	}

	void D3D11StageRenderer::SetShadowTextures(ID3D11ShaderResourceView *const *views)
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			shadowViews_[cascade] = views ? views[cascade] : nullptr;
	}

	void D3D11StageRenderer::EndShadowPass(ID3D11DeviceContext *context)
	{
		if(shadowBindings_.EndPass() && context)
			ReleaseShadowAlpha(context);
	}

	void D3D11StageRenderer::ReleaseShadowAlpha(ID3D11DeviceContext *context)
	{
		ID3D11ShaderResourceView *empty = nullptr;
		context->PSSetShaderResources(0, 1, &empty);
	}

	void D3D11StageRenderer::BindShadowPipeline(ID3D11DeviceContext *context,
		ID3D11InputLayout *layout, ID3D11VertexShader *vertexShader, ID3D11Buffer *vertexBuffer,
		UINT stride, ID3D11Buffer *indexBuffer, ID3D11Buffer *palette)
	{
		if(shadowBindings_.BindShared())
		{
			context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			context->VSSetConstantBuffers(0, 1, &constantBuffer_);
			context->PSSetConstantBuffers(0, 1, &constantBuffer_);
			context->PSSetSamplers(0, 1, &shadowAlphaSampler_);
			context->RSSetState(shadowRasterizerState_);
			context->OMSetDepthStencilState(depthWriteState_, 0);
			const float blendFactor[4] = {};
			context->OMSetBlendState(shadowBlendState_, blendFactor, 0xffffffffu);
		}
		if(shadowBindings_.BindProgram(vertexShader))
		{
			context->IASetInputLayout(layout);
			context->VSSetShader(vertexShader, nullptr, 0);
		}
		if(shadowBindings_.BindGeometry({vertexBuffer, stride, indexBuffer}))
		{
			const UINT offset = 0;
			context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
			context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
		}
		if(palette && shadowBindings_.BindPalette(palette))
			context->VSSetConstantBuffers(1, 1, &palette);
	}

	bool D3D11StageRenderer::DrawShadowRange(ID3D11DeviceContext *context, unsigned int first,
		unsigned int count, const StageShaderConstants &state, ID3D11ShaderResourceView *alpha)
	{
		if(!UpdateStageConstants(context, state))
			return false;
		// PSShadow only discards alpha-tested fragments. Opaque depth draws
		// have no fragment work or color attachment.
		const bool alphaTest = state.alphaRef > 0.0f;
		if(shadowBindings_.BindAlphaTest(alphaTest))
			context->PSSetShader(alphaTest ? shadowPixelShader_ : nullptr, nullptr, 0);
		if(alphaTest && shadowBindings_.BindAlpha(alpha))
			context->PSSetShaderResources(0, 1, &alpha);
		context->DrawIndexed(count, first, 0);
		return true;
	}

	void D3D11StageRenderer::DrawShadow(ID3D11DeviceContext *context,
		const D3D11Mesh &mesh, const StageShaderConstants &constants,
		const std::vector<ShadowBatchState> &shadowBatches,
		const std::vector<D3D11BatchTextureSet> *batchTextures,
		const std::vector<ShadowBatchGroup>* groups, ShadowBatchFilter filter,
		const ShadowCascadeReplay* cascadeReplay)
	{
		if(!context || mesh.Empty() || !shadowVertexShader_ || !shadowPixelShader_ ||
			!shadowInputLayout_ || !constantBuffer_)
			return;
		if(shadowBatches.empty() && filter == ShadowBatchFilter::TimeVariant)
			return;
		shadowBindings_.BeginDraw();
		const auto prepare = [&]
		{
			BindShadowPipeline(context, shadowInputLayout_, shadowVertexShader_,
				mesh.VertexBuffer(), mesh.VertexStride(), mesh.IndexBuffer(), nullptr);
			return true;
		};

		if(shadowBatches.empty())
		{
			StageShaderConstants drawConstants = constants;
			drawConstants.alphaRef = 0.0f;
			prepare();
			if(DrawShadowRange(context, 0, mesh.IndexCount(), drawConstants, nullptr))
			{
				++statistics_.shadowDraws;
				statistics_.shadowTriangles += mesh.IndexCount() / 3;
				if(!shadowBindings_.InPass())
					ReleaseShadowAlpha(context);
			}
			return;
		}

        if (!ReplayShadowBatches(
                shadowBatches, batchTextures, constants, statistics_, false, prepare,
                [&](unsigned int first, unsigned int count, const StageShaderConstants &state,
                    ID3D11ShaderResourceView *alpha) {
                    return DrawShadowRange(context, first, count, state, alpha);
                }, [&](const MaterialDescriptor &material, const D3D11BatchTextureSet *textures) {
                    ID3D11ShaderResourceView *opacity = textures ? textures->stages[6] : nullptr;
                    context->PSSetShaderResources(6, 1, &opacity);
                    return BindAssetSamplers(context, material);
                }, groups, filter, cascadeReplay))
            return;
		if(!shadowBindings_.InPass())
			ReleaseShadowAlpha(context);
	}

	void D3D11StageRenderer::DrawSkinnedShadow(ID3D11DeviceContext *context,
		ID3D11Buffer *vertexBuffer, ID3D11Buffer *indexBuffer,
		const std::vector<ShadowBatchState> &shadowBatches, const float *palette,
		int boneCount, const StageShaderConstants &constants,
		const std::vector<D3D11BatchTextureSet> *batchTextures,
		std::uint64_t poseRevision, const std::vector<ShadowBatchGroup>* groups,
		const ShadowCascadeReplay* cascadeReplay)
	{
		if(!context || !vertexBuffer || !indexBuffer || !palette || boneCount <= 0 ||
			shadowBatches.empty() || !skinnedShadowVertexShader_ || !shadowPixelShader_ ||
			!skinnedShadowInputLayout_ || !constantBuffer_ || !paletteBuffer_)
			return;
		boneCount = std::min(boneCount, static_cast<int>(kMaxSkinningBones));
		shadowBindings_.BeginDraw();
		bool prepared = false;
		const auto prepare = [&]() -> bool
		{
			auto* paletteBuffer = PrepareSkinningPalette(context, palette, boneCount, poseRevision);
			if(!paletteBuffer) return false;
			BindShadowPipeline(context, skinnedShadowInputLayout_, skinnedShadowVertexShader_,
				vertexBuffer, sizeof(SkinnedVertex), indexBuffer, paletteBuffer);
			prepared = true;
			return true;
		};
        if (!ReplayShadowBatches(
                shadowBatches, batchTextures, constants, statistics_, true, prepare,
                [&](unsigned int first, unsigned int count, const StageShaderConstants &state,
                    ID3D11ShaderResourceView *alpha) {
                    return DrawShadowRange(context, first, count, state, alpha);
                }, [&](const MaterialDescriptor &material, const D3D11BatchTextureSet *textures) {
                    ID3D11ShaderResourceView *opacity = textures ? textures->stages[6] : nullptr;
                    context->PSSetShaderResources(6, 1, &opacity);
                    return BindAssetSamplers(context, material);
                }, groups, ShadowBatchFilter::All, cascadeReplay))
            return;
		if(prepared && !shadowBindings_.InPass())
			ReleaseShadowAlpha(context);
	}

}
}
