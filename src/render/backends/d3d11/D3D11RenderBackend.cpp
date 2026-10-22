#include "render/backends/d3d11/D3D11RenderBackend.h"

#include "core/diagnostics/Log.h"

#include <algorithm>
#include <chrono>
#include <dxgi1_5.h>
#include <wrl/client.h>

namespace
{
	// Two queued frames keep the GPU fed across a missed vertical blank.
	constexpr UINT kMaximumFrameLatency = 2;

	template <typename T>
	void SafeRelease(T **value)
	{
		if(value && *value)
		{
			(*value)->Release();
			*value = 0;
		}
	}
}

namespace Priston
{
namespace Render
{
	VideoMemoryStatus D3D11RenderBackend::QueryVideoMemory() const
	{
		VideoMemoryStatus status;
		DXGI_QUERY_VIDEO_MEMORY_INFO info{};
		if(!memoryAdapter_ || FAILED(memoryAdapter_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)) ||
			info.Budget == 0)
			return status;
		status.valid = true;
		status.budget = info.Budget;
		status.usage = info.CurrentUsage;
		status.headroom = static_cast<std::int64_t>(info.Budget) - static_cast<std::int64_t>(info.CurrentUsage);
		return status;
	}

	RenderBackendMetadata D3D11RenderBackend::Metadata() const
	{
		RenderBackendMetadata result{"D3D11", "unverified", "unavailable", SwapInterval()};
		if(!device_) return result;
		result.version = std::to_string(device_->GetFeatureLevel());
		IDXGIDevice* dxgiDevice = nullptr;
		if(SUCCEEDED(device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDevice))))
		{
			IDXGIAdapter* adapter = nullptr;
			if(SUCCEEDED(dxgiDevice->GetAdapter(&adapter)))
			{
				DXGI_ADAPTER_DESC description{};
				if(SUCCEEDED(adapter->GetDesc(&description)))
				{
					char name[512]{};
					if(WideCharToMultiByte(CP_UTF8, 0, description.Description, -1,
						name, sizeof(name), nullptr, nullptr)) result.renderer = name;
					result.vendor = std::to_string(description.VendorId);
				}
				adapter->Release();
			}
			dxgiDevice->Release();
		}
		return result;
	}

	D3D11RenderBackend::D3D11RenderBackend() :
		window_(NULL),
		vsync_(true),
		width_(0),
		height_(0),
		device_(0),
		context_(0),
		swapChain_(0),
		renderTargetView_(0),
		depthStencil_(0),
		depthStencilView_(0),
		deviceLost_(false)
	{
	}

	D3D11RenderBackend::~D3D11RenderBackend()
	{
		Shutdown();
	}

	bool D3D11RenderBackend::Initialize(Priston::Platform::NativeWindowHandle window, int width, int height, bool vsync,
		unsigned int)
	{
		if(!window || width <= 0 || height <= 0)
			return false;

		Shutdown();

		window_ = window;
		width_ = width;
		height_ = height;
		vsync_ = vsync;

		DXGI_SWAP_CHAIN_DESC swapDesc = {};
		swapDesc.BufferCount = 2;
		swapDesc.BufferDesc.Width = width;
		swapDesc.BufferDesc.Height = height;
		swapDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		swapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		swapDesc.OutputWindow = window;
		swapDesc.SampleDesc.Count = 1;
		swapDesc.SampleDesc.Quality = 0;
		swapDesc.Windowed = TRUE;
		swapDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

		D3D_FEATURE_LEVEL featureLevels[] = {
			D3D_FEATURE_LEVEL_11_0,
			D3D_FEATURE_LEVEL_10_1,
			D3D_FEATURE_LEVEL_10_0
		};
		D3D_FEATURE_LEVEL selectedFeatureLevel = D3D_FEATURE_LEVEL_10_0;

		HRESULT hr = D3D11CreateDevice(
			NULL,
			D3D_DRIVER_TYPE_HARDWARE,
			NULL,
			0,
			featureLevels,
			sizeof(featureLevels) / sizeof(featureLevels[0]),
			D3D11_SDK_VERSION,
			&device_,
			&selectedFeatureLevel,
			&context_);

		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11CreateDevice failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
		Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
		Microsoft::WRL::ComPtr<IDXGIFactory> factory;
		if(FAILED(device_->QueryInterface(IID_PPV_ARGS(&dxgiDevice))) ||
			FAILED(dxgiDevice->GetAdapter(&adapter)) ||
			FAILED(adapter->GetParent(IID_PPV_ARGS(&factory))))
		{
			Shutdown();
			return false;
		}
		// DXGI 1.4 (Windows 10) reports the budget; without it the scene keeps its limit.
		if(FAILED(adapter->QueryInterface(IID_PPV_ARGS(&memoryAdapter_))))
			memoryAdapter_ = nullptr;
		Microsoft::WRL::ComPtr<IDXGIFactory2> factory2;
		Microsoft::WRL::ComPtr<IDXGIFactory5> factory5;
		BOOL tearingSupported = FALSE;
		if(SUCCEEDED(factory.As(&factory5)))
			if(FAILED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,
				&tearingSupported, sizeof(tearingSupported))))
				tearingSupported = FALSE;
		// VSync is a runtime choice (SetVSync): the flip chain allows tearing where
		// DXGI supports it and always bounds its queue. Without tearing support an
		// unsynchronized interval still presents at the compositor's rate.
		if(SUCCEEDED(factory.As(&factory2)))
		{
			DXGI_SWAP_CHAIN_DESC1 flipDesc = {};
			flipDesc.Width = width;
			flipDesc.Height = height;
			flipDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			flipDesc.SampleDesc.Count = 1; // MSAA lives in the offscreen scene.
			flipDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			// A third buffer lets a frame that misses a vertical blank queue
			// behind the displayed one instead of halving the synchronized rate.
			flipDesc.BufferCount = 3;
			flipDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
			flipDesc.Flags = (tearingSupported ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0) |
				DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
			Microsoft::WRL::ComPtr<IDXGISwapChain1> flipChain;
			hr = factory2->CreateSwapChainForHwnd(device_, window, &flipDesc, nullptr, nullptr, &flipChain);
			if(SUCCEEDED(hr))
			{
				swapChainFlags_ = flipDesc.Flags;
				Microsoft::WRL::ComPtr<IDXGISwapChain2> latencyChain;
				if(SUCCEEDED(flipChain.As(&latencyChain)) &&
					SUCCEEDED(latencyChain->SetMaximumFrameLatency(kMaximumFrameLatency)))
					frameLatencyWaitable_ = latencyChain->GetFrameLatencyWaitableObject();
				swapChain_ = flipChain.Detach();
				flipPresentation_ = true;
				allowTearing_ = tearingSupported != FALSE;
			}
		}
		if(!swapChain_)
			hr = factory->CreateSwapChain(device_, &swapDesc, &swapChain_);
		if(FAILED(hr) || !swapChain_)
		{
			Log::getInstance()->output(LOG_ERROR, "DXGI swap-chain creation failed: 0x%08X", hr);
			Shutdown();
			return false;
		}
		// Fullscreen is an application window policy, not DXGI exclusive mode.
		// Automatic Alt+Enter could violate the windowed-only tearing contract.
		factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
		Log::getInstance()->output(LOG_DEBUG, "D3D11 presentation: flip=%d tearing=%d interval=%d latencyWait=%d",
			flipPresentation_, allowTearing_, vsync_ ? 1 : 0, frameLatencyWaitable_ != nullptr);
		if(!CreateBackBufferViews(width, height))
		{
			Shutdown();
			return false;
		}
		return true;
	}

	void D3D11RenderBackend::Shutdown()
	{
		ReleaseBackBufferViews();
		if(frameLatencyWaitable_)
			CloseHandle(frameLatencyWaitable_);
		frameLatencyWaitable_ = nullptr;
		frameLatencyWaited_ = false;
		SafeRelease(&swapChain_);
		SafeRelease(&memoryAdapter_);
		SafeRelease(&context_);
		SafeRelease(&device_);
		window_ = NULL;
		width_ = 0;
		height_ = 0;
		deviceLost_ = false;
		flipPresentation_ = allowTearing_ = false;
		swapChainFlags_ = 0;
		lastPresentResult_ = S_OK;
	}

	bool D3D11RenderBackend::Resize(int width, int height)
	{
		if(width <= 0 || height <= 0)
			return false;

		if(!swapChain_)
			return false;

		ReleaseBackBufferViews();
		HRESULT hr = swapChain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, SwapChainFlags());
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "IDXGISwapChain::ResizeBuffers failed: 0x%08X", hr);
			return false;
		}

		if(!CreateBackBufferViews(width, height))
			return false;
		width_ = width;
		height_ = height;
		return true;
	}

	bool D3D11RenderBackend::BeginFrame()
	{
		if(deviceLost_ || !context_ || !renderTargetView_ || !depthStencilView_)
			return false;
		// Blocks only while kMaximumFrameLatency frames are already queued; this
		// bounds display latency instead of letting Present queue three frames.
		// The object is released once per Present, so wait once per frame.
		frameWaitMs_ = 0.0;
		if(frameLatencyWaitable_ && !frameLatencyWaited_)
		{
			const auto waitStart = std::chrono::steady_clock::now();
			WaitForSingleObjectEx(frameLatencyWaitable_, 1000, TRUE);
			frameWaitMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waitStart).count();
			frameLatencyWaited_ = true;
		}

		context_->OMSetRenderTargets(1, &renderTargetView_, depthStencilView_);
		SetScissorRect(false, 0, 0, width_, height_);
		return true;
	}

	void D3D11RenderBackend::Clear(float r, float g, float b, float a)
	{
		if(!context_)
			return;

		float color[4] = { r, g, b, a };
		if(renderTargetView_)
			context_->ClearRenderTargetView(renderTargetView_, color);
		if(depthStencilView_)
			context_->ClearDepthStencilView(depthStencilView_, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	}

	void D3D11RenderBackend::ClearDepth()
	{
		// Depth-only clear of the scene depth-stencil view (leave color intact), so a
		// follow-up portrait pass sits on top of everything already drawn this frame.
		if(context_ && depthStencilView_)
			context_->ClearDepthStencilView(depthStencilView_, D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	void D3D11RenderBackend::SetScissorRect(bool enabled, int left, int top, int right, int bottom)
	{
		if(!context_)
			return;
		D3D11_RECT rect = {};
		if(enabled)
		{
			const int clampedLeft = std::max(0, std::min(left, width_));
			const int clampedTop = std::max(0, std::min(top, height_));
			rect.left = clampedLeft;
			rect.right = std::max(clampedLeft, std::min(right, width_));
			rect.top = clampedTop;
			rect.bottom = std::max(clampedTop, std::min(bottom, height_));
		}
		else
		{
			rect.right = width_;
			rect.bottom = height_;
		}
		context_->RSSetScissorRects(1, &rect);
	}

	bool D3D11RenderBackend::EndFrame()
	{
		if(deviceLost_ || !swapChain_)
			return false;

		HRESULT hr = swapChain_->Present(vsync_ ? 1 : 0,
			!vsync_ && allowTearing_ ? DXGI_PRESENT_ALLOW_TEARING : 0);
		lastPresentResult_ = hr;
		frameLatencyWaited_ = false;
		if(hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
		{
			// The GPU was reset/removed (driver TDR, GPU hang, removal). Surface the
			// reason instead of silently no-oping every subsequent frame. Full device
			// recreation would be the next step.
			HRESULT reason = device_ ? device_->GetDeviceRemovedReason() : hr;
			Log::getInstance()->output(LOG_ERROR, "D3D11 device lost on Present: 0x%08X (reason 0x%08X)", hr, reason);
			deviceLost_ = true;
		}
		else if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "IDXGISwapChain::Present failed: 0x%08X", hr);
		}
		return SUCCEEDED(hr);
	}

	UINT D3D11RenderBackend::SwapChainFlags() const
	{
		return swapChainFlags_;
	}

	bool D3D11RenderBackend::CreateBackBufferViews(int width, int height)
	{
		ID3D11Texture2D *backBuffer = 0;
		HRESULT hr = swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&backBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "IDXGISwapChain::GetBuffer failed: 0x%08X", hr);
			return false;
		}

		hr = device_->CreateRenderTargetView(backBuffer, NULL, &renderTargetView_);
		SafeRelease(&backBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateRenderTargetView failed: 0x%08X", hr);
			return false;
		}

		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = width;
		depthDesc.Height = height;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		depthDesc.SampleDesc.Count = 1;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		hr = device_->CreateTexture2D(&depthDesc, NULL, &depthStencil_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateTexture2D depth failed: 0x%08X", hr);
			return false;
		}

		hr = device_->CreateDepthStencilView(depthStencil_, NULL, &depthStencilView_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateDepthStencilView failed: 0x%08X", hr);
			return false;
		}

		D3D11_VIEWPORT viewport = {};
		viewport.Width = (float)width;
		viewport.Height = (float)height;
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context_->RSSetViewports(1, &viewport);
		return true;
	}

	void D3D11RenderBackend::ReleaseBackBufferViews()
	{
		if(context_)
			context_->OMSetRenderTargets(0, NULL, NULL);

		SafeRelease(&depthStencilView_);
		SafeRelease(&depthStencil_);
		SafeRelease(&renderTargetView_);
	}

	bool D3D11RenderBackend::ReadPresentation(std::vector<unsigned char> &rgba, int &width, int &height) const
	{
		if(!device_ || !context_ || !renderTargetView_)
			return false;
		ID3D11Resource *resource = nullptr;
		renderTargetView_->GetResource(&resource);
		ID3D11Texture2D *backBuffer = nullptr;
		const bool texture = resource && SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D),
			reinterpret_cast<void **>(&backBuffer)));
		if(resource) resource->Release();
		if(!texture)
			return false;
		D3D11_TEXTURE2D_DESC description = {};
		backBuffer->GetDesc(&description);
		description.BindFlags = 0;
		description.MiscFlags = 0;
		description.Usage = D3D11_USAGE_STAGING;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ID3D11Texture2D *staging = nullptr;
		bool read = SUCCEEDED(device_->CreateTexture2D(&description, nullptr, &staging));
		if(read)
		{
			context_->CopyResource(staging, backBuffer);
			D3D11_MAPPED_SUBRESOURCE mapped = {};
			read = SUCCEEDED(context_->Map(staging, 0, D3D11_MAP_READ, 0, &mapped));
			if(read)
			{
				width = static_cast<int>(description.Width);
				height = static_cast<int>(description.Height);
				rgba.resize(static_cast<std::size_t>(width) * height * 4);
				for(int y = 0; y < height; ++y)
					memcpy(&rgba[static_cast<std::size_t>(y) * width * 4],
						static_cast<const unsigned char *>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch,
						static_cast<std::size_t>(width) * 4);
				context_->Unmap(staging, 0);
			}
			staging->Release();
		}
		backBuffer->Release();
		return read;
	}

}
}
