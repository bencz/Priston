#include "platform/Platform.h"
#include <cstring>
#include "platform/FileSystem.h"

// This is the native open boundary. The game-facing compatibility macro calls
// back into OpenFile and must not replace its underlying CRT operation.
#ifdef fopen
#undef fopen
#endif

namespace Priston::Platform
{
std::string NormalizeAssetPath(const char* path)
{
    std::string normalized = path ? path : "";
    for(char& character : normalized)
    {
        if(character == '\\')
        {
            character = '/';
        }
    }
    return ResolveCaseInsensitivePath(normalized);
}

FILE* OpenFile(const char* path, const char* mode)
{
    if(!path || !mode)
    {
        return nullptr;
    }
    const std::string normalized = NormalizeAssetPath(path);
    return std::fopen(normalized.c_str(), mode);
}

std::filesystem::path NormalizeAssetPath(const std::filesystem::path& path)
{
    return std::filesystem::u8path(NormalizeAssetPath(path.u8string().c_str()));
}

FILE* OpenFile(const std::filesystem::path& path, const char* mode)
{
    if(!mode) return nullptr;
    const auto normalized = NormalizeAssetPath(path);
#ifdef _WIN32
    const std::wstring wideMode(mode, mode + std::char_traits<char>::length(mode));
    return _wfopen(normalized.c_str(), wideMode.c_str());
#else
    return std::fopen(normalized.c_str(), mode);
#endif
}
}

// Each thread's own: model metadata decodes on worker threads.
namespace { thread_local char DataDirectory[128]; }

char *SetDirectoryFromFile(char *filename)
{
	int len;
	int cnt;

	strcpy_s(DataDirectory, filename);

	len = lstrlen(DataDirectory);

	for(cnt = len; cnt >= 0; cnt--)
		if(DataDirectory[cnt] == '\\') break;

	DataDirectory[cnt + 1] = 0;

	return DataDirectory;
}


char *ChangeFileExt(char *filename, const char *FileExt)
{
	// Absolute Windows paths can exceed the old 64-byte scratch buffer.
	static thread_local std::string changed;
	changed = filename;
	const auto separator = changed.find_last_of("/\\");
	const auto extension = changed.find_last_of('.');
	if(extension != std::string::npos &&
		(separator == std::string::npos || extension > separator))
		changed.resize(extension);
	changed += '.';
	changed += FileExt;
	return changed.data();
}

char *smFindFile(char *szfile, const char *FileExt, DWORD *lpFileLen)
{
	HANDLE hFindHandle;
	WIN32_FIND_DATA	fd;

	char *szFileName;


	if(FileExt)
	{
		szFileName = ChangeFileExt(szfile, FileExt);
	}
	else
	{
		szFileName = szfile;
	}

	hFindHandle = FindFirstFile(szFileName, &fd);


	if(hFindHandle == INVALID_HANDLE_VALUE)
	{
		FindClose(hFindHandle);
		return FALSE;
	}

	FindClose(hFindHandle);

	if(lpFileLen)
	{
		*lpFileLen = fd.nFileSizeLow;
	}


	if(!FileExt)
	{
		return szFileName;
	}

	// Runtime loads the compiled asset whenever it exists.  Source timestamps are
	// packaging metadata and must not make the game rebuild an SMD/SMB/INX/CAM.
	return szFileName;
}
