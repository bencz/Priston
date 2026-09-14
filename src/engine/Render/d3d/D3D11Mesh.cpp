#include "Render/d3d/D3D11Mesh.h"

#include <string.h>

#include "Log/Log.h"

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

	bool FitsD3D11Buffer(size_t count, size_t stride)
	{
		return count > 0 && stride > 0 && count <= (size_t)0xFFFFFFFFu / stride;
	}
}

namespace Priston
{
namespace Render
{
	D3D11Mesh::D3D11Mesh() :
		vertexBuffer_(0),
		indexBuffer_(0),
		vertexCount_(0),
		indexCount_(0),
		vertexCapacity_(0),
		indexCapacity_(0),
		dynamic_(false)
	{
	}

	D3D11Mesh::~D3D11Mesh()
	{
		Shutdown();
	}

	void D3D11Mesh::Shutdown()
	{
		SafeRelease(&indexBuffer_);
		SafeRelease(&vertexBuffer_);
		vertexCount_ = 0;
		indexCount_ = 0;
		vertexCapacity_ = 0;
		indexCapacity_ = 0;
		dynamic_ = false;
		batches_.clear();
	}

	bool D3D11Mesh::UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh)
	{
		if (Empty())
		{
			return UpdateDynamic(device, context, mesh);
		}
		if (!context || !dynamic_ || mesh.Vertices().size() != vertexCount_ || mesh.Indices().size() != indexCount_)
		{
			return false;
		}
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (FAILED(context->Map(vertexBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			return false;
		}
		memcpy(mapped.pData, mesh.Vertices().data(), mesh.Vertices().size() * sizeof(WorldVertex));
		context->Unmap(vertexBuffer_, 0);
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
		return true;
	}

	bool D3D11Mesh::Upload(ID3D11Device *device, const StageMesh &mesh)
	{
		if(!device || mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		if(!FitsD3D11Buffer(vertices.size(), sizeof(WorldVertex)) ||
			!FitsD3D11Buffer(indices.size(), sizeof(unsigned int)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 mesh upload skipped: buffer is too large");
			return false;
		}

		ID3D11Buffer *newVertexBuffer = 0;
		ID3D11Buffer *newIndexBuffer = 0;

		D3D11_BUFFER_DESC vertexDesc = {};
		vertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		vertexDesc.ByteWidth = (UINT)(vertices.size() * sizeof(WorldVertex));
		vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

		D3D11_SUBRESOURCE_DATA vertexData = {};
		vertexData.pSysMem = &vertices[0];

		HRESULT hr = device->CreateBuffer(&vertexDesc, &vertexData, &newVertexBuffer);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateBuffer vertex failed: 0x%08X", hr);
			return false;
		}

		D3D11_BUFFER_DESC indexDesc = {};
		indexDesc.Usage = D3D11_USAGE_IMMUTABLE;
		indexDesc.ByteWidth = (UINT)(indices.size() * sizeof(unsigned int));
		indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

		D3D11_SUBRESOURCE_DATA indexData = {};
		indexData.pSysMem = &indices[0];

		hr = device->CreateBuffer(&indexDesc, &indexData, &newIndexBuffer);
		if(FAILED(hr))
		{
			SafeRelease(&newVertexBuffer);
			Log::getInstance()->output(LOG_ERROR, "ID3D11Device::CreateBuffer index failed: 0x%08X", hr);
			return false;
		}

		Shutdown();
		vertexBuffer_ = newVertexBuffer;
		indexBuffer_ = newIndexBuffer;
		vertexCount_ = (unsigned int)vertices.size();
		indexCount_ = (unsigned int)indices.size();
		vertexCapacity_ = vertexCount_;
		indexCapacity_ = indexCount_;
		dynamic_ = false;
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
		return true;
	}

	bool D3D11Mesh::UpdateDynamic(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh)
	{
		if(!device || !context || mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		if(!FitsD3D11Buffer(vertices.size(), sizeof(WorldVertex)) ||
			!FitsD3D11Buffer(indices.size(), sizeof(unsigned int)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 dynamic mesh update skipped: buffer is too large");
			return false;
		}

		unsigned int requiredVertices = (unsigned int)vertices.size();
		unsigned int requiredIndices = (unsigned int)indices.size();
		if(!dynamic_ || !vertexBuffer_ || !indexBuffer_ ||
			vertexCapacity_ < requiredVertices || indexCapacity_ < requiredIndices)
		{
			Shutdown();

			// Allocate with 50% headroom (never shrink) so an animating actor whose
			// frame vertex count fluctuates upward does not trigger a heavyweight
			// GPU buffer reallocation every frame.
			unsigned int vertexCapacity = requiredVertices + requiredVertices / 2;
			unsigned int indexCapacity = requiredIndices + requiredIndices / 2;
			if(!FitsD3D11Buffer(vertexCapacity, sizeof(WorldVertex)))
				vertexCapacity = requiredVertices;
			if(!FitsD3D11Buffer(indexCapacity, sizeof(unsigned int)))
				indexCapacity = requiredIndices;

			D3D11_BUFFER_DESC vertexDesc = {};
			vertexDesc.Usage = D3D11_USAGE_DYNAMIC;
			vertexDesc.ByteWidth = vertexCapacity * sizeof(WorldVertex);
			vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
			vertexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			HRESULT hr = device->CreateBuffer(&vertexDesc, NULL, &vertexBuffer_);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR, "CreateBuffer dynamic vertex failed: 0x%08X", hr);
				Shutdown();
				return false;
			}

			D3D11_BUFFER_DESC indexDesc = {};
			indexDesc.Usage = D3D11_USAGE_DYNAMIC;
			indexDesc.ByteWidth = indexCapacity * sizeof(unsigned int);
			indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
			indexDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			hr = device->CreateBuffer(&indexDesc, NULL, &indexBuffer_);
			if(FAILED(hr))
			{
				Log::getInstance()->output(LOG_ERROR, "CreateBuffer dynamic index failed: 0x%08X", hr);
				Shutdown();
				return false;
			}

			vertexCapacity_ = vertexCapacity;
			indexCapacity_ = indexCapacity;
			dynamic_ = true;
		}

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		HRESULT hr = context->Map(vertexBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "Map dynamic vertex failed: 0x%08X", hr);
			return false;
		}
		memcpy(mapped.pData, &vertices[0], vertices.size() * sizeof(WorldVertex));
		context->Unmap(vertexBuffer_, 0);

		hr = context->Map(indexBuffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		if(FAILED(hr))
		{
			Log::getInstance()->output(LOG_ERROR, "Map dynamic index failed: 0x%08X", hr);
			return false;
		}
		memcpy(mapped.pData, &indices[0], indices.size() * sizeof(unsigned int));
		context->Unmap(indexBuffer_, 0);

		vertexCount_ = requiredVertices;
		indexCount_ = requiredIndices;
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
		return true;
	}
}
}
