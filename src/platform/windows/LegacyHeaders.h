#pragma once

// Legacy game units expect shared Win32 declarations, just as on the POSIX
// compatibility path. Keep Winsock 2 before windows.h.
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <oleauto.h>
