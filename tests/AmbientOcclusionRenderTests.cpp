#include "render/scene/RenderSystem.h"
#include "render/shared/AmbientOcclusion.h"
#include "NativeTestWindow.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <tuple>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;
	constexpr int kSize = 256;

	void Require(bool condition, const char *message)
	{
		if(!condition) throw std::runtime_error(message);
	}

	// A floor and a wall standing on it, both double-sided and white.
	StageMesh MakeCorner()
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		const auto quad = [&](std::array<std::array<float, 3>, 4> corners, std::array<float, 3> normal)
		{
			const auto first = static_cast<unsigned int>(vertices.size());
			for(const auto &corner : corners)
			{
				WorldVertex vertex{};
				vertex.x = corner[0]; vertex.y = corner[1]; vertex.z = corner[2];
				vertex.nx = normal[0]; vertex.ny = normal[1]; vertex.nz = normal[2];
				for(auto &channel : vertex.light) channel = 255;
				vertices.push_back(vertex);
			}
			for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
				indices.push_back(first + offset);
		};
		quad({{{-100, 0, 0}, {100, 0, 0}, {-100, 0, 200}, {100, 0, 200}}}, {0, 1, 0});
		quad({{{-100, 0, 100}, {100, 0, 100}, {-100, 100, 100}, {100, 100, 100}}}, {0, 0, -1});
		StageMesh mesh;
		std::vector<MeshBatch> batches;
		Require(mesh.SetData(vertices, indices, batches), "corner scene creation failed");
		return mesh;
	}

	// Pixel of a world point in the bottom-up rows ReadSceneColor returns.
	std::array<int, 2> Pixel(const float matrix[16], float x, float y, float z)
	{
		const float clipX = matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12];
		const float clipY = matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13];
		const float clipW = matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15];
		return {static_cast<int>((clipX / clipW * 0.5f + 0.5f) * kSize),
			static_cast<int>((clipY / clipW * 0.5f + 0.5f) * kSize)};
	}

	void Run(SDL_Window *window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(NativeTestWindow(window), kSize, kSize, false, 1), "renderer initialization failed");
		const auto mesh = MakeCorner();
		ModernStageResources resource;
		Require(renderer.UploadStageResources(resource, mesh), "corner scene upload failed");
		StageShaderConstants constants{};
		const POINT3D camera{0, 90 * fONE, -10 * fONE};
		const POINT3D target{0, 0, 100 * fONE};
		BuildWorldViewProjection(constants.worldViewProjection, camera, target, kSize, kSize, 0.9f, 20.0f, kSceneFarPlane);
		constants.cameraPosition[0] = 0.0f;
		constants.cameraPosition[1] = 90.0f;
		constants.cameraPosition[2] = -10.0f;
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};
		const auto frame = [&](bool earlyFlush, bool lateDraw)
		{
			Require(renderer.BeginFrame(kSize, kSize, black), "corner frame failed");
			renderer.DrawMesh(resource, constants, lights, 0, true);
			if(earlyFlush) renderer.FlushWorld();
			renderer.CompleteWorld();
			if(lateDraw)
			{
				// Drawn after the world over the same depth: never occluded.
				renderer.DrawMesh(resource, constants, lights, 0, true);
				renderer.FlushWorld();
			}
			std::vector<unsigned char> rgba;
			int width = 0, height = 0;
			Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize,
				"corner scene readback failed");
			const auto depthDraws = renderer.Statistics().depthPrepassDraws;
			const auto shadowDraws = renderer.Statistics().shadowDraws;
			renderer.EndFrame(kSize, kSize);
			return std::make_tuple(rgba, depthDraws, shadowDraws);
		};
		const auto [world, depthDraws, shadowDraws] = frame(false, false);
		const auto [late, lateDepthDraws, lateShadowDraws] = frame(false, true);
		Require(depthDraws > 0 && shadowDraws == 0, "the camera depth pass was not counted on its own");
		const auto red = [](const std::vector<unsigned char> &pixels, std::array<int, 2> pixel)
		{
			Require(pixel[0] >= 0 && pixel[0] < kSize && pixel[1] >= 0 && pixel[1] < kSize, "probe outside the view");
			return static_cast<int>(pixels[(static_cast<std::size_t>(pixel[1]) * kSize + pixel[0]) * 4]);
		};
		const auto open = Pixel(constants.worldViewProjection, 0, 0, 50);
		const auto crease = Pixel(constants.worldViewProjection, 0, 0, 97);
		const auto wallBase = Pixel(constants.worldViewProjection, 0, 3, 100);
		std::printf("open %d/%d crease %d/%d wall base %d/%d (world/late)\n", red(world, open), red(late, open),
			red(world, crease), red(late, crease), red(world, wallBase), red(late, wallBase));
		Require(red(late, open) > 200, "the corner fixture is not lit");
		Require(std::abs(red(world, open) - red(late, open)) <= 2, "open floor was occluded");
		// A right-angle crease halves the cosine-weighted sky: about 190 of 241.
		Require(red(world, crease) + 30 < red(late, crease), "the floor at the wall was not occluded");
		Require(red(world, wallBase) + 30 < red(late, wallBase), "the wall at the floor was not occluded");
		// An early replay serves the previous result for an unchanged camera.
		const auto [early, earlyDepthDraws, earlyShadowDraws] = frame(true, false);
		Require(early == world && earlyDepthDraws == 0, "early replay did not reuse the unchanged camera's occlusion");
		resource.Shutdown();
		renderer.Shutdown();
	}
}

int main(int, char **)
{
	if(const char *setting = std::getenv("PRISTON_AMBIENT_OCCLUSION"); setting && !ParseScreenSpaceSetting(setting))
		return 77;
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Ambient occlusion", 0, 0, kSize, kSize,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		SDL_DestroyWindow(window); SDL_Quit(); return 77;
	}
	int result = 0;
	try { Run(window); }
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what()); result = 1;
	}
	SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
	return result;
}
