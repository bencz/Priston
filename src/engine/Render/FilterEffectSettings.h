#pragma once

namespace Priston
{
namespace Render
{
	struct FilterEffectSettings
	{
		bool motionBlur = false;
		bool brightContrast = false;
		float motionAlpha = 0.0f;
		float brightContrastAlpha = 0.0f;
	};
}
}
