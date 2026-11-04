#include "platform/win32_compat/Win32Core.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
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

    // A directory lists as NTFS lists it: by upper-cased name, '_' after the letters.
    char directory[] = "/tmp/priston-find-order-XXXXXX";
    if(!mkdtemp(directory))
        throw std::runtime_error("could not create test directory");
    const std::string folder(directory);
    const char* const names[] = {"A_b.inf", "aa.inf", "AB.inf"};
    for(const char* name : names)
        if(FILE* created = fopen((folder + "/" + name).c_str(), "wb"))
            std::fclose(created);
    WIN32_FIND_DATA found{};
    std::string order;
    HANDLE search = FindFirstFile((folder + "/*.inf").c_str(), &found);
    if(search != INVALID_HANDLE_VALUE)
    {
        do
            order += std::string(found.cFileName) + " ";
        while(FindNextFile(search, &found));
        FindClose(search);
    }
    for(const char* name : names)
        unlink((folder + "/" + name).c_str());
    rmdir(directory);
    if(order != "aa.inf AB.inf A_b.inf ")
    {
        std::cerr << "FindFirstFile listed " << order << "instead of the NTFS order\n";
        return 1;
    }
    return 0;
}
