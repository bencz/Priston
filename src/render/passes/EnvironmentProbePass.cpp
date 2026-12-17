#include "render/scene/RenderSystem.h"
#include "render/settings/GraphicsSettings.h"

#include <type_traits>

namespace Priston::Render
{
	namespace
	{
		template<class Handle> std::uint64_t HandleKey(Handle handle)
		{
			if constexpr(std::is_pointer_v<Handle>) return reinterpret_cast<std::uintptr_t>(handle);
			else return static_cast<std::uint64_t>(handle);
		}

		std::uint64_t Mix(std::uint64_t key, std::uint64_t value)
		{
			return key ^ (value + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2));
		}
	}

	void ModernRenderSystem::PopulateEnvironmentProbe(StageShaderConstants &constants) const
	{
		constants.environmentProbe[0] = environmentProbeValid_ ? 1.0f : 0.0f;
		constants.environmentProbe[1] = static_cast<float>(kEnvironmentSpecularMips - 1);
		constants.environmentProbe[2] = static_cast<float>(Render::CurrentDeveloperSettings().renderDebugView);
	}

	// The backdrop's identity: its geometry and textures, not its animation or
	// lighting, which the progressive recapture follows.
	std::uint64_t ModernRenderSystem::EnvironmentSignature() const
	{
		std::uint64_t key = environmentResources_.Size();
		for(std::size_t index = 0; index < environmentResources_.Size(); ++index)
		{
			const auto &snapshot = environmentResources_.Get(index);
			key = Mix(key, snapshot.batches.size());
			key = Mix(key, snapshot.skinnedGeometry ? 1u : 0u);
			for(const auto &textures : snapshot.textures)
				key = Mix(key, HandleKey(textures.stages[0]));
		}
		return key ? key : 1;
	}

	void ModernRenderSystem::CaptureEnvironmentFace(ModernEnvironmentProbe &probe, unsigned face,
		const float clearColor[4])
	{
		probe.BeginFace(backend_.Context(), face, clearColor);
		for(std::size_t index = 0; index < environmentResources_.Size(); ++index)
		{
			const auto &snapshot = environmentResources_.Get(index);
			// Each backdrop is drawn around its own camera.
			StageShaderConstants constants = snapshot.constants;
			constants.outputParameters[0] = 1.0f;
			if(constants.atmosphere[0] > 0.5f)
				PopulateAtmosphere(constants);
			BuildCubeFaceViewProjection(constants.cameraPosition, face, kSceneFarPlane, constants.worldViewProjection);
			if(snapshot.skinnedGeometry)
				stageRenderer_.DrawSkinned(backend_.Context(), *snapshot.skinnedGeometry, snapshot.batches,
					snapshot.palette.data(),
					static_cast<int>(snapshot.palette.size() / kSkinningPaletteFloats), constants, snapshot.Lights(),
					snapshot.worldAnchor, snapshot.depthWrite, &snapshot.textures, snapshot.poseRevision);
			else
				stageRenderer_.Draw(backend_.Context(), snapshot.mesh, constants, snapshot.Lights(),
					snapshot.batches, snapshot.depthWrite, &snapshot.textures);
		}
	}

	void ModernRenderSystem::UpdateEnvironmentProbe()
	{
		const std::size_t count = environmentResources_.Size();
		if(!environmentProbes_[0].Ready() || count == 0)
		{
			environmentProbeValid_ = environmentCapturing_ = false;
			environmentResources_.Clear();
			return;
		}
		// Below the horizon the backdrop leaves the fog color, as on screen. The
		// capture stores linear light, as the scene target does.
		const auto &fog = environmentResources_.Get(0).constants.fogColor;
		const float fogColor[4] = {fog[0], fog[1], fog[2], 1.0f};
		float clearColor[4];
		DisplayToScene(fogColor, clearColor);
		const std::uint64_t signature = EnvironmentSignature();
		const bool progressive = environmentProbes_[1].Ready() && environmentProbeValid_ &&
			signature == environmentSignature_;
		if(!progressive)
		{
			auto &probe = environmentProbes_[environmentCurrent_];
			probe.BeginCapture(backend_.Context());
			for(unsigned face = 0; face < 6; ++face)
				CaptureEnvironmentFace(probe, face, clearColor);
			probe.Filter(backend_.Context());
			environmentProbeValid_ = true;
			environmentCapturing_ = false;
			environmentSignature_ = signature;
		}
		else
		{
			// The refresh captures a face a frame, then filters a level a frame, and takes over once filtered.
			auto &probe = environmentProbes_[1 - environmentCurrent_];
			if(!environmentCapturing_)
			{
				environmentCapturing_ = true;
				environmentFace_ = 0;
			}
			probe.BeginCapture(backend_.Context());
			if(environmentFace_ < 6)
			{
				CaptureEnvironmentFace(probe, environmentFace_, clearColor);
				probe.EndCapture(backend_.Context());
			}
			else if(probe.FilterStep(backend_.Context(), environmentFace_ - 6))
			{
				environmentCurrent_ = 1 - environmentCurrent_;
				stageRenderer_.SetEnvironmentProbe(&environmentProbes_[environmentCurrent_]);
				environmentCapturing_ = false;
			}
			++environmentFace_;
		}
		environmentResources_.Clear();
	}
}
