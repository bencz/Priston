#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "presentation/audio/effectsnd.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok)
        throw std::runtime_error(message);
}

std::string Lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

const std::string MONSTER_FOLDER = "wav\\effects\\monster\\";
// The Land of Nurwn's monsters keep their sounds in wav\Effects\<name>\.
const std::string NURWN_FOLDER = "wav\\effects\\";

// The codes a monster's sound folder plays for (a folder may serve several).
std::set<DWORD> FolderCodes(const std::string &name)
{
    std::set<DWORD> codes;
    for (int index = 0; index < snFIND_EFFECT_MAX; ++index)
    {
        const std::string folder = Lower(snFindEffects[index].lpStringCode);
        if (folder == MONSTER_FOLDER + Lower(name) + "\\" || folder == NURWN_FOLDER + Lower(name) + "\\")
            codes.insert(snFindEffects[index].CharSoundCode);
    }
    return codes;
}

// The word after a monster definition's last sound key line, as the server reads it.
std::string SoundName(const std::string &text)
{
    std::string name;
    size_t last = 0;
    for (const std::string key : {"*\xC8\xBF\xB0\xFA\xC0\xBD", "*\xBC\xD2\xB8\xAE"})
    {
        for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + 1))
        {
            const size_t after = at + key.size();
            if ((at > 0 && text[at - 1] != '\n') || after >= text.size() || (text[after] != ' ' && text[after] != '\t'))
                continue;
            const size_t begin = text.find_first_not_of(" \t\"", after);
            const size_t end = text.find_first_of(" \t\r\n\"", begin);
            if (begin != std::string::npos && begin < end && at >= last)
            {
                name = text.substr(begin, end - begin);
                last = at;
            }
        }
    }
    return name;
}
} // namespace

int RunMonsterSoundTests()
{
    std::set<DWORD> codes;
    for (int index = 0; index < snFIND_EFFECT_MAX; ++index)
    {
        const std::string folder = Lower(snFindEffects[index].lpStringCode);
        if (folder.rfind(MONSTER_FOLDER, 0) == 0 || snFindEffects[index].CharSoundCode >= snCHAR_SOUND_ACERO)
            Require(codes.insert(snFindEffects[index].CharSoundCode).second, "a monster code has two folders: " + folder);
    }
    Require(CharSoundCodeOfName("Dey") == snCHAR_SOUND_DEY && FolderCodes("Dey") == std::set<DWORD>{snCHAR_SOUND_DEY},
        "Sea of Abyss's Dey has no sound");
    Require(CharSoundCodeOfName("FlameMaiden") == snCHAR_SOUND_FLAMEMAIDEN, "Flame Maiden has no sound");
    const std::pair<const char *, DWORD> nurwn[] = {{"Deius", snCHAR_SOUND_DEIUS}, {"Grangium", snCHAR_SOUND_GRANGIUM},
        {"Oblanko", snCHAR_SOUND_OBLANKO}, {"Raeda", snCHAR_SOUND_RAEDA}, {"Roblanko", snCHAR_SOUND_ROBLANKO},
        {"Sylers", snCHAR_SOUND_SYLERS}, {"Tees", snCHAR_SOUND_TEES}, {"Toos", snCHAR_SOUND_TOOS}};
    for (const auto &[name, code] : nurwn)
        Require(CharSoundCodeOfName(name) == code && FolderCodes(name) == std::set<DWORD>{code},
            std::string("the Land of Nurwn's ") + name + " has no sound");

    // Every original monster whose sound name has a folder plays that folder's sounds; a name without one keeps a code
    // of its own or names no sound files at all.
    const std::set<std::string> silent = {"furia", "khandoor", "lizarddoor", "lucifer", "maplefairy", "mapletree", "sakura",
                                          "soldier_d"};
    int checked = 0;
    for (const auto &entry : std::filesystem::directory_iterator("../Server/GameServer/Monster"))
    {
        if (Lower(entry.path().extension().string()) != ".inf")
            continue;
        std::ifstream file(entry.path(), std::ios::binary);
        const std::string name = SoundName(std::string(std::istreambuf_iterator<char>(file), {}));
        if (name.empty())
            continue;
        const DWORD code = CharSoundCodeOfName(name.c_str());
        if (const std::set<DWORD> folder = FolderCodes(name); !folder.empty())
            Require(folder.count(code), entry.path().filename().string() + ": " + name + " does not play its folder");
        else
            Require(code || silent.count(Lower(name)), entry.path().filename().string() + ": " + name + " has no sound");
        ++checked;
    }
    Require(checked > 600, "the monster definitions were not read: " + std::to_string(checked));
    std::cout << "Monster sounds: " << checked << " definitions play their folders.\n";
    return 0;
}
