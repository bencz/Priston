#pragma once

#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	// Attribute locations of stage.vert and stage_skinned.vert (and their shadow
	// casters), declared in the shader sources. Keeping the two vertex contracts
	// here lets resources capture their immutable input layout in a VAO once,
	// instead of rebuilding attributes for every actor submission.
	namespace OpenGLVertexAttribute
	{
		constexpr GLuint WorldPosition = 0;
		constexpr GLuint WorldLight = 1;
		constexpr GLuint WorldTexCoord = 2;
		constexpr GLuint WorldNormal = 10;
		constexpr GLuint WorldTangent = 11;

		constexpr GLuint SkinnedPosition = 0;
		constexpr GLuint SkinnedNormal = 1;
		constexpr GLuint SkinnedLight = 2;
		constexpr GLuint SkinnedTexCoord = 3;
		constexpr GLuint SkinnedTangent = 11;
		constexpr GLuint SkinnedJoints = 12;
		constexpr GLuint SkinnedWeights = 13;
		constexpr GLuint SkinnedLightingVector = 14;
		constexpr GLuint SkinnedLightingMode = 15;
	}

	bool CreateWorldVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray);
	bool CreateSkinnedVertexArray(GLuint vertexBuffer, GLuint indexBuffer, GLuint *vertexArray);
}
}
