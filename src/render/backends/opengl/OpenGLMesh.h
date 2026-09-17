#pragma once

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

		bool Empty() const
		{
			return !HasGpuBuffers() || indexCount_ == 0;
		}
		unsigned int IndexCount() const { return indexCount_; }
		const std::vector<MeshBatch> &Batches() const { return batches_; }

		GLuint VertexBuffer() const { return vertexBuffer_; }
		GLuint IndexBuffer() const { return indexBuffer_; }
		GLuint VertexArray() const { return vertexArray_; }
		bool HasGpuBuffers() const { return vertexArray_ != 0 && vertexBuffer_ != 0 && indexBuffer_ != 0; }

	private:
		std::vector<MeshBatch> batches_;
		GLuint vertexArray_;
		GLuint vertexBuffer_;
		GLuint indexBuffer_;
		unsigned int vertexCount_;
		unsigned int indexCount_;
		unsigned int vertexCapacity_;
		unsigned int indexCapacity_;
	};
}
}
