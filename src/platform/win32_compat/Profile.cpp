#include "platform/win32_compat/windows.h"

#include "platform/Platform.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace
{
struct IniLine
{
    std::string text;
    std::string section;
    std::string key;
    std::string value;
    bool sectionLine = false;
    bool keyLine = false;
};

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

bool SameName(const std::string& left, const char* right)
{
    if (!right || left.size() != std::char_traits<char>::length(right))
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
    {
        const unsigned char a = static_cast<unsigned char>(left[index]);
        const unsigned char b = static_cast<unsigned char>(right[index]);
        if (std::tolower(a) != std::tolower(b))
            return false;
    }
    return true;
}

std::vector<IniLine> ReadDocument(const char* fileName)
{
    std::vector<IniLine> lines;
    if (!fileName)
        return lines;

    const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
    std::ifstream input(path, std::ios::binary);
    std::string activeSection;
    std::string raw;
    while (std::getline(input, raw))
    {
        if (!raw.empty() && raw.back() == '\r')
            raw.pop_back();

        IniLine line;
        line.text = raw;
        const std::string trimmed = Trim(raw);
        if (trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']')
        {
            activeSection = Trim(trimmed.substr(1, trimmed.size() - 2));
            line.section = activeSection;
            line.sectionLine = true;
        }
        else if (!trimmed.empty() && trimmed.front() != ';' && trimmed.front() != '#')
        {
            const std::size_t equals = raw.find('=');
            if (equals != std::string::npos)
            {
                line.section = activeSection;
                line.key = Trim(raw.substr(0, equals));
                line.value = Trim(raw.substr(equals + 1));
                line.keyLine = !line.key.empty();
            }
        }
        lines.push_back(std::move(line));
    }
    return lines;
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

DWORD CopyEnumeration(const std::vector<std::string>& values, char* destination, DWORD capacity)
{
    if (!destination || capacity == 0)
        return 0;
    DWORD used = 0;
    for (const std::string& value : values)
    {
        if (used + value.size() + 2 > capacity)
            break;
        std::copy(value.begin(), value.end(), destination + used);
        used += static_cast<DWORD>(value.size());
        destination[used++] = '\0';
    }
    if (used < capacity)
        destination[used] = '\0';
    else
        destination[capacity - 1] = '\0';
    return used;
}

bool WriteDocument(const char* fileName, const std::vector<IniLine>& lines)
{
    if (!fileName)
        return false;
    const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
    const std::string temporary = path + ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output)
            return false;
        for (const IniLine& line : lines)
            output << line.text << "\r\n";
        if (!output)
            return false;
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0)
    {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}
}

DWORD GetPrivateProfileString(const char* section, const char* key, const char* defaultValue,
                              char* value, DWORD capacity, const char* fileName)
{
    const std::vector<IniLine> lines = ReadDocument(fileName);
    if (!section)
    {
        std::vector<std::string> sections;
        for (const IniLine& line : lines)
        {
            if (line.sectionLine && std::find(sections.begin(), sections.end(), line.section) == sections.end())
                sections.push_back(line.section);
        }
        return CopyEnumeration(sections, value, capacity);
    }
    if (!key)
    {
        std::vector<std::string> keys;
        for (const IniLine& line : lines)
        {
            if (line.keyLine && SameName(line.section, section))
                keys.push_back(line.key);
        }
        return CopyEnumeration(keys, value, capacity);
    }
    for (const IniLine& line : lines)
    {
        if (line.keyLine && SameName(line.section, section) && SameName(line.key, key))
            return CopyValue(line.value, value, capacity);
    }
    return CopyValue(defaultValue ? Trim(defaultValue) : std::string(), value, capacity);
}

UINT GetPrivateProfileInt(const char* section, const char* key, int defaultValue, const char* fileName)
{
    char text[64] = {};
    if (!GetPrivateProfileString(section, key, "", text, sizeof(text), fileName) || !text[0])
        return static_cast<UINT>(defaultValue);
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(text, &end, 10);
    if (errno != 0 || end == text)
        return static_cast<UINT>(defaultValue);
    return static_cast<UINT>(parsed);
}

BOOL WritePrivateProfileString(const char* section, const char* key, const char* value, const char* fileName)
{
    if (!fileName)
        return FALSE;
    if (!section)
        return TRUE; // Win32 uses this form only to flush its profile cache.

    std::vector<IniLine> lines = ReadDocument(fileName);
    std::size_t sectionBegin = lines.size();
    std::size_t sectionEnd = lines.size();
    for (std::size_t index = 0; index < lines.size(); ++index)
    {
        if (!lines[index].sectionLine)
            continue;
        if (sectionBegin != lines.size())
        {
            sectionEnd = index;
            break;
        }
        if (SameName(lines[index].section, section))
            sectionBegin = index;
    }

    if (!key)
    {
        if (sectionBegin == lines.size())
            return TRUE;
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(sectionBegin),
                    lines.begin() + static_cast<std::ptrdiff_t>(sectionEnd));
        return WriteDocument(fileName, lines) ? TRUE : FALSE;
    }

    if (sectionBegin != lines.size())
    {
        for (std::size_t index = sectionBegin + 1; index < sectionEnd; ++index)
        {
            if (!lines[index].keyLine || !SameName(lines[index].key, key))
                continue;
            if (!value)
                lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(index));
            else
                lines[index].text = std::string(key) + "=" + value;
            return WriteDocument(fileName, lines) ? TRUE : FALSE;
        }
    }
    if (!value)
        return TRUE;

    IniLine added;
    added.text = std::string(key) + "=" + value;
    if (sectionBegin == lines.size())
    {
        if (!lines.empty() && !lines.back().text.empty())
            lines.push_back(IniLine{});
        IniLine heading;
        heading.text = std::string("[") + section + "]";
        lines.push_back(std::move(heading));
        lines.push_back(std::move(added));
    }
    else
    {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(sectionEnd), std::move(added));
    }
    return WriteDocument(fileName, lines) ? TRUE : FALSE;
}
