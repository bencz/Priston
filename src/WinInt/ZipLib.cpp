#include "ZipLib.h"

#include "platform/AtomicFile.h"
#include "platform/FileSystem.h"

#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

namespace
{
bool ReadFileContents(const char* path, std::vector<BYTE>& contents)
{
    FILE* file = Priston::Platform::OpenFile(path, "rb");
    if(!file)
        return false;

    bool success = false;
    if(std::fseek(file, 0, SEEK_END) == 0)
    {
        const long length = std::ftell(file);
        if(length > 0 && static_cast<unsigned long>(length) <= MAX_ZIP_BUFF_SIZE &&
           std::fseek(file, 0, SEEK_SET) == 0)
        {
            contents.resize(static_cast<std::size_t>(length));
            success = std::fread(contents.data(), 1, contents.size(), file) == contents.size();
        }
    }
    std::fclose(file);
    if(!success)
        contents.clear();
    return success;
}

bool GetStoredFileName(const SZIP_HEADER& header, std::string& name)
{
    const std::size_t length = strnlen(header.OrgFileName, MAX_FILE_NAME);
    if(length == 0 || length == MAX_FILE_NAME)
        return false;

    name.assign(header.OrgFileName, length);
    if(name == "." || name == ".." ||
       name.find('/') != std::string::npos ||
       name.find('\\') != std::string::npos ||
       name.find(':') != std::string::npos)
        return false;
    return std::filesystem::path(name).filename().string() == name;
}

bool ValidateHeader(const SZIP_HEADER& header)
{
    if(header.Type != ZIP_FORMAT_VERSION ||
       header.TotalFileSize < sizeof(SZIP_HEADER) ||
       header.TotalFileSize > MAX_ZIP_BUFF_SIZE ||
       header.TotalOrgSize == 0 ||
       header.TotalOrgSize > MAX_ZIP_BUFF_SIZE ||
       header.ZipSize == 0)
        return false;
    return header.TotalFileSize == sizeof(SZIP_HEADER) + header.ZipSize;
}

int Decode(const BYTE* source, std::vector<BYTE>& output)
{
    if(!source)
        return ZIP_UN_ERROR;

    SZIP_HEADER header{};
    std::memcpy(&header, source, sizeof(header));
    if(header.Type != ZIP_FORMAT_VERSION)
        return ZIP_TYPE_ERROR;
    if(!ValidateHeader(header))
        return ZIP_BUFF_SIZE_ERROR;

    output.resize(header.TotalOrgSize);
    uLongf decodedSize = static_cast<uLongf>(output.size());
    const int result = uncompress(output.data(), &decodedSize,
        source + sizeof(SZIP_HEADER), static_cast<uLong>(header.ZipSize));
    if(result != Z_OK || decodedSize != header.TotalOrgSize)
    {
        output.clear();
        return ZIP_UN_ERROR;
    }
    return ZIP_OK;
}

int Encode(const BYTE* source, DWORD sourceSize, const std::string& storedName,
    BYTE* destination, DWORD* destinationSize)
{
    if(!source || !destination || !destinationSize ||
       sourceSize == 0 || sourceSize > MAX_ZIP_BUFF_SIZE ||
       *destinationSize <= sizeof(SZIP_HEADER) ||
       *destinationSize > MAX_ZIP_BUFF_SIZE)
    {
        if(destinationSize)
            *destinationSize = 0;
        return ZIP_BUFF_SIZE_ERROR;
    }
    if(storedName.size() >= MAX_FILE_NAME)
    {
        *destinationSize = 0;
        return ZIP_NAME_ERROR;
    }

    SZIP_HEADER header{};
    header.Type = ZIP_FORMAT_VERSION;
    header.TotalOrgSize = sourceSize;
    if(!storedName.empty())
        std::memcpy(header.OrgFileName, storedName.c_str(), storedName.size() + 1);

    uLongf compressedSize =
        static_cast<uLongf>(*destinationSize - sizeof(SZIP_HEADER));
    const int result = compress2(destination + sizeof(SZIP_HEADER), &compressedSize,
        source, static_cast<uLong>(sourceSize), Z_DEFAULT_COMPRESSION);
    if(result != Z_OK ||
       compressedSize > std::numeric_limits<DWORD>::max() - sizeof(SZIP_HEADER))
    {
        *destinationSize = 0;
        return ZIP_ERROR;
    }

    header.ZipSize = static_cast<DWORD>(compressedSize);
    header.TotalFileSize = static_cast<DWORD>(sizeof(SZIP_HEADER)) + header.ZipSize;
    std::memcpy(destination, &header, sizeof(header));
    *destinationSize = header.TotalFileSize;
    return ZIP_OK;
}

int WriteContents(const std::string& path, const std::vector<BYTE>& contents)
{
    const std::string normalized = Priston::Platform::NormalizeAssetPath(path.c_str());
    const std::string binary(
        reinterpret_cast<const char*>(contents.data()), contents.size());
    std::string error;
    return Priston::Platform::WriteFileAtomically(normalized, binary, error)
        ? ZIP_OK : ZIP_FILE_ERROR;
}

std::string ReplaceExtensionWithZpt(const std::string& path)
{
    std::filesystem::path output(path);
    if(!output.has_extension())
        return {};
    output.replace_extension(".zpt");
    return output.string();
}
}

