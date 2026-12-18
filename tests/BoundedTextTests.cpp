#include "core/text/BoundedText.h"

#include <cstdio>
#include <cstring>

namespace
{
int failures = 0;

void Check(bool ok, const char *message)
{
    if (!ok)
    {
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}
} // namespace

// The bounded copies that replace lstrcpy, lstrcat and wsprintf in the server: they cut at the array's size, always
// end the text, and say when they cut.
int main()
{
    using namespace Priston::Text;
    char id[8];
    std::memset(id, 'x', sizeof(id));
    Check(Copy(id, "short") && std::strcmp(id, "short") == 0, "a text that fits was not copied whole");
    Check(!Copy(id, "much-too-long") && std::strcmp(id, "much-to") == 0, "a long text was not cut at the array");
    Check(Copy(id, nullptr) && id[0] == 0, "a null source did not leave an empty text");

    char path[12] = "ab";
    Check(Append(path, "cdef") && std::strcmp(path, "abcdef") == 0, "a text that fits was not appended");
    Check(!Append(path, "ghijklmn") && std::strcmp(path, "abcdefghijk") == 0, "an append was not cut at the array");
    char full[4] = {'a', 'b', 'c', 'd'};
    Check(!Append(full, "e") && full[3] == 0, "an unterminated array was not ended");

    char line[16];
    std::snprintf(line, Capacity(line), "%s-%d", "player", 123456789);
    Check(std::strcmp(line, "player-12345678") == 0 && Capacity(line) == 16, "a formatted text was not cut at the array");

    char name[10] = "abc";
    Check(!CopyBounded(name + 1, sizeof(name) - 1, "longer-than-nine") && std::strcmp(name, "alonger-t") == 0,
        "an offset copy was not cut at the array's end");
    if (failures)
        return 1;
    std::puts("Bounded copies cut at the array and always end the text.");
    return 0;
}
