#include "Render/opengl/OpenGLMesh.h"

#include "Log/Log.h"

namespace Priston
{
namespace Render
{
	OpenGLMesh::OpenGLMesh() :
		vertexBuffer_(0),
		indexBuffer_(0),
		vertexCount_(0),
		indexCount_(0),
		vertexCapacity_(0),
		indexCapacity_(0)
	{
	}

	OpenGLMesh::~OpenGLMesh()
	{
		Shutdown();
	}

	void OpenGLMesh::Shutdown()
	{
		if(indexBuffer_)
			glDeleteBuffers(1, &indexBuffer_);
		if(vertexBuffer_)
			glDeleteBuffers(1, &vertexBuffer_);
		vertexBuffer_ = 0;
		indexBuffer_ = 0;
		vertexCount_ = 0;
		indexCount_ = 0;
		vertexCapacity_ = 0;
		indexCapacity_ = 0;
		batches_.clear();
	}

	bool OpenGLMesh::Upload(OpenGLRenderBackend *, const StageMesh &mesh)
	{
		if (mesh.Empty())
		{
			return false;
		}

		Shutdown();
		const auto &vertices = mesh.Vertices();
		const auto &indices = mesh.Indices();
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());

		glGenBuffers(1, &vertexBuffer_);
		glGenBuffers(1, &indexBuffer_);
		if (!vertexBuffer_ || !indexBuffer_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL buffer allocation failed");
			Shutdown();
			return false;
		}

		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(WorldVertex), &vertices[0], GL_STATIC_DRAW);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

		if (glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL static mesh upload failed");
			Shutdown();
			return false;
		}

		vertexCount_ = (unsigned int)vertices.size();
		indexCount_ = (unsigned int)indices.size();
		vertexCapacity_ = vertexCount_;
		indexCapacity_ = indexCount_;
		return true;
	}

	bool OpenGLMesh::UpdateDeformed(OpenGLRenderBackend *device, OpenGLRenderBackend *context, const ActorFrameMesh &mesh)
	{
		if (Empty())
		{
			return UpdateDynamic(device, context, mesh);
		}
		if (mesh.Vertices().size() != vertexCount_ || mesh.Indices().size() != indexCount_)
		{
			return false;
		}
		const auto &vertices = mesh.Vertices();
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		glBufferData(GL_ARRAY_BUFFER, vertexCapacity_ * sizeof(WorldVertex), nullptr, GL_DYNAMIC_DRAW);
		glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(WorldVertex), vertices.data());
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());
		return glGetError() == GL_NO_ERROR;
	}

	bool OpenGLMesh::UpdateDynamic(OpenGLRenderBackend *, OpenGLRenderBackend *, const ActorFrameMesh &mesh)
	{
		if (mesh.Empty())
		{
			return false;
		}
		const auto &vertices = mesh.Vertices();
		const auto &indices = mesh.Indices();
		batches_ = mesh.Batches();
		UpdateBatchBounds(batches_, mesh.Vertices(), mesh.Indices());

		unsigned int requiredVertices = (unsigned int)vertices.size();
		unsigned int requiredIndices = (unsigned int)indices.size();
		if (!vertexBuffer_)
		{
			glGenBuffers(1, &vertexBuffer_);
		}
		if (!indexBuffer_)
		{
			glGenBuffers(1, &indexBuffer_);
		}
		if (!vertexBuffer_ || !indexBuffer_)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL dynamic buffer allocation failed");
			Shutdown();
			return false;
		}

		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
		if (vertexCapacity_ < requiredVertices)
		{
			glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(WorldVertex), &vertices[0], GL_DYNAMIC_DRAW);
			vertexCapacity_ = requiredVertices;
		}
		else
		{
			glBufferData(GL_ARRAY_BUFFER, vertexCapacity_ * sizeof(WorldVertex), 0, GL_DYNAMIC_DRAW);
			glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(WorldVertex), &vertices[0]);
		}

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
		if (indexCapacity_ < requiredIndices)
		{
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_DYNAMIC_DRAW);
			indexCapacity_ = requiredIndices;
		}
		else
		{
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCapacity_ * sizeof(unsigned int), 0, GL_DYNAMIC_DRAW);
			glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, indices.size() * sizeof(unsigned int), &indices[0]);
		}
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

		if (glGetError() != GL_NO_ERROR)
		{
			Log::getInstance()->output(LOG_ERROR, "OpenGL dynamic mesh upload failed");
			Shutdown();
			return false;
		}

		vertexCount_ = requiredVertices;
		indexCount_ = requiredIndices;
		return true;
	}
} // namespace Render
} // namespace Priston
