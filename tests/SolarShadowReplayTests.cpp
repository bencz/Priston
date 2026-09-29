#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLTextureCache.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"
#include "NativeTestWindow.h"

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
		// Keep the relative fixture name inside the frozen 64-byte asset field.
		const std::filesystem::path path = "pt-solar-" + std::to_string(SDL_GetPerformanceCounter()) + ".bmp";
		const std::array<unsigned char, 70> bmp = {
			'B','M',70,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,0,0,0,2,0,0,0,
			1,0,32,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
			0,0,255,255,0,255,0,255,255,255,255,0,0,255,255,255};
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char *>(bmp.data()), bmp.size());
		Require(static_cast<bool>(file), "fixture bitmap write failed");
		return path;
	}

	void TestSolarReplay(SDL_Window* window, bool skinned)
	{
		using namespace Priston::Render;
		ModernRenderSystem renderer;
		Require(renderer.Initialize(NativeTestWindow(window), 32, 32, false), "render system initialization failed");
		const auto path = WriteFixtureBitmap();
		Priston::Render::TextureReference texture{};
		std::strncpy(texture.Name, path.string().c_str(), sizeof(texture.Name) - 1);
		Priston::Render::EffectMaterial material{};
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
		smLib3d::Asset asset;
		asset.textures.resize(1);
		asset.textures[0].path = path.u8string();
		asset.materials.resize(1);
		asset.materials[0].textures.push_back({});
		asset.materials[0].textures[0].texture = 0;
		asset.meshes.resize(1);
		asset.meshes[0].primitives = {{0, 3, 0}};
		asset.meshes[0].positions = {{35, 20, 0}, {160, 20, 0}, {35, 150, 0}};
		asset.meshes[0].indices = {0, 1, 2};
		asset.meshes[0].uvSets.resize(1, std::vector<smLib3d::Vec2f>(3));
		auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
		ActorFrameMesh actorMesh;
		actorMesh.InitializeAsset(model, {});
		smLib3d::Pose pose(model);
		OpenGLActorResources actor;
		const POINT3D lightDirection{0, fONE, 0};
		const float anchor[3]{};
		StageShaderConstants constants{};
		for(int axis = 0; axis < 4; ++axis) constants.worldViewProjection[axis * 5] = 1.0f;
		constants.worldViewProjection[0] = constants.worldViewProjection[5] = 1.0f / 200.0f;
		FramePointLights lights{};
		const float clear[4] = {0, 0, 0, 1};
		const auto boundShadowTexture = [&]()
		{
			glActiveTexture(GL_TEXTURE0 + 8);
			GLint shadowTexture = 0;
			glGetIntegerv(GL_TEXTURE_BINDING_2D, &shadowTexture);
			glActiveTexture(GL_TEXTURE0);
			Require(shadowTexture != 0, "world did not bind shadow map");
			return static_cast<GLuint>(shadowTexture);
		};
		const auto readShadowDepth = [&](GLuint shadowTexture)
		{
			glBindTexture(GL_TEXTURE_2D, shadowTexture);
			GLint width = 0;
			glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
			std::vector<float> depth(static_cast<std::size_t>(width) * width);
			glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
			Require(glGetError() == GL_NO_ERROR, "solar readback emitted GL error");
			Require(*std::min_element(depth.begin(), depth.end()) < 0.99f,
				"solar map is empty");
			return depth;
		};
		const auto frame = [&](float sunX, bool completeEarly)
		{
			Require(renderer.BeginFrame(32, 32, clear), "solar frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true; sun.strength = 0.58f;
			sun.lightDirection[0] = sunX;
			sun.lightDirection[1] = 0.7f;
			sun.lightDirection[2] = 0.35f;
			renderer.SetDirectionalShadowFrame(&sun);
			if(skinned)
			{
				Require(renderer.UpdateActorResources(actor, actorMesh, pose,
					lightDirection, 1.0, 0), "actor solar update failed");
				Require(actor.IsSkinned(), "actor solar fixture is not skinned");
				renderer.DrawMesh(actor, constants, lights, anchor, 0, true);
			}
			else
				renderer.DrawMesh(resource, constants, lights, 0, true);
			if(completeEarly)
			{
				renderer.CompleteWorld();
				Require(renderer.Statistics().shadowCascadesUpdated == 3 &&
					renderer.Statistics().shadowDraws > 0,
					"CompleteWorld did not redraw all solar cascades");
				Require(!renderer.DirectionalShadowsActive(),
					"CompleteWorld did not end the active directional-shadow frame");
				const auto shadowTexture = boundShadowTexture();
				const auto beforeEnd = readShadowDepth(shadowTexture);
				renderer.CompleteWorld();
				Require(renderer.Statistics().shadowCascadesUpdated == 3,
					"second CompleteWorld redrew solar cascades");
				renderer.EndFrame(32, 32);
				Require(renderer.Statistics().shadowCascadesUpdated == 3,
					"EndFrame redrew cascades already completed by CompleteWorld");
				const auto afterEnd = readShadowDepth(shadowTexture);
				Require(beforeEnd == afterEnd,
					"EndFrame changed solar depth already completed by CompleteWorld");
				return beforeEnd;
			}

			// A prior scene replay retains the C5 path: CompleteWorld cannot move the
			// shadow update ahead of it, so EndFrame remains responsible for the update.
			renderer.FlushWorld();
			const auto shadowTexture = boundShadowTexture();
			renderer.CompleteWorld();
			Require(renderer.Statistics().shadowCascadesUpdated == 0,
				"CompleteWorld updated shadows after a prior scene replay");
			renderer.EndFrame(32, 32);
			Require(renderer.Statistics().shadowCascadesUpdated == 3 &&
				renderer.Statistics().shadowDraws > 0,
				"EndFrame did not preserve fallback solar cascade update");
			Require(!renderer.DirectionalShadowsActive(),
				"EndFrame did not end the fallback directional-shadow frame");
			return readShadowDepth(shadowTexture);
		};
		const auto morning = frame(0.7f, true);
		const auto repeat = frame(0.7f, true);
		const auto afternoon = frame(-0.7f, true);
		Require(morning == repeat, "unchanged sun changed shadow depth");
		Require(morning != afternoon, "moving sun did not update shadow depth");
		Require(morning == frame(0.7f, false),
			"fallback EndFrame shadow update differs from CompleteWorld output");
		actor.Shutdown();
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
		TestSolarReplay(window, false);
		TestSolarReplay(window, true);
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
