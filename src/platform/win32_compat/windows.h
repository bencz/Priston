#pragma once

// Win32 source compatibility for the original client. Implementations live in
// the SDL client host; gameplay code only sees the stable message/window API.
#include "platform/Platform.h"

#include <chrono>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <limits>
#include <unistd.h>

struct SDL_Window;

using HWND = SDL_Window*;
using HINSTANCE = void*;
using HMENU = void*;
using HICON = void*;
using HCURSOR = void*;
using HBRUSH = void*;
using HGDIOBJ = void*;
using HFONT = void*;
using HBITMAP = void*;
using HPEN = void*;
using HKEY = void*;
using HGLOBAL = void*;
using HPSTR = char*;
using LPVOID = void*;
using LPCVOID = const void*;
using LPCSTR = const char*;
using LPCTSTR = const char*;
using LPCWSTR = const wchar_t*;
using LPWSTR = wchar_t*;
using WCHAR = wchar_t;
using OLECHAR = wchar_t;
using BSTR = OLECHAR*;
using LPARAM = std::intptr_t;
using WPARAM = std::uintptr_t;
using LRESULT = std::intptr_t;
using LONG = std::int32_t;
using ULONG = std::uint32_t;
using ATOM = std::uint16_t;
using COLORREF = std::uint32_t;
using LPRECT = RECT*;
using LPCRECT = const RECT*;

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef WINBASEAPI
#define WINBASEAPI
#endif
#ifndef FAR
#define FAR
#endif
#ifndef __cdecl
#define __cdecl
#endif
#ifndef __declspec
#define __declspec(attribute)
#endif

constexpr UINT GMEM_FIXED = 0x0000;
constexpr UINT GMEM_ZEROINIT = 0x0040;
constexpr UINT GPTR = GMEM_FIXED | GMEM_ZEROINIT;
constexpr UINT GHND = 0x0042;

inline HGLOBAL GlobalAlloc(UINT flags, std::size_t size)
{
    return (flags & GMEM_ZEROINIT) ? std::calloc(1, size) : std::malloc(size);
}

inline HGLOBAL GlobalFree(HGLOBAL memory)
{
    std::free(memory);
    return nullptr;
}

#define GlobalAllocPtr(flags, size) GlobalAlloc((flags), (size))
#define GlobalFreePtr(memory) (GlobalFree((memory)) == nullptr)

#include "platform/win32_compat/Winsock.h"

using WNDPROC = LRESULT (CALLBACK*)(HWND, UINT, WPARAM, LPARAM);
using LPTHREAD_START_ROUTINE = DWORD (WINAPI*)(LPVOID);

struct WNDCLASS
{
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    const char* lpszMenuName;
    const char* lpszClassName;
};

struct MSG
{
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
};

struct PAINTSTRUCT
{
    HDC hdc;
    BOOL erase;
    RECT paint;
};

struct SIZE
{
    LONG cx;
    LONG cy;
};

struct SYSTEMTIME
{
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
};

inline void GetLocalTime(SYSTEMTIME* result)
{
    if (!result)
        return;
    const auto now = std::chrono::system_clock::now();
    const std::time_t clock = std::chrono::system_clock::to_time_t(now);
    std::tm local = {};
    localtime_r(&clock, &local);
    result->wYear = static_cast<WORD>(local.tm_year + 1900);
    result->wMonth = static_cast<WORD>(local.tm_mon + 1);
    result->wDayOfWeek = static_cast<WORD>(local.tm_wday);
    result->wDay = static_cast<WORD>(local.tm_mday);
    result->wHour = static_cast<WORD>(local.tm_hour);
    result->wMinute = static_cast<WORD>(local.tm_min);
    result->wSecond = static_cast<WORD>(local.tm_sec);
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch());
    result->wMilliseconds = static_cast<WORD>(milliseconds.count() % 1000);
}

struct TEXTMETRIC
{
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    char tmFirstChar;
    char tmLastChar;
    char tmDefaultChar;
    char tmBreakChar;
    BYTE tmItalic;
    BYTE tmUnderlined;
    BYTE tmStruckOut;
    BYTE tmPitchAndFamily;
    BYTE tmCharSet;
};

