#include "FileIO.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <algorithm>
#include <atomic>

namespace smLib3d::detail
{
void AtomicWrite(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes, bool replace)
{
	static std::atomic<std::uint64_t> sequence{0};
	const auto temporary = std::filesystem::path(path.native() + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(sequence.fetch_add(1)));
	HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		throw Error("Cannot create temporary asset: " + temporary.u8string());
	}
	try
	{
		std::size_t offset = 0;
		while (offset < bytes.size())
		{
			const auto count = static_cast<DWORD>(std::min<std::size_t>(bytes.size() - offset, 16 * 1024 * 1024));
			DWORD written = 0;
			if (!WriteFile(file, bytes.data() + offset, count, &written, nullptr) || written != count)
			{
				throw Error("Cannot write temporary asset: " + temporary.u8string());
			}
			offset += count;
		}
		if (!FlushFileBuffers(file))
		{
			throw Error("Cannot flush temporary asset: " + temporary.u8string());
		}
		CloseHandle(file);
		file = INVALID_HANDLE_VALUE;
		const DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
		if (!MoveFileExW(temporary.c_str(), path.c_str(), flags))
		{
			throw Error("Cannot publish asset: " + path.u8string() + " (Windows error " + std::to_string(GetLastError()) + ")");
		}
	}
	catch (...)
	{
		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
		}
		DeleteFileW(temporary.c_str());
		throw;
	}
}
}
