#include "render/backends/d3d11/D3D11VolumetricLight.h"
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
	D3D11VolumetricLight::~D3D11VolumetricLight()
	{
		Shutdown();
	}

	bool D3D11VolumetricLight::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;
		D3D11_BUFFER_DESC buffer = {};
		buffer.ByteWidth = sizeof(VolumetricShaderConstants);
		buffer.Usage = D3D11_USAGE_DEFAULT;
		buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		D3D11_SAMPLER_DESC sampler = {};
		sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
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
			CreateD3D11PixelShader(device, CompiledShaders::VolumetricFragment, &pixelShader_) &&
			SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constantBuffer_)) &&
			SUCCEEDED(device->CreateSamplerState(&sampler, &sampler_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabledState_)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &opaqueBlendState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizerState_));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 volumetric light initialization failed");
			Shutdown();
			return false;
		}
		return true;
	}

	void D3D11VolumetricLight::Shutdown()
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

	void D3D11VolumetricLight::ReleaseTargets()
	{
		for(unsigned int index = 0; index < 4; ++index)
		{
			Release(&targets_[index]);
			Release(&views_[index]);
			Release(&textures_[index]);
		}
		width_ = height_ = 0;
		historyValid_ = false;
	}

	bool D3D11VolumetricLight::ResizeTargets(ID3D11Device *device, int width, int height)
	{
		if(width == width_ && height == height_ && targets_[3])
			return true;
		ReleaseTargets();
		D3D11_TEXTURE2D_DESC texture = {};
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(unsigned int index = 0; created && index < 4; ++index)
		{
			texture.Width = static_cast<UINT>(index != 1 ? (width + 1) / 2 : width);
			texture.Height = static_cast<UINT>(index != 1 ? (height + 1) / 2 : height);
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &textures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(textures_[index], nullptr, &targets_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(textures_[index], nullptr, &views_[index]));
		}
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 volumetric light targets %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	ID3D11ShaderResourceView *D3D11VolumetricLight::Apply(ID3D11Device *device, ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *scene, ID3D11ShaderResourceView *depth, ID3D11ShaderResourceView *const *cascades,
		int width, int height, VolumetricShaderConstants constants)
	{
		if(!Ready() || !device || !context || !scene || !depth || !cascades || !ResizeTargets(device, width, height))
			return nullptr;
		ID3D11ShaderResourceView *empty[7] = {};
		context->PSSetShaderResources(0, 7, empty);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetShader(pixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		ID3D11SamplerState *samplers[7] = {sampler_, sampler_, sampler_, sampler_, sampler_, sampler_, sampler_};
		context->PSSetSamplers(0, 7, samplers);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(opaqueBlendState_, blendFactor, 0xffffffffu);
		context->RSSetState(rasterizerState_);
		constants.temporal[0] = historyValid_ ? constants.temporal[0] : 0.0f;
		const unsigned int write = historyRead_ == 2 ? 3 : 2;
		// March, accumulate into the history, compose from it.
		const struct { float pass; unsigned int target, scattering, history; } steps[3] = {
			{0.0f, 0, 4, 4}, {2.0f, write, 0, historyRead_}, {1.0f, 1, write, 4}};
		for(const auto &step : steps)
		{
			constants.camera[3] = step.pass;
			context->UpdateSubresource(constantBuffer_, 0, nullptr, &constants, 0, 0);
			context->PSSetShaderResources(0, 7, empty);
			context->OMSetRenderTargets(1, &targets_[step.target], nullptr);
			D3D11_VIEWPORT viewport = {};
			viewport.Width = static_cast<float>(step.target != 1 ? (width + 1) / 2 : width);
			viewport.Height = static_cast<float>(step.target != 1 ? (height + 1) / 2 : height);
			viewport.MaxDepth = 1.0f;
			context->RSSetViewports(1, &viewport);
			ID3D11ShaderResourceView *inputs[7] = {scene, depth, step.scattering < 4 ? views_[step.scattering] : nullptr,
				cascades[0], cascades[1], cascades[2], step.history < 4 ? views_[step.history] : nullptr};
			context->PSSetShaderResources(0, 7, inputs);
			context->Draw(3, 0);
		}
		historyRead_ = write;
		historyValid_ = true;
		context->PSSetShaderResources(0, 7, empty);
		context->OMSetRenderTargets(0, nullptr, nullptr);
		return views_[1];
	}
}
}
