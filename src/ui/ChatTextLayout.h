#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace Priston::Ui
{
// Wrap at the width of the font that will actually draw the text. The byte
// limit also keeps each line inside the legacy chat bubble's 64-byte rows.
template <typename Measure>
std::vector<std::string> WrapChatText(const char* text, int maxPixels,
                                     std::size_t maxLines, std::size_t maxLineBytes,
                                     Measure measure)
{
    std::vector<std::string> lines;
    if (!text || maxPixels <= 0 || maxLines == 0 || maxLineBytes == 0)
        return lines;

    const std::string source(text);
    std::size_t pos = 0;
    while (pos < source.size() && lines.size() < maxLines)
    {
        const std::size_t newline = source.find_first_of("\r\n", pos);
        const std::size_t end = newline == std::string::npos ? source.size() : newline;
        if (end == pos)
        {
            lines.emplace_back();
            pos = end + 1;
            if (source[end] == '\r' && pos < source.size() && source[pos] == '\n')
                ++pos;
            continue;
        }

        const std::size_t limit = std::min(end - pos, maxLineBytes);
        std::size_t low = 0;
        std::size_t high = limit;
        while (low < high)
        {
            const std::size_t mid = low + (high - low + 1) / 2;
            if (measure(source.data() + pos, static_cast<int>(mid)) <= maxPixels)
                low = mid;
            else
                high = mid - 1;
        }
        std::size_t count = std::max<std::size_t>(1, low);
        // Never cut a UTF-8 code point in the middle when chat contains one.
        if (pos + count < end)
            while (count > 1 && (static_cast<unsigned char>(source[pos + count]) & 0xc0) == 0x80)
                --count;

        if (count < end - pos)
        {
            const std::size_t space = source.rfind(' ', pos + count - 1);
            if (space != std::string::npos && space > pos && space < pos + count)
                count = space - pos;
        }

        std::string line = source.substr(pos, count);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        lines.push_back(std::move(line));
        pos += count;
        while (pos < end && (source[pos] == ' ' || source[pos] == '\t'))
            ++pos;
        if (pos == end && newline != std::string::npos)
        {
            ++pos;
            if (source[newline] == '\r' && pos < source.size() && source[pos] == '\n')
                ++pos;
        }
    }
    return lines;
}
}
