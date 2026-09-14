#include "Render/d3d/D3D11UiRenderer.h"

#include <cstddef>
#include <d3dcompiler.h>
#include <algorithm>
#include <string.h>

#include "Log/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const int kMaxQuads = 2048;

		const char *kUiShaderSource =
			"cbuffer UiConstants : register(b0) {"
			"	float4x4 ortho;"
			"	float useTexture;"
			"	float alphaRef;"
			"	float2 pad;"
			"};"
			"Texture2D uiTexture : register(t0);"
			"SamplerState uiSampler : register(s0);"
			"struct VSInput {"
			"	float3 position : POSITION;"
			"	float2 uv : TEXCOORD0;"
			"	float4 color : COLOR0;"
			" float4 specular : COLOR1;"
			" float4 fogColor : COLOR2;"
			" float fogAmount : TEXCOORD1;"
			" float rhw : TEXCOORD2;"
			"};"
			"struct VSOutput {"
			"	float4 position : SV_POSITION;"
			"	float2 uv : TEXCOORD0;"
			"	float4 color : COLOR0;"
			" float4 specular : COLOR1;"
			" float4 fogColor : COLOR2;"
			" float fogAmount : TEXCOORD1;"
			"};"
			"VSOutput VSMain(VSInput input) {"
			"	VSOutput output;"
			" float4 projected = mul(float4(input.position, 1.0f), ortho);"
			" float clipW = input.rhw > 0.0000001f ? rcp(input.rhw) : 1.0f;"
			"	output.position = float4(projected.xyz * clipW, clipW);"
			"	output.uv = input.uv;"
			"	output.color = input.color;"
			" output.specular = input.specular;"
			" output.fogColor = input.fogColor;"
			" output.fogAmount = input.fogAmount;"
			"	return output;"
			"}"
			"float4 PSMain(VSOutput input) : SV_TARGET {"
			"	float4 color = input.color;"
			"	if(useTexture > 0.5f)"
			"		color *= uiTexture.Sample(uiSampler, input.uv);"
			"	color.rgb = saturate(color.rgb + input.specular.rgb);"
			"	clip(color.a - alphaRef);"
			"\tcolor.rgb = lerp(color.rgb, input.fogColor.rgb, saturate(input.fogAmount));"
			"	return color;"
			"}";

		struct UiConstants
		{
			float ortho[16];
			float useTexture;
			float alphaRef;
			float pad[2];
		};
		static_assert(sizeof(UiConstants) == 80,
			"UiConstants no longer matches the HLSL constant buffer");
		static_assert(offsetof(UiSpriteVertex, position) == 0 &&
			offsetof(UiSpriteVertex, uv) == 12 &&
			offsetof(UiSpriteVertex, color) == 20 &&
			offsetof(UiSpriteVertex, specular) == 24 &&
			offsetof(UiSpriteVertex, fogColor) == 28 &&
			offsetof(UiSpriteVertex, fogAmount) == 32 &&
			offsetof(UiSpriteVertex, rhw) == 36,
			"UiSpriteVertex no longer matches the D3D11 input layout");

		template <typename T>
		void SafeRelease(T **value)
		{
			if(value && *value)
			{
				(*value)->Release();
				*value = 0;
			}
		}

		bool CompileUiShader(const char *entry, const char *target, ID3DBlob **blob)
		{
			UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR;
#ifdef NDEBUG
			flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
			flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
			ID3DBlob *errorBlob = 0;
			HRESULT hr = D3DCompile(kUiShaderSource, strlen(kUiShaderSource), "UiShader", NULL, NULL,
				entry, target, flags, 0, blob, &errorBlob);
			if(FAILED(hr))
			{
				if(errorBlob)
				{
					Log::getInstance()->output(LOG_ERROR, "UI D3DCompile %s failed: %s", entry, (const char *)errorBlob->GetBufferPointer());
					errorBlob->Release();
				}
				else
				{
					Log::getInstance()->output(LOG_ERROR, "UI D3DCompile %s failed: 0x%08X", entry, hr);
				}
				return false;
			}
			SafeRelease(&errorBlob);
			return true;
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
	}

	D3D11UiRenderer::D3D11UiRenderer() :
		vertexShader_(0), pixelShader_(0), inputLayout_(0), vertexBuffer_(0),
		constantBuffer_(0), depthOff_(0), depthRead_(0), depthReadWrite_(0), rasterizer_(0),
		activeContext_(0), batchSrv_(0), batchHasSrv_(false), blendMode_(UiBlendMode::Alpha),
		depthMode_(UiDepthMode::Off), alphaRef_(0.0f), samplingMode_(UiSamplingMode::Point),
		addressU_(UiAddressMode::Clamp), addressV_(UiAddressMode::Clamp), width_(0), height_(0)
	{
		memset(samplers_, 0, sizeof(samplers_));
		memset(blendStates_, 0, sizeof(blendStates_));
	}

	D3D11UiRenderer::~D3D11UiRenderer()
	{
		Shutdown();
	}

	bool D3D11UiRenderer::Initialize(ID3D11Device *device)
	{
		if(!device)
			return false;
		Shutdown();

		ID3DBlob *vsBlob = 0;
		ID3DBlob *psBlob = 0;
		if(!CompileUiShader("VSMain", "vs_4_0", &vsBlob) || !CompileUiShader("PSMain", "ps_4_0", &psBlob))
		{
			SafeRelease(&vsBlob);
			SafeRelease(&psBlob);
			return false;
		}

		bool ok = !FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &vertexShader_));
		ok = ok && !FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &pixelShader_));

		const D3D11_INPUT_ELEMENT_DESC layout[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(UiSpriteVertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(UiSpriteVertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(UiSpriteVertex, color)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(UiSpriteVertex, specular)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 2, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(UiSpriteVertex, fogColor)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, static_cast<UINT>(offsetof(UiSpriteVertex, fogAmount)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT, 0, static_cast<UINT>(offsetof(UiSpriteVertex, rhw)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
		};
		ok = ok && !FAILED(device->CreateInputLayout(layout, 7, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &inputLayout_));
		SafeRelease(&vsBlob);
		SafeRelease(&psBlob);
		if(!ok)
		{
			Shutdown();
			return false;
		}

		// Dynamic vertex buffer (ring, refilled each flush).
		D3D11_BUFFER_DESC vbDesc = {};
		vbDesc.ByteWidth = (UINT)(sizeof(UiSpriteVertex) * kMaxQuads * 6);
		vbDesc.Usage = D3D11_USAGE_DYNAMIC;
		vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&vbDesc, NULL, &vertexBuffer_)))
		{
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC cbDesc = {};
		cbDesc.ByteWidth = sizeof(UiConstants);
		cbDesc.Usage = D3D11_USAGE_DYNAMIC;
		cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&cbDesc, NULL, &constantBuffer_)))
		{
			Shutdown();
			return false;
		}

		// Filtering and U/V address modes are independent. Projected smRender
		// geometry defaults to WRAP, while retained HUD sprites use CLAMP.
		D3D11_SAMPLER_DESC sampDesc = {};
		sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
		sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
		for(int filter = 0; filter < 2; ++filter)
		{
			sampDesc.Filter = filter == 0 ? D3D11_FILTER_MIN_MAG_MIP_POINT : D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
			for(int addressU = 0; addressU < 3; ++addressU)
			{
				sampDesc.AddressU = AddressMode(static_cast<UiAddressMode>(addressU));
				for(int addressV = 0; addressV < 3; ++addressV)
				{
					sampDesc.AddressV = AddressMode(static_cast<UiAddressMode>(addressV));
					if(FAILED(device->CreateSamplerState(&sampDesc, &samplers_[filter][addressU][addressV])))
					{
						Shutdown();
						return false;
					}
				}
			}
		}

		const D3D11_BLEND sources[7] = {D3D11_BLEND_ONE, D3D11_BLEND_SRC_ALPHA,
			D3D11_BLEND_SRC_COLOR, D3D11_BLEND_ZERO, D3D11_BLEND_SRC_ALPHA,
			D3D11_BLEND_SRC_COLOR, D3D11_BLEND_ZERO};
		const D3D11_BLEND destinations[7] = {D3D11_BLEND_ZERO, D3D11_BLEND_INV_SRC_ALPHA,
			D3D11_BLEND_INV_SRC_COLOR, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_ONE,
			D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_COLOR};
		for(int index = 0; index < 7; ++index)
		{
			D3D11_BLEND_DESC blendDesc = {};
			blendDesc.RenderTarget[0].BlendEnable = index != static_cast<int>(UiBlendMode::Opaque);
			blendDesc.RenderTarget[0].SrcBlend = sources[index];
			blendDesc.RenderTarget[0].DestBlend = destinations[index];
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].SrcBlendAlpha = AlphaFactor(sources[index]);
			blendDesc.RenderTarget[0].DestBlendAlpha = AlphaFactor(destinations[index]);
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			if(FAILED(device->CreateBlendState(&blendDesc, &blendStates_[index])))
			{
				Shutdown();
				return false;
			}
		}

		D3D11_DEPTH_STENCIL_DESC dsDesc = {};
		dsDesc.DepthEnable = FALSE;
		dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		dsDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
		if(FAILED(device->CreateDepthStencilState(&dsDesc, &depthOff_)))
		{
			Shutdown();
			return false;
		}
		dsDesc.DepthEnable = TRUE;
		dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
		if(FAILED(device->CreateDepthStencilState(&dsDesc, &depthRead_)))
		{
			Shutdown();
			return false;
		}
		dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
		if(FAILED(device->CreateDepthStencilState(&dsDesc, &depthReadWrite_)))
		{
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC rsDesc = {};
		rsDesc.FillMode = D3D11_FILL_SOLID;
		rsDesc.CullMode = D3D11_CULL_NONE;
		rsDesc.DepthClipEnable = TRUE;
		if(FAILED(device->CreateRasterizerState(&rsDesc, &rasterizer_)))
		{
			Shutdown();
			return false;
		}

		vertices_.reserve((size_t)kMaxQuads * 6);
		return true;
	}

	void D3D11UiRenderer::Shutdown()
	{
		SafeRelease(&rasterizer_);
		SafeRelease(&depthReadWrite_);
		SafeRelease(&depthRead_);
		SafeRelease(&depthOff_);
		for(auto &state : blendStates_)
			SafeRelease(&state);
		for(auto &filters : samplers_)
			for(auto &addressRows : filters)
				for(auto &sampler : addressRows)
					SafeRelease(&sampler);
		SafeRelease(&constantBuffer_);
		SafeRelease(&vertexBuffer_);
		SafeRelease(&inputLayout_);
		SafeRelease(&pixelShader_);
		SafeRelease(&vertexShader_);
		activeContext_ = 0;
		batchSrv_ = 0;
		batchHasSrv_ = false;
		blendMode_ = UiBlendMode::Alpha;
		depthMode_ = UiDepthMode::Off;
		alphaRef_ = 0.0f;
		samplingMode_ = UiSamplingMode::Point;
		addressU_ = UiAddressMode::Clamp;
		addressV_ = UiAddressMode::Clamp;
		vertices_.clear();
	}

	void D3D11UiRenderer::Begin(ID3D11DeviceContext *context, int width, int height)
	{
		if(!context || width <= 0 || height <= 0)
			return;
		activeContext_ = context;
		width_ = width;
		height_ = height;
		vertices_.clear();
		batchSrv_ = 0;
		batchHasSrv_ = false;
		blendMode_ = UiBlendMode::Alpha;
		depthMode_ = UiDepthMode::Off;
		alphaRef_ = 0.0f;
		samplingMode_ = UiSamplingMode::Point;
		addressU_ = UiAddressMode::Clamp;
		addressV_ = UiAddressMode::Clamp;

		D3D11_VIEWPORT vp = {};
		vp.Width = (float)width;
		vp.Height = (float)height;
		vp.MaxDepth = 1.0f;
		context->RSSetViewports(1, &vp);

		UINT stride = sizeof(UiSpriteVertex);
		UINT offset = 0;
		context->IASetInputLayout(inputLayout_);
		context->IASetVertexBuffers(0, 1, &vertexBuffer_, &stride, &offset);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		ID3D11SamplerState *sampler = samplers_[0][static_cast<int>(addressU_)][static_cast<int>(addressV_)];
		context->PSSetSamplers(0, 1, &sampler);
		float blendFactor[4] = { 0, 0, 0, 0 };
		context->OMSetBlendState(blendStates_[static_cast<int>(blendMode_)], blendFactor, 0xFFFFFFFF);
		context->OMSetDepthStencilState(depthOff_, 0);
		context->RSSetState(rasterizer_);
	}

	void D3D11UiRenderer::SetDepthMode(UiDepthMode mode)
	{
		if(!activeContext_ || mode == depthMode_)
			return;
		Flush(activeContext_);
		depthMode_ = mode;
		ID3D11DepthStencilState* state = depthOff_;
		if(mode == UiDepthMode::Read)
			state = depthRead_;
		else if(mode == UiDepthMode::ReadWrite)
			state = depthReadWrite_;
		activeContext_->OMSetDepthStencilState(state, 0);
	}

	void D3D11UiRenderer::SetAlphaRef(float alphaRef)
	{
		if(!activeContext_)
			return;
		alphaRef = std::max(0.0f, std::min(1.0f, alphaRef));
		if(alphaRef == alphaRef_)
			return;
		Flush(activeContext_);
		alphaRef_ = alphaRef;
	}

	void D3D11UiRenderer::SetSamplingMode(UiSamplingMode mode)
	{
		if(!activeContext_ || mode == samplingMode_)
			return;
		Flush(activeContext_);
		samplingMode_ = mode;
		ID3D11SamplerState *sampler = samplers_[static_cast<int>(samplingMode_)][static_cast<int>(addressU_)][static_cast<int>(addressV_)];
		activeContext_->PSSetSamplers(0, 1, &sampler);
	}

	void D3D11UiRenderer::SetAddressMode(UiAddressMode addressU, UiAddressMode addressV)
	{
		if(!activeContext_ || (addressU == addressU_ && addressV == addressV_))
			return;
		Flush(activeContext_);
		addressU_ = addressU;
		addressV_ = addressV;
		ID3D11SamplerState *sampler = samplers_[static_cast<int>(samplingMode_)][static_cast<int>(addressU_)][static_cast<int>(addressV_)];
		activeContext_->PSSetSamplers(0, 1, &sampler);
	}

	void D3D11UiRenderer::SetBlendMode(UiBlendMode mode)
	{
		if(!activeContext_ || mode == blendMode_)
			return;
		Flush(activeContext_);
		blendMode_ = mode;
		float blendFactor[4] = {0, 0, 0, 0};
		activeContext_->OMSetBlendState(blendStates_[static_cast<int>(mode)], blendFactor, 0xFFFFFFFF);
	}

	void D3D11UiRenderer::Flush(ID3D11DeviceContext *context)
	{
		if(vertices_.empty() || !context)
			return;
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		const HRESULT vertexMap = context->Map(vertexBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(vertexMap))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 UI vertex-buffer map failed: 0x%08X", vertexMap);
			vertices_.clear();
			return;
		}
		memcpy(mapped.pData, vertices_.data(), vertices_.size() * sizeof(UiSpriteVertex));
		context->Unmap(vertexBuffer_, 0);

		// Pixel->NDC ortho (row-major; matches PACK_MATRIX_ROW_MAJOR): top-left origin.
		UiConstants cb = {};
		float w = (float)width_;
		float h = (float)height_;
		cb.ortho[0] = 2.0f / w; cb.ortho[1] = 0.0f;        cb.ortho[2] = 0.0f; cb.ortho[3] = 0.0f;
		cb.ortho[4] = 0.0f;     cb.ortho[5] = -2.0f / h;   cb.ortho[6] = 0.0f; cb.ortho[7] = 0.0f;
		cb.ortho[8] = 0.0f;     cb.ortho[9] = 0.0f;        cb.ortho[10] = 1.0f; cb.ortho[11] = 0.0f;
		cb.ortho[12] = -1.0f;   cb.ortho[13] = 1.0f;       cb.ortho[14] = 0.0f; cb.ortho[15] = 1.0f;
		cb.useTexture = batchHasSrv_ ? 1.0f : 0.0f;
		cb.alphaRef = alphaRef_;
		D3D11_MAPPED_SUBRESOURCE cbMapped = {};
		const HRESULT constantMap = context->Map(constantBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &cbMapped);
		if(FAILED(constantMap))
		{
			Log::getInstance()->output(LOG_ERROR,
				"D3D11 UI constant-buffer map failed: 0x%08X", constantMap);
			vertices_.clear();
			return;
		}
		memcpy(cbMapped.pData, &cb, sizeof(cb));
		context->Unmap(constantBuffer_, 0);

		ID3D11ShaderResourceView *srv = batchHasSrv_ ? batchSrv_ : 0;
		context->PSSetShaderResources(0, 1, &srv);
		context->Draw((UINT)vertices_.size(), 0);

		vertices_.clear();
	}

	void D3D11UiRenderer::DrawQuad(const UiRect &dst, float u0, float v0, float u1, float v1, unsigned int rgba, const UiTexture *texture, float additive)
	{
		if(!activeContext_)
			return;
		ID3D11ShaderResourceView *srv = (texture && texture->srv) ? texture->srv : 0;
		bool hasSrv = srv != 0;
		if(!vertices_.empty() && (hasSrv != batchHasSrv_ || (hasSrv && srv != batchSrv_)))
			Flush(activeContext_);
		if(vertices_.empty())
		{
			batchSrv_ = srv;
			batchHasSrv_ = hasSrv;
		}
		if(vertices_.size() + 6 > (size_t)kMaxQuads * 6)
		{
			Flush(activeContext_);
			batchSrv_ = srv;
			batchHasSrv_ = hasSrv;
		}

		float x0 = dst.x;
		float y0 = dst.y;
		float x1 = dst.x + dst.w;
		float y1 = dst.y + dst.h;

		const unsigned int channel = static_cast<unsigned int>(additive * 255.0f + 0.5f) & 0xffu;
		const unsigned int specular = channel | (channel << 8u) | (channel << 16u);
		UiSpriteVertex tl = { { x0, y0, 0.0f }, { u0, v0 }, rgba, specular };
		UiSpriteVertex tr = { { x1, y0, 0.0f }, { u1, v0 }, rgba, specular };
		UiSpriteVertex bl = { { x0, y1, 0.0f }, { u0, v1 }, rgba, specular };
		UiSpriteVertex br = { { x1, y1, 0.0f }, { u1, v1 }, rgba, specular };
		vertices_.push_back(tl);
		vertices_.push_back(tr);
		vertices_.push_back(bl);
		vertices_.push_back(bl);
		vertices_.push_back(tr);
		vertices_.push_back(br);
	}

	void D3D11UiRenderer::DrawTriangles(const UiSpriteVertex *vertices, size_t count, const UiTexture *texture)
	{
		if(!activeContext_ || !vertices || count == 0 || count % 3 != 0)
			return;
		ID3D11ShaderResourceView *srv = texture && texture->srv ? texture->srv : 0;
		const bool hasSrv = srv != 0;
		if(!vertices_.empty() && (hasSrv != batchHasSrv_ || (hasSrv && srv != batchSrv_)))
			Flush(activeContext_);
		if(vertices_.empty())
		{
			batchSrv_ = srv;
			batchHasSrv_ = hasSrv;
		}
		const size_t capacity = (size_t)kMaxQuads * 6;
		for(size_t offset = 0; offset < count;)
		{
			if(vertices_.size() == capacity)
			{
				Flush(activeContext_);
				batchSrv_ = srv;
				batchHasSrv_ = hasSrv;
			}
			const size_t available = capacity - vertices_.size();
			const size_t chunk = std::min(available, count - offset);
			vertices_.insert(vertices_.end(), vertices + offset, vertices + offset + chunk);
			offset += chunk;
		}
	}

	void D3D11UiRenderer::End(ID3D11DeviceContext *context)
	{
		ID3D11DeviceContext *ctx = context ? context : activeContext_;
		if(ctx)
			Flush(ctx);
		activeContext_ = 0;
	}
}
}
