#include "render/scene/RenderSystem.h"

#include <algorithm>
#include <iterator>

namespace Priston::Render
{
	void ModernRenderSystem::DrawRain(const RainFrame &rain, const float viewProjection[16], const float eye[3],
		const float centre[3], float focalPerHeight, int width, int height)
	{
		const float share = std::clamp(rain.rain, 0.0f, 1.0f);
		const int drops[2] = {static_cast<int>(static_cast<float>(kRainNearDrops) * share),
			static_cast<int>(static_cast<float>(kRainFarDrops) * share)};
		if(!rain_.Ready() || width <= 0 || height <= 0 || (drops[0] == 0 && drops[1] == 0 && rain.splashVertices == 0))
			return;
		rain_.SetOcclusion(rain.occlusion, rain.occlusionGeneration);
		SceneCommands::Rain command;
		RainShaderConstants &constants = command.constants;
		std::copy_n(viewProjection, 16, constants.viewProjection);
		std::copy_n(centre, 3, constants.volume);
		constants.volume[3] = rain.clock;
		constants.boxes[0] = kRainNearBox;
		constants.boxes[1] = kRainFarBox;
		constants.boxes[2] = kRainBoxHeight;
		constants.boxes[3] = kRainStreakSeconds;
		constants.fall[0] = rain.wind[0];
		constants.fall[1] = -kRainFallSpeed;
		constants.fall[2] = rain.wind[1];
		std::copy_n(rain.cameraVelocity, 3, constants.cameraVelocity);
		std::copy_n(eye, 3, constants.cameraPosition);
		constants.screen[3] = kRainDropWidth;
		std::copy_n(rain.radiance, 3, constants.color);
		constants.color[3] = kRainOpacity;
		std::copy_n(rain.occlusionCentre, 2, constants.occlusion);
		constants.occlusion[2] = kRainOcclusionCellSize;
		constants.occlusion[3] = rain.occlusionReady ? 1.0f : 0.0f;
		constants.output[2] = static_cast<float>(kRainOcclusionCells);
		std::copy(std::begin(drops), std::end(drops), command.drops);
		command.focalPerHeight = focalPerHeight;
		command.width = width;
		command.height = height;
		sceneCommands_.AddRain(command, rain.splashes, rain.splashVertices);
		if(!sceneCaptureActive_)
			FlushWorld();
	}
}
