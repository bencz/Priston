#include "render/scene/RenderSystem.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"
#include "render/settings/GraphicsSettings.h"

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

		// The cloud field repeats every kCloudCoverageTile km and the cirrus every kCirrusTile: offsets wrap there
		// and keep their precision; the sky's clock likewise.
		float Wrap(double value, double period)
		{
			const double wrapped = std::fmod(value, period);
			return static_cast<float>(wrapped < 0.0 ? wrapped + period : wrapped);
		}

		// How far a wrapped offset moved since before: the short way across the wrap.
		float CloudMotion(float now, float before)
		{
			const float moved = now - before;
			return moved > 0.5f * kCloudCoverageTile ? moved - kCloudCoverageTile :
				moved < -0.5f * kCloudCoverageTile ? moved + kCloudCoverageTile : moved;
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
		const CloudQuality quality = Render::CurrentGraphicsSettings().clouds;
		const float coverage = quality != CloudQuality::Off ?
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
		constants.cloudOffset[0] = Wrap(camera[0] + wind[0], kCloudCoverageTile);
		constants.cloudOffset[1] = Wrap(camera[1] + wind[1], kCloudCoverageTile);
		// The march count selects the texels (its low two bits) and the jitter.
		constants.cloudOffset[2] = static_cast<float>(cloudMarches_ % 4096u);
		const float motion[2] = {CloudMotion(constants.cloudOffset[0], cloudOffset_[0]),
			CloudMotion(constants.cloudOffset[1], cloudOffset_[1])};
		// The history converges through the sky's gradual changes (the lights, the cover); the clouds start over only
		// when they appear or vanish, when their image changes size, when the field jumps (a teleport) or after frames
		// without the sky.
		const bool clear = coverage <= 0.0f;
		const bool refresh = !atmosphereValid_ || quality != cloudQuality_ || clear == cloudsShown_ ||
			renderFrameIndex_ != cloudFrame_ + 1 ||
			motion[0] * motion[0] + motion[1] * motion[1] > kCloudMotionReset * kCloudMotionReset;
		constants.cloudOffset[3] = refresh ? 1.0f : kCloudHistoryShare;
		constants.cloudMotion[0] = refresh ? 0.0f : motion[0];
		constants.cloudMotion[1] = refresh ? 0.0f : motion[1];
		const float night = NightShare(frame.skyToSun[1]);
		constants.cloudMotion[2] = night * kNightSkyGlow * kNightCloudGlow;
		// A clear sky renders once to clear the images, then needs no pass; clouds march at most every
		// kCloudMarchInterval, and at once when the sun starts casting their shadow. The shadow renders with the
		// march while the surfaces read it.
		const float shadowStrength = frame.skyToSun[1] > kSunCastsCloudShadows ?
			SunThroughClouds(frame.skyCloud, frame.skySunBreak) : 0.0f;
		const bool castShadow = !clear && shadowStrength > 0.0f;
		const auto now = std::chrono::steady_clock::now();
		const bool due = std::chrono::duration<double>(now - cloudMarchTime_).count() >= kCloudMarchInterval ||
			(castShadow && !cloudShadowValid_);
		const bool renderClouds = refresh || (!clear && due);
		frameMetrics_.Begin(GpuProfilePass::Atmosphere, context);
		const bool updated = atmosphere_.Update(context, constants, atmosphereChanged, skyViewChanged, renderClouds,
			castShadow, CloudImageSize(quality));
		frameMetrics_.End(GpuProfilePass::Atmosphere, context);
		if(!updated)
			return;
		if(renderClouds)
		{
			cloudOffset_[0] = constants.cloudOffset[0];
			cloudOffset_[1] = constants.cloudOffset[1];
			cloudMarchTime_ = now;
			cloudMarches_ += refresh ? kCloudUpdatePhases : 1u;
			cloudShadowCamera_[0] = camera[0];
			cloudShadowCamera_[1] = camera[1];
		}
		cloudShadowValid_ = castShadow && (renderClouds || cloudShadowValid_);
		cloudQuality_ = quality;
		cloudsShown_ = !clear;
		cloudFrame_ = renderFrameIndex_;
		stageRenderer_.SetSkyTextures(atmosphere_.SkyView(), atmosphere_.Clouds(), atmosphere_.SkySampler(),
			atmosphere_.CloudNoise(), atmosphere_.CloudNoiseSampler(), atmosphere_.CloudShadow());
		atmosphereTurbidity_ = frame.skyTurbidity;
		atmosphereValid_ = true;
		if(skyViewChanged)
		{
			atmosphereConstants_ = constants;
			float transmittance[3], zenith[3];
			AtmosphereTransmittance(parameters, parameters.observerAltitude, frame.skyToSun[1], transmittance);
			AtmosphereTransmittance(parameters, parameters.observerAltitude, 1.0f, zenith);
			for(int c = 0; c < 3; ++c)
			{
				atmosphereSunColor_[c] = frame.skySunIlluminance * transmittance[c];
				atmosphereAir_[c] = -std::log(std::max(zenith[c], 1e-6f));
			}
		}
		const float cloud = std::clamp(frame.skyCloud, 0.0f, 1.0f);
		atmosphereEffects_[0] = RainbowStrength(SunThroughClouds(cloud, frame.skySunBreak),
			std::clamp(frame.skyRain, 0.0f, 1.0f), std::asin(std::clamp(frame.skyToSun[1], -1.0f, 1.0f)));
		atmosphereEffects_[1] = std::clamp((coverage - kDeckClosesAt) / kDeckCloses, 0.0f, 1.0f);
		atmosphereEffects_[2] = quality == CloudQuality::Off ? cloud * kOvercastSkyGrey : 0.0f;
		atmosphereEffects_[3] = kClearCirrus * (1.0f - cloud);
		atmosphereNight_[0] = night * night * kStarLevel;
		atmosphereNight_[1] = frame.skyTurn;
		atmosphereNight_[2] = frame.skyAurora ? night * kAuroraLevel : 0.0f;
		atmosphereDrift_[0] = Wrap(camera[0] + wind[0], kCirrusTile);
		atmosphereDrift_[1] = Wrap(camera[1] + wind[1], kCirrusTile);
		atmosphereDrift_[2] = Wrap(seconds, kSkyClockPeriod);
		atmosphereDrift_[3] = cloudsShown_ ? 1.0f : 0.0f;
		const float flashDirection[3] = {std::sin(frame.skyFlashAzimuth), kFlashElevation,
			std::cos(frame.skyFlashAzimuth)};
		const float flashLength = std::sqrt(1.0f + kFlashElevation * kFlashElevation);
		for(int c = 0; c < 3; ++c)
			atmosphereFlash_[c] = flashDirection[c] / flashLength;
		atmosphereFlash_[3] = std::clamp(frame.skyFlash, 0.0f, 1.0f) * kFlashCloudLevel;
		if(castShadow)
		{
			cloudShadow_[0] = kCloudShadowExtent * kWorldUnitsPerKilometre;
			cloudShadow_[1] = static_cast<float>(cloudShadowCamera_[0] * kWorldUnitsPerKilometre);
			cloudShadow_[2] = static_cast<float>(cloudShadowCamera_[1] * kWorldUnitsPerKilometre);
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
		constants.atmosphere[3] = kSceneryAerial;
		for(int c = 0; c < 3; ++c)
		{
			constants.atmosphereSun[c] = atmosphereConstants_.toSun[c];
			constants.atmosphereSunColor[c] = atmosphereSunColor_[c];
			constants.atmosphereMoon[c] = atmosphereConstants_.toMoon[c];
			constants.atmosphereAir[c] = atmosphereAir_[c];
		}
		constants.atmosphereAir[3] = std::clamp(environmentLighting_.mist, 0.0f, 1.0f);
		// The moon's disc follows its light's fade.
		constants.atmosphereMoon[3] = kAtmosphereRadianceScale * kMoonDiscRadiance *
			std::clamp(atmosphereConstants_.toMoon[3] / kMoonSkyIlluminance, 0.0f, 1.0f);
		constants.atmosphereNight[0] = std::cos(kMoonAngularRadius);
		std::copy_n(atmosphereNight_, 3, constants.atmosphereNight + 1);
		std::copy_n(atmosphereEffects_, 4, constants.atmosphereEffects);
		std::copy_n(atmosphereDrift_, 4, constants.atmosphereDrift);
		std::copy_n(atmosphereFlash_, 4, constants.atmosphereFlash);
	}

	void ModernRenderSystem::PopulateCloudShadow(StageShaderConstants &constants) const
	{
		const bool outdoor = constants.environmentAmbient[3] > 0.5f;
		for(int c = 0; c < 4; ++c)
			constants.cloudShadow[c] = outdoor ? cloudShadow_[c] : 0.0f;
	}
}
