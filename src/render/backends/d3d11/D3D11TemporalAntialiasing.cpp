#include "render/backends/d3d11/D3D11TemporalAntialiasing.h"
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
	D3D11TemporalAntialiasing::~D3D11TemporalAntialiasing()
	{
		Shutdown();
	}

	bool D3D11TemporalAntialiasing::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;
		D3D11_BUFFER_DESC buffer = {};
		buffer.ByteWidth = sizeof(TemporalShaderConstants);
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
			CreateD3D11PixelShader(device, CompiledShaders::TemporalFragment, &pixelShader_) &&
			SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constantBuffer_)) &&
			SUCCEEDED(device->CreateSamplerState(&sampler, &sampler_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabledState_)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &opaqueBlendState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizerState_));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 temporal antialiasing initialization failed");
			Shutdown();
			return false;
		}
		return true;
	}

	void D3D11TemporalAntialiasing::Shutdown()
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

	void D3D11TemporalAntialiasing::ReleaseTargets()
	{
		for(unsigned int index = 0; index < 2; ++index)
		{
			Release(&historyTargets_[index]);
			Release(&historyViews_[index]);
			Release(&historyTextures_[index]);
		}
		width_ = height_ = 0;
		read_ = 0;
	}

	bool D3D11TemporalAntialiasing::ResizeTargets(ID3D11Device *device, int width, int height)
	{
		if(width == width_ && height == height_ && historyTargets_[1])
			return true;
		ReleaseTargets();
		D3D11_TEXTURE2D_DESC texture = {};
		texture.Width = static_cast<UINT>(width);
		texture.Height = static_cast<UINT>(height);
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(unsigned int index = 0; created && index < 2; ++index)
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &historyTextures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(historyTextures_[index], nullptr, &historyTargets_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(historyTextures_[index], nullptr, &historyViews_[index]));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 temporal history %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	ID3D11ShaderResourceView *D3D11TemporalAntialiasing::Resolve(ID3D11Device *device, ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *scene, ID3D11ShaderResourceView *motion, ID3D11ShaderResourceView *depth,
		int width, int height, const TemporalShaderConstants &constants)
	{
		if(!Ready() || !device || !context || !scene || !motion || !depth || !ResizeTargets(device, width, height))
			return nullptr;
		const int write = 1 - read_;
		ID3D11ShaderResourceView *empty[4] = {};
		context->PSSetShaderResources(0, 4, empty);
		// Stage draws read the history (t17) and camera depth (t18).
		context->PSSetShaderResources(16, 3, empty);
		context->OMSetRenderTargets(1, &historyTargets_[write], nullptr);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(width);
		viewport.Height = static_cast<float>(height);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		context->UpdateSubresource(constantBuffer_, 0, nullptr, &constants, 0, 0);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetShader(pixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		ID3D11SamplerState *samplers[4] = {sampler_, sampler_, sampler_, sampler_};
		context->PSSetSamplers(0, 4, samplers);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(opaqueBlendState_, blendFactor, 0xffffffffu);
		context->RSSetState(rasterizerState_);
		ID3D11ShaderResourceView *inputs[4] = {scene, historyViews_[read_], motion, depth};
		context->PSSetShaderResources(0, 4, inputs);
		context->Draw(3, 0);
		context->PSSetShaderResources(0, 4, empty);
		context->OMSetRenderTargets(0, nullptr, nullptr);
		read_ = write;
		return historyViews_[read_];
	}
}
}
