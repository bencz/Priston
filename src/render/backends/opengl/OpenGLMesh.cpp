#include "render/backends/opengl/OpenGLMesh.h"

#include <assert.h>

#include "core/diagnostics/Log.h"
#include "render/backends/opengl/OpenGLVertexArray.h"

namespace Priston
{
namespace Render
{
	OpenGLMesh::GpuBuffers::GpuBuffers() :
		vertexArray(0), vertexBuffer(0), indexBuffer(0)
	{
	}

	OpenGLMesh::GpuBuffers::~GpuBuffers()
	{
		if(vertexArray)
			glDeleteVertexArrays(1, &vertexArray);
		if(indexBuffer)
			glDeleteBuffers(1, &indexBuffer);
		if(vertexBuffer)
			glDeleteBuffers(1, &vertexBuffer);
	}

	OpenGLMesh::OpenGLMesh() :
		vertexCount_(0), indexCount_(0), vertexCapacity_(0), indexCapacity_(0)
	{
	}

	OpenGLMesh::~OpenGLMesh()
	{
		Shutdown();
	}

	std::shared_ptr<OpenGLMesh::GpuBuffers> OpenGLMesh::CreateGpuBuffers()
	{
		std::shared_ptr<GpuBuffers> buffers(new GpuBuffers());
		glGenBuffers(1, &buffers->vertexBuffer);
		glGenBuffers(1, &buffers->indexBuffer);
		if(!buffers->vertexBuffer || !buffers->indexBuffer ||
			!CreateWorldVertexArray(buffers->vertexBuffer, buffers->indexBuffer, &buffers->vertexArray))
			return std::shared_ptr<GpuBuffers>();
		return buffers;
	}

	GLuint OpenGLMesh::VertexBuffer() const
	{
		return gpuBuffers_ ? gpuBuffers_->vertexBuffer : 0;
	}

	GLuint OpenGLMesh::IndexBuffer() const
	{
		return gpuBuffers_ ? gpuBuffers_->indexBuffer : 0;
	}

	GLuint OpenGLMesh::VertexArray() const
	{
		return gpuBuffers_ ? gpuBuffers_->vertexArray : 0;
	}

	bool OpenGLMesh::HasGpuBuffers() const
	{
		return gpuBuffers_ && gpuBuffers_->vertexArray && gpuBuffers_->vertexBuffer && gpuBuffers_->indexBuffer;
	}

	std::shared_ptr<const OpenGLMesh> OpenGLMesh::CaptureSnapshot() const
	{
		std::shared_ptr<OpenGLMesh> snapshot(new OpenGLMesh());
		CaptureSnapshotInto(*snapshot);
		return snapshot;
	}

	void OpenGLMesh::CaptureSnapshotInto(OpenGLMesh &destination) const
	{
		assert(this != &destination);
		if(this == &destination)
			return;
		destination.gpuBuffers_ = gpuBuffers_;
		destination.vertexCount_ = vertexCount_;
		destination.indexCount_ = indexCount_;
		destination.vertexCapacity_ = vertexCapacity_;
		destination.indexCapacity_ = indexCapacity_;
		destination.batches_ = batches_;
		// Shadow replay owns material state separately; snapshots must not keep a
		// pointer into mutable legacy material storage.
		for(std::vector<MeshBatch>::iterator it = destination.batches_.begin(); it != destination.batches_.end(); ++it)
			it->legacyMaterial = 0;
	}

	void OpenGLMesh::Shutdown()
	{
		gpuBuffers_.reset();
		vertexCount_ = 0;
		indexCount_ = 0;
		vertexCapacity_ = 0;
		indexCapacity_ = 0;
		batches_.clear();
	}

