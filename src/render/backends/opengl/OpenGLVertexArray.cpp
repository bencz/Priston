#include "render/backends/opengl/OpenGLVertexArray.h"

#include <cstddef>

#include "render/scene/RenderMesh.h"

namespace
{
	template<typename Configure>
	bool CreateVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray,
		Configure configure)
	{
		if(!vertexArray || !vertexBuffer || !indexBuffer)
			return false;

		GLint previousVertexArray = 0;
		GLint previousVertexBuffer = 0;
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousVertexBuffer);

		GLuint created = 0;
		glGenVertexArrays(1, &created);
		if(created)
		{
			glBindVertexArray(created);
			glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
			configure();
		}

		glBindVertexArray(static_cast<GLuint>(previousVertexArray));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousVertexBuffer));
		if(!created)
			return false;
		*vertexArray = created;
		return true;
	}
}

namespace Priston
{
namespace Render
{
	bool CreateWorldVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray)
	{
		return CreateVertexArray(vertexBuffer, indexBuffer, vertexArray, [] {
			glEnableVertexAttribArray(OpenGLVertexAttribute::WorldPosition);
			glVertexAttribPointer(OpenGLVertexAttribute::WorldPosition, 3, GL_FLOAT, GL_FALSE,
				sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, x)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::WorldLight);
			glEnableVertexAttribArray(OpenGLVertexAttribute::WorldNormal);
			glVertexAttribPointer(OpenGLVertexAttribute::WorldNormal, 3, GL_FLOAT, GL_FALSE,
				sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, nx)));
			glVertexAttribPointer(OpenGLVertexAttribute::WorldLight, 4, GL_SHORT, GL_FALSE,
				sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, light)));
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			{
				const GLuint attribute = OpenGLVertexAttribute::WorldTexCoord + stage;
				glEnableVertexAttribArray(attribute);
				glVertexAttribPointer(attribute, 2, GL_FLOAT, GL_FALSE, sizeof(WorldVertex),
					reinterpret_cast<const void *>(offsetof(WorldVertex, uv) + stage * sizeof(float) * 2));
			}
		});
	}

	bool CreateSkinnedVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray)
	{
		return CreateVertexArray(vertexBuffer, indexBuffer, vertexArray, [] {
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedPosition);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedPosition, 3, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, position)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedNormal);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedNormal, 4, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, normal)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedBoneIndex);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedBoneIndex, 1, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, boneIndex)));
			for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
			{
				const GLuint attribute = OpenGLVertexAttribute::SkinnedTexCoord + stage;
				glEnableVertexAttribArray(attribute);
				glVertexAttribPointer(attribute, 2, GL_FLOAT, GL_FALSE, sizeof(SkinnedVertex),
					reinterpret_cast<const void *>(offsetof(SkinnedVertex, uv) + stage * sizeof(float) * 2));
			}
		});
	}
}
}
