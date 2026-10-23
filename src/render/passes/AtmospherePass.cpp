#include "render/scene/RenderSystem.h"
#include "render/shared/Atmosphere.h"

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
	}

	void ModernRenderSystem::UpdateAtmosphere(ModernContext &context)
	{
		const auto &frame = environmentLighting_;
		if(!frame.sky || !atmosphere_.Ready())
			return;
		const bool atmosphereChanged = !atmosphereValid_ || frame.skyTurbidity != atmosphereTurbidity_;
		if(!atmosphereChanged &&
			!LightMoved(atmosphereConstants_.toSun, frame.skyToSun, frame.skySunIlluminance) &&
			!LightMoved(atmosphereConstants_.toMoon, frame.skyToMoon, frame.skyMoonIlluminance))
			return;
		const auto parameters = AtmosphereForTurbidity(frame.skyTurbidity);
		AtmosphereShaderConstants constants;
		BuildAtmosphereConstants(parameters, frame.skyToSun, frame.skySunIlluminance, frame.skyToMoon,
			frame.skyMoonIlluminance, kAtmosphereSkyViewWidth, kAtmosphereSkyViewHeight, &constants);
		if(!atmosphere_.Update(context, constants, atmosphereChanged))
			return;
		if(!atmosphereValid_)
			stageRenderer_.SetSkyView(atmosphere_.SkyView(), atmosphere_.SkyViewSampler());
		atmosphereConstants_ = constants;
		atmosphereTurbidity_ = frame.skyTurbidity;
		atmosphereValid_ = true;
		float transmittance[3];
		AtmosphereTransmittance(parameters, parameters.observerAltitude, frame.skyToSun[1], transmittance);
		for(int c = 0; c < 3; ++c)
			atmosphereSunColor_[c] = kAtmosphereRadianceScale * kSunDiscRadiance * frame.skySunIlluminance *
				transmittance[c];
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
		for(int c = 0; c < 3; ++c)
		{
			constants.atmosphereSun[c] = atmosphereConstants_.toSun[c];
			constants.atmosphereSunColor[c] = atmosphereSunColor_[c];
		}
	}
}
