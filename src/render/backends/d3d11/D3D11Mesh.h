#pragma once

#include <d3d11.h>
#include <vector>

#include "render/scene/RenderMesh.h"

namespace Priston
{
namespace Render
{
	class D3D11Mesh
	{
	public:
		D3D11Mesh();

		D3D11Mesh(const D3D11Mesh &) = delete;
		D3D11Mesh &operator=(const D3D11Mesh &) = delete;
		~D3D11Mesh();

		bool Upload(ID3D11Device *device, const StageMesh &mesh);
		bool UpdateDynamic(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh);
		bool UpdateDeformed(ID3D11Device *device, ID3D11DeviceContext *context, const ActorFrameMesh &mesh);
		void Shutdown();

		bool Empty() const { return !vertexBuffer_ || !indexBuffer_ || indexCount_ == 0; }
		ID3D11Buffer *VertexBuffer() const { return vertexBuffer_; }
		ID3D11Buffer *IndexBuffer() const { return indexBuffer_; }
		unsigned int VertexStride() const { return sizeof(WorldVertex); }
		unsigned int IndexCount() const { return indexCount_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

	private:
		ID3D11Buffer *vertexBuffer_;
		ID3D11Buffer *indexBuffer_;
		unsigned int vertexCount_;
		unsigned int indexCount_;
		unsigned int vertexCapacity_;
		unsigned int indexCapacity_;
		bool dynamic_;
		std::vector<MeshBatch> batches_;
	};
}
}
