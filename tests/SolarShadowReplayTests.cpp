#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLTextureCache.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"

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


	std::filesystem::path WriteFixtureBitmap()
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() /
			("priston-frame-resource-" + std::to_string(SDL_GetTicks()) + ".bmp");
		const std::array<unsigned char, 70> bmp = {
			'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
			1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
			0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char *>(bmp.data()), bmp.size());
		Require(static_cast<bool>(file), "fixture bitmap write failed");
		return path;
	}

	void TestSolarReplay(SDL_Window* window)
	{
		using namespace Priston::Render;
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, 32, 32, false), "render system initialization failed");
		const auto path = WriteFixtureBitmap();
		smTEXTUREHANDLE texture{};
		std::strncpy(texture.Name, path.string().c_str(), sizeof(texture.Name) - 1);
		smMATERIAL material{};
		material.TextureCounter = 1;
		material.smTexture[0] = &texture;
		std::vector<WorldVertex> vertices(3);
		vertices[0].x = 35; vertices[0].y = 20;
		vertices[1].x = 160; vertices[1].y = 20;
		vertices[2].x = 35; vertices[2].y = 150;
		std::vector<unsigned int> indices{0, 1, 2};
		std::vector<MeshBatch> batches(1);
		batches[0].indexCount = 3;
		batches[0].legacyMaterial = &material;
		batches[0].descriptor.textureCount = 1;
		batches[0].descriptor.writesDepth = true;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "solar caster fixture failed");
		OpenGLStageResources resource;
		Require(renderer.UploadStageResources(resource, mesh), "solar caster upload failed");
		StageShaderConstants constants{};
		for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1.0f;
		constants.worldViewProjection[0] = constants.worldViewProjection[5] = 1.0f / 200.0f;
		FramePointLights lights{};
		const float clear[4] = {0, 0, 0, 1};
		const auto frame = [&](float sunX)
		{
			Require(renderer.BeginFrame(32, 32, clear), "solar frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true; sun.strength = 0.58f;
			sun.lightDirection[0] = sunX;
			sun.lightDirection[1] = 0.7f;
			sun.lightDirection[2] = 0.35f;
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, constants, lights, 0, true);
			glActiveTexture(GL_TEXTURE0 + 8);
			GLint shadowTexture = 0;
			glGetIntegerv(GL_TEXTURE_BINDING_2D, &shadowTexture);
			glActiveTexture(GL_TEXTURE0);
			Require(shadowTexture != 0, "world did not bind shadow map");
			// Match the game's EndScene boundary: stop capture before Flip replay.
			renderer.SetDirectionalShadowFrame(nullptr);
			renderer.EndFrame(32, 32);
			Require(renderer.Statistics().shadowCascadesUpdated == 3 &&
				renderer.Statistics().shadowDraws > 0, "solar frame did not redraw cascades");
			glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(shadowTexture));
			GLint width = 0;
			glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
			std::vector<float> depth(static_cast<std::size_t>(width) * width);
			glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
			Require(glGetError() == GL_NO_ERROR, "solar readback emitted GL error");
			Require(*std::min_element(depth.begin(), depth.end()) < 0.99f, "solar map is empty");
			return depth;
		};
		const auto morning = frame(0.7f);
		const auto repeat = frame(0.7f);
		const auto afternoon = frame(-0.7f);
		Require(morning == repeat, "unchanged sun changed shadow depth");
		Require(morning != afternoon, "moving sun did not update shadow depth");
		resource.Shutdown();
		renderer.Shutdown();
		std::filesystem::remove(path);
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
	SDL_Window *window = SDL_CreateWindow("Solar shadow replay", 0, 0, 32, 32,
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
		TestSolarReplay(window);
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