	bool OpenGLMesh::UploadDynamicBuffers(const std::shared_ptr<GpuBuffers> &buffers,
		unsigned int vertexCapacity, unsigned int indexCapacity,
		const std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
		bool reallocate)
	{
		GLint previousVertexArray = 0;
		GLint previousVertexBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousVertexBuffer);
		glBindVertexArray(buffers->vertexArray);
		glBindBuffer(GL_ARRAY_BUFFER, buffers->vertexBuffer);
		if(reallocate && vertexCapacity == vertices.size())
			glBufferData(GL_ARRAY_BUFFER, vertexCapacity * sizeof(WorldVertex), vertices.data(), GL_DYNAMIC_DRAW);
		else
		{
			glBufferData(GL_ARRAY_BUFFER, vertexCapacity * sizeof(WorldVertex), 0, GL_DYNAMIC_DRAW);
			glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(WorldVertex), vertices.data());
		}
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers->indexBuffer);
		if(reallocate && indexCapacity == indices.size())
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCapacity * sizeof(unsigned int), indices.data(), GL_DYNAMIC_DRAW);
		else
		{
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCapacity * sizeof(unsigned int), 0, GL_DYNAMIC_DRAW);
			glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, indices.size() * sizeof(unsigned int), indices.data());
		}
		glBindVertexArray(static_cast<GLuint>(previousVertexArray));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousVertexBuffer));
		return glGetError() == GL_NO_ERROR;
	}

	bool OpenGLMesh::Upload(OpenGLRenderBackend *, const StageMesh &mesh)
	{
		if(mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		std::shared_ptr<GpuBuffers> newBuffers = CreateGpuBuffers();
		if(!newBuffers)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL world geometry allocation failed");
			return false;
		}

		GLint previousVertexArray = 0;
		GLint previousVertexBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousVertexBuffer);
		glBindVertexArray(newBuffers->vertexArray);
		glBindBuffer(GL_ARRAY_BUFFER, newBuffers->vertexBuffer);
		glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(WorldVertex), vertices.data(), GL_STATIC_DRAW);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, newBuffers->indexBuffer);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
		glBindVertexArray(static_cast<GLuint>(previousVertexArray));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousVertexBuffer));
		if(glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL static mesh upload failed");
			return false;
		}

		gpuBuffers_ = newBuffers;
		vertexCount_ = static_cast<unsigned int>(vertices.size());
		indexCount_ = static_cast<unsigned int>(indices.size());
		vertexCapacity_ = vertexCount_;
		indexCapacity_ = indexCount_;
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, vertices, indices);
		return true;
	}

	bool OpenGLMesh::UpdateDeformed(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh)
	{
		if(Empty())
			return UpdateDynamic(device, context, mesh);
		if(mesh.Vertices().size() != vertexCount_ || mesh.Indices().size() != indexCount_)
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		const bool shared = gpuBuffers_.use_count() > 1;
		std::shared_ptr<GpuBuffers> target = gpuBuffers_;
		if(shared)
		{
			target = CreateGpuBuffers();
			if(!target || !UploadDynamicBuffers(target, vertexCapacity_, indexCapacity_, vertices, indices, true))
				return false;
		}
		else
		{
			GLint previousVertexBuffer = 0;
			glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousVertexBuffer);
			glBindBuffer(GL_ARRAY_BUFFER, target->vertexBuffer);
			glBufferData(GL_ARRAY_BUFFER, vertexCapacity_ * sizeof(WorldVertex), 0, GL_DYNAMIC_DRAW);
			glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(WorldVertex), vertices.data());
			glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousVertexBuffer));
			if(glGetError() != GL_NO_ERROR)
				return false;
		}

		if(shared)
			gpuBuffers_ = target;
		UpdateBatchBounds(batches_, vertices, indices);
		return true;
	}

	bool OpenGLMesh::UpdateDynamic(OpenGLRenderBackend *, OpenGLRenderBackend *, const ActorFrameMesh &mesh)
	{
		if(mesh.Empty())
			return false;

		const std::vector<WorldVertex> &vertices = mesh.Vertices();
		const std::vector<unsigned int> &indices = mesh.Indices();
		const unsigned int requiredVertices = static_cast<unsigned int>(vertices.size());
		const unsigned int requiredIndices = static_cast<unsigned int>(indices.size());
		const bool shared = gpuBuffers_ && gpuBuffers_.use_count() > 1;
		const bool needsAllocation = !gpuBuffers_ || shared ||
			vertexCapacity_ < requiredVertices || indexCapacity_ < requiredIndices;

		std::shared_ptr<GpuBuffers> target = needsAllocation ? CreateGpuBuffers() : gpuBuffers_;
		if(!target)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL dynamic buffer allocation failed");
			return false;
		}
		const unsigned int targetVertexCapacity = needsAllocation ? requiredVertices : vertexCapacity_;
		const unsigned int targetIndexCapacity = needsAllocation ? requiredIndices : indexCapacity_;
		if(!UploadDynamicBuffers(target, targetVertexCapacity, targetIndexCapacity, vertices, indices, needsAllocation))
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL dynamic mesh upload failed");
			return false;
		}

		if(needsAllocation)
			gpuBuffers_ = target;
		vertexCount_ = requiredVertices;
		indexCount_ = requiredIndices;
		vertexCapacity_ = targetVertexCapacity;
		indexCapacity_ = targetIndexCapacity;
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, vertices, indices);
		return true;
	}
} // namespace Render
} // namespace Priston