#define LOWORD(value) static_cast<WORD>(static_cast<std::uintptr_t>(value) & 0xffffu)
#define HIWORD(value) static_cast<WORD>((static_cast<std::uintptr_t>(value) >> 16u) & 0xffffu)
#define MAKELPARAM(low, high) static_cast<LPARAM>((static_cast<std::uint32_t>(static_cast<WORD>(low))) | (static_cast<std::uint32_t>(static_cast<WORD>(high)) << 16u))
#define MAKEINTRESOURCE(value) reinterpret_cast<const char*>(static_cast<std::uintptr_t>(value))
#define RGB(r, g, b) (static_cast<COLORREF>((static_cast<BYTE>(r)) | (static_cast<WORD>(static_cast<BYTE>(g)) << 8u) | (static_cast<DWORD>(static_cast<BYTE>(b)) << 16u)))
#ifndef FAILED
#define FAILED(result) (static_cast<HRESULT>(result) < 0)
#endif
#ifndef SUCCEEDED
#define SUCCEEDED(result) (static_cast<HRESULT>(result) >= 0)
#endif

inline int GET_X_LPARAM(LPARAM value) { return static_cast<std::int16_t>(LOWORD(value)); }
inline int GET_Y_LPARAM(LPARAM value) { return static_cast<std::int16_t>(HIWORD(value)); }

constexpr UINT WM_NULL = 0x0000;
constexpr UINT WM_CREATE = 0x0001;
constexpr UINT WM_DESTROY = 0x0002;
constexpr UINT WM_MOVE = 0x0003;
constexpr UINT WM_SIZE = 0x0005;
constexpr UINT WM_ACTIVATE = 0x0006;
constexpr UINT WM_SETFOCUS = 0x0007;
constexpr UINT WM_KILLFOCUS = 0x0008;
constexpr UINT WM_PAINT = 0x000f;
constexpr UINT WM_CLOSE = 0x0010;
constexpr UINT WM_QUIT = 0x0012;
constexpr UINT WM_ERASEBKGND = 0x0014;
constexpr UINT WM_SETCURSOR = 0x0020;
constexpr UINT WM_GETMINMAXINFO = 0x0024;
constexpr UINT WM_NCACTIVATE = 0x0086;
constexpr UINT WM_KEYDOWN = 0x0100;
constexpr UINT WM_KEYUP = 0x0101;
constexpr UINT WM_CHAR = 0x0102;
constexpr UINT WM_SYSKEYDOWN = 0x0104;
constexpr UINT WM_SYSKEYUP = 0x0105;
constexpr UINT WM_SYSCHAR = 0x0106;
constexpr UINT WM_IME_COMPOSITION = 0x010f;
constexpr UINT WM_COMMAND = 0x0111;
constexpr UINT WM_TIMER = 0x0113;
constexpr UINT WM_IME_CHAR = 0x0286;
constexpr UINT WM_MOUSEMOVE = 0x0200;
constexpr UINT WM_LBUTTONDOWN = 0x0201;
constexpr UINT WM_LBUTTONUP = 0x0202;
constexpr UINT WM_LBUTTONDBLCLK = 0x0203;
constexpr UINT WM_RBUTTONDOWN = 0x0204;
constexpr UINT WM_RBUTTONUP = 0x0205;
constexpr UINT WM_RBUTTONDBLCLK = 0x0206;
constexpr UINT WM_MBUTTONDOWN = 0x0207;
constexpr UINT WM_MBUTTONUP = 0x0208;
constexpr UINT WM_MOUSEWHEEL = 0x020a;
constexpr UINT WM_USER = 0x0400;
constexpr UINT WM_APP = 0x8000;
constexpr UINT WM_INITDIALOG = 0x0110;

constexpr WPARAM SIZE_RESTORED = 0;
constexpr WPARAM SIZE_MINIMIZED = 1;
constexpr WPARAM SIZE_MAXIMIZED = 2;

