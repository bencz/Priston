#include "presentation/effects/EffectResourceFiles.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

int main()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() /
        ("priston-effect-scan-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code error; fs::remove_all(path, error); }
    } cleanup{root};
    try
    {
        fs::create_directories(root / "models");
        fs::create_directories(root / "textures" / "directory.smd");
        fs::create_directories(root / "empty");
        std::ofstream(root / "models" / "effect.SMD").put('x');
        std::ofstream(root / "textures" / "ft3_boneCrash.bmp").put('x');
        std::ofstream(root / "textures" / "no_extension").put('x');
        const auto scan = [&](const char* name) { return ExistAseFile((root / name / "*.*").string().c_str()); };
        // The previous scanner left "smd" on the stack after visiting models,
        // then read it for the dot-directory entries in the texture folder.
        for (int i = 0; i < 1000; ++i)
        {
            if (!scan("models") || scan("textures") || scan("empty") || scan("missing"))
                throw std::runtime_error("Effect directory classification depends on previous scan or directory entries");
        }
        fs::remove(root / "models" / "effect.SMD");
        std::ofstream(root / "models" / "effect.AsE").put('x');
        if (!scan("models")) throw std::runtime_error("ASE extension was not recognized");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
