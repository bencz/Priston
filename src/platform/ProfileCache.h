#pragma once

#include "platform/Types.h"

// Reads INI values as GetPrivateProfileString and GetPrivateProfileInt do, with the portable reader's rules
// (case-insensitive section and key, trimmed values, ';' and '#' comment lines, the first matching key), parsing each
// file once per process. For data files that do not change while the game runs, such as the effect definitions.
DWORD CachedProfileString(const char* section, const char* key, const char* defaultValue, char* value, DWORD capacity,
                          const char* fileName);
UINT CachedProfileInt(const char* section, const char* key, int defaultValue, const char* fileName);
