#include "core/diagnostics/GameLog.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

// The startup and world-entry timeline: each step goes to game.log with the milliseconds since the process started
// and since the step before, in order.
int main()
{
    namespace fs = std::filesystem;
    const fs::path previous = fs::current_path();
    const fs::path directory = fs::temp_directory_path() /
        ("priston-timeline-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(directory);
    fs::current_path(directory);
    Utils_LogTimeline("first step");
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    Utils_LogTimeline("second step");
    std::vector<std::string> lines;
    {
        std::ifstream log(GameLogFile);
        for (std::string line; std::getline(log, line);)
            if (line.find("Timeline: ") != std::string::npos)
                lines.push_back(line.substr(line.find("Timeline: ")));
    }
    fs::current_path(previous);
    std::error_code error;
    fs::remove_all(directory, error);
    double at[2] = {}, since[2] = {};
    std::string step[2];
    bool parsed = lines.size() == 2;
    for (std::size_t index = 0; parsed && index < 2; ++index)
    {
        const std::size_t name = std::string("Timeline: ").size(), times = lines[index].find(" at ");
        parsed = times != std::string::npos &&
            std::sscanf(lines[index].c_str() + times, " at %lf ms (+%lf ms)", &at[index], &since[index]) == 2;
        if (parsed)
            step[index] = lines[index].substr(name, times - name);
    }
    if (!parsed)
    {
        std::fprintf(stderr, "the timeline lines are missing or malformed\n");
        return 1;
    }
    if (step[0] != "first step" || step[1] != "second step" || at[1] < at[0] + 19.0 ||
        since[1] < 19.0 || since[1] > at[1] - at[0] + 0.2)
    {
        std::fprintf(stderr, "the timeline steps are out of order or mistimed: %f %f %f\n", at[0], at[1], since[1]);
        return 1;
    }
    return 0;
}
