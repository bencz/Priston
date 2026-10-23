#include "render/scene/RenderSystem.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"
#include "presentation/PresentationSettings.h"

#include <algorithm>
#include <cmath>

namespace Priston::Render
{
	namespace
	{
		// The sky view follows its lights by a twentieth of a degree and their
		// illuminance by a fifth of a percent.
		bool LightMoved(const float previous[4], const float direction[3], float illuminance)
		{
			const float cosine = previous[0] * direction[0] + previous[1] * direction[1] + previous[2] * direction[2];
			return cosine < 0.9999996f ||
				std::abs(previous[3] - illuminance) > 0.002f * std::max(std::abs(illuminance), 1e-3f);
		}

		// A jump the progressive sky would take frames to follow: a light moving by
		// a degree, its illuminance by 5%, the cloud cover by 0.05 or the camera by
		// a kilometre.
		bool SkyJumped(const std::array<float, 11> &before, const std::array<float, 11> &now)
		{
			const auto turned = [&](int first) {
				return before[first] * now[first] + before[first + 1] * now[first + 1] +
					before[first + 2] * now[first + 2] < 0.99985f;
			};
			const auto changed = [&](int index) {
				return std::abs(before[index] - now[index]) > 0.05f * std::max(std::abs(now[index]), 1e-3f);
			};
			const float dx = before[9] - now[9], dz = before[10] - now[10];
			return turned(0) || changed(3) || turned(4) || changed(7) || std::abs(before[8] - now[8]) > 0.05f ||
				dx * dx + dz * dz > 1.0f;
		}

		// The cloud field repeats every kCloudCoverageTile km, a multiple of its
		// noise tile: offsets wrap there and keep their precision.
		float WrapCloudOffset(double kilometres)
		{
			const double wrapped = std::fmod(kilometres, double(kCloudCoverageTile));
			return static_cast<float>(wrapped < 0.0 ? wrapped + kCloudCoverageTile : wrapped);
		}
	}

