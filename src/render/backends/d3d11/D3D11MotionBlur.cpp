#include "render/backends/d3d11/D3D11MotionBlur.h"
#include "render/CompiledShaders.h"
#include "render/backends/d3d11/D3D11Shaders.h"

#include "core/diagnostics/Log.h"

namespace
{
	template<typename T>
	void Release(T **object)
	{
		if(object && *object)
		{
			(*object)->Release();
			*object = nullptr;
		}
	}
}

namespace Priston
{
namespace Render
{
	D3D11MotionBlur::~D3D11MotionBlur()
	{
		Shutdown();
	}

	bool D3D11MotionBlur::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;
		D3D11_BUFFER_DESC buffer = {};
		buffer.ByteWidth = sizeof(MotionBlurShaderConstants);
		buffer.Usage = D3D11_USAGE_DEFAULT;
		buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		D3D11_SAMPLER_DESC sampler = {};
		sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler.MaxLOD = D3D11_FLOAT32_MAX;
		D3D11_DEPTH_STENCIL_DESC depth = {};
		depth.DepthEnable = FALSE;
		depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
		D3D11_BLEND_DESC blend = {};
		blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		D3D11_RASTERIZER_DESC rasterizer = {};
		rasterizer.FillMode = D3D11_FILL_SOLID;
		rasterizer.CullMode = D3D11_CULL_NONE;
		rasterizer.DepthClipEnable = TRUE;
		const bool created = CreateD3D11VertexShader(device, CompiledShaders::FullscreenVertex, &vertexShader_) &&
			CreateD3D11PixelShader(device, CompiledShaders::MotionBlurFragment, &pixelShader_) &&
			SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constantBuffer_)) &&
			SUCCEEDED(device->CreateSamplerState(&sampler, &sampler_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabledState_)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &opaqueBlendState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizerState_));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 motion blur initialization failed");
			Shutdown();
			return false;
		}
		return true;
	}

	void D3D11MotionBlur::Shutdown()
	{
		ReleaseTargets();
		Release(&vertexShader_);
		Release(&pixelShader_);
		Release(&constantBuffer_);
		Release(&sampler_);
		Release(&depthDisabledState_);
		Release(&opaqueBlendState_);
		Release(&rasterizerState_);
	}

	void D3D11MotionBlur::ReleaseTargets()
	{
		for(unsigned int index = 0; index < kPasses; ++index)
		{
			Release(&targets_[index]);
			Release(&views_[index]);
			Release(&textures_[index]);
		}
		width_ = height_ = tileSize_ = tileWidth_ = tileHeight_ = 0;
	}

	bool D3D11MotionBlur::ResizeTargets(ID3D11Device *device, int width, int height, int tileSize)
	{
		if(width == width_ && height == height_ && tileSize == tileSize_ && targets_[kPasses - 1])
			return true;
		ReleaseTargets();
		const int tileWidth = (width + tileSize - 1) / tileSize, tileHeight = (height + tileSize - 1) / tileSize;
		D3D11_TEXTURE2D_DESC texture = {};
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(unsigned int index = 0; created && index < kPasses; ++index)
		{
			const bool full = index == 0 || index == kPasses - 1;
			texture.Width = static_cast<UINT>(full ? width : tileWidth);
			texture.Height = static_cast<UINT>(index == 2 || index == 3 ? tileHeight : height);
			texture.Format = full ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R16G16_FLOAT;
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &textures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(textures_[index], nullptr, &targets_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(textures_[index], nullptr, &views_[index]));
		}
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 motion blur targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		tileSize_ = tileSize;
		tileWidth_ = tileWidth;
		tileHeight_ = tileHeight;
		return true;
	}

	void D3D11MotionBlur::DrawPass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target, int width,
		int height, const MotionBlurShaderConstants &constants, ID3D11ShaderResourceView *tiles,
		ID3D11ShaderResourceView *prepared)
	{
		ID3D11ShaderResourceView *empty[5] = {};
		context->PSSetShaderResources(0, 5, empty);
		context->OMSetRenderTargets(1, &target, nullptr);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(width);
		viewport.Height = static_cast<float>(height);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		context->UpdateSubresource(constantBuffer_, 0, nullptr, &constants, 0, 0);
		ID3D11ShaderResourceView *inputs[5] = {color_, motion_, depth_, tiles, prepared};
		context->PSSetShaderResources(0, 5, inputs);
		context->Draw(3, 0);
	}

	ID3D11ShaderResourceView *D3D11MotionBlur::Apply(ID3D11Device *device, ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *color, ID3D11ShaderResourceView *motion, ID3D11ShaderResourceView *depth,
		int width, int height, int tileSize, MotionBlurShaderConstants constants)
	{
		if(!Ready() || !device || !context || !color || !motion || !depth || tileSize <= 0 ||
			!ResizeTargets(device, width, height, tileSize))
			return nullptr;
		color_ = color;
		motion_ = motion;
		depth_ = depth;
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetShader(pixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		ID3D11SamplerState *samplers[5] = {sampler_, sampler_, sampler_, sampler_, sampler_};
		context->PSSetSamplers(0, 5, samplers);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(opaqueBlendState_, blendFactor, 0xffffffffu);
		context->RSSetState(rasterizerState_);
		for(unsigned int pass = 0; pass < kPasses; ++pass)
		{
			constants.blurParameters[3] = static_cast<float>(pass);
			const bool full = pass == 0 || pass == kPasses - 1;
			DrawPass(context, targets_[pass], full ? width_ : tileWidth_, pass == 2 || pass == 3 ? tileHeight_ : height_,
				constants, pass >= 2 ? views_[pass - 1] : nullptr, pass >= 1 ? views_[0] : nullptr);
		}
		ID3D11ShaderResourceView *empty[5] = {};
		context->PSSetShaderResources(0, 5, empty);
		context->OMSetRenderTargets(0, nullptr, nullptr);
		color_ = motion_ = depth_ = nullptr;
		return views_[kPasses - 1];
	}
}
}
