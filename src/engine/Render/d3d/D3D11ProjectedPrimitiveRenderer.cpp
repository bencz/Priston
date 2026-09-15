#include "Render/d3d/D3D11ProjectedPrimitiveRenderer.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <d3dcompiler.h>
#include <iterator>

#include "Log/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		constexpr std::size_t kVertexCapacity = 65535;

		const char *kShaderSource = R"HLSL(
cbuffer ProjectedConstants : register(b0)
{
    float4x4 ortho;
    float4 textureFactor;
    float4 colorStates[8];
    float4 alphaStates[8];
    float alphaRef;
    float3 padding;
};
Texture2D stageTexture0 : register(t0);
Texture2D stageTexture1 : register(t1);
Texture2D stageTexture2 : register(t2);
Texture2D stageTexture3 : register(t3);
Texture2D stageTexture4 : register(t4);
Texture2D stageTexture5 : register(t5);
Texture2D stageTexture6 : register(t6);
Texture2D stageTexture7 : register(t7);
SamplerState stageSampler0 : register(s0);
SamplerState stageSampler1 : register(s1);
SamplerState stageSampler2 : register(s2);
SamplerState stageSampler3 : register(s3);
SamplerState stageSampler4 : register(s4);
SamplerState stageSampler5 : register(s5);
SamplerState stageSampler6 : register(s6);
SamplerState stageSampler7 : register(s7);

