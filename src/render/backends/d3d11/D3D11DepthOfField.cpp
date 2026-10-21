#include "render/backends/d3d11/D3D11DepthOfField.h"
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
	D3D11DepthOfField::~D3D11DepthOfField()
	{
		Shutdown();
	}

	bool D3D11DepthOfField::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;
		D3D11_BUFFER_DESC buffer = {};
		buffer.ByteWidth = sizeof(DepthOfFieldShaderConstants);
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
			CreateD3D11PixelShader(device, CompiledShaders::DepthOfFieldFragment, &pixelShader_) &&
			SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constantBuffer_)) &&
			SUCCEEDED(device->CreateSamplerState(&sampler, &sampler_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabledState_)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &opaqueBlendState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizerState_));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 depth of field initialization failed");
			Shutdown();
			return false;
		}
		return true;
	}

	void D3D11DepthOfField::Shutdown()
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

	std::uint64_t D3D11DepthOfField::TargetTexels() const
	{
		std::uint64_t texels = 0;
		for(const auto &size : sizes_)
			texels += std::uint64_t(size[0]) * std::uint64_t(size[1]);
		return texels;
	}

	void D3D11DepthOfField::ReleaseTargets()
	{
		for(unsigned int index = 0; index < kTargets; ++index)
		{
			Release(&targets_[index]);
			Release(&views_[index]);
			Release(&textures_[index]);
			sizes_[index][0] = sizes_[index][1] = 0;
		}
		width_ = height_ = tileSize_ = 0;
	}

	bool D3D11DepthOfField::ResizeTargets(ID3D11Device *device, int width, int height, int tileSize)
	{
		if(width == width_ && height == height_ && tileSize == tileSize_ && targets_[kTargets - 1])
			return true;
		ReleaseTargets();
		const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
		const int tileWidth = (halfWidth + tileSize - 1) / tileSize, tileHeight = (halfHeight + tileSize - 1) / tileSize;
		const int sizes[kTargets][2] = {{halfWidth, halfHeight}, {tileWidth, tileHeight}, {tileWidth, tileHeight},
			{halfWidth, halfHeight}, {halfWidth, halfHeight}, {width, height}};
		D3D11_TEXTURE2D_DESC texture = {};
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(unsigned int index = 0; created && index < kTargets; ++index)
		{
			const bool tiles = index == 1 || index == 2;
			texture.Format = tiles ? DXGI_FORMAT_R16G16_FLOAT : DXGI_FORMAT_R16G16B16A16_FLOAT;
			texture.Width = static_cast<UINT>(sizes[index][0]);
			texture.Height = static_cast<UINT>(sizes[index][1]);
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &textures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(textures_[index], nullptr, &targets_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(textures_[index], nullptr, &views_[index]));
		}
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 depth of field targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		tileSize_ = tileSize;
		for(unsigned int index = 0; index < kTargets; ++index)
		{
			sizes_[index][0] = sizes[index][0];
			sizes_[index][1] = sizes[index][1];
		}
		return true;
	}

	ID3D11ShaderResourceView *D3D11DepthOfField::Apply(ID3D11Device *device, ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *color, ID3D11ShaderResourceView *depth, int width, int height, int tileSize,
		DepthOfFieldShaderConstants constants)
	{
		if(!Ready() || !device || !context || !color || !depth || tileSize <= 0 ||
			!ResizeTargets(device, width, height, tileSize))
			return nullptr;
		ID3D11ShaderResourceView *empty[6] = {};
		context->PSSetShaderResources(0, 6, empty);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetShader(pixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		ID3D11SamplerState *samplers[6] = {sampler_, sampler_, sampler_, sampler_, sampler_, sampler_};
		context->PSSetSamplers(0, 6, samplers);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(opaqueBlendState_, blendFactor, 0xffffffffu);
		context->RSSetState(rasterizerState_);
		// Pass n writes target n: half copy, tile maxima, neighbourhood maxima,
		// background, foreground, result.
		for(unsigned int pass = 0; pass < kTargets; ++pass)
		{
			constants.passParameters[2] = static_cast<float>(pass);
			context->UpdateSubresource(constantBuffer_, 0, nullptr, &constants, 0, 0);
			context->PSSetShaderResources(0, 6, empty);
			context->OMSetRenderTargets(1, &targets_[pass], nullptr);
			D3D11_VIEWPORT viewport = {};
			viewport.Width = static_cast<float>(sizes_[pass][0]);
			viewport.Height = static_cast<float>(sizes_[pass][1]);
			viewport.MaxDepth = 1.0f;
			context->RSSetViewports(1, &viewport);
			// Inputs by binding: color, depth, half copy, tiles, background, foreground.
			ID3D11ShaderResourceView *inputs[6] = {color, depth, pass == 0 ? nullptr : views_[0],
				pass == 2 ? views_[1] : pass == 4 ? views_[2] : nullptr,
				pass == 5 ? views_[3] : nullptr, pass == 5 ? views_[4] : nullptr};
			context->PSSetShaderResources(0, 6, inputs);
			context->Draw(3, 0);
		}
		context->PSSetShaderResources(0, 6, empty);
		context->OMSetRenderTargets(0, nullptr, nullptr);
		return views_[kTargets - 1];
	}
}
}
