#pragma once

#include <d3d11.h>
#include <memory>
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
		// The returned mesh owns a point-in-time view of the GPU generation and
		// draw metadata.  It is safe to keep while the live mesh is updated.
		std::shared_ptr<const D3D11Mesh> CaptureSnapshot() const;
		void CaptureSnapshotInto(D3D11Mesh &destination) const;

		bool Empty() const { return !HasGpuBuffers() || indexCount_ == 0; }
		ID3D11Buffer *VertexBuffer() const;
		ID3D11Buffer *IndexBuffer() const;
		unsigned int VertexStride() const { return sizeof(WorldVertex); }
		unsigned int IndexCount() const { return indexCount_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

	private:
		struct GpuBuffers
		{
			GpuBuffers();
			~GpuBuffers();

			ID3D11Buffer *vertexBuffer;
			ID3D11Buffer *indexBuffer;
		};

		static std::shared_ptr<GpuBuffers> CreateDynamicBuffers(ID3D11Device *device,
			unsigned int vertexCapacity, unsigned int indexCapacity);
		bool HasGpuBuffers() const;

		std::shared_ptr<GpuBuffers> gpuBuffers_;
		unsigned int vertexCount_;
		unsigned int indexCount_;
		unsigned int vertexCapacity_;
		unsigned int indexCapacity_;
		bool dynamic_;
		std::vector<MeshBatch> batches_;
	};
}
}