extern "C" int SetExtChangeZip(char* destination)
{
    if(!destination)
        return FALSE;
    char* separator = std::strrchr(destination, '.');
    if(!separator)
        return FALSE;
    std::memcpy(separator + 1, "zpt", 4);
    return TRUE;
}

extern "C" int ZipData(BYTE* destination, DWORD* destinationSize,
    BYTE* source, DWORD sourceSize)
{
    return Encode(source, sourceSize, {}, destination, destinationSize);
}

extern "C" int UnZipData(BYTE* destination, DWORD* destinationSize, BYTE* source)
{
    if(!destination || !destinationSize)
        return ZIP_BUFF_SIZE_ERROR;

    SZIP_HEADER header{};
    if(!source)
    {
        *destinationSize = 0;
        return ZIP_UN_ERROR;
    }
    std::memcpy(&header, source, sizeof(header));
    if(header.Type != ZIP_FORMAT_VERSION)
    {
        *destinationSize = 0;
        return ZIP_TYPE_ERROR;
    }
    if(!ValidateHeader(header) || *destinationSize < header.TotalOrgSize)
    {
        *destinationSize = 0;
        return ZIP_BUFF_SIZE_ERROR;
    }

    uLongf decodedSize = static_cast<uLongf>(*destinationSize);
    const int result = uncompress(destination, &decodedSize,
        source + sizeof(SZIP_HEADER), static_cast<uLong>(header.ZipSize));
    if(result != Z_OK || decodedSize != header.TotalOrgSize)
    {
        *destinationSize = 0;
        return ZIP_UN_ERROR;
    }
    *destinationSize = static_cast<DWORD>(decodedSize);
    return ZIP_OK;
}

extern "C" int ZipFile(char* sourceFileName)
{
    if(!sourceFileName || !sourceFileName[0])
        return ZIP_FILE_ERROR;

    std::vector<BYTE> source;
    if(!ReadFileContents(sourceFileName, source))
        return ZIP_FILE_ERROR;

    const std::string storedName =
        std::filesystem::path(sourceFileName).filename().string();
    if(storedName.empty() || storedName.size() >= MAX_FILE_NAME)
        return ZIP_NAME_ERROR;

    std::vector<BYTE> encoded(MAX_ZIP_BUFF_SIZE);
    DWORD encodedSize = static_cast<DWORD>(encoded.size());
    const int result = Encode(source.data(), static_cast<DWORD>(source.size()),
        storedName, encoded.data(), &encodedSize);
    if(result != ZIP_OK)
        return result;
    encoded.resize(encodedSize);

    const std::string output = ReplaceExtensionWithZpt(sourceFileName);
    return output.empty() ? ZIP_NAME_ERROR : WriteContents(output, encoded);
}

extern "C" int UnZipFile(char* sourceFileName)
{
    if(!sourceFileName || !sourceFileName[0])
        return ZIP_FILE_ERROR;

    std::vector<BYTE> source;
    if(!ReadFileContents(sourceFileName, source) ||
       source.size() < sizeof(SZIP_HEADER))
        return ZIP_FILE_ERROR;

    SZIP_HEADER header{};
    std::memcpy(&header, source.data(), sizeof(header));
    if(!ValidateHeader(header) || header.TotalFileSize != source.size())
        return header.Type == ZIP_FORMAT_VERSION
            ? ZIP_BUFF_SIZE_ERROR : ZIP_TYPE_ERROR;

    std::string outputName;
    if(!GetStoredFileName(header, outputName))
        return ZIP_NAME_ERROR;

    std::vector<BYTE> decoded;
    const int result = Decode(source.data(), decoded);
    return result == ZIP_OK ? WriteContents(outputName, decoded) : result;
}

extern "C" int UnZipDataToFile(BYTE* source)
{
    if(!source)
        return ZIP_UN_ERROR;

    SZIP_HEADER header{};
    std::memcpy(&header, source, sizeof(header));
    std::string outputName;
    if(!GetStoredFileName(header, outputName))
        return ZIP_NAME_ERROR;

    std::vector<BYTE> decoded;
    const int result = Decode(source, decoded);
    return result == ZIP_OK ? WriteContents(outputName, decoded) : result;
}

extern "C" int UnZipDataToDirectory(char* directory, BYTE* source)
{
    if(!directory || !directory[0] || !source)
        return ZIP_FILE_ERROR;

    SZIP_HEADER header{};
    std::memcpy(&header, source, sizeof(header));
    std::string outputName;
    if(!GetStoredFileName(header, outputName))
        return ZIP_NAME_ERROR;

    std::vector<BYTE> decoded;
    const int result = Decode(source, decoded);
    if(result != ZIP_OK)
        return result;

    const std::string normalizedDirectory =
        Priston::Platform::NormalizeAssetPath(directory);
    if(!Priston::Platform::EnsureDirectory(normalizedDirectory))
        return ZIP_FILE_ERROR;
    const std::filesystem::path output =
        std::filesystem::path(normalizedDirectory) / outputName;
    return WriteContents(output.string(), decoded);
}
