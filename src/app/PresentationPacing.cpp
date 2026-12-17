#include "app/PresentationPacing.h"
#include "platform/System.h"
#include "render/settings/GraphicsSettings.h"
#include <chrono>
#include <thread>

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#endif

namespace Priston::App
{
	namespace
	{
		void Spin()
		{
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
			_mm_pause();
#else
			std::this_thread::yield();
#endif
		}
	}

	void PacePresentation()
	{
		using Clock = std::chrono::steady_clock;
		const unsigned int rate = Priston::Render::CurrentPresentationSettings().pacingRate;
		if(!rate)
			return;
		const auto period = std::chrono::nanoseconds(1000000000LL / rate);
		static auto deadline = Clock::now();
		auto now = Clock::now();
		// A timed wait ends up to a timer period late: sleep to kSpinMargin before the deadline and spin the rest, so
		// the frame starts within microseconds of it.
		if(now < deadline - kSpinMargin)
			Priston::Platform::SleepUntil(deadline - kSpinMargin);
		while((now = Clock::now()) < deadline)
			Spin();
		if(now > deadline + period * 4)
			deadline = now;
		deadline += period;
	}
}
