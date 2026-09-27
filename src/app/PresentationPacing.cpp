#include "app/PresentationPacing.h"
#include "platform/System.h"
#include "presentation/PresentationSettings.h"
#include <chrono>

namespace Priston::App
{
	void PacePresentation()
	{
		using Clock = std::chrono::steady_clock;
		const unsigned int rate = Priston::Presentation::CurrentPresentationSettings().pacingRate;
		if(!rate)
			return;
		const auto period = std::chrono::nanoseconds(1000000000LL / rate);
		static auto deadline = Clock::now();
		auto now = Clock::now();
		if(now < deadline)
			Priston::Platform::SleepUntil(deadline);
		now = Clock::now();
		if(now > deadline + period * 4)
			deadline = now;
		deadline += period;
	}
}
