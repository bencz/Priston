#include "render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h"
#include "priston_render_shaders.h"
#include "render/shared/PrimitiveGeometry.h"
#include "render/shared/ProjectedMaterial.h"
#include <string>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <d3dcompiler.h>
#include <iterator>

#include "core/diagnostics/Log.h"

namespace Priston
{
namespace Render
{
	namespace
	{
		const std::string kShaderText = std::string(Priston::Render::EmbeddedShaders::d3d11_material) +
			Priston::Render::EmbeddedShaders::d3d11_projected;
		const char *kShaderSource = kShaderText.c_str();


		template<typename T> void Release(T **value)
		{
			if(value && *value) { (*value)->Release(); *value = nullptr; }
		}

		bool Compile(const char *entry, const char *target, ID3DBlob **blob)
		{
			ID3DBlob *errors = nullptr;
			UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_PACK_MATRIX_ROW_MAJOR;
#ifdef NDEBUG
			flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
			flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
			const HRESULT result = D3DCompile(kShaderSource, std::strlen(kShaderSource),
				"ProjectedPrimitiveShader", nullptr, nullptr, entry, target, flags, 0, blob, &errors);
			if(FAILED(result))
			{
				Log::getInstance()->output(LOG_ERROR, "D3DCompile projected %s failed: %s", entry,
					errors ? static_cast<const char *>(errors->GetBufferPointer()) : "unknown error");
				Release(&errors);
				return false;
			}
			Release(&errors);
			return true;
		}

		D3D11_TEXTURE_ADDRESS_MODE AddressMode(UiAddressMode mode)
		{
			switch(mode)
			{
			case UiAddressMode::Wrap: return D3D11_TEXTURE_ADDRESS_WRAP;
			case UiAddressMode::Mirror: return D3D11_TEXTURE_ADDRESS_MIRROR;
			case UiAddressMode::Clamp:
			default: return D3D11_TEXTURE_ADDRESS_CLAMP;
			}
		}

		D3D11_BLEND AlphaFactor(D3D11_BLEND factor)
		{
			switch(factor)
			{
			case D3D11_BLEND_SRC_COLOR: return D3D11_BLEND_SRC_ALPHA;
			case D3D11_BLEND_INV_SRC_COLOR: return D3D11_BLEND_INV_SRC_ALPHA;
			case D3D11_BLEND_DEST_COLOR: return D3D11_BLEND_DEST_ALPHA;
			case D3D11_BLEND_INV_DEST_COLOR: return D3D11_BLEND_INV_DEST_ALPHA;
			default: return factor;
			}
		}

	}

	D3D11ProjectedPrimitiveRenderer::D3D11ProjectedPrimitiveRenderer() = default;
	D3D11ProjectedPrimitiveRenderer::~D3D11ProjectedPrimitiveRenderer() { Shutdown(); }

	bool D3D11ProjectedPrimitiveRenderer::Initialize(ID3D11Device *device)
	{
		if(!device) return false;
		Shutdown();
		device_ = device;
		ID3DBlob *vs = nullptr;
		ID3DBlob *ps = nullptr;
		if(!Compile("VSMain", "vs_4_0", &vs) || !Compile("PSMain", "ps_4_0", &ps))
		{
			Release(&vs); Release(&ps); return false;
		}
		HRESULT result = device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertexShader_);
		if(SUCCEEDED(result)) result = device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixelShader_);
		Release(&ps);

