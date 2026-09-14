#pragma once
#include <windows.h>

constexpr int WHEEL_DELTA = 120;
inline short GET_WHEEL_DELTA_WPARAM(WPARAM value)
{
    return static_cast<short>(HIWORD(value));
}
