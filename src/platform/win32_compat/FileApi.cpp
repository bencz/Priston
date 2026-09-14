#include "platform/FileSystem.h"
#include "platform/win32_compat/Handle.h"
#include "platform/win32_compat/Win32Core.h"

#include <filesystem>
#include <limits>
#include <memory>
#include <sys/stat.h>

namespace
{
PristonWin32Handle* FileHandle(HANDLE handle)
{
    return handle && handle != INVALID_HANDLE_VALUE &&
           handle->kind == PristonWin32HandleKind::File ? handle : nullptr;
}

bool FillFindData(const std::filesystem::path& path, WIN32_FIND_DATA* data)
{
    if(!data)
        return false;
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if(error || !std::filesystem::exists(status))
        return false;
    const std::uintmax_t size = std::filesystem::is_regular_file(status)
        ? std::filesystem::file_size(path, error) : 0;
    data->dwFileAttributes = std::filesystem::is_directory(status)
        ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    data->nFileSizeHigh = static_cast<DWORD>(size >> 32u);
    data->nFileSizeLow = static_cast<DWORD>(size & 0xffffffffu);
    struct stat info {};
    data->ftLastWriteTime.value = ::stat(path.c_str(), &info) == 0
        ? static_cast<std::uint64_t>(info.st_mtime) : 0;
    const std::string name = path.filename().string();
    strcpy_s(data->cFileName, sizeof(data->cFileName), name.c_str());
    return true;
}
}

FILE* PristonPlatformFopen(const char* path, const char* mode)
{
    return Priston::Platform::OpenFile(path, mode);
}

HANDLE CreateFileA(const char* path, DWORD desiredAccess, DWORD, void*,
    DWORD creationDisposition, DWORD, void*)
{
    const char* mode = "rb";
    if((desiredAccess & GENERIC_WRITE) != 0)
    {
        if(creationDisposition == CREATE_ALWAYS)
            mode = "w+b";
        else if(creationDisposition == OPEN_ALWAYS)
            mode = "r+b";
        else
            mode = "r+b";
    }
    FILE* file = PristonPlatformFopen(path, mode);
    if(!file && (desiredAccess & GENERIC_WRITE) != 0 && creationDisposition == OPEN_ALWAYS)
        file = PristonPlatformFopen(path, "w+b");
    if(!file)
        return INVALID_HANDLE_VALUE;
    auto* handle = new PristonWin32Handle;
    handle->kind = PristonWin32HandleKind::File;
    handle->file = file;
    return handle;
}

BOOL CloseHandle(HANDLE handle)
{
    if(!handle || handle == INVALID_HANDLE_VALUE)
        return FALSE;
    if(handle->kind == PristonWin32HandleKind::Thread)
        return PristonCloseThreadHandle(handle);
    bool success = true;
    if(handle->kind == PristonWin32HandleKind::File && handle->file)
        success = std::fclose(handle->file) == 0;
    delete handle;
    return success ? TRUE : FALSE;
}

BOOL ReadFile(HANDLE handle, void* buffer, DWORD bytesToRead, DWORD* bytesRead, void*)
{
    auto* file = FileHandle(handle);
    if(!file || (!buffer && bytesToRead != 0))
        return FALSE;
    const std::size_t count = std::fread(buffer, 1, bytesToRead, file->file);
    if(bytesRead)
        *bytesRead = static_cast<DWORD>(count);
    return count == bytesToRead ? TRUE : FALSE;
}

BOOL WriteFile(HANDLE handle, const void* buffer, DWORD bytesToWrite, DWORD* bytesWritten, void*)
{
    auto* file = FileHandle(handle);
    if(!file || (!buffer && bytesToWrite != 0))
        return FALSE;
    const std::size_t count = std::fwrite(buffer, 1, bytesToWrite, file->file);
    if(bytesWritten)
        *bytesWritten = static_cast<DWORD>(count);
    return count == bytesToWrite ? TRUE : FALSE;
}

DWORD GetFileSize(HANDLE handle, void*)
{
    auto* file = FileHandle(handle);
    if(!file)
        return 0xffffffffu;
    const off_t current = ftello(file->file);
    if(current < 0 || fseeko(file->file, 0, SEEK_END) != 0)
        return 0xffffffffu;
    const off_t end = ftello(file->file);
    fseeko(file->file, current, SEEK_SET);
    return end >= 0 && static_cast<std::uint64_t>(end) <= 0xffffffffu
        ? static_cast<DWORD>(end) : 0xffffffffu;
}

BOOL SetFilePointerEx(HANDLE handle, LARGE_INTEGER distance, LARGE_INTEGER* newPointer, DWORD moveMethod)
{
    auto* file = FileHandle(handle);
    if(!file || fseeko(file->file, static_cast<off_t>(distance.QuadPart), moveMethod) != 0)
        return FALSE;
    if(newPointer)
        newPointer->QuadPart = static_cast<std::int64_t>(ftello(file->file));
    return TRUE;
}

DWORD SetFilePointer(HANDLE handle, LONG distance, LONG*, DWORD moveMethod)
{
    LARGE_INTEGER move {distance};
    LARGE_INTEGER result {};
    return SetFilePointerEx(handle, move, &result, moveMethod)
        ? static_cast<DWORD>(result.QuadPart) : 0xffffffffu;
}

BOOL GetFileAttributesExA(const char* path, int, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if(!path || !data)
        return FALSE;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    struct stat info {};
    if(::stat(normalized.c_str(), &info) != 0)
        return FALSE;
    data->ftLastWriteTime.value = static_cast<std::uint64_t>(info.st_mtime);
    return TRUE;
}

DWORD GetFileAttributesA(const char* path)
{
    if(!path)
        return INVALID_FILE_ATTRIBUTES;
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path);
    std::error_code error;
    const auto status = std::filesystem::status(normalized, error);
    if(error || !std::filesystem::exists(status))
        return INVALID_FILE_ATTRIBUTES;
    return std::filesystem::is_directory(status)
        ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

HANDLE FindFirstFile(const char* path, WIN32_FIND_DATA* data)
{
    if(!path)
        return INVALID_HANDLE_VALUE;
    const std::filesystem::path normalized = Priston::Platform::NormalizeAssetPath(path);
    if(!FillFindData(normalized, data))
        return INVALID_HANDLE_VALUE;
    auto* handle = new PristonWin32Handle;
    handle->kind = PristonWin32HandleKind::Search;
    handle->searchPath = normalized;
    return handle;
}

BOOL FindNextFile(HANDLE handle, WIN32_FIND_DATA*)
{
    if(!handle || handle == INVALID_HANDLE_VALUE || handle->kind != PristonWin32HandleKind::Search)
        return FALSE;
    handle->searchConsumed = true;
    return FALSE;
}

BOOL FindClose(HANDLE handle)
{
    if(!handle || handle == INVALID_HANDLE_VALUE || handle->kind != PristonWin32HandleKind::Search)
        return FALSE;
    delete handle;
    return TRUE;
}

HFILE _lcreat(const char* path, int)
{
    return CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

UINT _lwrite(HFILE handle, LPSTR buffer, UINT bytes)
{
    DWORD written = 0;
    return WriteFile(handle, buffer, bytes, &written, nullptr) ? written : 0;
}

int _lclose(HFILE handle)
{
    return CloseHandle(handle) ? 0 : -1;
}
