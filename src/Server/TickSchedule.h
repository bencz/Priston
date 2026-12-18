#pragma once

#include <chrono>

namespace Priston
{
// The server's tick schedule: a tick every period from the first call. A call runs the ticks due by the clock, which it
// reads again before each one, so a late server catches up; past kMaxCatchUp + 1 ticks in one call it starts the
// schedule over from the clock's time instead of running the rest of the backlog.
class TickSchedule
{
  public:
    using Clock = std::chrono::steady_clock;
    static constexpr int kMaxCatchUp = 140;

    explicit TickSchedule(Clock::duration period) : period_(period) {}

    // The time the next tick is due; the clock's time before the first call.
    Clock::time_point Next() const { return next_; }

    // Runs tick(delay) for each tick due, delay being how late it starts against its time, until none is due or stop()
    // holds; returns how many ran.
    template <class Now, class Stop, class Tick> int RunDue(Now &&now, Stop &&stop, Tick &&tick)
    {
        if (!started_)
        {
            next_ = now();
            started_ = true;
        }
        int count = 0;
        for (;;)
        {
            const Clock::time_point at = now();
            if (next_ > at || stop())
                break;
            if (count > kMaxCatchUp)
            {
                next_ = at;
                break;
            }
            const Clock::duration delay = at - next_;
            next_ += period_;
            tick(delay);
            ++count;
        }
        return count;
    }

  private:
    Clock::duration period_;
    Clock::time_point next_ = Clock::now();
    bool started_ = false;
};
} // namespace Priston