	void ModernRenderSystem::UpdateAtmosphere(ModernContext &context)
	{
		const auto &frame = environmentLighting_;
		std::fill(std::begin(cloudShadow_), std::end(cloudShadow_), 0.0f);
		if(!frame.sky || !atmosphere_.Ready())
			return;
		const bool atmosphereChanged = !atmosphereValid_ || frame.skyTurbidity != atmosphereTurbidity_;
		const bool skyViewChanged = atmosphereChanged ||
			LightMoved(atmosphereConstants_.toSun, frame.skyToSun, frame.skySunIlluminance) ||
			LightMoved(atmosphereConstants_.toMoon, frame.skyToMoon, frame.skyMoonIlluminance);
		const auto parameters = AtmosphereForTurbidity(frame.skyTurbidity);
		AtmosphereShaderConstants constants;
		BuildAtmosphereConstants(parameters, frame.skyToSun, frame.skySunIlluminance, frame.skyToMoon,
			frame.skyMoonIlluminance, kAtmosphereSkyViewWidth, kAtmosphereSkyViewHeight, &constants);
		// The clouds drift with the wind and stay put as the camera moves.
		const float coverage = Presentation::CurrentGraphicsSettings().clouds ?
			CloudCoverage(frame.skyCloudCover, frame.skyCloud, frame.skyRain) : 0.0f;
		const float density = CloudDensity(frame.skyRain);
		const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - cloudEpoch_).count();
		const double wind[2] = {kCloudWind[0] * seconds, kCloudWind[1] * seconds};
		const double camera[2] = {frameCameraValid_ ? frameCameraPosition_[0] / kWorldUnitsPerKilometre : 0.0,
			frameCameraValid_ ? frameCameraPosition_[2] / kWorldUnitsPerKilometre : 0.0};
		constants.clouds[0] = kCloudBottom;
		constants.clouds[1] = kCloudThickness;
		constants.clouds[2] = coverage;
		constants.clouds[3] = density;
		constants.cloudOffset[0] = WrapCloudOffset(camera[0] + wind[0]);
		constants.cloudOffset[1] = WrapCloudOffset(camera[1] + wind[1]);
		// The frame selects the texels (its low four bits) and the jitter.
		constants.cloudOffset[2] = static_cast<float>(renderFrameIndex_ % 4096u);
		const std::array<float, 11> state = {frame.skyToSun[0], frame.skyToSun[1], frame.skyToSun[2],
			frame.skySunIlluminance, frame.skyToMoon[0], frame.skyToMoon[1], frame.skyToMoon[2],
			frame.skyMoonIlluminance, coverage, static_cast<float>(camera[0]), static_cast<float>(camera[1])};
		const bool refresh = !atmosphereValid_ || SkyJumped(skyRefreshed_, state);
		constants.cloudOffset[3] = refresh ? 1.0f : 0.0f;
		const bool renderClouds = refresh || coverage > 0.0f || clearCloudFrames_ < kCloudUpdatePhases;
		frameMetrics_.Begin(GpuProfilePass::Atmosphere, context);
		const bool updated = atmosphere_.Update(context, constants, atmosphereChanged, skyViewChanged, renderClouds);
		frameMetrics_.End(GpuProfilePass::Atmosphere, context);
		if(!updated)
			return;
		if(coverage > 0.0f)
			clearCloudFrames_ = 0;
		else if(renderClouds)
			clearCloudFrames_ = refresh ? kCloudUpdatePhases : clearCloudFrames_ + 1;
		stageRenderer_.SetSkyTextures(atmosphere_.SkyView(), atmosphere_.Clouds(), atmosphere_.SkySampler(),
			atmosphere_.CloudNoise(), atmosphere_.CloudNoiseSampler(), atmosphere_.CloudShadow());
		atmosphereTurbidity_ = frame.skyTurbidity;
		atmosphereValid_ = true;
		if(refresh)
			skyRefreshed_ = state;
		if(skyViewChanged)
		{
			atmosphereConstants_ = constants;
			float transmittance[3];
			AtmosphereTransmittance(parameters, parameters.observerAltitude, frame.skyToSun[1], transmittance);
			for(int c = 0; c < 3; ++c)
				atmosphereSunColor_[c] = kAtmosphereRadianceScale * kSunDiscRadiance * frame.skySunIlluminance *
					transmittance[c];
		}
		// An overcast weather already dims the direct light evenly (the classic
		// weather transmission): the clouds' shadow fades as it gathers.
		const float shadowStrength = 1.0f - std::clamp(frame.skyCloud, 0.0f, 1.0f);
		if(coverage > 0.0f && shadowStrength > 0.0f)
		{
			cloudShadow_[0] = kCloudShadowExtent * kWorldUnitsPerKilometre;
			cloudShadow_[1] = static_cast<float>(camera[0] * kWorldUnitsPerKilometre);
			cloudShadow_[2] = static_cast<float>(camera[1] * kWorldUnitsPerKilometre);
			cloudShadow_[3] = shadowStrength;
		}
	}

	void ModernRenderSystem::PopulateAtmosphere(StageShaderConstants &constants) const
	{
		if(!atmosphereValid_)
		{
			std::fill(std::begin(constants.atmosphere), std::end(constants.atmosphere), 0.0f);
			return;
		}
		constants.atmosphere[1] = kAtmosphereRadianceScale;
		constants.atmosphere[2] = std::cos(kSunAngularRadius);
		constants.atmosphere[3] = kSceneryAerial;
		for(int c = 0; c < 3; ++c)
		{
			constants.atmosphereSun[c] = atmosphereConstants_.toSun[c];
			constants.atmosphereSunColor[c] = atmosphereSunColor_[c];
			constants.atmosphereMoon[c] = atmosphereConstants_.toMoon[c];
		}
		// The moon's disc follows its light's fade; the stars the sun's depth.
		constants.atmosphereMoon[3] = kAtmosphereRadianceScale * kMoonDiscRadiance *
			std::clamp(atmosphereConstants_.toMoon[3] / kMoonSkyIlluminance, 0.0f, 1.0f);
		constants.atmosphereNight[0] = std::cos(kMoonAngularRadius);
		constants.atmosphereNight[1] = std::clamp((atmosphereConstants_.toSun[1] - kStarsFadeStart) /
			(kStarsFadeEnd - kStarsFadeStart), 0.0f, 1.0f);
	}

	void ModernRenderSystem::PopulateCloudShadow(StageShaderConstants &constants) const
	{
		const bool outdoor = constants.environmentAmbient[3] > 0.5f;
		for(int c = 0; c < 4; ++c)
			constants.cloudShadow[c] = outdoor ? cloudShadow_[c] : 0.0f;
	}
}
