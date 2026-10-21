#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/scene/RenderMesh.h"

#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	Priston::Render::ActorFrameMesh MakeFrame(unsigned int vertexCount, float marker)
	{
		using namespace Priston::Render;
		std::vector<WorldVertex> vertices(vertexCount);
		for(unsigned int index = 0; index < vertexCount; ++index)
		{
			vertices[index].x = marker + static_cast<float>(index);
			vertices[index].y = marker * 2.0f;
			vertices[index].z = -marker;
			vertices[index].nx = 0.0f;
			vertices[index].ny = 1.0f;
			vertices[index].nz = 0.0f;
		}
		std::vector<unsigned int> indices;
		for(unsigned int index = 0; index + 2 < vertexCount; index += 3)
		{
			indices.push_back(index);
			indices.push_back(index + 1);
			indices.push_back(index + 2);
		}
		std::vector<MeshBatch> batches(1);
		batches[0].firstIndex = 0;
		batches[0].indexCount = static_cast<unsigned int>(indices.size());
		ActorFrameMesh frame;
		Require(frame.SetData(vertices, indices, batches), "frame fixture creation failed");
		return frame;
	}

	std::vector<unsigned char> ReadBuffer(GLuint buffer, size_t bytes)
	{
		using GetBufferSubData = void (APIENTRYP)(GLenum, GLintptr, GLsizeiptr, void *);
		const GetBufferSubData getBufferSubData =
			reinterpret_cast<GetBufferSubData>(SDL_GL_GetProcAddress("glGetBufferSubData"));
		Require(getBufferSubData != nullptr, "glGetBufferSubData unavailable");
		std::vector<unsigned char> result(bytes);
		glBindBuffer(GL_ARRAY_BUFFER, buffer);
		getBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), result.data());
		Require(glGetError() == GL_NO_ERROR, "GPU buffer readback failed");
		return result;
	}

	void TestSnapshotMutation(Priston::Render::OpenGLRenderBackend &backend)
	{
		using namespace Priston::Render;
		OpenGLMesh mesh;
		ActorFrameMesh large = MakeFrame(12, 10.0f);
		ActorFrameMesh small = MakeFrame(6, 20.0f);
		ActorFrameMesh deformed = MakeFrame(6, 30.0f);
		ActorFrameMesh dynamicUpdate = MakeFrame(6, 40.0f);
		Require(mesh.UpdateDynamic(&backend, &backend, large), "initial dynamic upload failed");
		const GLuint grownVertex = mesh.VertexBuffer();
		const GLuint grownIndex = mesh.IndexBuffer();
		Require(mesh.UpdateDynamic(&backend, &backend, small), "smaller dynamic upload failed");
		Require(mesh.VertexBuffer() == grownVertex && mesh.IndexBuffer() == grownIndex,
			"unpinned smaller dynamic upload reallocated buffers");

		auto snapshot = mesh.CaptureSnapshot();
		Require(snapshot && snapshot->IndexCount() == small.Indices().size(), "snapshot did not capture small frame");
		const GLuint pinnedVertex = snapshot->VertexBuffer();
		const GLuint pinnedIndex = snapshot->IndexBuffer();
		const std::vector<unsigned char> pinnedBytes = ReadBuffer(pinnedVertex,
			small.Vertices().size() * sizeof(WorldVertex));
		Require(mesh.UpdateDeformed(&backend, &backend, deformed), "pinned deformation failed");
		Require(mesh.VertexBuffer() != pinnedVertex && mesh.IndexBuffer() != pinnedIndex,
			"pinned deformation mutated its snapshot generation");
		Require(ReadBuffer(pinnedVertex, pinnedBytes.size()) == pinnedBytes,
			"pinned vertex bytes changed after deformation");

		auto dynamicSnapshot = mesh.CaptureSnapshot();
		const GLuint dynamicPinnedVertex = dynamicSnapshot->VertexBuffer();
		const std::vector<unsigned char> dynamicPinnedBytes = ReadBuffer(dynamicPinnedVertex,
			deformed.Vertices().size() * sizeof(WorldVertex));
		Require(mesh.UpdateDynamic(&backend, &backend, dynamicUpdate), "pinned dynamic update failed");
		Require(mesh.VertexBuffer() != dynamicPinnedVertex,
			"pinned dynamic update mutated its snapshot generation");
		Require(ReadBuffer(dynamicPinnedVertex, dynamicPinnedBytes.size()) == dynamicPinnedBytes,
			"pinned vertex bytes changed after dynamic update");

		snapshot.reset();
		dynamicSnapshot.reset();
		const GLuint reusableVertex = mesh.VertexBuffer();
		const GLuint reusableIndex = mesh.IndexBuffer();
		Require(mesh.UpdateDynamic(&backend, &backend, small), "final unpinned dynamic update failed");
		Require(mesh.VertexBuffer() == reusableVertex && mesh.IndexBuffer() == reusableIndex,
			"unpinned dynamic update did not reuse capacity");
	}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0)
		return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Mesh snapshot mutation", 0, 0, 32, 32,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 77;
	}
	int result = 0;
	try
	{
		Priston::Render::OpenGLRenderBackend backend;
		Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
		TestSnapshotMutation(backend);
		backend.Shutdown();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		result = 1;
	}
	SDL_GL_DeleteContext(context);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return result;
}
