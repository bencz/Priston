#pragma once

#include <d3d11.h>

#include "render/backends/RenderBackend.h"

namespace Priston
{
namespace Render
{
	class D3D11RenderBackend : public IRenderBackend
	{
	public:
		D3D11RenderBackend();
		~D3D11RenderBackend();

		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync) override;
		void Shutdown() override;
		bool Resize(int width, int height) override;

		bool BeginFrame() override;
		int SwapInterval() const { return vsync_ ? 1 : 0; }
		RenderBackendMetadata Metadata() const;
		void Clear(float r, float g, float b, float a) override;
		void ClearDepth() override;
		void SetScissorRect(bool enabled, int left, int top, int right, int bottom) override;
		bool EndFrame() override;

		ID3D11Device *Device() const { return device_; }
		ID3D11DeviceContext *Context() const { return context_; }
		ID3D11RenderTargetView *BackBufferView() const { return renderTargetView_; }
		bool DeviceLost() const { return deviceLost_; }
		bool UsesFlipPresentation() const { return flipPresentation_; }
		bool AllowsTearing() const { return allowTearing_; }
		HRESULT LastPresentResult() const { return lastPresentResult_; }

	private:
		bool CreateBackBufferViews(int width, int height);
		void ReleaseBackBufferViews();

		Priston::Platform::NativeWindowHandle window_;
		bool vsync_;
		int width_;
		int height_;

		ID3D11Device *device_;
		ID3D11DeviceContext *context_;
		IDXGISwapChain *swapChain_;
		ID3D11RenderTargetView *renderTargetView_;
		ID3D11Texture2D *depthStencil_;
		ID3D11DepthStencilView *depthStencilView_;
		bool deviceLost_;
		bool flipPresentation_ = false;
		bool allowTearing_ = false;
		HRESULT lastPresentResult_ = S_OK;
	};
}
}
