#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLTextureCache.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/ShadowFrameResources.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <algorithm>
#include "render/backends/opengl/OpenGLShadowMap.h"
#include <stdexcept>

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

	bool IsBuffer(GLuint buffer)
	{
		using IsBufferFunction = GLboolean(APIENTRYP)(GLuint);
		const IsBufferFunction isBuffer = reinterpret_cast<IsBufferFunction>(SDL_GL_GetProcAddress("glIsBuffer"));
		Require(isBuffer != nullptr, "glIsBuffer unavailable");
		return isBuffer(buffer) == GL_TRUE;
	}

	std::filesystem::path WriteFixtureBitmap()
	{
		// Keep the relative fixture name inside the frozen 64-byte asset field.
		const std::filesystem::path path = "pt-snapshot-" + std::to_string(SDL_GetPerformanceCounter()) + ".bmp";
		const std::array<unsigned char, 70> bmp = {
			'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
			1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
			0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char *>(bmp.data()), bmp.size());
		Require(static_cast<bool>(file), "fixture bitmap write failed");
		return path;
	}

	Priston::Render::StageMesh MakeStageMesh()
	{
		using namespace Priston::Render;
		std::vector<WorldVertex> vertices(3);
		vertices[1].x = 1.0f;
		vertices[2].y = 1.0f;
		std::vector<unsigned int> indices{0, 1, 2};
		std::vector<MeshBatch> batches;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "stage mesh fixture failed");
		return mesh;
	}

	void TestTexturePins(Priston::Render::OpenGLRenderBackend &backend)
	{
		using namespace Priston::Render;
		const auto path = WriteFixtureBitmap();
		Priston::Render::TextureReference legacy = {};
		std::strncpy(legacy.Name, path.string().c_str(), sizeof(legacy.Name) - 1);
		OpenGLTextureCache cache;
		Require(cache.ResidentBytes() == 0, "empty cache size incorrect");
		const int owner = 1;
		const GLuint first = cache.Load(&backend, &backend, &legacy, false, &owner);
		Require(first != 0, "texture cache load failed");
		for(int i = 0; i < 1000; ++i)
			Require(cache.ResidentBytes() == 20, "resident mip total incorrect");
		const int sharedOwner = 3;
		Require(cache.Load(&backend, &backend, &legacy, false, &sharedOwner) == first, "cache hit failed");
		cache.ReleaseOwner(&sharedOwner);
		Require(cache.ResidentBytes() == 20, "shared lease changed resident bytes");
		auto firstPin = cache.Pin(first);
		Require(firstPin && firstPin->texture == first, "texture pin failed");
		cache.ReleaseOwner(&owner);
		Require(cache.ResidentBytes() == 0, "eviction did not update resident bytes");
		Require(glIsTexture(first) == GL_TRUE, "owner eviction destroyed pinned texture");
		const int secondOwner = 2;
		const GLuint second = cache.Load(&backend, &backend, &legacy, false, &secondOwner);
		Require(second != 0 && second != first, "pinned texture handle was reused");
		Require(cache.ResidentBytes() == 20, "reload did not update resident bytes");
		cache.Clear();
		Require(glIsTexture(first) == GL_TRUE, "clear destroyed pinned texture");
		Require(cache.ResidentBytes() == 0, "clear did not reset resident bytes");
		firstPin.reset();
		Require(glIsTexture(first) == GL_FALSE, "last pin did not destroy old texture");
		Require(glIsTexture(second) == GL_FALSE, "clear did not destroy unpinned texture");
		std::error_code ignored;
		std::filesystem::remove(path, ignored);
	}

	void TestMeshSnapshot(Priston::Render::OpenGLRenderBackend &backend)
	{
		using namespace Priston::Render;
		StageMesh stageMesh = MakeStageMesh();
		OpenGLMesh source;
		Require(source.Upload(&backend, stageMesh), "source mesh upload failed");
		auto snapshot = source.CaptureSnapshot();
		Require(snapshot && snapshot->HasGpuBuffers(), "mesh snapshot failed");
		const GLuint vertexBuffer = snapshot->VertexBuffer();
		const GLuint indexBuffer = snapshot->IndexBuffer();
		source.Shutdown();
		Require(IsBuffer(vertexBuffer) && IsBuffer(indexBuffer),
			"source shutdown destroyed snapshot buffers");
		snapshot.reset();
		Require(!IsBuffer(vertexBuffer) && !IsBuffer(indexBuffer),
			"snapshot release did not destroy buffers");
	}

	void TestShadowFrameResourceLifetime(Priston::Render::OpenGLRenderBackend &backend)
	{
		using namespace Priston::Render;
		const auto path = WriteFixtureBitmap();
		auto legacyTexture = std::make_unique<Priston::Render::TextureReference>();
		std::strncpy(legacyTexture->Name, path.string().c_str(), sizeof(legacyTexture->Name) - 1);
		auto material = std::make_unique<Priston::Render::EffectMaterial>();
		material->TextureCounter = 1;
		material->smTexture[0] = legacyTexture.get();
		std::vector<WorldVertex> vertices(3);
		vertices[1].x = 0.8f;
		vertices[2].y = 0.8f;
		for(auto& vertex : vertices) vertex.z = 0.5f;
		std::vector<unsigned int> indices{0, 1, 2};
		std::vector<MeshBatch> batches(1);
		batches[0].indexCount = 3;
		batches[0].legacyMaterial = material.get();
		batches[0].descriptor.textureCount = 1;
		batches[0].descriptor.writesDepth = true;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "shadow stage fixture failed");

		OpenGLTextureCache cache;
		OpenGLStageResources resource;
		Require(resource.Upload(&backend, &backend, mesh, &cache), "shadow resource upload failed");
		Require(resource.UpdateTextures(&backend, &backend, &cache, 0, true), "shadow texture upload failed");
		ShadowFrameResources pool;
		const std::size_t slot = pool.Capture(resource, cache, 0);
		const ShadowFrameResources::Snapshot &snapshot = pool.Get(slot);
		Require(snapshot.mesh.HasGpuBuffers() && !snapshot.batches.empty(), "shadow snapshot mesh missing");
		Require(!snapshot.texturePins.empty() && snapshot.textures[0].stages[0] != 0,
			"shadow snapshot did not pin base texture");
		const GLuint texture = snapshot.textures[0].stages[0];
		const GLuint vertexBuffer = snapshot.mesh.VertexBuffer();
		resource.Shutdown();
		cache.Clear();
		material.reset();
		legacyTexture.reset();
		mesh.Clear();
		Require(snapshot.batches[0].geometry.legacyMaterial == nullptr &&
			snapshot.mesh.Batches()[0].legacyMaterial == nullptr,
			"shadow snapshot kept a legacy material pointer");
		Require(glIsTexture(texture) == GL_TRUE && IsBuffer(vertexBuffer),
			"shadow snapshot retained game/cache-owned resources instead of pins");
		OpenGLStageRenderer renderer;
		OpenGLShadowMap shadow;
		Require(renderer.Initialize(&backend) && shadow.Initialize(32), "shadow fixture initialization failed");
		StageShaderConstants constants{};
		for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1.0f;
		shadow.BeginCascade(0);
		renderer.DrawShadow(snapshot.mesh, constants, snapshot.batches, &snapshot.textures);
		std::vector<float> depth(shadow.Resolution() * shadow.Resolution());
		glReadPixels(0, 0, shadow.Resolution(), shadow.Resolution(), GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
		Require(*std::min_element(depth.begin(), depth.end()) < 0.99f,
			"snapshot did not render after source destruction");
		Require(glGetError() == GL_NO_ERROR, "shadow replay emitted GL error");
		shadow.EndCascades();
		shadow.Shutdown();
		renderer.Shutdown();
		pool.Clear();
		Require(glIsTexture(texture) == GL_FALSE && !IsBuffer(vertexBuffer),
			"shadow pool clear did not release captured GPU resources");
		mesh = MakeStageMesh();
		Require(resource.Upload(&backend, &backend, mesh, &cache), "shadow resource reupload failed");
		Require(pool.Capture(resource, cache, 0) == 0, "shadow pool did not reuse cleared slot");
		pool.Clear();
		resource.Shutdown();
		std::error_code ignored;
		std::filesystem::remove(path, ignored);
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
	SDL_Window *window = SDL_CreateWindow("Frame resource snapshots", 0, 0, 32, 32,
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
		TestTexturePins(backend);
		TestMeshSnapshot(backend);
		TestShadowFrameResourceLifetime(backend);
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
