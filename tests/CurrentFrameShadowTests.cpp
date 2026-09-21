#include "render/scene/RenderSystem.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;
	void Require(bool condition, const char *message)
	{
		if(!condition) throw std::runtime_error(message);
	}

	StageMesh MakeScene()
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		const auto quad = [&](float extent, float height)
		{
			const unsigned int first = static_cast<unsigned int>(vertices.size());
			for(const auto &position : std::array<std::array<float, 2>, 4>{{
				{{-extent, -extent}}, {{extent, -extent}}, {{-extent, extent}}, {{extent, extent}}}})
			{
				WorldVertex vertex{};
				vertex.x = position[0]; vertex.y = height; vertex.z = position[1];
				vertex.ny = 1.0f;
				for(auto &channel : vertex.light) channel = 255;
				vertices.push_back(vertex);
			}
			for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(first + offset);
		};
		quad(150, 0); // Receiver floor.
		quad(25, 65); // Opaque elevated caster.
		StageMesh mesh;
		std::vector<MeshBatch> batches;
		Require(mesh.SetData(vertices, indices, batches), "receiver scene creation failed");
		return mesh;
	}

	void Run(SDL_Window *window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, 64, 64, false), "renderer initialization failed");
		const auto mesh = MakeScene();
		ModernStageResources resource;
		Require(renderer.UploadStageResources(resource, mesh), "receiver scene upload failed");
		StageShaderConstants constants{};
		constants.worldViewProjection[0] = 1.0f / 180.0f; // x -> screen x
		constants.worldViewProjection[9] = 1.0f / 180.0f; // z -> screen y
		constants.worldViewProjection[6] = -1.0f / 200.0f; // raised surface is nearer
		constants.worldViewProjection[14] = 0.7f;
		constants.worldViewProjection[15] = 1.0f;
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};
		using Pixels = std::array<unsigned char, 64 * 64 * 4>;
		const auto frame = [&](float sunX, bool earlyFlush, bool enabled, bool lateDraw)
		{
			Require(renderer.BeginFrame(64, 64, black), "receiver frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = enabled;
			sun.strength = 0.7f;
			sun.lightDirection[0] = sunX;
			sun.lightDirection[1] = 0.7f;
			sun.lightDirection[2] = 0.2f;
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, constants, lights, 0, true);
			if(earlyFlush) renderer.FlushWorld();
			renderer.CompleteWorld();
			if(lateDraw)
			{
				// Model the UI/portrait scope after world completion. It must not
				// inherit shadow receiving just because current-frame maps exist.
				renderer.DrawMesh(resource, constants, lights, 0, true);
				renderer.FlushWorld();
			}
			Pixels pixels{};
			glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
			Require(glGetError() == GL_NO_ERROR, "receiver frame emitted OpenGL error");
			renderer.EndFrame(64, 64);
			return pixels;
		};

		const auto morning = frame(0.8f, false, true, false);
		Require(morning == frame(0.8f, false, true, false),
			"first world frame did not receive its own shadow maps/constants");
		const auto smallSunStep = frame(0.79f, false, true, false);
		Require(smallSunStep != morning, "small solar motion did not reach receiver pixels");
		Require(smallSunStep == frame(0.79f, false, true, false), "small solar motion lagged a frame");
		Require(morning == frame(0.8f, false, true, false), "returning sun did not restore receiver pixels");
		const auto fallback = frame(-0.8f, true, true, false);
		Require(fallback == morning, "early replay mixed current/previous shadow data");
		const auto afternoon = frame(-0.8f, false, true, false);
		Require(afternoon != morning, "receiver pixels did not respond to changed sun direction");
		Require(afternoon == frame(-0.8f, false, true, false), "shadow color lagged a world frame");
		const auto unshadowed = frame(-0.8f, false, false, false);
		Require(morning != unshadowed && afternoon != unshadowed, "receiver fixture did not render shadows");
		Require(unshadowed == frame(-0.8f, false, true, true), "post-world draw inherited world shadows");
		// Actor anchors need not lie inside their geometry (large attachments,
		// deformed meshes, translated pivots). Missing bounds must fail open.
		auto actorVertices = mesh.Vertices();
		auto actorIndices = mesh.Indices();
		std::vector<MeshBatch> actorBatches;
		ActorFrameMesh actorMesh;
		Require(actorMesh.SetData(actorVertices, actorIndices, actorBatches), "actor caster fixture failed");
		ModernActorResources actor;
		Require(renderer.UpdateDeformedResources(actor, actorMesh, 0), "actor caster upload failed");
		const auto actorFrame = [&](float anchorX, bool casts) {
			Require(renderer.BeginFrame(64, 64, black), "actor shadow frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true; sun.strength = 0.7f;
			sun.lightDirection[0] = 0.8f; sun.lightDirection[1] = 0.7f; sun.lightDirection[2] = 0.2f;
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, constants, lights, 0, false);
			const float anchor[3] = {anchorX, 0, 0};
			if(casts) renderer.CaptureActorShadow(actor, anchor, 0, 0);
			renderer.CompleteWorld();
			Pixels pixels{};
			glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
			renderer.EndFrame(64, 64);
			return pixels;
		};
		const auto actorShadow = actorFrame(0, true);
		Require(actorShadow != actorFrame(0, false), "actor fixture did not cast a shadow");
		Require(actorShadow == actorFrame(10000, true),
			"off-center actor anchor discarded geometry inside the light volume");
		actor.Shutdown();
		resource.Shutdown();
		renderer.Shutdown();
	}
}

int main(int argc, char **argv)
{
	// Set after process-global compatibility objects have been constructed so
	// this fixture's renderer, rather than an unused global one, owns the trace.
	if(argc == 2) SDL_setenv("PRISTON_FRAME_METRICS", argv[1], 1);
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Current frame shadows", 0, 0, 64, 64,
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
