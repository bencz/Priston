#include "render/scene/RenderSystem.h"
#include "render/shared/AmbientOcclusion.h"

#include <algorithm>
#include <cstdlib>

namespace Priston::Render
{
	namespace
	{
		bool LocalProbesEnabled()
		{
			static const bool enabled = ParseScreenSpaceSetting(std::getenv("PRISTON_LOCAL_PROBES"));
			return enabled;
		}
		// The probe sits above the player; the parallax box spans the nearby world.
		constexpr float kLocalProbeHeight = 40.0f;
		constexpr float kLocalProbeHalfWidth = 500.0f;
		constexpr float kLocalProbeBelow = 60.0f;
		constexpr float kLocalProbeAbove = 400.0f;
		// Recaptured when the player has moved this far, or this often for the
		// time of day and weather.
		constexpr float kLocalProbeMove = 200.0f;
		constexpr auto kLocalProbeRefresh = std::chrono::seconds(5);
	}

	bool ModernRenderSystem::LocalProbesConfigured()
	{
		return LocalProbesEnabled();
	}

	void ModernRenderSystem::BeginLocalProbeFrame()
	{
		localCaptureFrame_ = false;
		if(!localProbes_[0].Ready() || !localProbes_[1].Ready() || !localTargetValid_)
			return;
		if(!localCapturing_)
		{
			const float dx = localTarget_[0] - localCenter_[0], dz = localTarget_[2] - localCenter_[2];
			const bool moved = dx * dx + dz * dz > kLocalProbeMove * kLocalProbeMove ||
				std::abs(localTarget_[1] - localCenter_[1]) > kLocalProbeMove;
			if(localValid_ && !moved && std::chrono::steady_clock::now() - localCaptured_ < kLocalProbeRefresh)
				return;
			localCapturing_ = true;
			localFace_ = 0;
			std::copy_n(localTarget_, 3, localCaptureCenter_);
		}
		localCaptureFrame_ = true;
	}

	void ModernRenderSystem::PopulateLocalProbe(StageShaderConstants &constants) const
	{
		std::fill(std::begin(constants.localProbeCenter), std::end(constants.localProbeCenter), 0.0f);
		if(!localValid_)
			return;
		std::copy_n(localCenter_, 3, constants.localProbeCenter);
		constants.localProbeCenter[3] = 1.0f;
		const float minimum[3] = {localCenter_[0] - kLocalProbeHalfWidth, localCenter_[1] - kLocalProbeHeight - kLocalProbeBelow,
			localCenter_[2] - kLocalProbeHalfWidth};
		const float maximum[3] = {localCenter_[0] + kLocalProbeHalfWidth, localCenter_[1] - kLocalProbeHeight + kLocalProbeAbove,
			localCenter_[2] + kLocalProbeHalfWidth};
		std::copy_n(minimum, 3, constants.localProbeMin);
		std::copy_n(maximum, 3, constants.localProbeMax);
		constants.localProbeMin[3] = static_cast<float>(kEnvironmentSpecularMips - 1);
	}

	void ModernRenderSystem::UpdateLocalProbe()
	{
		// The player for the next capture: the shadow focus, else the camera.
		localTargetValid_ = frameCameraValid_;
		if(shadowFocusSeen_)
		{
			std::copy_n(shadowFocusWorld_, 3, localTarget_);
			localTarget_[1] += kLocalProbeHeight;
			localTargetValid_ = true;
		}
		else if(frameCameraValid_)
			std::copy_n(frameCameraPosition_, 3, localTarget_);
		// Only the game's world view captures (and applies) the probe.
		const std::size_t count = localResources_.Size();
		if(!localCaptureFrame_ || !worldViewRequested_ || count == 0)
		{
			localResources_.Clear();
			return;
		}
		auto &probe = localProbes_[1 - localCurrent_];
		// Zero coverage where no geometry is drawn: the backdrop probe shows there.
		const float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
		constexpr bool bottomUp = ModernEnvironmentProbe::kFacesBottomUp;
		probe.BeginCapture(backend_.Context());
		stageRenderer_.SetMirroredWinding(bottomUp);
		probe.BeginFace(backend_.Context(), localFace_, clearColor);
		for(std::size_t index = 0; index < count; ++index)
		{
			const auto &snapshot = localResources_.Get(index);
			StageShaderConstants constants = snapshot.constants;
			constants.outputParameters[0] = 1.0f;
			std::copy_n(localCaptureCenter_, 3, constants.cameraPosition);
			BuildCubeFaceViewProjection(constants.cameraPosition, localFace_, kSceneFarPlane, bottomUp,
				constants.worldViewProjection);
			// The capture is a plain view: no screen-space terms, no probe of its own.
			std::fill(std::begin(constants.ambientOcclusion), std::end(constants.ambientOcclusion), 0.0f);
			std::fill(std::begin(constants.screenReflection), std::end(constants.screenReflection), 0.0f);
			std::fill(std::begin(constants.localProbeCenter), std::end(constants.localProbeCenter), 0.0f);
			constants.outputParameters[1] = constants.outputParameters[2] = constants.outputParameters[3] = 0.0f;
			stageRenderer_.Draw(backend_.Context(), snapshot.mesh, constants, snapshot.lights,
				snapshot.batches, snapshot.depthWrite, &snapshot.textures);
		}
		stageRenderer_.SetMirroredWinding(false);
		localResources_.Clear();
		if(++localFace_ < 6)
		{
			probe.EndCapture(backend_.Context());
			return;
		}
		probe.Filter(backend_.Context());
		localCurrent_ = 1 - localCurrent_;
		stageRenderer_.SetLocalProbe(&localProbes_[localCurrent_]);
		std::copy_n(localCaptureCenter_, 3, localCenter_);
		localValid_ = true;
		localCapturing_ = false;
		localCaptured_ = std::chrono::steady_clock::now();
	}
}
