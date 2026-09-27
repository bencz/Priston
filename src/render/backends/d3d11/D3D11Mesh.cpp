#include "render/backends/d3d11/D3D11Mesh.h"

#include <assert.h>
#include <string.h>

#include "core/diagnostics/Log.h"
#include "render/resources/BufferBounds.h"

namespace
{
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
	D3D11Mesh::GpuBuffers::GpuBuffers() : vertexBuffer(0), indexBuffer(0)
	{
	}

	D3D11Mesh::GpuBuffers::~GpuBuffers()
	{
		SafeRelease(&indexBuffer);
		SafeRelease(&vertexBuffer);
	}

    D3D11Mesh::D3D11Mesh() : dynamic_(false)
    {
	}

	D3D11Mesh::~D3D11Mesh()
	{
		Shutdown();
	}

	ID3D11Buffer *D3D11Mesh::VertexBuffer() const
	{
		return gpuBuffers_ ? gpuBuffers_->vertexBuffer : 0;
	}

	ID3D11Buffer *D3D11Mesh::IndexBuffer() const
	{
		return gpuBuffers_ ? gpuBuffers_->indexBuffer : 0;
	}

	bool D3D11Mesh::HasGpuBuffers() const
	{
		return gpuBuffers_ && gpuBuffers_->vertexBuffer && gpuBuffers_->indexBuffer;
	}

	std::shared_ptr<const D3D11Mesh> D3D11Mesh::CaptureSnapshot() const
	{
		std::shared_ptr<D3D11Mesh> snapshot(new D3D11Mesh());
		CaptureSnapshotInto(*snapshot);
		return snapshot;
	}

	void D3D11Mesh::CaptureSnapshotInto(D3D11Mesh &destination) const
	{
		assert(this != &destination);
		if(this == &destination)
			return;
		destination.gpuBuffers_ = gpuBuffers_;
		destination.dynamic_ = dynamic_;
        CaptureMetadataInto(destination);
    }

	void D3D11Mesh::Shutdown()
	{
		gpuBuffers_.reset();
		dynamic_ = false;
        ResetMetadata();
    }

