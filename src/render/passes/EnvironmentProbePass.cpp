#include "render/scene/RenderSystem.h"

namespace Priston::Render
{
	void ModernRenderSystem::PopulateEnvironmentProbe(StageShaderConstants &constants) const
	{
		constants.environmentProbe[0] = environmentProbeValid_ ? 1.0f : 0.0f;
		constants.environmentProbe[1] = static_cast<float>(kEnvironmentSpecularMips - 1);
	}

	void ModernRenderSystem::UpdateEnvironmentProbe()
	{
		const std::size_t count = environmentResources_.Size();
		if(!environmentProbe_.Ready() || count == 0)
		{
			environmentProbeValid_ = false;
			environmentResources_.Clear();
			return;
		}
		// Below the horizon the backdrop leaves the fog color, as on screen. The
		// capture stores linear light, as the scene target does.
		const auto &fog = environmentResources_.Get(0).constants.fogColor;
		const float fogColor[4] = {fog[0], fog[1], fog[2], 1.0f};
		float clearColor[4];
		DisplayToScene(fogColor, clearColor);
		constexpr bool bottomUp = ModernEnvironmentProbe::kFacesBottomUp;
		environmentProbe_.BeginCapture(backend_.Context());
		stageRenderer_.SetMirroredWinding(bottomUp);
		for(unsigned face = 0; face < 6; ++face)
		{
			environmentProbe_.BeginFace(backend_.Context(), face, clearColor);
			for(std::size_t index = 0; index < count; ++index)
			{
				const auto &snapshot = environmentResources_.Get(index);
				// Each backdrop is drawn around its own camera.
				StageShaderConstants constants = snapshot.constants;
				constants.outputParameters[0] = 1.0f;
				BuildCubeFaceViewProjection(constants.cameraPosition, face, kSceneFarPlane, bottomUp,
					constants.worldViewProjection);
				if(snapshot.skinnedGeometry)
					stageRenderer_.DrawSkinned(backend_.Context(), *snapshot.skinnedGeometry, snapshot.batches,
						snapshot.palette.data(), snapshot.normalMatrices.data(),
						static_cast<int>(snapshot.normalMatrices.size()), constants, snapshot.lights,
						snapshot.worldAnchor, snapshot.depthWrite, &snapshot.textures, snapshot.poseRevision);
				else
					stageRenderer_.Draw(backend_.Context(), snapshot.mesh, constants, snapshot.lights,
						snapshot.batches, snapshot.depthWrite, &snapshot.textures);
			}
		}
		stageRenderer_.SetMirroredWinding(false);
		environmentProbe_.Filter(backend_.Context());
		environmentProbeValid_ = true;
		environmentResources_.Clear();
	}
}
