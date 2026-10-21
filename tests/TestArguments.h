#pragma once

#include <string>

namespace TestArgumentsDetail
{
inline void Remove(int& argc, char** argv, int index, int count)
{
    for(int j = index; j + count < argc; ++j)
        argv[j] = argv[j + count];
    argc -= count;
    argv[argc] = nullptr;
}
}

// Removes "<option> <value>" from the arguments and returns the value; empty
// when the option is absent.
inline std::string TakeArgument(int& argc, char** argv, const char* option)
{
    for(int i = 1; i + 1 < argc; ++i)
    {
        if(std::string(argv[i]) != option)
            continue;
        std::string value = argv[i + 1];
        TestArgumentsDetail::Remove(argc, argv, i, 2);
        return value;
    }
    return {};
}

// Removes a value-less option; true when it was present.
inline bool TakeFlag(int& argc, char** argv, const char* option)
{
    for(int i = 1; i < argc; ++i)
    {
        if(std::string(argv[i]) != option)
            continue;
        TestArgumentsDetail::Remove(argc, argv, i, 1);
        return true;
    }
    return false;
}
