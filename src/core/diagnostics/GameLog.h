#pragma once

#include <cstdio>
#include <cstdlib>
#include "core/diagnostics/Log.h"
#include "platform/Types.h"

#define GameLogFile "game.log"
#define ErrorLogFile "error.log"
#define DebugLogFile "debug.log"

inline constexpr int LOG_GAME = 2;

void Utils_DeleteLogFiles();

void Utils_Log(DWORD type, const char* msg, ...);

// A step of starting the client or entering the world: game.log records the milliseconds since the process started
// and since the step before.
void Utils_LogTimeline(const char* step);
