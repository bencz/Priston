#pragma once

#include <cstdint>
#include <type_traits>

#if defined(_WIN32)
#include <windows.h>
#else
using BYTE = std::uint8_t;
using CHAR = char;
using WORD = std::uint16_t;
using DWORD = std::uint32_t;
using BOOL = int;
using UINT = std::uint32_t;
using INT = std::int32_t;
using LONG = std::int32_t;
using ULONG = std::uint32_t;
using FLOAT = float;
using VOID = void;
using LONGLONG = std::int64_t;
using ULONGLONG = std::uint64_t;
using INT64 = std::int64_t;
using UINT64 = std::uint64_t;
using HRESULT = std::int32_t;

#ifndef FALSE
#define FALSE 0
#endif
#ifndef TRUE
#define TRUE 1
#endif
#endif

static_assert(sizeof(BYTE) == 1);
static_assert(sizeof(WORD) == 2);
static_assert(sizeof(DWORD) == 4);
static_assert(sizeof(float) == 4);

namespace Priston::Platform
{
// Some original in-process encodings used the low 32 bits of a pointer as a
// reversible key. Make that truncation explicit without changing DWORD-sized
// file or packet fields to the native pointer width.
template <typename Pointer>
inline DWORD RuntimePointerKey32(Pointer pointer) noexcept
{
    static_assert(std::is_pointer_v<Pointer>);
    return static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(pointer));
}
}
