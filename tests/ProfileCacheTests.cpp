#include "platform/ProfileCache.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
int failures = 0;

void Require(bool condition, const char* message)
{
    if (!condition)
    {
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}

std::string Read(const char* section, const char* key, const std::string& file)
{
    char value[64] = {};
    CachedProfileString(section, key, "fallback", value, sizeof(value), file.c_str());
    return value;
}
} // namespace

// An effect definition is read with the profile rules and parsed once: the second effect initialisation (opening,
// then the game) reads the same values without touching the file again.
int main()
{
    const std::filesystem::path directory = std::filesystem::temp_directory_path() /
        ("priston-profile-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    const std::string file = (directory / "Hit1.ini").string();
    std::ofstream(file, std::ios::binary) << "; comment\r\n[IMAGE]\r\n  Name  = Effect\\\\ImageData\\\\Hit1.tga \r\n"
                                             "Count = 7\r\ncount = 9\r\n# Count = 3\r\n[Animation]\r\nDelay=1,2,3\r\n"
                                             "Broken = x1\r\n";

    Require(Read("image", "NAME", file) == "Effect\\\\ImageData\\\\Hit1.tga", "a value was not trimmed or matched by case");
    Require(CachedProfileInt("IMAGE", "Count", 0, file.c_str()) == 7, "the first key did not win over a repeat or comment");
    Require(Read("ANIMATION", "delay", file) == "1,2,3", "a later section was not read");
    Require(Read("ANIMATION", "Missing", file) == "fallback" && Read("NONE", "Delay", file) == "fallback",
            "a missing key or section did not return the default");
    Require(CachedProfileInt("ANIMATION", "Broken", 4, file.c_str()) == 4, "a non-number did not return the default");

    char small[4] = {};
    Require(CachedProfileString("ANIMATION", "Delay", nullptr, small, sizeof(small), file.c_str()) == 3 &&
                std::strcmp(small, "1,2") == 0, "a value was not cut to its destination");

    std::ofstream(file, std::ios::binary | std::ios::trunc) << "[IMAGE]\r\nCount = 1\r\n";
    Require(CachedProfileInt("IMAGE", "Count", 0, file.c_str()) == 7, "the file was parsed again");

    Require(Read("IMAGE", "Name", (directory / "Missing.ini").string()) == "fallback",
            "a missing file did not return the default");

    std::error_code error;
    std::filesystem::remove_all(directory, error);
    return failures == 0 ? 0 : 1;
}