	std::shared_ptr<D3D11Mesh::GpuBuffers> D3D11Mesh::CreateDynamicBuffers(ID3D11Device *device,
		unsigned int vertexCapacity, unsigned int indexCapacity)
	{
		std::shared_ptr<GpuBuffers> buffers(new GpuBuffers());
		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
		vertexDesc.ByteWidth = D3D11ByteWidth(vertexCapacity, sizeof(WorldVertex));
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		HRESULT hr = device->CreateBuffer(&vertexDesc, NULL, &buffers->vertexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer dynamic vertex failed: 0x%08X", hr);
			return std::shared_ptr<GpuBuffers>();
		}

		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_DYNAMIC;
		indexDesc.ByteWidth = D3D11ByteWidth(indexCapacity, sizeof(unsigned int));
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		indexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&indexDesc, NULL, &buffers->indexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "CreateBuffer dynamic index failed: 0x%08X", hr);
			return std::shared_ptr<GpuBuffers>();
		}
		return buffers;
	}

	bool D3D11Mesh::UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh)
	{
		if(Empty())
			return UpdateDynamic(device, context, mesh);
		if(!device || !context || !dynamic_ || mesh.Vertices().size() != vertexCount_ || mesh.Indices().size() != indexCount_)
			return false;

		const bool shared = gpuBuffers_.use_count() > 1;
		std::shared_ptr<GpuBuffers> target = shared ? CreateDynamicBuffers(device, vertexCapacity_, indexCapacity_) : gpuBuffers_;
		if(!target)
			return false;

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		HRESULT hr = context->Map(target->vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(hr))
			return false;
		memcpy(mapped.pData, mesh.Vertices().data(), mesh.Vertices().size() * sizeof(WorldVertex));
		context->Unmap(target->vertexBuffer, 0);
		if(shared)
		{
			hr = context->Map(target->indexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
			if(FAILED(hr))
				return false;
			memcpy(mapped.pData, mesh.Indices().data(), mesh.Indices().size() * sizeof(unsigned int));
			context->Unmap(target->indexBuffer, 0);
		}

		if(shared)
			gpuBuffers_ = target;
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
		return true;
	}

	bool D3D11Mesh::Upload(ID3D11Device *device, const StageMesh &mesh)
	{
		if(!device || mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		if(!FitsD3D11ByteWidth(vertices.size(), sizeof(WorldVertex)) ||
			!FitsD3D11ByteWidth(indices.size(), sizeof(unsigned int)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 mesh upload skipped: buffer is too large");
			return false;
		}

		std::shared_ptr<GpuBuffers> newBuffers(new GpuBuffers());
		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		vertexDesc.ByteWidth = D3D11ByteWidth(vertices.size(), sizeof(WorldVertex));
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA vertexData = {};
		vertexData.pSysMem = vertices.data();
		HRESULT hr = device->CreateBuffer(&vertexDesc, &vertexData, &newBuffers->vertexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateBuffer vertex failed: 0x%08X", hr);
			return false;
		}

		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		indexDesc.ByteWidth = D3D11ByteWidth(indices.size(), sizeof(unsigned int));
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA indexData = {};
		indexData.pSysMem = indices.data();
		hr = device->CreateBuffer(&indexDesc, &indexData, &newBuffers->indexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateBuffer index failed: 0x%08X", hr);
			return false;
		}

		gpuBuffers_ = newBuffers;
		dynamic_ = false;
        SetMetadata(vertices, indices, mesh.Batches(), static_cast<unsigned int>(vertices.size()),
                    static_cast<unsigned int>(indices.size()));
        return true;
	}

	bool D3D11Mesh::ReplaceIndices(ID3D11Device *device, const StageMesh &mesh)
	{
		const std::vector<unsigned int> &indices = mesh.Indices();
		if(!device || dynamic_ || !HasGpuBuffers() || mesh.Vertices().size() != vertexCount_ ||
			indices.size() < indexCount_ || mesh.Batches().size() != batches_.size() ||
			!FitsD3D11ByteWidth(indices.size(), sizeof(unsigned int)))
			return false;

		std::shared_ptr<GpuBuffers> newBuffers(new GpuBuffers());
		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		indexDesc.ByteWidth = D3D11ByteWidth(indices.size(), sizeof(unsigned int));
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA indexData = {};
		indexData.pSysMem = indices.data();
		const HRESULT hr = device->CreateBuffer(&indexDesc, &indexData, &newBuffers->indexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateBuffer LOD index failed: 0x%08X", hr);
			return false;
		}
		newBuffers->vertexBuffer = gpuBuffers_->vertexBuffer;
		newBuffers->vertexBuffer->AddRef();
		gpuBuffers_ = newBuffers;
		SetMetadata(mesh.Vertices(), indices, mesh.Batches(), vertexCount_, static_cast<unsigned int>(indices.size()));
		return true;
	}

	bool D3D11Mesh::UpdateDynamic(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh)
	{
		if(!device || !context || mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		if(!FitsD3D11ByteWidth(vertices.size(), sizeof(WorldVertex)) ||
			!FitsD3D11ByteWidth(indices.size(), sizeof(unsigned int)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 dynamic mesh update skipped: buffer is too large");
			return false;
		}

		const unsigned int requiredVertices = static_cast<unsigned int>(vertices.size());
		const unsigned int requiredIndices = static_cast<unsigned int>(indices.size());
		const bool shared = gpuBuffers_ && gpuBuffers_.use_count() > 1;
		const bool needsAllocation = !dynamic_ || !HasGpuBuffers() || shared ||
			vertexCapacity_ < requiredVertices || indexCapacity_ < requiredIndices;
		unsigned int targetVertexCapacity = vertexCapacity_;
		unsigned int targetIndexCapacity = indexCapacity_;
		if(needsAllocation)
		{
			targetVertexCapacity = requiredVertices + requiredVertices / 2;
			targetIndexCapacity = requiredIndices + requiredIndices / 2;
			if(!FitsD3D11ByteWidth(targetVertexCapacity, sizeof(WorldVertex)))
				targetVertexCapacity = requiredVertices;
			if(!FitsD3D11ByteWidth(targetIndexCapacity, sizeof(unsigned int)))
				targetIndexCapacity = requiredIndices;
		}

		std::shared_ptr<GpuBuffers> target = needsAllocation ?
			CreateDynamicBuffers(device, targetVertexCapacity, targetIndexCapacity) : gpuBuffers_;
		if(!target)
			return false;

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		HRESULT hr = context->Map(target->vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "Map dynamic vertex failed: 0x%08X", hr);
			return false;
		}
		memcpy(mapped.pData, vertices.data(), vertices.size() * sizeof(WorldVertex));
		context->Unmap(target->vertexBuffer, 0);
		hr = context->Map(target->indexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "Map dynamic index failed: 0x%08X", hr);
			return false;
		}
		memcpy(mapped.pData, indices.data(), indices.size() * sizeof(unsigned int));
		context->Unmap(target->indexBuffer, 0);

		if(needsAllocation)
			gpuBuffers_ = target;
		dynamic_ = true;
        SetMetadata(vertices, indices, mesh.Batches(), targetVertexCapacity, targetIndexCapacity);
        return true;
	}
}
}
