#pragma once

// The original client is an ANSI/MBCS application. Keep the TCHAR contract
// narrow on portable builds so its asset names and persisted text remain byte
// compatible with the Windows build.

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <strings.h>

using TCHAR = char;
using LPTSTR = char*;
using LPCTSTR = const char*;

#define _T(value) value
#define TEXT(value) value

#define _tcslen std::strlen
#define _tcscpy std::strcpy
#define _tcscat std::strcat
#define _tcscmp std::strcmp
#define _tcsicmp strcasecmp
#define _tcscoll std::strcoll
#define _tcschr std::strchr
#define _tcspbrk std::strpbrk
#define _tcsrchr std::strrchr
#define _tcsstr std::strstr
#define _tcsspn std::strspn
#define _tcscspn std::strcspn
#define _tcsinc(value) ((value) + 1)
#define _tclen(value) 1
#define _istdigit(value) std::isdigit(static_cast<unsigned char>(value))
#define _ttoi std::atoi
#define _stprintf std::sprintf
#define _vstprintf std::vsprintf

inline char* _tcsrev(char* value)
{
    if (value) std::reverse(value, value + std::strlen(value));
    return value;
}