constexpr UINT CS_VREDRAW = 0x0001;
constexpr UINT CS_HREDRAW = 0x0002;
constexpr UINT CS_DBLCLKS = 0x0008;
constexpr DWORD WS_OVERLAPPEDWINDOW = 0x00cf0000u;
constexpr DWORD WS_SYSMENU = 0x00080000u;
constexpr DWORD WS_MINIMIZEBOX = 0x00020000u;
constexpr DWORD WS_MINIMIZE = 0x20000000u;
constexpr DWORD WS_POPUP = 0x80000000u;
constexpr DWORD WS_VISIBLE = 0x10000000u;
constexpr DWORD WS_CHILD = 0x40000000u;
constexpr DWORD WS_BORDER = 0x00800000u;
constexpr DWORD WS_EX_TOPMOST = 0x00000008u;
constexpr DWORD ES_LEFT = 0x0000u;
constexpr DWORD ES_MULTILINE = 0x0004u;
constexpr DWORD ES_AUTOVSCROLL = 0x0040u;
constexpr DWORD ES_READONLY = 0x0800u;
constexpr DWORD ES_WANTRETURN = 0x1000u;
constexpr int CW_USEDEFAULT = static_cast<int>(0x80000000u);
constexpr int SW_HIDE = 0;
constexpr int SW_SHOWNORMAL = 1;
constexpr int SW_SHOW = 5;
constexpr int SW_RESTORE = 9;
constexpr UINT PM_REMOVE = 0x0001;
constexpr UINT MB_OK = 0x00000000u;
constexpr UINT MB_ICONSTOP = 0x00000010u;
constexpr UINT MB_ICONERROR = MB_ICONSTOP;
constexpr UINT MB_ICONWARNING = 0x00000030u;
constexpr UINT MB_ICONINFORMATION = 0x00000040u;
constexpr int IDOK = 1;
constexpr WORD WA_INACTIVE = 0;
constexpr int GWLP_WNDPROC = -4;
constexpr int GWL_WNDPROC = GWLP_WNDPROC;
constexpr UINT SWP_SHOWWINDOW = 0x0040;
constexpr UINT SWP_NOSIZE = 0x0001;
constexpr UINT SWP_NOMOVE = 0x0002;
constexpr UINT SWP_NOZORDER = 0x0004;
constexpr int COLOR_WINDOW = 5;
constexpr int WHITE_BRUSH = 0;
#define HWND_TOP reinterpret_cast<HWND>(static_cast<std::uintptr_t>(1))
#define IDC_ARROW MAKEINTRESOURCE(32512)
#define HKEY_LOCAL_MACHINE reinterpret_cast<HKEY>(static_cast<std::uintptr_t>(0x80000002u))

constexpr WPARAM MK_LBUTTON = 0x0001;
constexpr WPARAM MK_RBUTTON = 0x0002;
constexpr WPARAM MK_MBUTTON = 0x0010;

constexpr UINT EM_GETSEL = 0x00b0;
constexpr UINT EM_SETSEL = 0x00b1;
constexpr UINT EM_SETLIMITTEXT = 0x00c5;
constexpr UINT EM_GETLIMITTEXT = 0x00d5;

constexpr DWORD CREATE_SUSPENDED = 0x00000004u;
constexpr DWORD WAIT_OBJECT_0 = 0x00000000u;
constexpr DWORD WAIT_TIMEOUT = 0x00000102u;
constexpr DWORD WAIT_FAILED = 0xffffffffu;
constexpr DWORD INFINITE = 0xffffffffu;
constexpr DWORD STILL_ACTIVE = 259u;
constexpr int THREAD_PRIORITY_NORMAL = 0;
constexpr int THREAD_PRIORITY_ABOVE_NORMAL = 1;
constexpr int THREAD_PRIORITY_HIGHEST = 2;

// Portable text uses UTF-8 as its process encoding. This gives CP_ACP a
// deterministic meaning on Linux/macOS instead of depending on the process
// locale, while retaining the Win32 sizing and terminator contract.
constexpr UINT CP_ACP = 0;
constexpr UINT CP_UTF8 = 65001;
constexpr DWORD MB_ERR_INVALID_CHARS = 0x00000008u;
constexpr DWORD WC_ERR_INVALID_CHARS = 0x00000080u;

