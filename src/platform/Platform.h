#pragma once

#include "platform/AtomicFile.h"
#include "platform/CrashHandler.h"
#include "platform/Directory.h"
#include "platform/FileSystem.h"
#include "platform/Types.h"
#include "platform/Window.h"

#if !defined(_WIN32)
#include "platform/win32_compat/Win32Core.h"
#endif
