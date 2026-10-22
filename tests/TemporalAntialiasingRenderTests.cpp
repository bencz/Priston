#include "render/scene/RenderSystem.h"
#include "RenderTestWindow.h"
#include "render/shared/AmbientOcclusion.h"
#include "RenderEvidence.h"
#include "presentation/PresentationSettings.h"
#ifdef PRISTON_RENDER_OPENGL
#include <SDL.h>
#include "NativeTestWindow.h"
#endif

#include <array>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("unexpected message pump call"); }
#endif

namespace
{
	using namespace Priston::Render;
	constexpr int kSize = 192;

	void Require(bool condition, const char *message)
	{
		if(!condition) throw std::runtime_error(message);
	}

	// A light floor crossed by dark stripes: every pan moves sharp edges.
	StageMesh MakeStripes()
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		const auto quad = [&](float x0, float x1, float z0, float z1, float y, short light)
		{
			const auto first = static_cast<unsigned int>(vertices.size());
			for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{x0, z0}}, {{x1, z0}}, {{x0, z1}}, {{x1, z1}}}})
			{
				WorldVertex vertex{};
				vertex.x = corner[0]; vertex.y = y; vertex.z = corner[1];
				vertex.ny = 1.0f;
				vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
				vertex.light[3] = 255;
				vertices.push_back(vertex);
			}
			for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
				indices.push_back(first + offset);
		};
		quad(-400, 400, -100, 600, 0, 230);
		for(int stripe = -12; stripe <= 12; ++stripe)
			quad(stripe * 30.0f, stripe * 30.0f + 9.0f, -100, 600, 0.5f, 30);
		StageMesh mesh;
		std::vector<MeshBatch> batches;
		Require(mesh.SetData(vertices, indices, batches), "stripe scene creation failed");
		return mesh;
	}

	// A wall facing the portrait camera, filling its view, with grey stripes
	// whose tones never equal the floor's.
	StageMesh MakePanel()
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		const auto quad = [&](float x0, float x1, float z, short light)
		{
			const auto first = static_cast<unsigned int>(vertices.size());
			for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{x0, -4000}}, {{x1, -4000}},
				{{x0, 4000}}, {{x1, 4000}}}})
			{
				WorldVertex vertex{};
				vertex.x = corner[0]; vertex.y = corner[1]; vertex.z = z;
				vertex.nz = -1.0f;
				vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
				vertex.light[3] = 255;
				vertices.push_back(vertex);
			}
			for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u, 0u, 2u, 1u, 1u, 2u, 3u})
				indices.push_back(first + offset);
		};
		quad(-4000, 4000, 400.0f, 150);
		for(int stripe = -40; stripe <= 40; ++stripe)
			quad(stripe * 24.0f, stripe * 24.0f + 10.0f, 399.0f, 80);
		StageMesh mesh;
		std::vector<MeshBatch> batches;
		Require(mesh.SetData(vertices, indices, batches), "portrait panel creation failed");
		return mesh;
	}

	// Captured rows run bottom-up on OpenGL and top-down on Direct3D 11; rows
	// are named here as displayed, from the top.
	int CapturedRow(int displayRow)
	{
#ifndef PRISTON_RENDER_OPENGL
		return displayRow;
#else
		return kSize - 1 - displayRow;
#endif
	}

	void Run(Priston::Platform::NativeWindowHandle window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
		const auto mesh = MakeStripes();
		ModernStageResources resource;
		Require(renderer.UploadStageResources(resource, mesh), "stripe scene upload failed");
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};
		const auto frame = [&](float cameraX, bool temporal, int *sceneWidth = nullptr, int *sceneHeight = nullptr)
		{
			StageShaderConstants constants{};
			const POINT3D camera{static_cast<int>(cameraX * fONE), 120 * fONE, -60 * fONE};
			const POINT3D target{static_cast<int>(cameraX * fONE), 0, 200 * fONE};
			BuildWorldViewProjection(constants.worldViewProjection, camera, target, kSize, kSize, 0.9f, 20.0f,
				kSceneFarPlane);
			constants.cameraPosition[0] = static_cast<float>(camera.x) / fONE;
			constants.cameraPosition[1] = 120.0f;
			constants.cameraPosition[2] = -60.0f;
			Require(renderer.BeginFrame(kSize, kSize, black), "stripe frame failed");
			renderer.DrawMesh(resource, constants, lights, 0, true);
			if(temporal) renderer.RequestWorldViewEffects();
			renderer.CompleteWorld();
			if(sceneWidth && sceneHeight)
			{
				std::vector<unsigned char> scene;
				Require(renderer.ReadSceneColor(scene, *sceneWidth, *sceneHeight), "scene readback failed");
			}
			renderer.CaptureNextComposition();
			Require(renderer.EndFrame(kSize, kSize), "stripe frame end failed");
			std::vector<unsigned char> rgba;
			int width = 0, height = 0;
			Require(renderer.CapturedComposition(rgba, width, height) && width == kSize && height == kSize,
				"composition capture failed");
			return rgba;
		};
		// A steady pan of a quarter stripe period per frame, then a still frame:
		// no motion blur, while the history built during the pan still dominates.
		std::vector<unsigned char> resolved;
		for(int step = 0; step < 24; ++step)
			frame(step * 7.5f, true);
		resolved = frame(23 * 7.5f, true);
		const auto reference = frame(23 * 7.5f, false);
		// Pixels that differ beyond antialiasing of an edge: ghosts of earlier
		// stripe positions would cover whole stripe widths.
		int ghosts = 0, edges = 0;
		// The resolve and its sharpening spread an edge over two pixels each side.
		for(int y = 2; y < kSize - 2; ++y)
			for(int x = 2; x < kSize - 2; ++x)
			{
				const auto at = [&](const std::vector<unsigned char> &pixels, int px, int py)
				{
					return static_cast<int>(pixels[(static_cast<std::size_t>(py) * kSize + px) * 4]);
				};
				const int value = at(reference, x, y);
				bool edge = false;
				for(int dy = -2; dy <= 2; ++dy)
					for(int dx = -2; dx <= 2; ++dx)
						edge = edge || std::abs(at(reference, x + dx, y + dy) - value) > 40;
				if(edge) { ++edges; continue; }
				if(std::abs(at(resolved, x, y) - value) > 24) ++ghosts;
			}
		std::printf("temporal pan: %d edge pixels, %d differing interior pixels\n", edges, ghosts);
		if(!RenderEvidenceDirectory().empty())
		{
			SaveRenderEvidence(resolved, kSize, kSize, "temporal-pan-resolved");
			SaveRenderEvidence(reference, kSize, kSize, "temporal-pan-reference");
		}
		Require(edges > 1000, "the stripe fixture has no edges");
		Require(ghosts * 200 < kSize * kSize, "reprojection left ghosts of earlier frames");
		// Motion blur: a fast pan widens every stripe edge along the motion; the
		// same view at rest keeps antialiased edges only.
		const auto transitions = [&](const std::vector<unsigned char> &pixels)
		{
			int count = 0;
			for(int row = kSize - kSize / 4; row < kSize - kSize / 8; ++row)
				for(int x = 0; x < kSize; ++x)
				{
					const int value = pixels[(static_cast<std::size_t>(CapturedRow(row)) * kSize + x) * 4];
					count += value > 70 && value < 180 ? 1 : 0;
				}
			return count;
		};
		std::vector<unsigned char> moving;
		for(int step = 0; step < 8; ++step)
			moving = frame(-84.0f + step * 24.0f, true);
		const auto still = frame(-84.0f + 7 * 24.0f, true);
		std::printf("motion blur: %d transition pixels moving, %d at rest\n", transitions(moving), transitions(still));
		if(!RenderEvidenceDirectory().empty())
		{
			SaveRenderEvidence(moving, kSize, kSize, "motion-blur-moving");
			SaveRenderEvidence(still, kSize, kSize, "motion-blur-still");
		}
		Require(transitions(moving) > 2 * transitions(still), "a fast pan was not blurred along its motion");

		// RenderScale: the world renders at half the output's size and the
		// temporal resolve reconstructs the output from its jittered frames.
		std::vector<unsigned char> full, upscaled;
		auto graphics = Priston::Presentation::CurrentGraphicsSettings();
		graphics.renderScale = 100;
		Priston::Presentation::SetGraphicsSettings(graphics);
		for(int step = 0; step < 24; ++step)
			full = frame(0.0f, true);
		graphics.renderScale = 50;
		Priston::Presentation::SetGraphicsSettings(graphics);
		int sceneWidth = 0, sceneHeight = 0;
		for(int step = 0; step < 24; ++step)
			upscaled = frame(0.0f, true, &sceneWidth, &sceneHeight);
		graphics.renderScale = 100;
		Priston::Presentation::SetGraphicsSettings(graphics);
		double difference = 0.0;
		int misplaced = 0;
		for(std::size_t texel = 0; texel < static_cast<std::size_t>(kSize) * kSize; ++texel)
		{
			const int delta = std::abs(int(upscaled[texel * 4]) - int(full[texel * 4]));
			difference += delta;
			misplaced += delta > 80 ? 1 : 0;
		}
		difference /= static_cast<double>(kSize) * kSize;
		std::printf("render scale 50%%: scene %dx%d, mean difference %.2f, %d misplaced pixels\n", sceneWidth,
			sceneHeight, difference, misplaced);
		if(!RenderEvidenceDirectory().empty())
		{
			SaveRenderEvidence(full, kSize, kSize, "render-scale-100");
			SaveRenderEvidence(upscaled, kSize, kSize, "render-scale-50");
		}
		Require(sceneWidth == kSize / 2 && sceneHeight == kSize / 2, "the scene did not render at half size");
		Require(difference < 8.0 && misplaced * 100 < kSize * kSize,
			"the reconstructed output does not match the full-size view");

		// A portrait drawn after the world through its own camera (depth cleared,
		// scissored to a corner, as the target portrait is) is an overlay: while
		// the world pans fast it stays as it is drawn at rest, without temporal
		// resolve or motion blur. Its uniform grey never equals the stripes.
		const auto panelMesh = MakePanel();
		ModernStageResources panel;
		Require(renderer.UploadStageResources(panel, panelMesh), "portrait panel upload failed");
		const auto portraitFrame = [&](float cameraX, bool portrait)
		{
			StageShaderConstants constants{};
			const POINT3D camera{static_cast<int>(cameraX * fONE), 120 * fONE, -60 * fONE};
			const POINT3D target{static_cast<int>(cameraX * fONE), 0, 200 * fONE};
			BuildWorldViewProjection(constants.worldViewProjection, camera, target, kSize, kSize, 0.9f, 20.0f,
				kSceneFarPlane);
			constants.cameraPosition[0] = static_cast<float>(camera.x) / fONE;
			constants.cameraPosition[1] = 120.0f;
			constants.cameraPosition[2] = -60.0f;
			Require(renderer.BeginFrame(kSize, kSize, black), "portrait frame failed");
			// The composition brightens the world; overlays must not take it.
			HdrCompositionSettings hdr;
			hdr.exposure = 1.6f;
			renderer.SetHdrComposition(hdr);
			renderer.DrawMesh(resource, constants, lights, 0, true);
			renderer.RequestWorldViewEffects();
			renderer.CompleteWorld();
			if(portrait)
			{
				StageShaderConstants view{};
				BuildWorldViewProjection(view.worldViewProjection, POINT3D{40 * fONE, 60 * fONE, -20 * fONE},
					POINT3D{0, 0, 150 * fONE}, kSize, kSize, 0.9f, 20.0f, kSceneFarPlane);
				view.cameraPosition[0] = 40.0f;
				view.cameraPosition[1] = 60.0f;
				view.cameraPosition[2] = -20.0f;
				// The HUD drawn so far (here an opaque minimap box) is flushed into
				// the scene before the portrait, as the game does.
				static const int checker = [&]
				{
					std::vector<unsigned char> rgba(8 * 8 * 4);
					for(int texel = 0; texel < 64; ++texel)
					{
						const bool dark = ((texel % 8) + (texel / 8)) % 2 != 0;
						const unsigned char color[4] = {32, static_cast<unsigned char>(dark ? 60 : 200), 160, 255};
						std::copy_n(color, 4, &rgba[static_cast<std::size_t>(texel) * 4]);
					}
					return renderer.CreateUiTexture("temporal-test-checker", rgba.data(), 8, 8);
				}();
				UiDrawList hud;
				hud.AddRect(checker, UiRect{kSize * 0.6f, kSize * 0.6f, kSize * 0.3f, kSize * 0.3f}, 0xFFFFFFFFu);
				renderer.SubmitUi(&hud);
				renderer.FlushUi(kSize, kSize);
				renderer.ClearDepth();
				renderer.SetScissorRect(true, 0, 0, kSize / 2, kSize / 2);
				renderer.DrawMesh(panel, view, lights, 0, true);
				renderer.SetScissorRect(false, 0, 0, 0, 0);
			}
			renderer.CaptureNextComposition();
			Require(renderer.EndFrame(kSize, kSize), "portrait frame end failed");
			std::vector<unsigned char> rgba;
			int width = 0, height = 0;
			Require(renderer.CapturedComposition(rgba, width, height) && width == kSize && height == kSize,
				"composition capture failed");
			return rgba;
		};
		// At a render scale the overlays still take the output's pixels, in the
		// places the game draws them.
		const auto measureOverlays = [&](unsigned int renderScale)
		{
			graphics.renderScale = renderScale;
			Priston::Presentation::SetGraphicsSettings(graphics);
			for(int step = 0; step < 8; ++step)
				portraitFrame(step * 2.0f, true);
			const auto atRest = portraitFrame(14.0f, true);
			const auto worldOnly = portraitFrame(14.0f, false);
			for(int step = 0; step < 8; ++step)
				portraitFrame(-84.0f + step * 24.0f, true);
			const auto panning = portraitFrame(-84.0f + 8 * 24.0f, true);
			const auto portraitAt = [&](int x, int y)
			{
				if(x < 0 || y < 0 || x >= kSize || y >= kSize) return false;
				const auto offset = (static_cast<std::size_t>(y) * kSize + x) * 4;
				for(int channel = 0; channel < 3; ++channel)
					if(std::abs(int(atRest[offset + channel]) - int(worldOnly[offset + channel])) > 40) return true;
				return false;
			};
			// The composition's sharpening reads neighbours across an overlay's edge,
			// so only the interiors must be untouched. The HUD box lies right of the
			// portrait's scissor.
			int portraitPixels = 0, hudPixels = 0, changed = 0, composedHud = 0;
			for(int y = 0; y < kSize; ++y)
				for(int x = 0; x < kSize; ++x)
				{
					bool interior = true;
					for(int dy = -2; dy <= 2 && interior; ++dy)
						for(int dx = -2; dx <= 2 && interior; ++dx)
							interior = portraitAt(x + dx, y + dy);
					if(!interior) continue;
					++(x > kSize / 2 ? hudPixels : portraitPixels);
					const auto offset = (static_cast<std::size_t>(y) * kSize + x) * 4;
					// The checker's red and blue are constant: the box shows them as
					// the HUD drawn after the composition does.
					if(x > kSize / 2 &&
						(std::abs(int(atRest[offset]) - 32) > 2 || std::abs(int(atRest[offset + 2]) - 160) > 2))
						++composedHud;
					for(int channel = 0; channel < 3; ++channel)
						if(std::abs(int(panning[offset + channel]) - int(atRest[offset + channel])) > 3)
						{
							++changed;
							break;
						}
				}
			std::printf("overlays: portrait %d pixels, HUD %d pixels, %d changed while the world pans, %d HUD pixels "
				"composed\n", portraitPixels, hudPixels, changed, composedHud);
			if(!RenderEvidenceDirectory().empty())
			{
				SaveRenderEvidence(atRest, kSize, kSize, "portrait-at-rest");
				SaveRenderEvidence(panning, kSize, kSize, "portrait-panning");
			}
			Require(portraitPixels > kSize * kSize / 16 && hudPixels > kSize * kSize / 32,
				"the overlays cover too little to measure");
			Require(changed == 0, "an overlay drawn after the world took the world's temporal effects");
			Require(composedHud == 0, "the HUD flushed for a portrait took the composition's exposure or scatter");
			return std::make_pair(atRest, worldOnly);
		};
		const auto [fullRest, fullWorld] = measureOverlays(100);
		const auto scaledRest = measureOverlays(50).first;
		graphics.renderScale = 100;
		Priston::Presentation::SetGraphicsSettings(graphics);
		int overlayPixels = 0, moved = 0;
		for(std::size_t texel = 0; texel < static_cast<std::size_t>(kSize) * kSize; ++texel)
		{
			bool overlay = false;
			for(int channel = 0; channel < 3; ++channel)
				overlay = overlay || std::abs(int(fullRest[texel * 4 + channel]) - int(fullWorld[texel * 4 + channel])) > 40;
			if(!overlay) continue;
			++overlayPixels;
			for(int channel = 0; channel < 3; ++channel)
				if(std::abs(int(scaledRest[texel * 4 + channel]) - int(fullRest[texel * 4 + channel])) > 8)
				{
					++moved;
					break;
				}
		}
		std::printf("overlays at render scale 50%%: %d of %d overlay pixels differ\n", moved, overlayPixels);
		if(!RenderEvidenceDirectory().empty())
			SaveRenderEvidence(scaledRest, kSize, kSize, "portrait-render-scale-50");
		Require(moved * 50 < overlayPixels, "overlays at a render scale left their places or resolution");
		panel.Shutdown();
		resource.Shutdown();
		renderer.Shutdown();
	}
}

int main(int argc, char **argv)
{
	TakeRenderEvidenceArgument(argc, argv);
	int result = 0;
#ifndef PRISTON_RENDER_OPENGL
	const auto window = CreateRenderTestWindow(L"Temporal antialiasing", kSize, kSize);
	if(!window) return 77;
	try { Run(window); }
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what()); result = 1;
	}
	DestroyWindow(window);
#else
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Temporal antialiasing", 0, 0, kSize, kSize,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		SDL_DestroyWindow(window); SDL_Quit(); return 77;
	}
	try { Run(NativeTestWindow(window)); }
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what()); result = 1;
	}
	SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit();
#endif
	return result;
}
