#include <windows.h>

#include <SDL.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>

extern INT WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance,
                          LPSTR commandLine, INT showCommand);

namespace
{
std::string QuoteArgument(const char* argument)
{
    const std::string value = argument ? argument : "";
    if (value.find_first_of(" \t\"") == std::string::npos)
        return value;

    std::string quoted(1, '"');
    std::size_t backslashes = 0;
    for (const char character : value)
    {
        if (character == '\\')
        {
            ++backslashes;
            continue;
        }
        if (character == '"')
        {
            quoted.append(backslashes * 2 + 1, '\\');
            quoted.push_back('"');
            backslashes = 0;
            continue;
        }
        quoted.append(backslashes, '\\');
        backslashes = 0;
        quoted.push_back(character);
    }
    quoted.append(backslashes * 2, '\\');
    quoted.push_back('"');
    return quoted;
}
}

int main(int argc, char** argv)
{
    SDL_SetMainReady();

    if (char* basePath = SDL_GetBasePath())
    {
        std::error_code error;
        std::filesystem::current_path(basePath, error);
        SDL_free(basePath);
        if (error)
        {
            std::cerr << "Unable to use the client asset directory: "
                      << error.message() << '\n';
            return 1;
        }
    }

    std::string commandLine;
    for (int index = 1; index < argc; ++index)
    {
        if (!commandLine.empty())
            commandLine.push_back(' ');
        commandLine += QuoteArgument(argv[index]);
    }

    const int result = WinMain(nullptr, nullptr, commandLine.data(), SW_SHOW);
    PristonShutdownPortableWindowHost();
    return result;
}
