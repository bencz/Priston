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
			glEnableVertexAttribArray(OpenGLVertexAttribute::WorldTangent);
			glVertexAttribPointer(OpenGLVertexAttribute::WorldTangent, 4, GL_FLOAT, GL_FALSE,
				sizeof(WorldVertex), reinterpret_cast<const void *>(offsetof(WorldVertex, tangent)));
			// Signed 16-bit vertex light reaches the shader as integers (ivec4), as
			// the Direct3D R16G16B16A16_SINT layout requires.
			glVertexAttribIPointer(OpenGLVertexAttribute::WorldLight, 4, GL_SHORT,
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
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedNormal, 3, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, normal)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedLight);
			glVertexAttribIPointer(OpenGLVertexAttribute::SkinnedLight, 4, GL_SHORT,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, light)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedTangent);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedTangent, 4, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, tangent)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedJoints);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedJoints, 4, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, joints)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedWeights);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedWeights, 4, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, weights)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedLightingVector);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedLightingVector, 3, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, lightingVector)));
			glEnableVertexAttribArray(OpenGLVertexAttribute::SkinnedLightingMode);
			glVertexAttribPointer(OpenGLVertexAttribute::SkinnedLightingMode, 1, GL_FLOAT, GL_FALSE,
				sizeof(SkinnedVertex), reinterpret_cast<const void *>(offsetof(SkinnedVertex, lightingMode)));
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
