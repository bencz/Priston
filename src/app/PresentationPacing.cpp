#include "app/PresentationPacing.h"
#include "presentation/PresentationSettings.h"
#include <chrono>
#include <thread>

namespace Priston::App
{
	void PacePresentation()
	{
		using Clock = std::chrono::steady_clock;
		const auto& settings = Priston::Presentation::CurrentPresentationSettings();
		if(!settings.UsesManualPacing())
			return;
		const auto period = std::chrono::nanoseconds(1000000000LL / settings.frameRateLimit);
		static auto deadline = Clock::now();
		auto now = Clock::now();
		if(now < deadline)
			std::this_thread::sleep_until(deadline);
		now = Clock::now();
		if(now > deadline + period * 4)
			deadline = now;
		deadline += period;
	}
}