struct VSInput
{
    float3 position : POSITION;
    float rhw : TEXCOORD8;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float4 fogColor : COLOR2;
    float fogAmount : TEXCOORD9;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
struct VSOutput
{
    float4 position : SV_POSITION;
    float4 diffuse : COLOR0;
    float3 specular : COLOR1;
    float4 fogColor : COLOR2;
    float fogAmount : TEXCOORD8;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
    float2 uv4 : TEXCOORD4;
    float2 uv5 : TEXCOORD5;
    float2 uv6 : TEXCOORD6;
    float2 uv7 : TEXCOORD7;
};
VSOutput VSMain(VSInput input)
{
    VSOutput output;
    float4 projected = mul(float4(input.position, 1.0f), ortho);
    float clipW = input.rhw > 0.0000001f ? rcp(input.rhw) : 1.0f;
    output.position = float4(projected.xyz * clipW, clipW);
    output.diffuse = input.diffuse;
    output.specular = input.specular.rgb;
    output.fogColor = input.fogColor;
    output.fogAmount = input.fogAmount;
    output.uv0 = input.uv0; output.uv1 = input.uv1;
    output.uv2 = input.uv2; output.uv3 = input.uv3;
    output.uv4 = input.uv4; output.uv5 = input.uv5;
    output.uv6 = input.uv6; output.uv7 = input.uv7;
    return output;
}

float4 SelectArgument(float encoded, float4 textureColor, float4 currentColor, float4 diffuse)
{
    int value = int(encoded + 0.5f);
    int argument = value & 3;
    float4 selected = currentColor;
    if(argument == 0) selected = diffuse;
    else if(argument == 2) selected = textureColor;
    else if(argument == 3) selected = textureFactor;
    if((value & 4) != 0) selected = 1.0f - selected;
    if((value & 8) != 0) selected = selected.aaaa;
    return selected;
}
float3 ApplyColor(float encoded, float3 argument1, float3 argument2)
{
    int operation = int(encoded + 0.5f);
    float3 result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0f;
    else if(operation == 5) result = argument1 * argument2 * 4.0f;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - 0.5f;
    else if(operation == 8) result = (argument1 + argument2 - 0.5f) * 2.0f;
    else if(operation == 9) result = argument1 - argument2;
    return saturate(result);
}
float ApplyAlpha(float encoded, float argument1, float argument2)
{
    int operation = int(encoded + 0.5f);
    float result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0f;
    else if(operation == 5) result = argument1 * argument2 * 4.0f;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - 0.5f;
    else if(operation == 8) result = (argument1 + argument2 - 0.5f) * 2.0f;
    else if(operation == 9) result = argument1 - argument2;
    return saturate(result);
}
void ApplyStage(inout float4 currentColor, float4 textureColor,
    float4 colorState, float4 alphaState, float4 diffuse)
{
    float4 color1 = SelectArgument(colorState.y, textureColor, currentColor, diffuse);
    float4 color2 = SelectArgument(colorState.z, textureColor, currentColor, diffuse);
    float4 alpha1 = SelectArgument(alphaState.y, textureColor, currentColor, diffuse);
    float4 alpha2 = SelectArgument(alphaState.z, textureColor, currentColor, diffuse);
    currentColor.rgb = ApplyColor(colorState.x, color1.rgb, color2.rgb);
    if(int(alphaState.x + 0.5f) != 0)
        currentColor.a = ApplyAlpha(alphaState.x, alpha1.a, alpha2.a);
}
float4 PSMain(VSOutput input) : SV_TARGET
{
    float4 color = input.diffuse;
#define APPLY_STAGE(I, TEX, SAMP, UV) if(colorStates[I].w > 0.5f) { \
        float4 textureColor = alphaStates[I].w > 0.5f ? TEX.Sample(SAMP, UV) : float4(1,1,1,1); \
        ApplyStage(color, textureColor, colorStates[I], alphaStates[I], input.diffuse); }
    APPLY_STAGE(0, stageTexture0, stageSampler0, input.uv0)
    APPLY_STAGE(1, stageTexture1, stageSampler1, input.uv1)
    APPLY_STAGE(2, stageTexture2, stageSampler2, input.uv2)
    APPLY_STAGE(3, stageTexture3, stageSampler3, input.uv3)
    APPLY_STAGE(4, stageTexture4, stageSampler4, input.uv4)
    APPLY_STAGE(5, stageTexture5, stageSampler5, input.uv5)
    APPLY_STAGE(6, stageTexture6, stageSampler6, input.uv6)
    APPLY_STAGE(7, stageTexture7, stageSampler7, input.uv7)
#undef APPLY_STAGE
    color.rgb = saturate(color.rgb + input.specular);
    clip(color.a - alphaRef);
    color.rgb = lerp(color.rgb, input.fogColor.rgb, saturate(input.fogAmount));
    return color;
}
)HLSL";

		struct Constants
		{
			float ortho[16];
			float textureFactor[4];
			float colorStates[kMaxMaterialTextureStages][4];
			float alphaStates[kMaxMaterialTextureStages][4];
			float alphaRef;
			float padding[3];
		};
		static_assert(sizeof(Constants) == 352, "Projected HLSL constant layout changed");

		template<typename T> void Release(T **value)
		{
			if(value && *value) { (*value)->Release(); *value = nullptr; }
		}

		bool Compile(const char *entry, const char *target, ID3DBlob **blob)
		{
			ID3DBlob *errors = nullptr;
			UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR;
#ifdef NDEBUG
			flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
			flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
			const HRESULT result = D3DCompile(kShaderSource, std::strlen(kShaderSource),
				"ProjectedPrimitiveShader", nullptr, nullptr, entry, target, flags, 0, blob, &errors);
			if(FAILED(result))
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile projected %s failed: %s", entry,
					errors ? static_cast<const char *>(errors->GetBufferPointer()) : "unknown error");
				Release(&errors);
				return false;
			}
			Release(&errors);
			return true;
		}

		D3D11_TEXTURE_ADDRESS_MODE AddressMode(UiAddressMode mode)
		{
			switch(mode)
			{
			case UiAddressMode::Wrap: return D3D11_TEXTURE_ADDRESS_WRAP;
			case UiAddressMode::Mirror: return D3D11_TEXTURE_ADDRESS_MIRROR;
			case UiAddressMode::Clamp:
			default: return D3D11_TEXTURE_ADDRESS_CLAMP;
			}
		}

		D3D11_BLEND AlphaFactor(D3D11_BLEND factor)
		{
			switch(factor)
			{
			case D3D11_BLEND_SRC_COLOR: return D3D11_BLEND_SRC_ALPHA;
			case D3D11_BLEND_INV_SRC_COLOR: return D3D11_BLEND_INV_SRC_ALPHA;
			case D3D11_BLEND_DEST_COLOR: return D3D11_BLEND_DEST_ALPHA;
			case D3D11_BLEND_INV_DEST_COLOR: return D3D11_BLEND_INV_DEST_ALPHA;
			default: return factor;
			}
		}

		float EncodeArgument(const ProjectedTextureArgument &argument)
		{
			unsigned int encoded = static_cast<unsigned int>(argument.source);
			if(argument.complement)
				encoded |= 4u;
			if(argument.alphaReplicate)
				encoded |= 8u;
			return static_cast<float>(encoded);
		}
	}

	D3D11ProjectedPrimitiveRenderer::D3D11ProjectedPrimitiveRenderer() = default;
	D3D11ProjectedPrimitiveRenderer::~D3D11ProjectedPrimitiveRenderer() { Shutdown(); }

	bool D3D11ProjectedPrimitiveRenderer::Initialize(ID3D11Device *device)
	{
		if(!device) return false;
		Shutdown();
		device_ = device;
		ID3DBlob *vs = nullptr;
		ID3DBlob *ps = nullptr;
		if(!Compile("VSMain", "vs_4_0", &vs) || !Compile("PSMain", "ps_4_0", &ps))
		{
			Release(&vs); Release(&ps); return false;
		}
		HRESULT result = device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertexShader_);
		if(SUCCEEDED(result)) result = device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixelShader_);
		Release(&ps);

		const D3D11_INPUT_ELEMENT_DESC layout[] = {
			{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,position)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",8,DXGI_FORMAT_R32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,rhw)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,diffuse)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",1,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,specular)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",2,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,fogColor)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",9,DXGI_FORMAT_R32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,fogAmount)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+0*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",1,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+1*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",2,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+2*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",3,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+3*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",4,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+4*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",5,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+5*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",6,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+6*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",7,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+7*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0}};
		if(SUCCEEDED(result)) result = device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)),
			vs->GetBufferPointer(), vs->GetBufferSize(), &inputLayout_);
		Release(&vs);
		if(FAILED(result)) { Shutdown(); return false; }

		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.ByteWidth = static_cast<UINT>(kVertexCapacity * sizeof(ProjectedPrimitiveVertex));
		vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&vertexDesc, nullptr, &vertexBuffer_))) { Shutdown(); return false; }
		D3D11_BUFFER_DESC constantDesc = {};
		constantDesc.ByteWidth = sizeof(Constants);
		constantDesc.Usage = D3D11_USAGE_DYNAMIC;
		constantDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		constantDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&constantDesc, nullptr, &constantBuffer_))) { Shutdown(); return false; }

		D3D11_SAMPLER_DESC samplerDesc = {};
		samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		for(int filter = 0; filter < 2; ++filter)
			for(int addressU = 0; addressU < 3; ++addressU)
				for(int addressV = 0; addressV < 3; ++addressV)
				{
					samplerDesc.Filter = filter == static_cast<int>(UiSamplingMode::Linear)
						? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT;
					samplerDesc.AddressU = AddressMode(static_cast<UiAddressMode>(addressU));
					samplerDesc.AddressV = AddressMode(static_cast<UiAddressMode>(addressV));
					if(FAILED(device->CreateSamplerState(&samplerDesc, &samplers_[filter][addressU][addressV])))
					{ Shutdown(); return false; }
				}

		const D3D11_BLEND sources[7] = {D3D11_BLEND_ONE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_SRC_COLOR,
			D3D11_BLEND_ZERO,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_SRC_COLOR,D3D11_BLEND_ZERO};
		const D3D11_BLEND destinations[7] = {D3D11_BLEND_ZERO,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_INV_SRC_COLOR,
			D3D11_BLEND_SRC_COLOR,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_COLOR};
		for(int index = 0; index < 7; ++index)
		{
			D3D11_BLEND_DESC desc = {};
			desc.RenderTarget[0].BlendEnable = index != static_cast<int>(UiBlendMode::Opaque);
			desc.RenderTarget[0].SrcBlend = sources[index];
			desc.RenderTarget[0].DestBlend = destinations[index];
			desc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			desc.RenderTarget[0].SrcBlendAlpha = AlphaFactor(sources[index]);
			desc.RenderTarget[0].DestBlendAlpha = AlphaFactor(destinations[index]);
			desc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			if(FAILED(device->CreateBlendState(&desc, &blendStates_[index]))) { Shutdown(); return false; }
		}
		D3D11_BLEND_DESC noColorDesc = {};
		noColorDesc.RenderTarget[0].RenderTargetWriteMask = 0;
		if(FAILED(device->CreateBlendState(&noColorDesc, &colorWriteDisabledState_)))
		{ Shutdown(); return false; }
		for(int mode = 0; mode < 3; ++mode)
		{
			D3D11_DEPTH_STENCIL_DESC desc = {};
			desc.DepthEnable = mode != static_cast<int>(UiDepthMode::Off);
			desc.DepthWriteMask = mode == static_cast<int>(UiDepthMode::ReadWrite)
				? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
			desc.DepthFunc = desc.DepthEnable ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_ALWAYS;
			if(FAILED(device->CreateDepthStencilState(&desc, &depthStates_[mode]))) { Shutdown(); return false; }
		}
		D3D11_RASTERIZER_DESC rasterizerDesc = {};
		rasterizerDesc.FillMode = D3D11_FILL_SOLID;
		rasterizerDesc.CullMode = D3D11_CULL_BACK;
		rasterizerDesc.FrontCounterClockwise = TRUE;
		rasterizerDesc.DepthClipEnable = TRUE;
		if(FAILED(device->CreateRasterizerState(&rasterizerDesc, &singleSidedRasterizer_)))
		{ Shutdown(); return false; }
		rasterizerDesc.CullMode = D3D11_CULL_NONE;
		if(FAILED(device->CreateRasterizerState(&rasterizerDesc, &twoSidedRasterizer_)))
		{ Shutdown(); return false; }
		return true;
	}

	void D3D11ProjectedPrimitiveRenderer::Shutdown()
	{
		for(auto &entry : visibilityQueries_)
			Release(&entry.second.object);
		visibilityQueries_.clear();
		frameIndex_ = 0;
		issuedVisibilityQueries_ = 0;
		device_ = nullptr;
		Release(&twoSidedRasterizer_);
		Release(&singleSidedRasterizer_);
		for(auto &state : depthStates_) Release(&state);
		Release(&colorWriteDisabledState_);
		for(auto &state : blendStates_) Release(&state);
		for(auto &filters : samplers_)
			for(auto &rows : filters)
				for(auto &sampler : rows) Release(&sampler);
		Release(&constantBuffer_);
		Release(&vertexBuffer_);
		Release(&inputLayout_);
		Release(&pixelShader_);
		Release(&vertexShader_);
	}

	void D3D11ProjectedPrimitiveRenderer::BeginFrame(std::uint64_t frameIndex)
	{
		frameIndex_ = frameIndex;
		issuedVisibilityQueries_ = 0;
		constexpr std::uint64_t kQueryLifetimeFrames = 300;
		for(auto it = visibilityQueries_.begin(); it != visibilityQueries_.end();)
		{
			if(it->second.lastUsedFrame + kQueryLifetimeFrames >= frameIndex_)
			{
				++it;
				continue;
			}
			Release(&it->second.object);
			it = visibilityQueries_.erase(it);
		}
	}

	float D3D11ProjectedPrimitiveRenderer::TestDepthVisibility(
		ID3D11DeviceContext *context, std::uint64_t key,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		int width, int height, float expectedSamples)
	{
		if(!device_ || !context || !vertices || count == 0 || count % 3 != 0 ||
			width <= 0 || height <= 0 || expectedSamples <= 0.0f)
			return 1.0f;

		VisibilityQuery &query = visibilityQueries_[key];
		query.lastUsedFrame = frameIndex_;
		if(!query.object)
		{
			D3D11_QUERY_DESC description = {};
			description.Query = D3D11_QUERY_OCCLUSION;
			if(FAILED(device_->CreateQuery(&description, &query.object)))
				return 1.0f;
		}

		if(query.pending)
		{
			UINT64 samplesPassed = 0;
			const HRESULT result = context->GetData(query.object, &samplesPassed,
				sizeof(samplesPassed), D3D11_ASYNC_GETDATA_DONOTFLUSH);
			if(result == S_OK)
			{
				query.coverage = std::clamp(
					static_cast<float>(samplesPassed) / query.normalizationSamples,
					0.0f, 1.0f);
				query.pending = false;
			}
		}

		constexpr std::uint64_t kQueryCadence = 4;
		const std::uint64_t querySlot = (key >> 4u) & (kQueryCadence - 1u);
		if(!query.pending && (query.lastIssuedFrame == 0 ||
			(frameIndex_ & (kQueryCadence - 1u)) == querySlot))
		{
			ProjectedPrimitiveState state = {};
			state.cullMode = CullMode::None;
			context->Begin(query.object);
			Draw(context, vertices, count, nullptr, state, UiBlendMode::Opaque,
				UiDepthMode::Read, 0.0f, width, height, false);
			context->End(query.object);
			query.normalizationSamples = expectedSamples;
			query.pending = true;
			query.lastIssuedFrame = frameIndex_;
			++issuedVisibilityQueries_;
		}

		return query.coverage;
	}

	void D3D11ProjectedPrimitiveRenderer::Draw(ID3D11DeviceContext *context,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		const UiTexture *const *textures, const ProjectedPrimitiveState &state,
		UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height,
		bool colorWriteEnabled)
	{
		if(!context || !vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0 ||
			!vertexShader_ || !pixelShader_ || !inputLayout_ || !vertexBuffer_ || !constantBuffer_)
			return;

		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(width);
		viewport.Height = static_cast<float>(height);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		UINT stride = sizeof(ProjectedPrimitiveVertex);
		UINT offset = 0;
		context->IASetInputLayout(inputLayout_);
		context->IASetVertexBuffers(0, 1, &vertexBuffer_, &stride, &offset);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetShader(pixelShader_, nullptr, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->RSSetState(state.cullMode == CullMode::None
			? twoSidedRasterizer_ : singleSidedRasterizer_);
		context->OMSetDepthStencilState(depthStates_[static_cast<int>(depthMode)], 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(colorWriteEnabled
			? blendStates_[static_cast<int>(blendMode)] : colorWriteDisabledState_,
			blendFactor, 0xffffffffu);

		Constants constants = {};
		const float w = static_cast<float>(width);
		const float h = static_cast<float>(height);
		constants.ortho[0]=2.0f/w; constants.ortho[5]=-2.0f/h; constants.ortho[10]=1.0f;
		constants.ortho[12]=-1.0f; constants.ortho[13]=1.0f; constants.ortho[15]=1.0f;
		std::copy(std::begin(state.textureFactor), std::end(state.textureFactor),
			constants.textureFactor);
		constants.alphaRef = std::clamp(alphaRef, 0.0f, 1.0f);
		ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
		ID3D11SamplerState *stageSamplers[kMaxMaterialTextureStages] = {};
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const ProjectedTextureStage &stageState = state.textureStages[stage];
			views[stage] = textures && textures[stage] ? textures[stage]->srv : nullptr;
			stageSamplers[stage] = samplers_[static_cast<int>(stageState.sampling)]
				[static_cast<int>(stageState.addressU)][static_cast<int>(stageState.addressV)];
			float *color = constants.colorStates[stage];
			color[0]=static_cast<float>(stageState.colorOperation);
			color[1]=EncodeArgument(stageState.colorArgument1);
			color[2]=EncodeArgument(stageState.colorArgument2);
			color[3]=stageState.enabled ? 1.0f : 0.0f;
			float *alpha = constants.alphaStates[stage];
			alpha[0]=static_cast<float>(stageState.alphaOperation);
			alpha[1]=EncodeArgument(stageState.alphaArgument1);
			alpha[2]=EncodeArgument(stageState.alphaArgument2);
			alpha[3]=views[stage] ? 1.0f : 0.0f;
		}
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if(FAILED(context->Map(constantBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 projected constant-buffer map failed");
			return;
		}
		std::memcpy(mapped.pData, &constants, sizeof(constants));
		context->Unmap(constantBuffer_, 0);
		context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
		context->PSSetSamplers(0, kMaxMaterialTextureStages, stageSamplers);

		for(std::size_t first = 0; first < count; first += kVertexCapacity)
		{
			const std::size_t chunk = std::min(kVertexCapacity, count - first);
			D3D11_MAPPED_SUBRESOURCE vertexMap = {};
			if(FAILED(context->Map(vertexBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &vertexMap)))
			{
				Log::getInstance()->output(LOG_ERROR, "D3D11 projected vertex-buffer map failed");
				return;
			}
			std::memcpy(vertexMap.pData, vertices + first, chunk * sizeof(ProjectedPrimitiveVertex));
			context->Unmap(vertexBuffer_, 0);
			context->Draw(static_cast<UINT>(chunk), 0);
		}
		ID3D11ShaderResourceView *nullViews[kMaxMaterialTextureStages] = {};
		context->PSSetShaderResources(0, kMaxMaterialTextureStages, nullViews);
	}
}
}
