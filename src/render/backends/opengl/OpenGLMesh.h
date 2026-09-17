#pragma once

#include <memory>
#include <vector>

#include "render/backends/opengl/OpenGLHeaders.h"
#include "render/scene/RenderMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"

namespace Priston
{
namespace Render
{
	class OpenGLMesh
	{
	public:
		OpenGLMesh();

		OpenGLMesh(const OpenGLMesh &) = delete;
		OpenGLMesh &operator=(const OpenGLMesh &) = delete;
		~OpenGLMesh();

		void Shutdown();
		bool Upload(OpenGLRenderBackend *device, const StageMesh &mesh);
		bool UpdateDynamic(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh);
		bool UpdateDeformed(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh);
		// The returned mesh owns a point-in-time view of the GPU generation and
		// draw metadata.  It is safe to keep while the live mesh is updated.
		std::shared_ptr<const OpenGLMesh> CaptureSnapshot() const;
		void CaptureSnapshotInto(OpenGLMesh &destination) const;

		bool Empty() const
		{
			return !HasGpuBuffers() || indexCount_ == 0;
		}
		unsigned int IndexCount() const { return indexCount_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

		GLuint VertexBuffer() const;
		GLuint IndexBuffer() const;
		GLuint VertexArray() const;
		bool HasGpuBuffers() const;

	private:
		struct GpuBuffers
		{
			GpuBuffers();
			~GpuBuffers();

			GLuint vertexArray;
			GLuint vertexBuffer;
			GLuint indexBuffer;
		};

		static std::shared_ptr<GpuBuffers> CreateGpuBuffers();
		bool UploadDynamicBuffers(const std::shared_ptr<GpuBuffers> &buffers,
			unsigned int vertexCapacity, unsigned int indexCapacity,
			const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
			bool reallocate);

		std::vector<MeshBatch> batches_;
		std::shared_ptr<GpuBuffers> gpuBuffers_;
		unsigned int vertexCount_;
		unsigned int indexCount_;
		unsigned int vertexCapacity_;
		unsigned int indexCapacity_;
	};
}
}
