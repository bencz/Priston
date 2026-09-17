#include "platform/win32_compat/Win32Core.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

int main()
{
    char path[] = "/tmp/priston-file-api-XXXXXX";
    const int descriptor = mkstemp(path);
    if(descriptor < 0)
        throw std::runtime_error("could not create test file");

    constexpr char contents[] = "NPC";
    if(write(descriptor, contents, sizeof(contents) - 1) != sizeof(contents) - 1)
        throw std::runtime_error("could not write test file");
    close(descriptor);

    HANDLE file = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(file == INVALID_HANDLE_VALUE)
        throw std::runtime_error("could not open test file");

    char buffer[8] = {};
    DWORD bytesRead = 0;
    const bool shortRead = ReadFile(file, buffer, sizeof(buffer), &bytesRead,
                                    nullptr) && bytesRead == sizeof(contents) - 1 &&
                           std::memcmp(buffer, contents, bytesRead) == 0;
    const bool eofRead = ReadFile(file, buffer, sizeof(buffer), &bytesRead,
                                  nullptr) && bytesRead == 0;
    CloseHandle(file);
    unlink(path);

    if(!shortRead || !eofRead)
    {
        std::cerr << "ReadFile must succeed on short and EOF reads\n";
        return 1;
    }
    return 0;
}
