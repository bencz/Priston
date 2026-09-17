#include "Render/d3d/D3D11FilterEffect.h"

#include <algorithm>
#include <d3dcompiler.h>
#include <string.h>

#include "Log/Log.h"

namespace
{
	const char *kFilterShaderSource = R"HLSL(
Texture2D primaryTexture : register(t0);
Texture2D secondaryTexture : register(t1);
SamplerState sceneSampler : register(s0);
cbuffer FilterConstants : register(b0)
{
    float4 controls;
    int passMode;
    float3 padding;
};
struct VSOut { float4 position : SV_POSITION; float2 uv : TEXCOORD0; };
VSOut VSMain(uint vertexId : SV_VertexID)
{
    float2 positions[3] = { float2(-1.0, -1.0), float2(-1.0, 3.0), float2(3.0, -1.0) };
    VSOut output;
    float2 position = positions[vertexId];
    output.position = float4(position, 0.0, 1.0);
    output.uv = float2((position.x + 1.0) * 0.5, 1.0 - ((position.y + 1.0) * 0.5));
    return output;
}
float4 AlphaComposite(float4 destination, float4 source, float vertexAlpha)
{
    float4 modulated = float4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}
float4 PSMain(VSOut input) : SV_TARGET
{
    float4 primary = primaryTexture.Sample(sceneSampler, input.uv);
    if(passMode == 1)
        return AlphaComposite(secondaryTexture.Sample(sceneSampler, input.uv), primary, controls.x);
    if(passMode == 2)
    {
        float2 texel = controls.zw;
        const float quarterAlpha = 63.0 / 255.0;
        float4 sampleColor = secondaryTexture.Sample(sceneSampler, input.uv + float2(texel.x, 0.0));
        float4 blurred = float4(sampleColor.rgb, sampleColor.a * quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv + float2(0.0, texel.y)), quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv - float2(texel.x, 0.0)), quarterAlpha);
        blurred = AlphaComposite(blurred, secondaryTexture.Sample(sceneSampler, input.uv - float2(0.0, texel.y)), quarterAlpha);
        return AlphaComposite(blurred, primary, controls.y);
    }
    return primary;
}
)HLSL";

	struct FilterConstants
	{
		float controls[4];
		int passMode;
		float padding[3];
	};
	static_assert(sizeof(FilterConstants) == 32,
		"FilterConstants no longer matches the HLSL constant buffer");

	template <typename T>
	void SafeRelease(T **value)
	{
		if(value && *value)
		{
			(*value)->Release();
			*value = 0;
		}
	}

	bool CompileShader(const char *entryPoint, const char *target, ID3DBlob **shaderBlob)
	{
		UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#ifdef NDEBUG
		flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
		flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
		ID3DBlob *errorBlob = 0;
		HRESULT hr = D3DCompile(
			kFilterShaderSource,
			strlen(kFilterShaderSource),
			"FilterEffectShader",
			NULL,
			NULL,
			entryPoint,
			target,
			flags,
			0,
			shaderBlob,
			&errorBlob);

		if(FAILED(hr))
		{
			if(errorBlob)
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile filter %s failed: %s", entryPoint, (const char *)errorBlob->GetBufferPointer());
				errorBlob->Release();
			}
			else
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile filter %s failed: 0x%08X", entryPoint, hr);
			}
			return false;
		}

		SafeRelease(&errorBlob);
		return true;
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

	bool D3D11FilterEffect::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;

		ID3DBlob *vertexBlob = 0;
		ID3DBlob *pixelBlob = 0;
		if(!CompileShader("VSMain", "vs_4_0", &vertexBlob) ||
			!CompileShader("PSMain", "ps_4_0", &pixelBlob))
		{
			SafeRelease(&vertexBlob);
			SafeRelease(&pixelBlob);
			Shutdown();
			return false;
		}

		HRESULT hr = device->CreateVertexShader(vertexBlob->GetBufferPointer(), vertexBlob->GetBufferSize(), NULL, &vertexShader_);
		SafeRelease(&vertexBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateVertexShader filter failed: 0x%08X", hr);
			SafeRelease(&pixelBlob);
			Shutdown();
			return false;
		}

		hr = device->CreatePixelShader(pixelBlob->GetBufferPointer(), pixelBlob->GetBufferSize(), NULL, &pixelShader_);
		SafeRelease(&pixelBlob);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreatePixelShader filter failed: 0x%08X", hr);
			Shutdown();
			return false;
		}

		D3D11_BUFFER_DESC bufferDesc = {};
		bufferDesc.ByteWidth = sizeof(FilterConstants);
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bufferDesc.Usage = D3D11_USAGE_DEFAULT;
		hr = device->CreateBuffer(&bufferDesc, NULL, &constantBuffer_);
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
		SafeRelease(&blendState_);
		SafeRelease(&depthDisabledState_);
		SafeRelease(&sampler_);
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

		ID3D11ShaderResourceView *nullViews[2] = {};
		context->PSSetShaderResources(0, 2, nullViews);
		context->OMSetRenderTargets(1, &sceneTargetView_, depthView_);

		D3D11_VIEWPORT viewport = {};
		viewport.Width = (float)width;
		viewport.Height = (float)height;
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);

		context->ClearRenderTargetView(sceneTargetView_, clearColor);
		context->ClearDepthStencilView(depthView_, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
		return true;
	}

	void D3D11FilterEffect::ClearDepth(ID3D11DeviceContext *context)
	{
		if(context && depthView_)
			context->ClearDepthStencilView(depthView_, D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	void D3D11FilterEffect::Apply(ID3D11DeviceContext *context, ID3D11RenderTargetView *targetView, int width, int height)
	{
		if(!ready_ || !context || !targetView || !sceneShaderView_ || width <= 0 || height <= 0)
			return;

		// Resolve the multisampled scene into the single-sample texture that the copy
		// pass samples. Unbind it as a target before resolving or sampling it.
		context->OMSetRenderTargets(0, NULL, NULL);
		// At 1x sampleCount_ there is nothing to resolve; sceneShaderView_ already
		// points at the scene texture directly.
		if(sampleCount_ > 1 && resolvedTexture_ && sceneTexture_)
			context->ResolveSubresource(resolvedTexture_, 0, sceneTexture_, 0, DXGI_FORMAT_R8G8B8A8_UNORM);

		UINT stride = 0;
		UINT offset = 0;
		ID3D11Buffer *nullBuffer = 0;
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		context->IASetInputLayout(NULL);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &nullBuffer, &stride, &offset);
		context->VSSetShader(vertexShader_, NULL, 0);
		context->PSSetShader(pixelShader_, NULL, 0);
		context->PSSetSamplers(0, 1, &sampler_);
		context->VSSetConstantBuffers(0, 1, &constantBuffer_);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		context->OMSetBlendState(blendState_, blendFactor, 0xFFFFFFFF);
		context->RSSetState(rasterizerState_);

		ID3D11ShaderResourceView *basis = sceneShaderView_;
		if(settings_.motionBlur)
		{
			const int historyWrite = historyValid_ ? 1 - historyRead_ : historyRead_;
			DrawPass(context, historyTargetViews_[historyWrite], width, height,
				sceneShaderView_, historyShaderViews_[historyRead_], historyValid_ ? 1 : 0);
			historyRead_ = historyWrite;
			historyValid_ = true;
			basis = historyShaderViews_[historyRead_];
		}

		if(settings_.brightContrast)
		{
			DrawPass(context, quarterTargetView_, quarterWidth_, quarterHeight_, basis, NULL, 0);
			DrawPass(context, targetView, width, height, basis, quarterShaderView_, 2);
		}
		else
		{
			DrawPass(context, targetView, width, height, basis, NULL, 0);
		}

		ID3D11ShaderResourceView *nullViews[2] = {};
		context->PSSetShaderResources(0, 2, nullViews);
	}

	void D3D11FilterEffect::DrawPass(ID3D11DeviceContext *context,
		ID3D11RenderTargetView *target, int width, int height,
		ID3D11ShaderResourceView *primary, ID3D11ShaderResourceView *secondary,
		int mode)
	{
		ID3D11ShaderResourceView *nullViews[2] = {};
		context->PSSetShaderResources(0, 2, nullViews);
		context->OMSetRenderTargets(1, &target, NULL);

		D3D11_VIEWPORT viewport = {};
		viewport.Width = (float)width;
		viewport.Height = (float)height;
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);

		FilterConstants constants = {};
		constants.controls[0] = settings_.motionAlpha;
		constants.controls[1] = settings_.brightContrastAlpha;
		constants.controls[2] = 1.0f / (float)width_;
		constants.controls[3] = 1.0f / (float)height_;
		constants.passMode = mode;
		context->UpdateSubresource(constantBuffer_, 0, NULL, &constants, 0, 0);

		ID3D11ShaderResourceView *views[2] = {primary, secondary};
		context->PSSetShaderResources(0, 2, views);
		context->Draw(3, 0);
	}

	void D3D11FilterEffect::SetSettings(const FilterEffectSettings &settings)
	{
		const bool motionWasEnabled = settings_.motionBlur;
		settings_ = settings;
		settings_.motionAlpha = std::clamp(settings.motionAlpha, 0.0f, 1.0f);
		settings_.brightContrastAlpha = std::clamp(settings.brightContrastAlpha, 0.0f, 1.0f);
		if(settings_.motionBlur && !motionWasEnabled)
			historyValid_ = false;
		if(!settings_.motionBlur)
			historyValid_ = false;
	}

	void D3D11FilterEffect::SetBrightContrastAlpha(unsigned int alpha)
	{
		if(alpha > 255)
			alpha = 255;
		settings_.brightContrastAlpha = (float)alpha / 255.0f;
	}

	bool D3D11FilterEffect::ResizeSceneTarget(ID3D11Device *device, int width, int height)
	{
		if(sceneTexture_ && width_ == width && height_ == height)
			return true;

		ReleaseSceneTarget();
		width_ = width;
		height_ = height;
		quarterWidth_ = std::max(1, width / 4);
		quarterHeight_ = std::max(1, height / 4);

		// Pick the largest supported MSAA sample count up to 8x. The scene (all 3D
		// geometry) is rasterized into this offscreen target, so this is where MSAA
		// actually antialiases edges. Validate both the colour and depth formats; fall
		// back to 1x (no MSAA) if the driver can't honor it. The swap-chain back
		// buffer, the shadow/moment targets and the UI pass stay single-sampled.
		const DXGI_FORMAT kColorFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
		const DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
		sampleCount_ = 1;
		for(UINT samples = 8; samples >= 2; samples >>= 1)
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

		auto createColorTarget = [device](int targetWidth, int targetHeight,
			ID3D11Texture2D **texture, ID3D11RenderTargetView **target,
			ID3D11ShaderResourceView **shaderView) -> HRESULT
		{
			D3D11_TEXTURE2D_DESC desc = {};
			desc.Width = (UINT)targetWidth;
			desc.Height = (UINT)targetHeight;
			desc.MipLevels = 1;
			desc.ArraySize = 1;
			desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			desc.SampleDesc.Count = 1;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			HRESULT result = device->CreateTexture2D(&desc, NULL, texture);
			if(SUCCEEDED(result))
				result = device->CreateRenderTargetView(*texture, NULL, target);
			if(SUCCEEDED(result))
				result = device->CreateShaderResourceView(*texture, NULL, shaderView);
			return result;
		};

		for(int index = 0; index < 2; ++index)
		{
			hr = createColorTarget(width, height, &historyTextures_[index],
				&historyTargetViews_[index], &historyShaderViews_[index]);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR,
					"Create filter history target %d failed: 0x%08X", index, hr);
				ReleaseSceneTarget();
				return false;
			}
		}
		hr = createColorTarget(quarterWidth_, quarterHeight_, &quarterTexture_,
			&quarterTargetView_, &quarterShaderView_);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR,
				"Create filter quarter-size target failed: 0x%08X", hr);
			ReleaseSceneTarget();
			return false;
		}
		Log::getInstance()->output(LOG_DEBUG,
			"D3D11 scene multisampling: samples=%u size=%dx%d",
			sampleCount_, width_, height_);

		return true;
	}

	void D3D11FilterEffect::ReleaseSceneTarget()
	{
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
