#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "platform/Platform.h"

namespace Priston
{
// FILE32 assets use bounded 32-bit offsets. Runtime pointers never enter this reader.
class LegacyBinaryReader
{
  public:
	explicit LegacyBinaryReader(HANDLE file) : file_(file)
	{
		LARGE_INTEGER zero = {};
		LARGE_INTEGER current = {};
		LARGE_INTEGER end = {};
		Require(file != INVALID_HANDLE_VALUE && file != nullptr, "Invalid legacy file handle");
		Require(SetFilePointerEx(file, zero, &current, FILE_CURRENT) != FALSE, "Cannot query legacy file position");
		Require(SetFilePointerEx(file, zero, &end, FILE_END) != FALSE, "Cannot query legacy file size");
		Require(SetFilePointerEx(file, current, nullptr, FILE_BEGIN) != FALSE, "Cannot restore legacy file position");
		Require(end.QuadPart >= current.QuadPart && end.QuadPart <= 1024LL * 1024 * 1024, "Legacy file exceeds the 1 GiB budget");
		size_ = static_cast<std::uint64_t>(end.QuadPart);
	}

	static void Require(bool valid, const char *message)
	{
		if (!valid)
		{
			throw std::runtime_error(message);
		}
	}

	std::uint64_t Position() const
	{
		LARGE_INTEGER zero = {};
		LARGE_INTEGER position = {};
		Require(SetFilePointerEx(file_, zero, &position, FILE_CURRENT) != FALSE && position.QuadPart >= 0, "Cannot query legacy read position");
		return static_cast<std::uint64_t>(position.QuadPart);
	}

	void CheckBytes(std::uint64_t bytes) const
	{
		const std::uint64_t position = Position();
		Require(position <= size_ && bytes <= size_ - position, "Truncated legacy file body");
	}

	void Seek(std::uint64_t offset)
	{
		Require(offset <= size_, "Legacy file offset is outside the file");
		LARGE_INTEGER distance = {};
		distance.QuadPart = static_cast<long long>(offset);
		Require(SetFilePointerEx(file_, distance, nullptr, FILE_BEGIN) != FALSE, "Cannot seek legacy file");
	}

	void Read(void *destination, std::size_t bytes)
	{
		CheckBytes(bytes);
		if (bytes == 0)
		{
			return;
		}
		DWORD received = 0;
		Require(ReadFile(file_, destination, static_cast<DWORD>(bytes), &received, nullptr) != FALSE && received == bytes, "Incomplete legacy file read");
	}

	template <typename T> T Record()
	{
		T value = {};
		Read(&value, sizeof(value));
		return value;
	}

	template <typename T> std::vector<T> Array(std::size_t count)
	{
		Require(count <= (1024u * 1024u * 1024u) / sizeof(T), "Legacy array exceeds the allocation budget");
		CheckBytes(static_cast<std::uint64_t>(count) * sizeof(T));
		std::vector<T> values(count);
		Read(values.data(), values.size() * sizeof(T));
		return values;
	}

  private:
	HANDLE file_;
	std::uint64_t size_ = 0;
};

class LegacyFileHandle
{
  public:
	explicit LegacyFileHandle(const char *path) : handle(CreateFile(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}

	~LegacyFileHandle()
	{
		if (handle != INVALID_HANDLE_VALUE && handle != nullptr)
		{
			CloseHandle(handle);
		}
	}

	LegacyFileHandle(const LegacyFileHandle &) = delete;
	LegacyFileHandle &operator=(const LegacyFileHandle &) = delete;
	HANDLE handle;
};
} // namespace Priston
