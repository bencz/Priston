#ifndef _UTILS_LOGGING_H_
#define _UTILS_LOGGING_H_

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

void Utils_DumpPacket(char* pckname, BYTE* buffer, int size);

#endif
