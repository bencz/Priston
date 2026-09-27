#include "platform/System.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using Clock = std::chrono::steady_clock;
    std::vector<double> late;
    for(int sample = 0; sample < 15; ++sample)
    {
        const auto deadline = Clock::now() + std::chrono::milliseconds(2);
        Priston::Platform::SleepUntil(deadline);
        const auto woke = Clock::now();
        if(woke < deadline)
        {
            std::fprintf(stderr, "SleepUntil returned before its deadline\n");
            return 1;
        }
        late.push_back(std::chrono::duration<double, std::milli>(woke - deadline).count());
    }
    std::sort(late.begin(), late.end());
    const double median = late[late.size() / 2];
    // A default-resolution Windows sleep overshoots a 2 ms wait by ~13 ms.
    if(median > 4.0)
    {
        std::fprintf(stderr, "SleepUntil median lateness %.3f ms\n", median);
        return 1;
    }
    std::printf("SleepUntil median lateness %.3f ms\n", median);
    return 0;
}