namespace Priston::Platform::Win32Compat
{
struct Utf8CodePoint
{
    std::uint32_t value;
    std::size_t length;
    bool valid;
};

inline Utf8CodePoint DecodeUtf8(const unsigned char* input, std::size_t remaining)
{
    if (remaining == 0)
        return {0, 0, false};

    const std::uint32_t first = input[0];
    if (first <= 0x7fu)
        return {first, 1, true};

    std::size_t length = 0;
    std::uint32_t value = 0;
    std::uint32_t minimum = 0;
    if (first >= 0xc2u && first <= 0xdfu)
    {
        length = 2;
        value = first & 0x1fu;
        minimum = 0x80u;
    }
    else if (first >= 0xe0u && first <= 0xefu)
    {
        length = 3;
        value = first & 0x0fu;
        minimum = 0x800u;
    }
    else if (first >= 0xf0u && first <= 0xf4u)
    {
        length = 4;
        value = first & 0x07u;
        minimum = 0x10000u;
    }
    else
    {
        return {0xfffdu, 1, false};
    }

    if (remaining < length)
        return {0xfffdu, 1, false};

    for (std::size_t index = 1; index < length; ++index)
    {
        const std::uint32_t continuation = input[index];
        if ((continuation & 0xc0u) != 0x80u)
            return {0xfffdu, 1, false};
        value = (value << 6u) | (continuation & 0x3fu);
    }

    if (value < minimum || value > 0x10ffffu ||
        (value >= 0xd800u && value <= 0xdfffu))
    {
        return {0xfffdu, 1, false};
    }
    return {value, length, true};
}

inline std::size_t WideUnits(std::uint32_t value)
{
    return sizeof(wchar_t) == 2 && value > 0xffffu ? 2u : 1u;
}

inline void WriteWide(std::uint32_t value, wchar_t* output, std::size_t& offset)
{
    if constexpr (sizeof(wchar_t) == 2)
    {
        if (value > 0xffffu)
        {
            value -= 0x10000u;
            output[offset++] = static_cast<wchar_t>(0xd800u + (value >> 10u));
            output[offset++] = static_cast<wchar_t>(0xdc00u + (value & 0x3ffu));
            return;
        }
    }
    output[offset++] = static_cast<wchar_t>(value);
}

inline Utf8CodePoint DecodeWide(const wchar_t* input, std::size_t remaining)
{
    if (remaining == 0)
        return {0, 0, false};

    const std::uint32_t first = static_cast<std::uint32_t>(input[0]);
    if constexpr (sizeof(wchar_t) == 2)
    {
        if (first >= 0xd800u && first <= 0xdbffu)
        {
            if (remaining < 2)
                return {0xfffdu, 1, false};
            const std::uint32_t second = static_cast<std::uint32_t>(input[1]);
            if (second < 0xdc00u || second > 0xdfffu)
                return {0xfffdu, 1, false};
            return {0x10000u + ((first - 0xd800u) << 10u) + (second - 0xdc00u), 2, true};
        }
        if (first >= 0xdc00u && first <= 0xdfffu)
            return {0xfffdu, 1, false};
    }
    else if (first > 0x10ffffu || (first >= 0xd800u && first <= 0xdfffu))
    {
        return {0xfffdu, 1, false};
    }
    return {first, 1, true};
}

inline std::size_t Utf8Units(std::uint32_t value)
{
    if (value <= 0x7fu) return 1;
    if (value <= 0x7ffu) return 2;
    if (value <= 0xffffu) return 3;
    return 4;
}

inline void WriteUtf8(std::uint32_t value, char* output, std::size_t& offset)
{
    if (value <= 0x7fu)
    {
        output[offset++] = static_cast<char>(value);
    }
    else if (value <= 0x7ffu)
    {
        output[offset++] = static_cast<char>(0xc0u | (value >> 6u));
        output[offset++] = static_cast<char>(0x80u | (value & 0x3fu));
    }
    else if (value <= 0xffffu)
    {
        output[offset++] = static_cast<char>(0xe0u | (value >> 12u));
        output[offset++] = static_cast<char>(0x80u | ((value >> 6u) & 0x3fu));
        output[offset++] = static_cast<char>(0x80u | (value & 0x3fu));
    }
    else
    {
        output[offset++] = static_cast<char>(0xf0u | (value >> 18u));
        output[offset++] = static_cast<char>(0x80u | ((value >> 12u) & 0x3fu));
        output[offset++] = static_cast<char>(0x80u | ((value >> 6u) & 0x3fu));
        output[offset++] = static_cast<char>(0x80u | (value & 0x3fu));
    }
}
}