		const D3D11_INPUT_ELEMENT_DESC layout[] = {
			{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,position)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",8,DXGI_FORMAT_R32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,rhw)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,diffuse)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",1,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,specular)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"COLOR",2,DXGI_FORMAT_R8G8B8A8_UNORM,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,fogColor)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",9,DXGI_FORMAT_R32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,fogAmount)),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+0*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",1,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+1*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",2,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+2*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",3,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+3*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",4,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+4*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",5,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+5*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",6,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+6*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0},
			{"TEXCOORD",7,DXGI_FORMAT_R32G32_FLOAT,0,static_cast<UINT>(offsetof(ProjectedPrimitiveVertex,uv)+7*sizeof(float)*2),D3D11_INPUT_PER_VERTEX_DATA,0}};
		if(SUCCEEDED(result)) result = device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)),
			vs->GetBufferPointer(), vs->GetBufferSize(), &inputLayout_);
		Release(&vs);
		if(FAILED(result)) { Shutdown(); return false; }

		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.ByteWidth = static_cast<UINT>(vertexRing_.Capacity() * sizeof(ProjectedPrimitiveVertex));
		vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&vertexDesc, nullptr, &vertexBuffer_))) { Shutdown(); return false; }
		D3D11_BUFFER_DESC constantDesc = {};
		constantDesc.ByteWidth = sizeof(Constants);
		constantDesc.Usage = D3D11_USAGE_DYNAMIC;
		constantDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		constantDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if(FAILED(device->CreateBuffer(&constantDesc, nullptr, &constantBuffer_))) { Shutdown(); return false; }

		D3D11_SAMPLER_DESC samplerDesc = {};
		samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
		for(int filter = 0; filter < 2; ++filter)
			for(int addressU = 0; addressU < 3; ++addressU)
				for(int addressV = 0; addressV < 3; ++addressV)
				{
					samplerDesc.Filter = filter == static_cast<int>(UiSamplingMode::Linear)
						? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT;
					samplerDesc.AddressU = AddressMode(static_cast<UiAddressMode>(addressU));
					samplerDesc.AddressV = AddressMode(static_cast<UiAddressMode>(addressV));
					if(FAILED(device->CreateSamplerState(&samplerDesc, &samplers_[filter][addressU][addressV])))
					{ Shutdown(); return false; }
				}

		const D3D11_BLEND sources[7] = {D3D11_BLEND_ONE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_SRC_COLOR,
			D3D11_BLEND_ZERO,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_SRC_COLOR,D3D11_BLEND_ZERO};
		const D3D11_BLEND destinations[7] = {D3D11_BLEND_ZERO,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_INV_SRC_COLOR,
			D3D11_BLEND_SRC_COLOR,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_COLOR};
		for(int index = 0; index < 7; ++index)
		{
			D3D11_BLEND_DESC desc = {};
			desc.RenderTarget[0].BlendEnable = index != static_cast<int>(UiBlendMode::Opaque);
			desc.RenderTarget[0].SrcBlend = sources[index];
			desc.RenderTarget[0].DestBlend = destinations[index];
			desc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			desc.RenderTarget[0].SrcBlendAlpha = AlphaFactor(sources[index]);
			desc.RenderTarget[0].DestBlendAlpha = AlphaFactor(destinations[index]);
			desc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			if(FAILED(device->CreateBlendState(&desc, &blendStates_[index]))) { Shutdown(); return false; }
		}
		D3D11_BLEND_DESC noColorDesc = {};
		noColorDesc.RenderTarget[0].RenderTargetWriteMask = 0;
		if(FAILED(device->CreateBlendState(&noColorDesc, &colorWriteDisabledState_)))
		{ Shutdown(); return false; }
		for(int mode = 0; mode < 3; ++mode)
		{
			D3D11_DEPTH_STENCIL_DESC desc = {};
			desc.DepthEnable = mode != static_cast<int>(UiDepthMode::Off);
			desc.DepthWriteMask = mode == static_cast<int>(UiDepthMode::ReadWrite)
				? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
			desc.DepthFunc = desc.DepthEnable ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_ALWAYS;
			if(FAILED(device->CreateDepthStencilState(&desc, &depthStates_[mode]))) { Shutdown(); return false; }
		}
		D3D11_RASTERIZER_DESC rasterizerDesc = {};
		rasterizerDesc.FillMode = D3D11_FILL_SOLID;
		rasterizerDesc.CullMode = D3D11_CULL_BACK;
		rasterizerDesc.FrontCounterClockwise = TRUE;
		rasterizerDesc.DepthClipEnable = TRUE;
		if(FAILED(device->CreateRasterizerState(&rasterizerDesc, &singleSidedRasterizer_)))
		{ Shutdown(); return false; }
		rasterizerDesc.CullMode = D3D11_CULL_NONE;
		if(FAILED(device->CreateRasterizerState(&rasterizerDesc, &twoSidedRasterizer_)))
		{ Shutdown(); return false; }
		return true;
	}

	void D3D11ProjectedPrimitiveRenderer::Shutdown()
	{
		for(auto &entry : visibilityQueries_)
			Release(&entry.second.object);
		visibilityQueries_.clear();
		frameIndex_ = 0;
		issuedVisibilityQueries_ = 0;
		bindings_ = {};
		constantCache_.Invalidate();
		vertexRing_.Reset();
		device_ = nullptr;
		Release(&twoSidedRasterizer_);
		Release(&singleSidedRasterizer_);
		for(auto &state : depthStates_) Release(&state);
		Release(&colorWriteDisabledState_);
		for(auto &state : blendStates_) Release(&state);
		for(auto &filters : samplers_)
			for(auto &rows : filters)
				for(auto &sampler : rows) Release(&sampler);
		Release(&constantBuffer_);
		Release(&vertexBuffer_);
		Release(&inputLayout_);
		Release(&pixelShader_);
		Release(&vertexShader_);
	}

	void D3D11ProjectedPrimitiveRenderer::BeginFrame(std::uint64_t frameIndex)
	{
		frameIndex_ = frameIndex;
		issuedVisibilityQueries_ = 0;
        AdvanceVisibilityQueries(visibilityQueries_, frameIndex_, [](auto &object) { Release(&object); });
    }

	DepthVisibilityRequest D3D11ProjectedPrimitiveRenderer::PrepareDepthVisibility(
		ID3D11DeviceContext *context, std::uint64_t key)
	{
		DepthVisibilityRequest request;
		if(!device_ || !context)
			return request;

		VisibilityQuery &query = visibilityQueries_[key];
		query.lastUsedFrame = frameIndex_;
		if(!query.object)
		{
			D3D11_QUERY_DESC description = {};
			description.Query = D3D11_QUERY_OCCLUSION;
			if(FAILED(device_->CreateQuery(&description, &query.object)))
				return request;
		}

		if(query.pending && query.lastIssuedFrame != frameIndex_)
		{
			UINT64 samplesPassed = 0;
			const HRESULT result = context->GetData(query.object, &samplesPassed,
				sizeof(samplesPassed), D3D11_ASYNC_GETDATA_DONOTFLUSH);
			if(result == S_OK)
			{
				query.coverage = std::clamp(
					static_cast<float>(samplesPassed) / query.normalizationSamples,
					0.0f, 1.0f);
				query.pending = false;
			}
		}

        return query.Schedule(key, frameIndex_);
    }

	void D3D11ProjectedPrimitiveRenderer::IssueDepthVisibility(
		ID3D11DeviceContext *context, const DepthVisibilityProbe &probe)
	{
		auto found = visibilityQueries_.find(probe.key);
		if(found == visibilityQueries_.end())
			return;
		VisibilityQuery &query = found->second;
		if(!query.scheduled || query.pending)
			return;
		query.scheduled = false;
		if(!device_ || !context || !probe.Valid() || !query.object)
			return;

		const std::array<ProjectedPrimitiveVertex, 6> vertices = probe.Vertices();
		ProjectedPrimitiveState state = {};
		state.cullMode = CullMode::None;
		context->Begin(query.object);
		Draw(context, vertices.data(), vertices.size(), nullptr, state, UiBlendMode::Opaque,
			UiDepthMode::Read, 0.0f, probe.width, probe.height, false);
		context->End(query.object);
        query.Issued(frameIndex_, probe.expectedSamples);
        ++issuedVisibilityQueries_;
	}

	void D3D11ProjectedPrimitiveRenderer::ReleaseTextures(ID3D11DeviceContext *context)
	{
		ID3D11ShaderResourceView *nullViews[kMaxMaterialTextureStages] = {};
		context->PSSetShaderResources(0, kMaxMaterialTextureStages, nullViews);
	}

	void D3D11ProjectedPrimitiveRenderer::EndPass(ID3D11DeviceContext *context)
	{
		if(bindings_.EndPass() && context)
			ReleaseTextures(context);
	}

	void D3D11ProjectedPrimitiveRenderer::Draw(ID3D11DeviceContext *context,
		const ProjectedPrimitiveVertex *vertices, std::size_t count,
		const UiTexture *const *textures, const ProjectedPrimitiveState &state,
		UiBlendMode blendMode, UiDepthMode depthMode, float alphaRef, int width, int height,
		bool colorWriteEnabled)
	{
		if(!context || !vertices || count == 0 || count % 3 != 0 || width <= 0 || height <= 0 ||
			!vertexShader_ || !pixelShader_ || !inputLayout_ || !vertexBuffer_ || !constantBuffer_)
			return;

		bindings_.BeginDraw();
		if(bindings_.BindShared())
		{
			UINT stride = sizeof(ProjectedPrimitiveVertex);
			UINT offset = 0;
			context->IASetInputLayout(inputLayout_);
			context->IASetVertexBuffers(0, 1, &vertexBuffer_, &stride, &offset);
			context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			context->VSSetShader(vertexShader_, nullptr, 0);
			context->PSSetShader(pixelShader_, nullptr, 0);
			context->VSSetConstantBuffers(0, 1, &constantBuffer_);
			context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		}
		if(bindings_.BindViewport(width, height))
		{
			D3D11_VIEWPORT viewport = {};
			viewport.Width = static_cast<float>(width);
			viewport.Height = static_cast<float>(height);
			viewport.MaxDepth = 1.0f;
			context->RSSetViewports(1, &viewport);
		}
		if(bindings_.BindCull(state.cullMode))
			context->RSSetState(state.cullMode == CullMode::None
				? twoSidedRasterizer_ : singleSidedRasterizer_);
		if(bindings_.BindDepth(depthMode))
			context->OMSetDepthStencilState(depthStates_[static_cast<int>(depthMode)], 0);
		if(bindings_.BindBlend(blendMode, colorWriteEnabled))
		{
			const float blendFactor[4] = {};
			context->OMSetBlendState(colorWriteEnabled
				? blendStates_[static_cast<int>(blendMode)] : colorWriteDisabledState_,
				blendFactor, 0xffffffffu);
		}

		Constants constants = {};
		const float w = static_cast<float>(width);
		const float h = static_cast<float>(height);
		constants.ortho[0]=2.0f/w; constants.ortho[5]=-2.0f/h; constants.ortho[10]=1.0f;
		constants.ortho[12]=-1.0f; constants.ortho[13]=1.0f; constants.ortho[15]=1.0f;
		bool hasTexture[kMaxMaterialTextureStages] = {};
		ID3D11ShaderResourceView *views[kMaxMaterialTextureStages] = {};
		ID3D11SamplerState *stageSamplers[kMaxMaterialTextureStages] = {};
		bool viewsChanged = false, samplersChanged = false;
		for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
		{
			const ProjectedTextureStage &stageState = state.textureStages[stage];
			views[stage] = textures && textures[stage] ? textures[stage]->srv : nullptr;
			stageSamplers[stage] = samplers_[static_cast<int>(stageState.sampling)]
				[static_cast<int>(stageState.addressU)][static_cast<int>(stageState.addressV)];
			hasTexture[stage] = views[stage] != nullptr;
			viewsChanged |= bindings_.BindTexture(stage, views[stage]);
			samplersChanged |= bindings_.BindSampler(stage, stageSamplers[stage]);
		}
		constants.material = BuildProjectedMaterialConstants(state, hasTexture, alphaRef);
		if(!constantCache_.Matches(constants))
		{
			D3D11_MAPPED_SUBRESOURCE mapped = {};
			if(FAILED(context->Map(constantBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				Log::getInstance()->output(LOG_ERROR, "D3D11 projected constant-buffer map failed");
				if(!bindings_.InPass()) ReleaseTextures(context);
				return;
			}
			std::memcpy(mapped.pData, &constants, sizeof(constants));
			context->Unmap(constantBuffer_, 0);
			constantCache_.Commit(constants);
		}
		if(viewsChanged)
			context->PSSetShaderResources(0, kMaxMaterialTextureStages, views);
		if(samplersChanged)
			context->PSSetSamplers(0, kMaxMaterialTextureStages, stageSamplers);

		for(std::size_t first = 0; first < count;)
		{
			const std::size_t chunk = std::min(vertexRing_.Capacity(), count - first);
			const auto range = vertexRing_.Allocate(chunk);
			D3D11_MAPPED_SUBRESOURCE vertexMap = {};
			if(FAILED(context->Map(vertexBuffer_, 0,
				range.replace ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &vertexMap)))
			{
				Log::getInstance()->output(LOG_ERROR, "D3D11 projected vertex-buffer map failed");
				vertexRing_.Reset();
				break;
			}
			std::memcpy(static_cast<ProjectedPrimitiveVertex *>(vertexMap.pData) + range.first,
				vertices + first, chunk * sizeof(ProjectedPrimitiveVertex));
			context->Unmap(vertexBuffer_, 0);
			context->Draw(static_cast<UINT>(chunk), static_cast<UINT>(range.first));
			statistics_.Upload(chunk, sizeof(ProjectedPrimitiveVertex));
			statistics_.Draw(chunk);
			first += chunk;
		}
		if(!bindings_.InPass())
			ReleaseTextures(context);
	}
}
}
