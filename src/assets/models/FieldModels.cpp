#include "assets/models/FieldModels.h"

#include "assets/models/PatternCache.h"
#include "core/diagnostics/Log.h"

#include <algorithm>
#include <cctype>
#include <deque>
#include <fstream>
#include <future>
#include <set>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace Priston::Assets
{
namespace
{
constexpr std::size_t kPreloadedFields = 2;

struct PreloadedField
{
    std::string key;
    std::vector<std::shared_future<std::shared_ptr<const CharacterModel>>> models;
};

struct State
{
    std::filesystem::path directory;
    // Models already recorded for each field, by lower-case name.
    std::unordered_map<std::string, std::set<std::string>> noted;
    std::deque<PreloadedField> preloaded;
};

State &FieldState()
{
    static State state;
    return state;
}

std::string Lower(std::string text)
{
    for (auto &c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// A field's stage path as a file name: lower case, separators and other punctuation as '_'.
std::string FieldKey(const char *field)
{
    std::string key = Lower(field ? field : "");
    for (auto &c : key)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '.')
            c = '_';
    return key;
}

std::filesystem::path Directory()
{
    auto &state = FieldState();
    if (state.directory.empty())
        state.directory = std::filesystem::current_path() / "cache" / "field-models";
    return state.directory;
}

std::filesystem::path FieldFile(const std::string &key)
{
    return Directory() / (key + ".txt");
}

std::set<std::string> &Noted(const std::string &key)
{
    auto &state = FieldState();
    const auto found = state.noted.find(key);
    if (found != state.noted.end())
        return found->second;
    auto &names = state.noted[key];
    std::ifstream file(FieldFile(key));
    for (std::string line; std::getline(file, line);)
        if (!line.empty())
            names.insert(Lower(line));
    return names;
}

void Release(PreloadedField &field)
{
    for (auto &model : field.models)
    {
        if (!model.valid() || model.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            continue;
        try { RetireCharacterModel(model.get()); }
        catch (const std::exception &) {}
    }
    field.models.clear();
}
} // namespace

void SetFieldModelDirectory(const std::filesystem::path &directory)
{
    auto &state = FieldState();
    state.directory = directory;
    state.noted.clear();
}

void NoteFieldModel(const char *field, const char *model)
{
    if (!field || !field[0] || !model || !model[0])
        return;
    const auto key = FieldKey(field);
    auto &names = Noted(key);
    if (!names.insert(Lower(model)).second)
        return;
    std::error_code error;
    std::filesystem::create_directories(Directory(), error);
    std::ofstream file(FieldFile(key), std::ios::app);
    file << model << '\n';
    if (!file)
        Log::getInstance()->output(LOG_ERROR, "Field model list cannot be written: %s", FieldFile(key).u8string().c_str());
}

void PreloadFieldModels(const char *field)
{
    if (!field || !field[0])
        return;
    auto &state = FieldState();
    const auto key = FieldKey(field);
    for (const auto &preloaded : state.preloaded)
        if (preloaded.key == key)
            return;
    PreloadedField preloading{key, {}};
    std::ifstream file(FieldFile(key));
    for (std::string line; std::getline(file, line);)
    {
        if (line.empty())
            continue;
        try { preloading.models.push_back(PreloadCharacterModel(line.c_str())); }
        catch (const std::exception &error)
        {
            Log::getInstance()->output(LOG_ERROR, "Field model preload failed: %s: %s", line.c_str(), error.what());
        }
    }
    state.preloaded.push_back(std::move(preloading));
    while (state.preloaded.size() > kPreloadedFields)
    {
        Release(state.preloaded.front());
        state.preloaded.pop_front();
    }
}

void ClearFieldModels()
{
    auto &state = FieldState();
    for (auto &field : state.preloaded)
        for (auto &model : field.models)
            if (model.valid())
                model.wait();
    state.preloaded.clear();
}
} // namespace Priston::Assets