inline int MultiByteToWideChar(UINT codePage, DWORD flags, LPCSTR input,
                               int inputCount, LPWSTR output, int outputCapacity)
{
    if ((codePage != CP_ACP && codePage != CP_UTF8) || !input ||
        inputCount == 0 || inputCount < -1 || outputCapacity < 0 ||
        (flags & ~MB_ERR_INVALID_CHARS) != 0 || (!output && outputCapacity != 0))
    {
        return 0;
    }

    const std::size_t inputLength = inputCount == -1
        ? std::strlen(input) + 1u
        : static_cast<std::size_t>(inputCount);
    const auto* bytes = reinterpret_cast<const unsigned char*>(input);
    std::size_t required = 0;
    for (std::size_t offset = 0; offset < inputLength;)
    {
        const auto decoded = Priston::Platform::Win32Compat::DecodeUtf8(
            bytes + offset, inputLength - offset);
        if (!decoded.valid && (flags & MB_ERR_INVALID_CHARS) != 0)
            return 0;
        required += Priston::Platform::Win32Compat::WideUnits(decoded.value);
        offset += decoded.length;
    }

    if (required > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return 0;
    if (!output)
        return static_cast<int>(required);
    if (static_cast<std::size_t>(outputCapacity) < required)
        return 0;

    std::size_t outputOffset = 0;
    for (std::size_t offset = 0; offset < inputLength;)
    {
        const auto decoded = Priston::Platform::Win32Compat::DecodeUtf8(
            bytes + offset, inputLength - offset);
        Priston::Platform::Win32Compat::WriteWide(decoded.value, output, outputOffset);
        offset += decoded.length;
    }
    return static_cast<int>(required);
}

inline int WideCharToMultiByte(UINT codePage, DWORD flags, LPCWSTR input,
                               int inputCount, char* output, int outputCapacity,
                               LPCSTR defaultCharacter, BOOL* usedDefaultCharacter)
{
    if (usedDefaultCharacter)
        *usedDefaultCharacter = FALSE;
    if ((codePage != CP_ACP && codePage != CP_UTF8) || !input ||
        inputCount == 0 || inputCount < -1 || outputCapacity < 0 ||
        (flags & ~WC_ERR_INVALID_CHARS) != 0 || (!output && outputCapacity != 0))
    {
        return 0;
    }

    const std::size_t inputLength = inputCount == -1
        ? std::wcslen(input) + 1u
        : static_cast<std::size_t>(inputCount);
    std::size_t required = 0;
    bool usedDefault = false;
    for (std::size_t offset = 0; offset < inputLength;)
    {
        const auto decoded = Priston::Platform::Win32Compat::DecodeWide(
            input + offset, inputLength - offset);
        if (!decoded.valid && (flags & WC_ERR_INVALID_CHARS) != 0)
            return 0;
        if (!decoded.valid && codePage == CP_ACP && defaultCharacter)
        {
            ++required;
            usedDefault = true;
        }
        else
        {
            required += Priston::Platform::Win32Compat::Utf8Units(decoded.value);
        }
        offset += decoded.length;
    }

    if (required > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return 0;
    if (usedDefaultCharacter)
        *usedDefaultCharacter = usedDefault ? TRUE : FALSE;
    if (!output)
        return static_cast<int>(required);
    if (static_cast<std::size_t>(outputCapacity) < required)
        return 0;

    std::size_t outputOffset = 0;
    for (std::size_t offset = 0; offset < inputLength;)
    {
        const auto decoded = Priston::Platform::Win32Compat::DecodeWide(
            input + offset, inputLength - offset);
        if (!decoded.valid && codePage == CP_ACP && defaultCharacter)
            output[outputOffset++] = *defaultCharacter;
        else
            Priston::Platform::Win32Compat::WriteUtf8(decoded.value, output, outputOffset);
        offset += decoded.length;
    }
    return static_cast<int>(required);
}

inline LPSTR CharUpper(LPSTR text)
{
    if (!text)
        return nullptr;
    for (char* character = text; *character; ++character)
    {
        if (*character >= 'a' && *character <= 'z')
            *character = static_cast<char>(*character - ('a' - 'A'));
    }
    return text;
}

inline LPSTR CharLower(LPSTR text)
{
    if (!text)
        return nullptr;
    for (char* character = text; *character; ++character)
    {
        if (*character >= 'A' && *character <= 'Z')
            *character = static_cast<char>(*character + ('a' - 'A'));
    }
    return text;
}

// ANSI and OEM share the same UTF-8 representation in the portable runtime.
// Copying is therefore the complete conversion, including in-place calls.
inline BOOL AnsiToOem(LPCSTR source, LPSTR destination)
{
    if (!source || !destination)
        return FALSE;
    std::memmove(destination, source, std::strlen(source) + 1u);
    return TRUE;
}

inline BOOL OemToAnsi(LPCSTR source, LPSTR destination)
{
    return AnsiToOem(source, destination);
}

inline int lstrlenA(LPCSTR text)
{
    return text ? static_cast<int>(std::strlen(text)) : 0;
}

inline BOOL GetComputerNameA(char* buffer, DWORD* capacity)
{
    if (!capacity)
        return FALSE;

    char hostName[256]{};
    if (gethostname(hostName, sizeof(hostName) - 1u) != 0)
        return FALSE;
    hostName[sizeof(hostName) - 1u] = '\0';

    const std::size_t length = std::strlen(hostName);
    if (!buffer || *capacity <= length)
    {
        *capacity = static_cast<DWORD>(length + 1u);
        return FALSE;
    }

    std::memcpy(buffer, hostName, length + 1u);
    *capacity = static_cast<DWORD>(length);
    return TRUE;
}

#define GetComputerName GetComputerNameA

constexpr int VK_BACK = 0x08;
constexpr int VK_TAB = 0x09;
constexpr int VK_RETURN = 0x0d;
constexpr int VK_SHIFT = 0x10;
constexpr int VK_CONTROL = 0x11;
constexpr int VK_MENU = 0x12;
constexpr int VK_PAUSE = 0x13;
constexpr int VK_CAPITAL = 0x14;
constexpr int VK_ESCAPE = 0x1b;
constexpr int VK_SPACE = 0x20;
constexpr int VK_PRIOR = 0x21;
constexpr int VK_NEXT = 0x22;
constexpr int VK_END = 0x23;
constexpr int VK_HOME = 0x24;
constexpr int VK_LEFT = 0x25;
constexpr int VK_UP = 0x26;
constexpr int VK_RIGHT = 0x27;
constexpr int VK_DOWN = 0x28;
constexpr int VK_INSERT = 0x2d;
constexpr int VK_DELETE = 0x2e;
constexpr int VK_NUMPAD0 = 0x60;
constexpr int VK_NUMPAD1 = 0x61;
constexpr int VK_NUMPAD2 = 0x62;
constexpr int VK_NUMPAD3 = 0x63;
constexpr int VK_NUMPAD4 = 0x64;
constexpr int VK_NUMPAD5 = 0x65;
constexpr int VK_NUMPAD6 = 0x66;
constexpr int VK_NUMPAD7 = 0x67;
constexpr int VK_NUMPAD8 = 0x68;
constexpr int VK_NUMPAD9 = 0x69;
constexpr int VK_ADD = 0x6b;
constexpr int VK_SUBTRACT = 0x6d;
constexpr int VK_F1 = 0x70;
constexpr int VK_F2 = 0x71;
constexpr int VK_F3 = 0x72;
constexpr int VK_F4 = 0x73;
constexpr int VK_F5 = 0x74;
constexpr int VK_F6 = 0x75;
constexpr int VK_F7 = 0x76;
constexpr int VK_F8 = 0x77;
constexpr int VK_F9 = 0x78;
constexpr int VK_F10 = 0x79;
constexpr int VK_F11 = 0x7a;
constexpr int VK_F12 = 0x7b;

ATOM RegisterClass(const WNDCLASS* windowClass);
HWND FindWindow(const char* className, const char* title);
HWND CreateWindow(const char* className, const char* title, DWORD style,
                  int x, int y, int width, int height, HWND parent, HMENU menu,
                  HINSTANCE instance, LPVOID parameter);
BOOL DestroyWindow(HWND window);
BOOL ShowWindow(HWND window, int command);
int MessageBox(HWND window, const char* text, const char* caption, UINT type);
BOOL UpdateWindow(HWND window);
HWND SetFocus(HWND window);
BOOL SetForegroundWindow(HWND window);
BOOL SetWindowText(HWND window, const char* title);
int GetWindowText(HWND window, char* text, int capacity);
BOOL GetClientRect(HWND window, RECT* rectangle);
BOOL GetWindowRect(HWND window, RECT* rectangle);
HWND GetDesktopWindow();
BOOL ClientToScreen(HWND window, POINT* point);
BOOL ScreenToClient(HWND window, POINT* point);
BOOL GetCursorPos(POINT* point);
BOOL SetCursorPos(int x, int y);
HCURSOR SetCursor(HCURSOR cursor);
int ShowCursor(BOOL show);
HCURSOR LoadCursor(HINSTANCE instance, const char* name);
HICON LoadIcon(HINSTANCE instance, const char* name);
HGDIOBJ GetStockObject(int object);
BOOL PeekMessage(MSG* message, HWND window, UINT minimum, UINT maximum, UINT remove);
BOOL WaitMessage();
BOOL TranslateMessage(const MSG* message);
LRESULT DispatchMessage(const MSG* message);
LRESULT DefWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
LRESULT CallWindowProc(WNDPROC procedure, HWND window, UINT message, WPARAM wParam, LPARAM lParam);
std::intptr_t SetWindowLongPtr(HWND window, int index, std::intptr_t value);
#define SetWindowLong SetWindowLongPtr
BOOL PostMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
void PostQuitMessage(int result);
short GetKeyState(int key);
short GetAsyncKeyState(int key);
HWND GetFocus();
HWND GetForegroundWindow();
HDC BeginPaint(HWND window, PAINTSTRUCT* paint);
BOOL EndPaint(HWND window, const PAINTSTRUCT* paint);
HDC GetDC(HWND window);
int ReleaseDC(HWND window, HDC context);
BOOL InvalidateRect(HWND window, const RECT* rectangle, BOOL erase);
BOOL AdjustWindowRect(RECT* rectangle, DWORD style, BOOL menu);
LRESULT SendMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
BOOL DeleteFile(const char* path);
BOOL CopyFile(const char* source, const char* destination, BOOL failIfExists);
inline DWORD GetCurrentDirectory(DWORD capacity, char* buffer)
{
    std::error_code error;
    const std::string path = std::filesystem::current_path(error).string();
    if (error)
        return 0;
    if (!buffer || capacity <= path.size())
        return static_cast<DWORD>(path.size() + 1u);
    std::memcpy(buffer, path.data(), path.size());
    buffer[path.size()] = '\0';
    return static_cast<DWORD>(path.size());
}
inline BOOL CreateDirectory(const char* path, void*)
{
    if (!path)
        return FALSE;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    return Priston::Platform::EnsureDirectory(normalized) ? TRUE : FALSE;
}
std::uintptr_t SetTimer(HWND window, std::uintptr_t timerId, UINT intervalMilliseconds, void* callback);
BOOL KillTimer(HWND window, std::uintptr_t timerId);
BOOL SetWindowPos(HWND window, HWND insertAfter, int x, int y, int width, int height, UINT flags);
BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint);
constexpr int SM_CXSCREEN = 0;
constexpr int SM_CYSCREEN = 1;
int GetSystemMetrics(int index);
void PristonShutdownPortableWindowHost();
void* ShellExecute(HWND window, const char* operation, const char* file, const char* parameters, const char* directory, std::intptr_t showCommand);
HANDLE CreateThread(void* securityAttributes, std::size_t stackSize,
                    LPTHREAD_START_ROUTINE startRoutine, LPVOID parameter,
                    DWORD creationFlags, DWORD* threadId);
[[noreturn]] void ExitThread(DWORD exitCode);
HANDLE GetCurrentThread();
DWORD GetCurrentThreadId();
DWORD SuspendThread(HANDLE thread);
DWORD ResumeThread(HANDLE thread);
BOOL TerminateThread(HANDLE thread, DWORD exitCode);
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
BOOL GetExitCodeThread(HANDLE thread, DWORD* exitCode);
BOOL SetThreadPriority(HANDLE thread, int priority);

// Portable implementations preserve the Win32 INI contract used by the
// original effect, party and help systems.
DWORD GetPrivateProfileString(const char* section, const char* key, const char* defaultValue,
                              char* value, DWORD capacity, const char* fileName);
UINT GetPrivateProfileInt(const char* section, const char* key, int defaultValue, const char* fileName);
BOOL WritePrivateProfileString(const char* section, const char* key, const char* value, const char* fileName);

constexpr int TRANSPARENT = 1;
constexpr int FW_THIN = 100;
constexpr int FW_NORMAL = 400;
constexpr int FW_ULTRABOLD = 800;
constexpr DWORD HANGEUL_CHARSET = 129;

inline BOOL IsDBCSLeadByte(BYTE value)
{
#if defined(_LANGUAGE_JAPANESE)
    return (value >= 0x81u && value <= 0x9Fu) ||
           (value >= 0xE0u && value <= 0xFCu);
#elif defined(_LANGUAGE_CHINESE) || defined(_LANGUAGE_TAIWAN)
    return value >= 0x81u && value <= 0xFEu;
#elif defined(_LANGUAGE_ENGLISH) || defined(_LANGUAGE_BRAZIL) || \
      defined(_LANGUAGE_ARGENTINA) || defined(_LANGUAGE_VEITNAM) || \
      defined(_LANGUAGE_THAI)
    return FALSE;
#else
    // The unqualified original distribution uses Korean CP949.
    return value >= 0x81u && value <= 0xFEu;
#endif
}
constexpr DWORD DEFAULT_CHARSET = 1;
constexpr DWORD OUT_DEFAULT_PRECIS = 0;
constexpr DWORD OUT_TT_PRECIS = 4;
constexpr DWORD CLIP_DEFAULT_PRECIS = 0;
constexpr DWORD DEFAULT_QUALITY = 0;
constexpr DWORD ANTIALIASED_QUALITY = 4;
constexpr DWORD DEFAULT_PITCH = 0;
constexpr DWORD FIXED_PITCH = 1;
constexpr DWORD VARIABLE_PITCH = 2;
constexpr DWORD FF_DONTCARE = 0;
constexpr DWORD FF_MODERN = 48;

HFONT CreateFont(int height, int width, int escapement, int orientation, int weight,
                 DWORD italic, DWORD underline, DWORD strikeOut, DWORD charSet,
                 DWORD outputPrecision, DWORD clipPrecision, DWORD quality,
                 DWORD pitchAndFamily, const char* faceName);
BOOL DeleteObject(HGDIOBJ object);
HGDIOBJ SelectObject(HDC context, HGDIOBJ object);
int SetBkMode(HDC context, int mode);
COLORREF SetTextColor(HDC context, COLORREF color);
BOOL TextOut(HDC context, int x, int y, const char* text, int count);
int DrawText(HDC context, const char* text, int count, RECT* rectangle, UINT format);
BOOL GetTextExtentPoint(HDC context, const char* text, int count, SIZE* size);
BOOL GetTextMetrics(HDC context, TEXTMETRIC* metrics);
void OutputDebugString(const char* text);

inline DWORD timeGetTime()
{
    return GetTickCount();
}

inline char* _ui64toa(std::uint64_t value, char* buffer, int radix)
{
    if (!buffer || radix < 2 || radix > 36)
        return nullptr;
    static constexpr char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    char reversed[65];
    std::size_t count = 0;
    do
    {
        reversed[count++] = digits[value % static_cast<unsigned>(radix)];
        value /= static_cast<unsigned>(radix);
    } while (value != 0);
    for (std::size_t index = 0; index < count; ++index)
        buffer[index] = reversed[count - index - 1];
    buffer[count] = '\0';
    return buffer;
}

inline void _splitpath(const char* path, char* drive, char* directory,
                       char* filename, char* extension)
{
    if (drive) drive[0] = '\0';
    if (directory) directory[0] = '\0';
    if (filename) filename[0] = '\0';
    if (extension) extension[0] = '\0';
    if (!path)
        return;

    const char* content = path;
    if (content[0] && content[1] == ':')
    {
        if (drive)
        {
            drive[0] = content[0];
            drive[1] = ':';
            drive[2] = '\0';
        }
        content += 2;
    }

    const char* lastSlash = nullptr;
    for (const char* cursor = content; *cursor; ++cursor)
    {
        if (*cursor == '/' || *cursor == '\\')
            lastSlash = cursor;
    }
    const char* base = lastSlash ? lastSlash + 1 : content;
    if (directory && lastSlash)
    {
        const std::size_t length = static_cast<std::size_t>(lastSlash - content + 1);
        std::memcpy(directory, content, length);
        directory[length] = '\0';
    }

    const char* lastDot = nullptr;
    for (const char* cursor = base; *cursor; ++cursor)
    {
        if (*cursor == '.')
            lastDot = cursor;
    }
    if (lastDot == base)
        lastDot = nullptr;
    const char* nameEnd = lastDot ? lastDot : base + std::strlen(base);
    if (filename)
    {
        const std::size_t length = static_cast<std::size_t>(nameEnd - base);
        std::memcpy(filename, base, length);
        filename[length] = '\0';
    }
    if (extension && lastDot)
        std::strcpy(extension, lastDot);
}

#define _snprintf std::snprintf
#define GetTextExtentPoint32 GetTextExtentPoint

constexpr UINT DT_LEFT = 0x0000;
constexpr UINT DT_CENTER = 0x0001;
constexpr UINT DT_RIGHT = 0x0002;
