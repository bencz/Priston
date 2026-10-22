#pragma once

#include <d3d11.h>
#include <dxgi1_4.h>
#include <vector>

#include "render/backends/RenderBackend.h"
#include "render/shared/VideoMemoryBudget.h"

namespace Priston
{
namespace Render
{
	class D3D11RenderBackend : public IRenderBackend
	{
	public:
		D3D11RenderBackend();
		~D3D11RenderBackend();

		bool Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
			unsigned int multisampleLimit = 8) override;
		void Shutdown() override;
		bool Resize(int width, int height) override;

		bool BeginFrame() override;
		int SwapInterval() const { return vsync_ ? 1 : 0; }
		// Applies from the next Present; the swap chain allows both intervals.
		void SetVSync(bool vsync) { vsync_ = vsync; }
		// Time the last BeginFrame blocked on the frame-latency object.
		double FrameWaitMilliseconds() const { return frameWaitMs_; }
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
		bool WaitsForFrameLatency() const { return frameLatencyWaitable_ != nullptr; }
		HRESULT LastPresentResult() const { return lastPresentResult_; }
		// The operating system's local video memory budget and this process's usage.
		VideoMemoryStatus QueryVideoMemory() const;
		// RGBA rows of the back buffer, top row first. Stalls the GPU; tests and
		// render evidence only.
		bool ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height) const;

	private:
		bool CreateBackBufferViews(int width, int height);
		void ReleaseBackBufferViews();
		UINT SwapChainFlags() const;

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
		UINT swapChainFlags_ = 0;
		HANDLE frameLatencyWaitable_ = nullptr;
		bool frameLatencyWaited_ = false;
		double frameWaitMs_ = 0.0;
		HRESULT lastPresentResult_ = S_OK;
		IDXGIAdapter3 *memoryAdapter_ = nullptr;
	};
}
}
