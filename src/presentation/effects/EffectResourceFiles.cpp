#include "presentation/effects/EffectResourceFiles.h"

#include "platform/Platform.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include <cstring>

bool ExistAseFile(const char* directoryPattern)
{
    WIN32_FIND_DATA entry{};
    const HANDLE search = FindFirstFile(directoryPattern, &entry);
    if (search == INVALID_HANDLE_VALUE)
        return false;

    bool found = false;
    do
    {
        // In particular, '.' and '..' have no usable extension. Never let
        // stale stack bytes from a previous directory classify this one.
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        const char* extension = std::strrchr(entry.cFileName, '.');
        if (extension && (_stricmp(extension, ".ase") == 0 || _stricmp(extension, ".smd") == 0))
        {
            found = true;
            break;
        }
    } while (FindNextFile(search, &entry));
    FindClose(search);
    return found;
}
