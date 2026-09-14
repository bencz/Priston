#pragma once

#include "platform/win32_compat/Win32Core.h"

#include <cstdio>
#include <filesystem>
#include <memory>

struct PristonWin32ThreadState;

enum class PristonWin32HandleKind
{
    File,
    Search,
    Thread
};

struct PristonWin32Handle
{
    PristonWin32HandleKind kind = PristonWin32HandleKind::File;
    FILE* file = nullptr;
    bool searchConsumed = false;
    std::filesystem::path searchPath;
    std::shared_ptr<PristonWin32ThreadState> thread;
};

BOOL PristonCloseThreadHandle(HANDLE handle);
