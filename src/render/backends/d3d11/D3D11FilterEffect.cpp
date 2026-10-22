#include "render/backends/d3d11/D3D11FilterEffect.h"
#include "render/CompiledShaders.h"
#include "render/backends/d3d11/D3D11Shaders.h"
#include "render/shared/PassConstants.h"

#include <algorithm>
#include <string.h>

#include "core/diagnostics/Log.h"

namespace
{
	constexpr DXGI_FORMAT kSceneFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;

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
	D3D11FilterEffect::D3D11FilterEffect() :
		ready_(false),
		width_(0),
		height_(0),
		quarterWidth_(0),
		quarterHeight_(0),
		sampleCount_(1),
		sceneTexture_(0),
		sceneTargetView_(0),
		sceneShaderView_(0),
		resolvedTexture_(0),
		quarterTexture_(0),
		quarterTargetView_(0),
		quarterShaderView_(0),
		depthTexture_(0),
		depthView_(0),
		historyRead_(0),
		historyValid_(false),
		vertexShader_(0),
		pixelShader_(0),
		constantBuffer_(0),
		sampler_(0),
		depthDisabledState_(0),
		blendState_(0),
		rasterizerState_(0)
	{
		memset(historyTextures_, 0, sizeof(historyTextures_));
		memset(historyTargetViews_, 0, sizeof(historyTargetViews_));
		memset(historyShaderViews_, 0, sizeof(historyShaderViews_));
	}

	D3D11FilterEffect::~D3D11FilterEffect()
	{
		Shutdown();
	}

