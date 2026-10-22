#pragma once

#include "platform/Types.h"

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <strings.h>
#include <thread>

using LPSTR = char*;
using LPCSTR = const char*;
using LPVOID = void*;
using LPCVOID = const void*;
using HDC = void*;
using HGDIOBJ = void*;
using HBITMAP = void*;
using COLORREF = std::uint32_t;

struct PristonWin32Handle;
using HANDLE = PristonWin32Handle*;
using HFILE = HANDLE;

struct POINT { LONG x; LONG y; };
struct RECT { LONG left; LONG top; LONG right; LONG bottom; };
struct LARGE_INTEGER { std::int64_t QuadPart; };
struct FILETIME { std::uint64_t value; };
struct WIN32_FILE_ATTRIBUTE_DATA { FILETIME ftLastWriteTime; };
struct WIN32_FIND_DATA
{
    DWORD dwFileAttributes;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    FILETIME ftLastWriteTime;
    char cFileName[260];
};
struct CRITICAL_SECTION { std::recursive_mutex mutex; };

struct BITMAPCOREHEADER
{
    DWORD bcSize;
    WORD bcWidth;
    WORD bcHeight;
    WORD bcPlanes;
    WORD bcBitCount;
};
struct BITMAPINFOHEADER
{
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
};
struct RGBTRIPLE { BYTE rgbtBlue; BYTE rgbtGreen; BYTE rgbtRed; };
struct RGBQUAD { BYTE rgbBlue; BYTE rgbGreen; BYTE rgbRed; BYTE rgbReserved; };

#define INVALID_HANDLE_VALUE reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-1))
inline constexpr DWORD GENERIC_READ = 0x80000000u;
inline constexpr DWORD GENERIC_WRITE = 0x40000000u;
inline constexpr DWORD FILE_SHARE_READ = 0x00000001u;
inline constexpr DWORD FILE_SHARE_WRITE = 0x00000002u;
inline constexpr DWORD OPEN_EXISTING = 3u;
inline constexpr DWORD OPEN_ALWAYS = 4u;
inline constexpr DWORD CREATE_ALWAYS = 2u;
inline constexpr DWORD FILE_ATTRIBUTE_DIRECTORY = 0x00000010u;
inline constexpr DWORD FILE_ATTRIBUTE_NORMAL = 0x00000080u;
inline constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xffffffffu;
inline constexpr DWORD FILE_BEGIN = SEEK_SET;
inline constexpr DWORD FILE_CURRENT = SEEK_CUR;
inline constexpr DWORD FILE_END = SEEK_END;
inline constexpr int GetFileExInfoStandard = 0;
inline constexpr HRESULT S_OK = 0;
inline constexpr HRESULT E_FAIL = static_cast<HRESULT>(0x80004005u);
inline constexpr HRESULT E_INVALIDARG = static_cast<HRESULT>(0x80070057u);

FILE* PristonPlatformFopen(const char* path, const char* mode);
HANDLE CreateFileA(const char* path, DWORD desiredAccess, DWORD shareMode,
    void* security, DWORD creationDisposition, DWORD attributes, void* templateFile);
BOOL CloseHandle(HANDLE handle);
BOOL ReadFile(HANDLE handle, void* buffer, DWORD bytesToRead, DWORD* bytesRead, void* overlapped);
BOOL WriteFile(HANDLE handle, const void* buffer, DWORD bytesToWrite, DWORD* bytesWritten, void* overlapped);
DWORD GetFileSize(HANDLE handle, void* highSize);
BOOL SetFilePointerEx(HANDLE handle, LARGE_INTEGER distance, LARGE_INTEGER* newPointer, DWORD moveMethod);
DWORD SetFilePointer(HANDLE handle, LONG distance, LONG* highDistance, DWORD moveMethod);
BOOL GetFileAttributesExA(const char* path, int level, WIN32_FILE_ATTRIBUTE_DATA* data);
DWORD GetFileAttributesA(const char* path);
HANDLE FindFirstFile(const char* path, WIN32_FIND_DATA* data);
BOOL FindNextFile(HANDLE handle, WIN32_FIND_DATA* data);
BOOL FindClose(HANDLE handle);
HFILE _lcreat(const char* path, int attribute);
UINT _lwrite(HFILE handle, LPSTR buffer, UINT bytes);
int _lclose(HFILE handle);

