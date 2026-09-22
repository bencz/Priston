#include "render/backends/opengl/OpenGLActorResources.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"

#include <cstdio>
#include <algorithm>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	bool IsBuffer(GLuint buffer)
	{
		using IsBufferFunction = GLboolean(APIENTRYP)(GLuint);
		const auto isBuffer = reinterpret_cast<IsBufferFunction>(SDL_GL_GetProcAddress("glIsBuffer"));
		Require(isBuffer != nullptr, "glIsBuffer unavailable");
		return isBuffer(buffer) == GL_TRUE;
	}

	bool IsVertexArray(GLuint vertexArray)
	{
		using IsVertexArrayFunction = GLboolean(APIENTRYP)(GLuint);
		const auto isVertexArray = reinterpret_cast<IsVertexArrayFunction>(
			SDL_GL_GetProcAddress("glIsVertexArray"));
		Require(isVertexArray != nullptr, "glIsVertexArray unavailable");
		return isVertexArray(vertexArray) == GL_TRUE;
	}

	void PopulateSkinnedPattern(smPAT3D *pattern)
	{
		Require(pattern != nullptr, "fixture pattern missing");
		auto *object = new smOBJ3D(3, 1);
		Require(object->AddVertex(0, 0, 0) == 0, "first fixture vertex failed");
		Require(object->AddVertex(fONE, 0, 0) == 1, "second fixture vertex failed");
		Require(object->AddVertex(0, fONE, 0) == 2, "third fixture vertex failed");
		Require(object->AddFace(0, 1, 2) == 0, "fixture face failed");
		object->Face[0].v[3] = static_cast<WORD>(-1);
		Require(pattern->AddObject(object) == TRUE, "fixture pattern object failed");
	}

	void TestSkinnedGeometryOutlivesActorResource(Priston::Render::OpenGLRenderBackend &backend)
	{
		using namespace Priston::Render;
		smPAT3D pattern;
		PopulateSkinnedPattern(&pattern);
		PatternObjectSelection selection;
		selection.Add(0);
		POINT3D position = {};
		POINT3D angle = {};
		POINT3D lightDirection = { 0, fONE, 0 };
		OpenGLActorResources resource;
		Require(resource.Update(&backend, &backend, pattern, selection, position, angle,
			lightDirection, nullptr, nullptr, 0, nullptr),
			"actual actor resource did not build skinned geometry");
		Require(resource.IsSkinned(), "fixture took the CPU-deformed actor path");
		auto poseRevision = resource.PoseRevision();
		Require(poseRevision != 0, "initial skinned pose has no shadow generation");
		auto snapshot = resource.CaptureSkinnedGeometry();
		Require(snapshot != nullptr && snapshot->vertexArray != 0 &&
			snapshot->vertexBuffer != 0 && snapshot->indexBuffer != 0,
			"actor resource did not initialize a skinned geometry lease");
		const GLuint vertexArray = snapshot->vertexArray;
		const GLuint vertexBuffer = snapshot->vertexBuffer;
		const GLuint indexBuffer = snapshot->indexBuffer;
		Require(IsVertexArray(vertexArray) && IsBuffer(vertexBuffer) && IsBuffer(indexBuffer),
			"skinned geometry was not uploaded");
		const MeshBatch capturedBounds = resource.SkinnedBatches().front();
		Require(capturedBounds.hasBounds, "real actor resource did not calculate pose bounds");
		for(int pose = 0; pose < 4; ++pose)
		{
			position = { (10 + pose) * fONE, -pose * fONE, 2 * pose * fONE };
			angle.y = pose * 256;
			resource.SetRenderScale(pose + 1.0f);
			Require(resource.Update(&backend, &backend, pattern, selection, position, angle,
				lightDirection, nullptr, nullptr, 0, nullptr), "actor pose update failed");
			Require(resource.PoseRevision() != poseRevision, "changed palette retained its shadow generation");
			poseRevision = resource.PoseRevision();
			Require(resource.CaptureSkinnedGeometry() == snapshot, "pose update rebuilt static geometry");
			const auto& batch = resource.SkinnedBatches().front();
			Require(batch.hasBounds, "changed pose lost its bounds");
			const float* matrix = resource.PaletteData();
			for(int vertex = 0; vertex < 3; ++vertex)
				for(int axis = 0; axis < 3; ++axis)
				{
					float value = matrix[12 + axis];
					if(vertex == 1) value += matrix[axis];
					if(vertex == 2) value += matrix[4 + axis];
					Require(value >= batch.boundsMin[axis] && value <= batch.boundsMax[axis],
						"resource pose bounds did not follow translation/rotation/scale");
				}
		}
		Require(!std::equal(capturedBounds.boundsMin, capturedBounds.boundsMin + 3,
			resource.SkinnedBatches().front().boundsMin), "pose cache retained the original bounds");

		resource.Shutdown();
		Require(IsVertexArray(vertexArray) && IsBuffer(vertexBuffer) && IsBuffer(indexBuffer),
			"actor shutdown destroyed captured skinned geometry");
		snapshot.reset();
		Require(!IsVertexArray(vertexArray) && !IsBuffer(vertexBuffer) && !IsBuffer(indexBuffer),
			"releasing the final skinned snapshot lease did not delete GPU objects");
	}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0)
		return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Skinned snapshot", 0, 0, 32, 32,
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
		TestSkinnedGeometryOutlivesActorResource(backend);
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
