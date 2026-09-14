#pragma once

#include "platform/Types.h"

#include <cstddef>

inline constexpr DWORD MAX_ZIP_BUFF_SIZE = (1024u * 1024u) * 5u;
inline constexpr std::size_t MAX_FILE_NAME = 64;
inline constexpr DWORD ZIP_FORMAT_VERSION = 100;

enum eZIP_ERROR
{
    ZIP_OK = 1,
    ZIP_ERROR = -1,
    ZIP_UN_ERROR = -2,
    ZIP_BUFF_SIZE_ERROR = -3,
    ZIP_TYPE_ERROR = -4,
    ZIP_FILE_ERROR = -5,
    ZIP_NAME_ERROR = -6,
};

struct SZIP_HEADER
{
    DWORD Type;
    DWORD TotalFileSize;
    DWORD TotalOrgSize;
    DWORD ZipSize;
    char OrgFileName[MAX_FILE_NAME];
    DWORD Reserved;
};

static_assert(sizeof(SZIP_HEADER) == 84,
    "The legacy compressed-file header is an 84-byte disk and network contract");

extern "C"
{
int SetExtChangeZip(char* destination);
int ZipData(BYTE* destination, DWORD* destinationSize,
    BYTE* source, DWORD sourceSize);
int UnZipData(BYTE* destination, DWORD* destinationSize, BYTE* source);
int ZipFile(char* sourceFileName);
int UnZipFile(char* sourceFileName);
int UnZipDataToFile(BYTE* source);
int UnZipDataToDirectory(char* directory, BYTE* source);
}