#define CreateFile CreateFileA

inline void InitializeCriticalSection(CRITICAL_SECTION*) {}
inline void DeleteCriticalSection(CRITICAL_SECTION*) {}
inline void EnterCriticalSection(CRITICAL_SECTION* section) { section->mutex.lock(); }
inline void LeaveCriticalSection(CRITICAL_SECTION* section) { section->mutex.unlock(); }

inline DWORD GetTickCount()
{
    return static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
inline DWORD GetCurrentTime() { return GetTickCount(); }
inline void Sleep(DWORD milliseconds) { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }

inline int fopen_s(FILE** file, const char* path, const char* mode)
{
    if(!file)
        return E_INVALIDARG;
    *file = PristonPlatformFopen(path, mode);
    return *file ? 0 : 1;
}
inline int CompareFileTime(const FILETIME* left, const FILETIME* right)
{
    return left->value < right->value ? -1 : left->value > right->value ? 1 : 0;
}

inline int strcpy_s(char* destination, std::size_t size, const char* source)
{
    if(!destination || !source || size == 0)
        return E_INVALIDARG;
    const std::size_t sourceLength = std::strlen(source);
    const std::size_t count = std::min(size - 1, sourceLength);
    std::memcpy(destination, source, count);
    destination[count] = 0;
    return count == sourceLength ? 0 : 1;
}
template<std::size_t Size>
inline int strcpy_s(char (&destination)[Size], const char* source)
{
    return strcpy_s(destination, Size, source);
}
inline int strcat_s(char* destination, std::size_t size, const char* source)
{
    if(!destination || !source || size == 0)
        return E_INVALIDARG;
    const std::size_t used = strnlen(destination, size);
    return used == size ? E_INVALIDARG : strcpy_s(destination + used, size - used, source);
}
template<std::size_t Size>
inline int strcat_s(char (&destination)[Size], const char* source)
{
    return strcat_s(destination, Size, source);
}
template<std::size_t Size, typename... Args>
inline int sprintf_s(char (&destination)[Size], const char* format, Args... args)
{
    return std::snprintf(destination, Size, format, args...);
}
template<typename... Args>
inline int sprintf_s(char* destination, std::size_t size, const char* format, Args... args)
{
    return std::snprintf(destination, size, format, args...);
}

// Copies at most size - 1 characters and always terminates, as Win32 does.
inline char* lstrcpyn(char* destination, const char* source, int size)
{
    if(!destination || size <= 0)
        return destination;
    std::size_t length = 0;
    while(length + 1 < static_cast<std::size_t>(size) && source[length])
        ++length;
    std::memcpy(destination, source, length);
    destination[length] = '\0';
    return destination;
}

#define ZeroMemory(destination, size) std::memset((destination), 0, (size))
#define CopyMemory(destination, source, size) std::memcpy((destination), (source), (size))
#define _fseeki64 fseeko
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define stricmp strcasecmp
#define lstrcmp std::strcmp
#define lstrcmpi strcasecmp
#define lstrlen std::strlen
#define lstrcpy std::strcpy
#define lstrcat std::strcat
#define wsprintf std::sprintf
#define FAILED(result) (static_cast<HRESULT>(result) < 0)
#define SUCCEEDED(result) (static_cast<HRESULT>(result) >= 0)

// Legacy game code opens asset names with Windows separators and casing.  Keep
// those call sites intact and route them through the same resolver used by the
// Win32 file compatibility functions.
#define fopen(path, mode) PristonPlatformFopen((path), (mode))