	bool D3D11FilterEffect::Initialize(ID3D11Device *device, unsigned int multisampleLimit)
	{
		Shutdown();
		if(!device)
			return false;
		multisampleLimit_ = std::min(std::max(multisampleLimit, 1u), 8u);
		sampleCap_ = multisampleLimit_;

		if(!CreateD3D11VertexShader(device, CompiledShaders::FullscreenVertex, &vertexShader_) ||
			!CreateD3D11PixelShader(device, CompiledShaders::FilterFragment, &pixelShader_))
		{
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC bufferDesc = {};
		bufferDesc.ByteWidth = sizeof(FilterShaderConstants);
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bufferDesc.Usage = D3D11_USAGE_DEFAULT;
		HRESULT hr = device->CreateBuffer(&bufferDesc, NULL, &constantBuffer_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer filter constants failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_SAMPLER_DESC samplerDesc = {};
		samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&samplerDesc, &sampler_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateSamplerState filter failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_DEPTH_STENCIL_DESC depthDesc = {};
		depthDesc.DepthEnable = FALSE;
		depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depthDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
		hr = device->CreateDepthStencilState(&depthDesc, &depthDisabledState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateDepthStencilState filter failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BLEND_DESC blendDesc = {};
		blendDesc.RenderTarget[0].BlendEnable = FALSE;
		blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		hr = device->CreateBlendState(&blendDesc, &blendState_);
		if(SUCCEEDED(hr))
		{
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].SrcBlend = blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].DestBlend = blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].BlendOp = blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			hr = device->CreateBlendState(&blendDesc, &additiveBlendState_);
		}
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBlendState filter failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_RASTERIZER_DESC rasterDesc = {};
		rasterDesc.FillMode = D3D11_FILL_SOLID;
		rasterDesc.CullMode = D3D11_CULL_NONE;
		rasterDesc.DepthClipEnable = TRUE;
		hr = device->CreateRasterizerState(&rasterDesc, &rasterizerState_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRasterizerState filter failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		ready_ = true;
		return true;
	}

	void D3D11FilterEffect::Shutdown()
	{
		ReleaseSceneTarget();
		SafeRelease(&rasterizerState_);
		SafeRelease(&additiveBlendState_);
		SafeRelease(&blendState_);
		SafeRelease(&depthDisabledState_);
		SafeRelease(&sampler_);
		SafeRelease(&gradingView_);
		SafeRelease(&constantBuffer_);
		SafeRelease(&pixelShader_);
		SafeRelease(&vertexShader_);
		ready_ = false;
	}

	bool D3D11FilterEffect::BeginScene(ID3D11Device *device, ID3D11DeviceContext *context, int width, int height, const float clearColor[4])
	{
		if(!ready_ || !device || !context || width <= 0 || height <= 0)
			return false;

		if(!ResizeSceneTarget(device, width, height))
			return false;
		sceneResolved_ = false;
		overlayActive_ = false;

		ID3D11ShaderResourceView *nullViews[2] = {};
		context->PSSetShaderResources(0, 2, nullViews);
		context->OMSetRenderTargets(1, &sceneTargetView_, depthView_);

		D3D11_VIEWPORT viewport = {};
		viewport.Width = (float)width;
		viewport.Height = (float)height;
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);

		// The clear color is display-referred, like every draw's result.
		float clear[4];
		DisplayToScene(clearColor, clear);
		context->ClearRenderTargetView(sceneTargetView_, clear);
		context->ClearDepthStencilView(depthView_, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
		return true;
	}

	void D3D11FilterEffect::ClearDepth(ID3D11DeviceContext *context)
	{
		ID3D11DepthStencilView *depth = overlayActive_ ? overlayDepthView_ : depthView_;
		if(context && depth)
			context->ClearDepthStencilView(depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	ID3D11ShaderResourceView *D3D11FilterEffect::ResolveScene(ID3D11DeviceContext *context)
	{
		if(!ready_ || !context || !sceneShaderView_)
			return nullptr;
		if(!sceneResolved_)
		{
			// Unbind the scene as a target before resolving or sampling it. At 1x
			// sceneShaderView_ already points at the scene texture itself.
			context->OMSetRenderTargets(0, NULL, NULL);
			if(sampleCount_ > 1 && resolvedTexture_ && sceneTexture_)
				context->ResolveSubresource(resolvedTexture_, 0, sceneTexture_, 0, kSceneFormat);
			sceneResolved_ = true;
		}
		return sceneShaderView_;
	}

	void D3D11FilterEffect::Apply(ID3D11DeviceContext *context, ID3D11RenderTargetView *targetView, int width, int height,
		ID3D11ShaderResourceView *basisOverride, ID3D11ShaderResourceView *overlays)
	{
		if(!ready_ || !context || !targetView || !sceneShaderView_ || width <= 0 || height <= 0)
			return;
		EnsureEffectTargets(context, width, height);
		ResolveScene(context);
		sceneResolved_ = false;
		context->OMSetRenderTargets(0, NULL, NULL);
		BindPassPipeline(context);

		ID3D11ShaderResourceView *basis = basisOverride ? basisOverride : sceneShaderView_;
		if(settings_.motionBlur && historyShaderViews_[1])
		{
			const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
			DrawPass(context, historyTargetViews_[historyWrite], width, height,
				basis, historyShaderViews_[historyRead_], historyValid_ ? 1 : 0, width, height);
			historyRead_ = historyWrite;
			historyValid_ = true;
			basis = historyShaderViews_[historyRead_];
		}

		const bool brightContrast = settings_.brightContrast && quarterShaderView_;
		if(brightContrast)
			DrawPass(context, quarterTargetView_, quarterWidth_, quarterHeight_, basis, NULL, 0, width, height);
		BeginSpan(GpuProfilePass::Bloom);
		DrawBloom(context, basis);
		EndSpan(GpuProfilePass::Bloom);
		BeginSpan(GpuProfilePass::Adaptation);
		ID3D11ShaderResourceView *adaptation = DrawAdaptation(context, basis);
		EndSpan(GpuProfilePass::Adaptation);
		adaptParameters_[0] = adaptParameters_[1] = 0.0f;
		adaptParameters_[2] = adaptation ? hdr_.adaptationMinimum : 0.0f;
		adaptParameters_[3] = adaptation ? hdr_.adaptationMaximum : 0.0f;
		overlayView_ = overlays;
		BeginSpan(GpuProfilePass::Composition);
		DrawPass(context, targetView, width, height, basis, brightContrast ? quarterShaderView_ : NULL, 6,
			width, height, bloomLevels_ ? bloomShaderViews_[0] : NULL, adaptation);
		EndSpan(GpuProfilePass::Composition);
		overlayView_ = nullptr;
		std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);

		ID3D11ShaderResourceView *nullViews[6] = {};
		context->PSSetShaderResources(0, 6, nullViews);
	}

	ID3D11ShaderResourceView *D3D11FilterEffect::DrawAdaptation(ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *basis)
	{
		if(!hdr_.eyeAdaptation || !adaptationViews_[1])
		{
			adaptationValid_ = false;
			return nullptr;
		}
		std::fill(std::begin(adaptParameters_), std::end(adaptParameters_), 0.0f);
		adaptParameters_[2] = hdr_.adaptationLowPercentile;
		adaptParameters_[3] = hdr_.adaptationHighPercentile;
		for(unsigned int level = 0; level < kAdaptationLevels; ++level)
		{
			const auto &step = kAdaptationLevelChain[level];
			// The trimmed mean reads the histogram and the level it counts.
			DrawPass(context, adaptationLevelTargets_[level], step.width, step.height,
				level ? adaptationLevelViews_[level - 1] : basis, step.pass == 11 ? adaptationLevelViews_[1] : NULL,
				step.pass,
				level ? kAdaptationLevelChain[level - 1].width : width_,
				level ? kAdaptationLevelChain[level - 1].height : height_);
		}
		const int write = 1 - adaptationRead_;
		adaptParameters_[0] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationShortSeconds) : 1.0f;
		adaptParameters_[1] = adaptationValid_ ? AdaptationBlend(frameSeconds_, hdr_.adaptationLongSeconds) : 1.0f;
		// A reset reads the current mean as its own history.
		DrawPass(context, adaptationTargets_[write], 1, 1, adaptationLevelViews_[kAdaptationLevels - 1],
			adaptationValid_ ? adaptationViews_[adaptationRead_] : adaptationLevelViews_[kAdaptationLevels - 1], 9, 1, 1);
		adaptationRead_ = write;
		adaptationValid_ = true;
		return adaptationViews_[adaptationRead_];
	}

	void D3D11FilterEffect::ReleaseAdaptation()
	{
		for(unsigned int level = 0; level < kAdaptationLevels; ++level)
		{
			SafeRelease(&adaptationLevelViews_[level]);
			SafeRelease(&adaptationLevelTargets_[level]);
			SafeRelease(&adaptationLevelTextures_[level]);
		}
		for(int index = 0; index < 2; ++index)
		{
			SafeRelease(&adaptationViews_[index]);
			SafeRelease(&adaptationTargets_[index]);
			SafeRelease(&adaptationTextures_[index]);
		}
		adaptationRead_ = 0;
		adaptationValid_ = false;
		adaptationAllocationAttempted_ = false;
	}

	void D3D11FilterEffect::DrawBloom(ID3D11DeviceContext *context, ID3D11ShaderResourceView *basis)
	{
		if(!bloomLevels_)
			return;
		int levelWidth[kMaxBloomLevels] = {}, levelHeight[kMaxBloomLevels] = {};
		for(unsigned int level = 0; level < bloomLevels_; ++level)
			BloomLevelSize(width_, height_, level, &levelWidth[level], &levelHeight[level]);
		DrawPass(context, bloomTargetViews_[0], levelWidth[0], levelHeight[0], basis, NULL, 3, width_, height_);
		for(unsigned int level = 1; level < bloomLevels_; ++level)
			DrawPass(context, bloomTargetViews_[level], levelWidth[level], levelHeight[level],
				bloomShaderViews_[level - 1], NULL, 4, levelWidth[level - 1], levelHeight[level - 1]);
		const float blendFactor[4] = {};
		context->OMSetBlendState(additiveBlendState_, blendFactor, 0xFFFFFFFF);
		for(unsigned int level = bloomLevels_ - 1; level > 0; --level)
			DrawPass(context, bloomTargetViews_[level - 1], levelWidth[level - 1], levelHeight[level - 1],
				bloomShaderViews_[level], NULL, 5, levelWidth[level], levelHeight[level]);
		context->OMSetBlendState(blendState_, blendFactor, 0xFFFFFFFF);
	}

	bool D3D11FilterEffect::ReadScene(ID3D11Device *device, ID3D11DeviceContext *context,
		std::vector<unsigned char> &rgba, int &width, int &height)
	{
		if(!device || !context || !sceneTexture_ || (sampleCount_ > 1 && !resolvedTexture_))
			return false;
		ID3D11Texture2D *source = sceneTexture_;
		if(sampleCount_ > 1)
		{
			context->ResolveSubresource(resolvedTexture_, 0, sceneTexture_, 0, kSceneFormat);
			source = resolvedTexture_;
		}
		D3D11_TEXTURE2D_DESC description = {};
		source->GetDesc(&description);
		description.BindFlags = 0;
		description.MiscFlags = 0;
		description.Usage = D3D11_USAGE_STAGING;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ID3D11Texture2D *staging = 0;
		if(FAILED(device->CreateTexture2D(&description, NULL, &staging)))
			return false;
		context->CopyResource(staging, source);
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		const bool mappedOk = SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped));
		if(mappedOk)
		{
			width = static_cast<int>(description.Width);
			height = static_cast<int>(description.Height);
			rgba.resize(static_cast<std::size_t>(width) * height * 4);
			for(int y = 0; y < height; ++y)
			{
				const auto *row = reinterpret_cast<const std::uint16_t *>(
					static_cast<const unsigned char *>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch);
				for(int x = 0; x < width; ++x)
				{
					const float color[4] = {HalfToFloat(row[x * 4]), HalfToFloat(row[x * 4 + 1]),
						HalfToFloat(row[x * 4 + 2]), HalfToFloat(row[x * 4 + 3])};
					PresentedSceneByteColor(color, true, hdr_, grading_, &rgba[(static_cast<std::size_t>(y) * width + x) * 4]);
				}
			}
			context->Unmap(staging, 0);
		}
		SafeRelease(&staging);
		return mappedOk;
	}

	void D3D11FilterEffect::BindPassPipeline(ID3D11DeviceContext *context)
	{
		UINT stride = 0;
		UINT offset = 0;
		ID3D11Buffer *nullBuffer = 0;
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		context->IASetInputLayout(NULL);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &nullBuffer, &stride, &offset);
		context->VSSetShader(vertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		ID3D11SamplerState *samplers[6] = {sampler_, sampler_, sampler_, sampler_, sampler_, sampler_};
		context->PSSetSamplers(0, 6, samplers);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		context->OMSetBlendState(blendState_, blendFactor, 0xFFFFFFFF);
		context->RSSetState(rasterizerState_);
	}

	bool D3D11FilterEffect::EnsureLayerTargets(ID3D11DeviceContext *context)
	{
		if(layerShaderViews_[1] || layerAllocationAttempted_)
			return layerShaderViews_[1] != nullptr;
		layerAllocationAttempted_ = true;
		ID3D11Device *device = nullptr;
		context->GetDevice(&device);
		if(!device)
			return false;
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = static_cast<UINT>(width_);
		desc.Height = static_cast<UINT>(height_);
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = kSceneFormat;
		desc.SampleDesc.Count = 1;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(int index = 0; created && index < 2; ++index)
			created = SUCCEEDED(device->CreateTexture2D(&desc, NULL, &layerTextures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(layerTextures_[index], NULL, &layerTargetViews_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(layerTextures_[index], NULL, &layerShaderViews_[index]));
		device->Release();
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "Create world layer targets failed");
			for(int index = 0; index < 2; ++index)
			{
				SafeRelease(&layerShaderViews_[index]);
				SafeRelease(&layerTargetViews_[index]);
				SafeRelease(&layerTextures_[index]);
			}
		}
		return created;
	}

	bool D3D11FilterEffect::EnsureOverlayTargets(ID3D11DeviceContext *context, int width, int height)
	{
		if(overlayShaderViews_[2] && overlayWidth_ == width && overlayHeight_ == height)
			return true;
		ReleaseOverlayTargets();
		ID3D11Device *device = nullptr;
		context->GetDevice(&device);
		if(!device)
			return false;
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = static_cast<UINT>(width);
		desc.Height = static_cast<UINT>(height);
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = kSceneFormat;
		desc.SampleDesc.Count = 1;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(int index = 0; created && index < 3; ++index)
			created = SUCCEEDED(device->CreateTexture2D(&desc, NULL, &overlayTextures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(overlayTextures_[index], NULL, &overlayTargetViews_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(overlayTextures_[index], NULL, &overlayShaderViews_[index]));
		D3D11_TEXTURE2D_DESC depthDesc = desc;
		depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		created = created && SUCCEEDED(device->CreateTexture2D(&depthDesc, NULL, &overlayDepthTexture_)) &&
			SUCCEEDED(device->CreateDepthStencilView(overlayDepthTexture_, NULL, &overlayDepthView_));
		device->Release();
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "Create overlay targets %dx%d failed", width, height);
			ReleaseOverlayTargets();
			return false;
		}
		overlayWidth_ = width;
		overlayHeight_ = height;
		return true;
	}

	void D3D11FilterEffect::ReleaseOverlayTargets()
	{
		for(int index = 0; index < 3; ++index)
		{
			SafeRelease(&overlayShaderViews_[index]);
			SafeRelease(&overlayTargetViews_[index]);
			SafeRelease(&overlayTextures_[index]);
		}
		SafeRelease(&overlayDepthView_);
		SafeRelease(&overlayDepthTexture_);
		overlayWidth_ = overlayHeight_ = 0;
		overlayActive_ = false;
	}

	bool D3D11FilterEffect::CaptureWorldLayer(ID3D11DeviceContext *context, int outputWidth, int outputHeight)
	{
		if(!ready_ || !context || !sceneTexture_ || !EnsureLayerTargets(context))
			return false;
		if(sampleCount_ > 1)
			context->ResolveSubresource(layerTextures_[0], 0, sceneTexture_, 0, kSceneFormat);
		else
			context->CopyResource(layerTextures_[0], sceneTexture_);
		if((outputWidth <= width_ && outputHeight <= height_) ||
			!EnsureOverlayTargets(context, outputWidth, outputHeight))
			return true;
		BindPassPipeline(context);
		DrawPass(context, overlayTargetViews_[0], outputWidth, outputHeight, layerShaderViews_[0], NULL, 0, width_,
			height_);
		ID3D11ShaderResourceView *nullViews[6] = {};
		context->PSSetShaderResources(0, 6, nullViews);
		context->OMSetRenderTargets(0, NULL, NULL);
		context->CopyResource(overlayTextures_[1], overlayTextures_[0]);
		context->OMSetRenderTargets(1, &overlayTargetViews_[0], overlayDepthView_);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(outputWidth);
		viewport.Height = static_cast<float>(outputHeight);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		context->ClearDepthStencilView(overlayDepthView_, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
		overlayActive_ = true;
		return true;
	}

	ID3D11ShaderResourceView *D3D11FilterEffect::SeparateOverlays(ID3D11DeviceContext *context)
	{
		if(overlayActive_ && ready_ && context)
		{
			context->OMSetRenderTargets(0, NULL, NULL);
			BindPassPipeline(context);
			DrawPass(context, overlayTargetViews_[2], overlayWidth_, overlayHeight_, overlayShaderViews_[0],
				overlayShaderViews_[1], 12, overlayWidth_, overlayHeight_);
			ID3D11ShaderResourceView *nullViews[6] = {};
			context->PSSetShaderResources(0, 6, nullViews);
			context->OMSetRenderTargets(0, NULL, NULL);
			return overlayShaderViews_[2];
		}
		if(!ready_ || !context || !layerTargetViews_[1] || !ResolveScene(context))
			return nullptr;
		context->OMSetRenderTargets(0, NULL, NULL);
		BindPassPipeline(context);
		DrawPass(context, layerTargetViews_[1], width_, height_, sceneShaderView_, layerShaderViews_[0], 12, width_,
			height_);
		ID3D11ShaderResourceView *nullViews[6] = {};
		context->PSSetShaderResources(0, 6, nullViews);
		context->OMSetRenderTargets(0, NULL, NULL);
		return layerShaderViews_[1];
	}

	void D3D11FilterEffect::DrawPass(ID3D11DeviceContext *context,
		ID3D11RenderTargetView *target, int width, int height,
		ID3D11ShaderResourceView *primary, ID3D11ShaderResourceView *secondary,
		int mode, int sourceWidth, int sourceHeight, ID3D11ShaderResourceView *bloom,
		ID3D11ShaderResourceView *adaptation)
	{
		ID3D11ShaderResourceView *nullViews[6] = {};
		context->PSSetShaderResources(0, 6, nullViews);
		context->OMSetRenderTargets(1, &target, NULL);

		D3D11_VIEWPORT viewport = {};
		viewport.Width = (float)width;
		viewport.Height = (float)height;
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);

		FilterShaderConstants constants = {};
		constants.controls[0] = settings_.motionAlpha;
		constants.controls[1] = settings_.brightContrastAlpha;
		constants.controls[2] = 1.0f / (float)width_;
		constants.controls[3] = 1.0f / (float)height_;
		constants.passMode = mode;
		constants.sourceTexel[0] = 1.0f / (float)std::max(sourceWidth, 1);
		constants.sourceTexel[1] = 1.0f / (float)std::max(sourceHeight, 1);
		constants.sourceTexel[2] = 1.0f / (float)std::max(width, 1);
		constants.sourceTexel[3] = 1.0f / (float)std::max(height, 1);
		std::copy(std::begin(adaptParameters_), std::end(adaptParameters_), constants.adaptParameters);
		constants.toneParameters[0] = hdr_.exposure;
		constants.toneParameters[1] = hdr_.neutralToe ? 1.0f : 0.0f;
		constants.toneParameters[2] = bloom && bloomLevels_ ? hdr_.bloomIntensity / (float)bloomLevels_ : 0.0f;
		constants.toneParameters[3] = secondary ? 1.0f : 0.0f;
		constants.bloomParameters[0] = hdr_.bloomThreshold;
		constants.bloomParameters[1] = hdr_.bloomKnee;
		constants.bloomParameters[2] = kAdaptationHistogramMinLog;
		constants.bloomParameters[3] = kAdaptationHistogramMaxLog;
		if(gradingView_ && grading_.Valid())
		{
			constants.gradeParameters[0] = grading_.strength;
			constants.gradeParameters[1] = static_cast<float>(grading_.size);
		}
		constants.gradeParameters[2] = mode == 6 ? sharpening_ : 0.0f;
		ID3D11ShaderResourceView *overlays = mode == 6 ? overlayView_ : nullptr;
		constants.gradeParameters[3] = overlays ? 1.0f : 0.0f;
		PopulateOutputParameters(hdr_, mode, bloom != 0, bloomLevels_, constants.outputParameters);
		PopulateMesopicParameters(hdr_, mode, constants.mesopicParameters);
		PopulateLensParameters(hdr_, mode, constants.lensParameters);
		context->UpdateSubresource(constantBuffer_, 0, NULL, &constants, 0, 0);

		ID3D11ShaderResourceView *views[6] = {primary, secondary, bloom, adaptation, gradingView_, overlays};
		context->PSSetShaderResources(0, 6, views);
		context->Draw(3, 0);
	}

	void D3D11FilterEffect::SetColorGrading(ID3D11Device *device, const ColorGradingTable &table)
	{
		SafeRelease(&gradingView_);
		grading_ = table;
		if(!device || !grading_.Valid())
			return;
		D3D11_TEXTURE3D_DESC description = {};
		description.Width = description.Height = description.Depth = static_cast<UINT>(grading_.size);
		description.MipLevels = 1;
		description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		description.Usage = D3D11_USAGE_IMMUTABLE;
		description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		const D3D11_SUBRESOURCE_DATA data{grading_.rgba.data(), static_cast<UINT>(grading_.size * 4),
			static_cast<UINT>(grading_.size * grading_.size * 4)};
		ID3D11Texture3D *texture = nullptr;
		if(FAILED(device->CreateTexture3D(&description, &data, &texture)) ||
			FAILED(device->CreateShaderResourceView(texture, nullptr, &gradingView_)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 colour grading table creation failed; grading disabled");
			SafeRelease(&gradingView_);
			grading_ = {};
		}
		SafeRelease(&texture);
	}

    void D3D11FilterEffect::SetSettings(const FilterEffectSettings &settings)
    {
        ApplyFilterSettings(settings, settings_, historyValid_);
    }

    void D3D11FilterEffect::SetBrightContrastAlpha(unsigned int alpha)
	{
		if(alpha > 255)
			alpha = 255;
		settings_.brightContrastAlpha = (float)alpha / 255.0f;
	}

	bool D3D11FilterEffect::ResizeSceneTarget(ID3D11Device *device, int width, int height)
	{
		const UINT cap = std::min(multisampleLimit_, sampleCap_);
		if(sceneTexture_ && width_ == width && height_ == height && allocatedCap_ == cap)
			return true;

		ReleaseSceneTarget();
		width_ = width;
		height_ = height;
		allocatedCap_ = cap;
		quarterWidth_ = std::max(1, width / 4);
		quarterHeight_ = std::max(1, height / 4);

		// Pick the largest supported MSAA sample count up to the limit. The scene (all 3D
		// geometry) is rasterized into this offscreen target, so this is where MSAA
		// actually antialiases edges. Validate both the colour and depth formats; fall
		// back to 1x (no MSAA) if the driver can't honor it. The swap-chain back
		// buffer, the shadow/moment targets and the UI pass stay single-sampled.
		const DXGI_FORMAT kColorFormat = kSceneFormat;
		const DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
		sampleCount_ = 1;
		for(UINT samples = std::min(cap, 8u); samples >= 2; samples >>= 1)
		{
			UINT colorQuality = 0;
			UINT depthQuality = 0;
			if(SUCCEEDED(device->CheckMultisampleQualityLevels(kColorFormat, samples, &colorQuality)) && colorQuality > 0 &&
				SUCCEEDED(device->CheckMultisampleQualityLevels(kDepthFormat, samples, &depthQuality)) && depthQuality > 0)
			{
				sampleCount_ = samples;
				break;
			}
		}

		D3D11_TEXTURE2D_DESC sceneDesc = {};
		sceneDesc.Width = width;
		sceneDesc.Height = height;
		sceneDesc.MipLevels = 1;
		sceneDesc.ArraySize = 1;
		sceneDesc.Format = kColorFormat;
		sceneDesc.SampleDesc.Count = sampleCount_;
		sceneDesc.SampleDesc.Quality = 0;
		// MSAA textures can't be Sample()d, so when multisampling we bind the scene
		// texture only as a render target and resolve into resolvedTexture_ for the
		// Apply pass. At 1x it doubles as the shader resource (original behavior).
		sceneDesc.BindFlags = (sampleCount_ > 1)
			? D3D11_BIND_RENDER_TARGET
			: (D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);

		HRESULT hr = device->CreateTexture2D(&sceneDesc, NULL, &sceneTexture_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateTexture2D filter scene failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}

		// NULL view desc lets D3D infer TEXTURE2DMS dimension for the MSAA target.
		hr = device->CreateRenderTargetView(sceneTexture_, NULL, &sceneTargetView_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateRenderTargetView filter scene failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}

		if(sampleCount_ > 1)
		{
			D3D11_TEXTURE2D_DESC resolvedDesc = sceneDesc;
			resolvedDesc.SampleDesc.Count = 1;
			resolvedDesc.SampleDesc.Quality = 0;
			resolvedDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			hr = device->CreateTexture2D(&resolvedDesc, NULL, &resolvedTexture_);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR, "CreateTexture2D filter resolve failed: 0x%08X", hr);
				ReleaseSceneTarget();
				return false;
			}

			hr = device->CreateShaderResourceView(resolvedTexture_, NULL, &sceneShaderView_);
		}
		else
		{
			hr = device->CreateShaderResourceView(sceneTexture_, NULL, &sceneShaderView_);
		}
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateShaderResourceView filter scene failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}

		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = width;
		depthDesc.Height = height;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = kDepthFormat;
		depthDesc.SampleDesc.Count = sampleCount_;
		depthDesc.SampleDesc.Quality = 0;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		hr = device->CreateTexture2D(&depthDesc, NULL, &depthTexture_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateTexture2D filter depth failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}

		hr = device->CreateDepthStencilView(depthTexture_, NULL, &depthView_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateDepthStencilView filter depth failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}

		Log::getInstance()->output(LOG_DEBUG,
			"D3D11 scene multisampling: samples=%u size=%dx%d",
			sampleCount_, width_, height_);
		return true;
	}

	void D3D11FilterEffect::EnsureEffectTargets(ID3D11DeviceContext* context, int width, int height)
	{
		if(historyShaderViews_[1] && (historyWidth_ != width || historyHeight_ != height))
		{
			for(int index = 0; index < 2; ++index)
			{
				SafeRelease(&historyShaderViews_[index]);
				SafeRelease(&historyTargetViews_[index]);
				SafeRelease(&historyTextures_[index]);
			}
			historyAllocationAttempted_ = historyValid_ = false;
		}
		const bool history = settings_.motionBlur && !historyAllocationAttempted_;
		const bool quarter = settings_.brightContrast && !quarterAllocationAttempted_;
		const bool bloom = hdr_.bloomIntensity > 0.0f && !bloomAllocationAttempted_;
		const bool adaptation = hdr_.eyeAdaptation && !adaptationAllocationAttempted_;
		if(!history && !quarter && !bloom && !adaptation) return;
		ID3D11Device* device = nullptr;
		context->GetDevice(&device);
		if(!device) return;
		auto createColorTarget = [device](int targetWidth, int targetHeight,
			ID3D11Texture2D **texture, ID3D11RenderTargetView **target,
			ID3D11ShaderResourceView **shaderView) -> HRESULT
		{
			D3D11_TEXTURE2D_DESC desc = {};
			desc.Width = (UINT)targetWidth;
			desc.Height = (UINT)targetHeight;
			desc.MipLevels = 1;
			desc.ArraySize = 1;
			desc.Format = kSceneFormat;
			desc.SampleDesc.Count = 1;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			HRESULT result = device->CreateTexture2D(&desc, NULL, texture);
			if(SUCCEEDED(result))
				result = device->CreateRenderTargetView(*texture, NULL, target);
			if(SUCCEEDED(result))
				result = device->CreateShaderResourceView(*texture, NULL, shaderView);
			return result;
		};

		if(history)
		{
			historyAllocationAttempted_ = true;
			historyWidth_ = width;
			historyHeight_ = height;
			for(int index = 0; index < 2; ++index)
			{
				const HRESULT hr = createColorTarget(width, height, &historyTextures_[index],
					&historyTargetViews_[index], &historyShaderViews_[index]);
				if(FAILED(hr))
				{
					Log::getInstance()->output(LOG_ERROR,
						"Create filter history target %d failed: 0x%08X; motion accumulation unavailable", index, hr);
					for(int release = 0; release < 2; ++release)
					{
						SafeRelease(&historyShaderViews_[release]);
						SafeRelease(&historyTargetViews_[release]);
						SafeRelease(&historyTextures_[release]);
					}
					break;
				}
			}
		}
		if(quarter)
		{
			quarterAllocationAttempted_ = true;
			const HRESULT hr = createColorTarget(quarterWidth_, quarterHeight_, &quarterTexture_,
				&quarterTargetView_, &quarterShaderView_);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR,
					"Create filter quarter-size target failed: 0x%08X; glow unavailable", hr);
				SafeRelease(&quarterShaderView_);
				SafeRelease(&quarterTargetView_);
				SafeRelease(&quarterTexture_);
			}
		}
		if(bloom)
		{
			bloomAllocationAttempted_ = true;
			const unsigned int levels = BloomLevelCount(width_, height_);
			for(unsigned int level = 0; level < levels; ++level)
			{
				int levelWidth = 0, levelHeight = 0;
				BloomLevelSize(width_, height_, level, &levelWidth, &levelHeight);
				const HRESULT hr = createColorTarget(levelWidth, levelHeight, &bloomTextures_[level],
					&bloomTargetViews_[level], &bloomShaderViews_[level]);
				if(FAILED(hr))
				{
					Log::getInstance()->output(LOG_ERROR,
						"Create bloom level %u failed: 0x%08X; bloom unavailable", level, hr);
					ReleaseBloom();
					break;
				}
				bloomLevels_ = level + 1;
			}
		}
		if(adaptation)
		{
			adaptationAllocationAttempted_ = true;
			HRESULT hr = S_OK;
			for(unsigned int level = 0; level < kAdaptationLevels && SUCCEEDED(hr); ++level)
				hr = createColorTarget(kAdaptationLevelChain[level].width, kAdaptationLevelChain[level].height,
					&adaptationLevelTextures_[level], &adaptationLevelTargets_[level], &adaptationLevelViews_[level]);
			for(int index = 0; index < 2 && SUCCEEDED(hr); ++index)
				hr = createColorTarget(1, 1, &adaptationTextures_[index], &adaptationTargets_[index], &adaptationViews_[index]);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR, "Create eye adaptation targets failed: 0x%08X; adaptation unavailable", hr);
				ReleaseAdaptation();
				adaptationAllocationAttempted_ = true;
			}
		}
		device->Release();
	}

	void D3D11FilterEffect::ReleaseBloom()
	{
		for(unsigned int level = 0; level < kMaxBloomLevels; ++level)
		{
			SafeRelease(&bloomShaderViews_[level]);
			SafeRelease(&bloomTargetViews_[level]);
			SafeRelease(&bloomTextures_[level]);
		}
		bloomLevels_ = 0;
	}

	void D3D11FilterEffect::ReleaseSceneTarget()
	{
		historyAllocationAttempted_ = quarterAllocationAttempted_ = bloomAllocationAttempted_ = false;
		layerAllocationAttempted_ = false;
		for(int index = 0; index < 2; ++index)
		{
			SafeRelease(&layerShaderViews_[index]);
			SafeRelease(&layerTargetViews_[index]);
			SafeRelease(&layerTextures_[index]);
		}
		ReleaseOverlayTargets();
		ReleaseBloom();
		ReleaseAdaptation();
		SafeRelease(&quarterShaderView_);
		SafeRelease(&quarterTargetView_);
		SafeRelease(&quarterTexture_);
		for(int index = 0; index < 2; ++index)
		{
			SafeRelease(&historyShaderViews_[index]);
			SafeRelease(&historyTargetViews_[index]);
			SafeRelease(&historyTextures_[index]);
		}
		SafeRelease(&depthView_);
		SafeRelease(&depthTexture_);
		SafeRelease(&sceneShaderView_);
		SafeRelease(&resolvedTexture_);
		SafeRelease(&sceneTargetView_);
		SafeRelease(&sceneTexture_);
		width_ = 0;
		height_ = 0;
		quarterWidth_ = 0;
		quarterHeight_ = 0;
		sampleCount_ = 1;
		historyRead_ = 0;
		historyValid_ = false;
	}
}
}
