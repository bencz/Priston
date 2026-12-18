#include "Server/TickSchedule.h"

#include <cstdio>
#include <stdexcept>
#include <vector>

namespace
{
void Require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
} // namespace

// The server's tick schedule: one tick a wake at its time, the backlog of a late wake caught up, a long stall cut after
// 141 ticks with the schedule starting over, the clock read before each tick, and a stop request honoured.
int main()
{
    using Clock = Priston::TickSchedule::Clock;
    using std::chrono::milliseconds;
    try
    {
        Clock::time_point clock{};
        const auto now = [&clock] { return clock; };
        const auto never = [] { return false; };
        Priston::TickSchedule schedule(milliseconds(14));
        std::vector<Clock::duration> delays;
        const auto record = [&delays](Clock::duration delay) { delays.push_back(delay); };

        clock += milliseconds(1000);
        Require(schedule.RunDue(now, never, record) == 1 && delays.back() == Clock::duration::zero(),
            "the first call does not run one tick at once");
        Require(schedule.Next() == clock + milliseconds(14), "the next tick is not one period later");
        for (int wake = 0; wake < 50; ++wake)
        {
            clock = schedule.Next();
            Require(schedule.RunDue(now, never, record) == 1 && delays.back() == Clock::duration::zero(),
                "a wake at the tick's time does not run exactly that tick");
        }
        Require(schedule.RunDue(now, never, record) == 0, "a tick ran before its time");

        // A wake 100 ms late runs the seven ticks due, each as late as it is.
        const auto due = schedule.Next();
        clock = due + milliseconds(100);
        delays.clear();
        Require(schedule.RunDue(now, never, record) == 8 && delays.front() == milliseconds(100) &&
                delays.back() == milliseconds(2),
            "a late wake does not catch up the ticks due");
        Require(schedule.Next() == due + milliseconds(14 * 8), "the catch-up moved the schedule");

        // A stall of a minute runs 141 ticks and starts the schedule over from the clock.
        clock += milliseconds(60000);
        Require(schedule.RunDue(now, never, record) == Priston::TickSchedule::kMaxCatchUp + 1 && schedule.Next() == clock,
            "a long stall was not cut after 141 ticks");

        // The clock is read before each tick: a tick that takes longer than the period makes the next one due.
        clock = schedule.Next();
        int ticks = 0;
        Require(schedule.RunDue(now, never, [&](Clock::duration) {
            clock += milliseconds(ticks == 0 ? 15 : 0);
            ++ticks;
        }) == 2 && ticks == 2, "the clock was not read again before each tick");

        // A stop request ends the call before the next tick.
        clock = schedule.Next() + milliseconds(50);
        int stopped = 0;
        Require(schedule.RunDue(now, [&] { return stopped == 1; }, [&](Clock::duration) { ++stopped; }) == 1,
            "a stop request did not end the ticks");
        std::puts("The server's ticks run one a wake at their time and catch up when late.");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
