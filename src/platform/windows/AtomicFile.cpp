#include "platform/AtomicFile.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>

namespace Priston
{
namespace Platform
{
	namespace
	{
		struct TemporaryFile
		{
			~TemporaryFile()
			{
				if (handle != INVALID_HANDLE_VALUE)
				{
					CloseHandle(handle);
				}
				if (removeOnExit)
				{
					DeleteFileA(name.c_str());
				}
			}

			TemporaryFile() = default;
			TemporaryFile(const TemporaryFile &) = delete;
			TemporaryFile &operator=(const TemporaryFile &) = delete;

			std::string name;
			HANDLE handle = INVALID_HANDLE_VALUE;
			bool removeOnExit = false;
		};

		bool Fail(const char *operation, const std::string &path, DWORD code, std::string &error)
		{
			error = std::string(operation) + " " + path + ": Windows error " + std::to_string(code);
			return false;
		}
	}

	bool WriteFileAtomically(const std::string &path, const std::string &contents, std::string &error)
	{
		error.clear();
		TemporaryFile temporary;
		static std::atomic<unsigned long long> nextTemporaryId{0};
		const unsigned int kTemporaryAttempts = 64;
		for (unsigned int attempt = 0; attempt < kTemporaryAttempts; ++attempt)
		{
			temporary.name = path + ".tmp." + std::to_string(GetCurrentProcessId()) + "." + std::to_string(nextTemporaryId.fetch_add(1));
			temporary.handle = CreateFileA(temporary.name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (temporary.handle != INVALID_HANDLE_VALUE)
			{
				temporary.removeOnExit = true;
				break;
			}
			const DWORD code = GetLastError();
			if (code != ERROR_FILE_EXISTS && code != ERROR_ALREADY_EXISTS)
			{
				return Fail("create temporary file for", path, code, error);
			}
		}
		if (temporary.handle == INVALID_HANDLE_VALUE)
		{
			return Fail("create unique temporary file for", path, ERROR_FILE_EXISTS, error);
		}

		const size_t kWriteChunkSize = 1024 * 1024;
		size_t offset = 0;
		while (offset < contents.size())
		{
			const DWORD count = static_cast<DWORD>(std::min(contents.size() - offset, kWriteChunkSize));
			DWORD written = 0;
			if (!WriteFile(temporary.handle, contents.data() + offset, count, &written, nullptr))
			{
				return Fail("write temporary file for", path, GetLastError(), error);
			}
			if (written == 0)
			{
				return Fail("write temporary file for", path, ERROR_WRITE_FAULT, error);
			}
			offset += written;
		}
		if (!FlushFileBuffers(temporary.handle))
		{
			return Fail("flush temporary file for", path, GetLastError(), error);
		}
		const BOOL closed = CloseHandle(temporary.handle);
		temporary.handle = INVALID_HANDLE_VALUE;
		if (!closed)
		{
			return Fail("close temporary file for", path, GetLastError(), error);
		}
		if (!MoveFileExA(temporary.name.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			return Fail("replace", path, GetLastError(), error);
		}
		temporary.removeOnExit = false;
		return true;
	}

	bool RemoveFileIfExists(const std::string &path, std::string &error)
	{
		error.clear();
		if (DeleteFileA(path.c_str()))
		{
			return true;
		}
		const DWORD code = GetLastError();
		if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
		{
			return true;
		}
		return Fail("remove", path, code, error);
	}
}
}
