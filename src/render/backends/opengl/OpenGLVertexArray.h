#pragma once

#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	// Attribute locations are fixed before shader linking. Keeping the two vertex
	// contracts here lets resources capture their immutable input layout in a VAO
	// once, instead of rebuilding 10-11 attributes for every actor submission.
	namespace OpenGLVertexAttribute
	{
		constexpr GLuint WorldPosition = 0;
		constexpr GLuint WorldLight = 1;
		constexpr GLuint WorldTexCoord = 2;
		constexpr GLuint WorldNormal = 10;

		constexpr GLuint SkinnedPosition = 0;
		constexpr GLuint SkinnedNormal = 1;
		constexpr GLuint SkinnedBoneIndex = 2;
		constexpr GLuint SkinnedTexCoord = 3;
	}

	bool CreateWorldVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray);
	bool CreateSkinnedVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray);
}
}
