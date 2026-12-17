#include "platform/ProfileCache.h"

#include "platform/FileSystem.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
struct Entry
{
    std::string section;
    std::string key;
    std::string value;
};

using Document = std::vector<Entry>;

std::string Trim(const std::string& value)
{
    std::size_t first = 0;
    while (first < value.size() && std::isspace(static_cast<unsigned char>(value[first])))
        ++first;
    std::size_t last = value.size();
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1])))
        --last;
    return value.substr(first, last - first);
}

std::string Folded(std::string value)
{
    for (char& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

std::shared_ptr<const Document> Parse(const std::string& path)
{
    auto document = std::make_shared<Document>();
    std::ifstream input(path, std::ios::binary);
    std::string section;
    std::string raw;
    while (std::getline(input, raw))
    {
        if (!raw.empty() && raw.back() == '\r')
            raw.pop_back();
        const std::string trimmed = Trim(raw);
        if (trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']')
        {
            section = Folded(Trim(trimmed.substr(1, trimmed.size() - 2)));
            continue;
        }
        if (trimmed.empty() || trimmed.front() == ';' || trimmed.front() == '#')
            continue;
        const std::size_t equals = raw.find('=');
        if (equals == std::string::npos)
            continue;
        std::string key = Trim(raw.substr(0, equals));
        if (key.empty())
            continue;
        document->push_back({section, Folded(std::move(key)), Trim(raw.substr(equals + 1))});
    }
    return document;
}

std::shared_ptr<const Document> Load(const char* fileName)
{
    static std::mutex lock;
    static std::unordered_map<std::string, std::shared_ptr<const Document>> documents;
    const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
    {
        std::lock_guard<std::mutex> guard(lock);
        const auto found = documents.find(path);
        if (found != documents.end())
            return found->second;
    }
    auto document = Parse(path);
    std::lock_guard<std::mutex> guard(lock);
    return documents.emplace(path, std::move(document)).first->second;
}

DWORD CopyValue(const std::string& source, char* destination, DWORD capacity)
{
    if (!destination || capacity == 0)
        return 0;
    const std::size_t count = std::min<std::size_t>(source.size(), capacity - 1);
    std::copy_n(source.data(), count, destination);
    destination[count] = '\0';
    return static_cast<DWORD>(count);
}
} // namespace

DWORD CachedProfileString(const char* section, const char* key, const char* defaultValue, char* value, DWORD capacity,
                          const char* fileName)
{
    if (fileName && section && key)
    {
        const std::string wantedSection = Folded(section);
        const std::string wantedKey = Folded(key);
        for (const Entry& entry : *Load(fileName))
        {
            if (entry.section == wantedSection && entry.key == wantedKey)
                return CopyValue(entry.value, value, capacity);
        }
    }
    return CopyValue(defaultValue ? Trim(defaultValue) : std::string(), value, capacity);
}

UINT CachedProfileInt(const char* section, const char* key, int defaultValue, const char* fileName)
{
    char text[64] = {};
    if (!CachedProfileString(section, key, "", text, sizeof(text), fileName) || !text[0])
        return static_cast<UINT>(defaultValue);
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(text, &end, 10);
    if (errno != 0 || end == text)
        return static_cast<UINT>(defaultValue);
    return static_cast<UINT>(parsed);
}
