#include "render/backends/d3d11/D3D11CameraDepth.h"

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
	D3D11CameraDepth::~D3D11CameraDepth()
	{
		Shutdown();
	}

	void D3D11CameraDepth::Shutdown()
	{
		ReleaseTargets();
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		passActive_ = false;
	}

	void D3D11CameraDepth::ReleaseTargets()
	{
		Release(&depthTarget_);
		Release(&depthView_);
		Release(&depthTexture_);
		Release(&motionTarget_);
		Release(&motionView_);
		Release(&motionTexture_);
		width_ = height_ = 0;
	}

	bool D3D11CameraDepth::ResizeTargets(ID3D11Device *device, int width, int height, bool motion)
	{
		if(width == width_ && height == height_ && depthTarget_ && (!motion || motionTarget_))
			return true;
		ReleaseTargets();
		D3D11_TEXTURE2D_DESC texture = {};
		texture.Width = static_cast<UINT>(width);
		texture.Height = static_cast<UINT>(height);
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.Format = DXGI_FORMAT_R32_TYPELESS;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
		D3D11_DEPTH_STENCIL_VIEW_DESC depthTarget = {};
		depthTarget.Format = DXGI_FORMAT_D32_FLOAT;
		depthTarget.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		D3D11_SHADER_RESOURCE_VIEW_DESC depthView = {};
		depthView.Format = DXGI_FORMAT_R32_FLOAT;
		depthView.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		depthView.Texture2D.MipLevels = 1;
		bool created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &depthTexture_)) &&
			SUCCEEDED(device->CreateDepthStencilView(depthTexture_, &depthTarget, &depthTarget_)) &&
			SUCCEEDED(device->CreateShaderResourceView(depthTexture_, &depthView, &depthView_));
		if(created && motion)
		{
			texture.Format = DXGI_FORMAT_R16G16_FLOAT;
			texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &motionTexture_)) &&
				SUCCEEDED(device->CreateRenderTargetView(motionTexture_, nullptr, &motionTarget_)) &&
				SUCCEEDED(device->CreateShaderResourceView(motionTexture_, nullptr, &motionView_));
		}
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 camera depth %dx%d allocation failed", width, height);
			ReleaseTargets();
			return false;
		}
		width_ = width;
		height_ = height;
		return true;
	}

	bool D3D11CameraDepth::Begin(ID3D11Device *device, ID3D11DeviceContext *context, int width, int height, bool motion)
	{
		if(!device || !context || width <= 0 || height <= 0 || passActive_ ||
			!ResizeTargets(device, width, height, motion))
			return false;
		passActive_ = true;
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		context->OMGetRenderTargets(1, &savedColorTarget_, &savedDepthTarget_);
		savedViewportCount_ = 1;
		context->RSGetViewports(&savedViewportCount_, &savedViewport_);
		// The occlusion, temporal and reflection passes read these targets at
		// t0-t3 and t16-t18.
		ID3D11ShaderResourceView *empty[4] = {};
		context->PSSetShaderResources(0, 4, empty);
		context->PSSetShaderResources(16, 3, empty);
		ID3D11RenderTargetView *target = motion ? motionTarget_ : nullptr;
		context->OMSetRenderTargets(motion ? 1 : 0, motion ? &target : nullptr, depthTarget_);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(width);
		viewport.Height = static_cast<float>(height);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		context->ClearDepthStencilView(depthTarget_, D3D11_CLEAR_DEPTH, 1.0f, 0);
		if(motion)
		{
			const float zero[4] = {};
			context->ClearRenderTargetView(motionTarget_, zero);
		}
		return true;
	}

	void D3D11CameraDepth::End(ID3D11DeviceContext *context)
	{
		if(!context || !passActive_)
			return;
		context->OMSetRenderTargets(1, &savedColorTarget_, savedDepthTarget_);
		if(savedViewportCount_ > 0)
			context->RSSetViewports(1, &savedViewport_);
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		passActive_ = false;
	}
}
}
