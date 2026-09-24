#include "FileIO.h"
#include "platform/FileSystem.h"

#include <cstdio>
#include <memory>

namespace smLib3d::detail
{
std::vector<std::uint8_t> ReadFile(const std::filesystem::path &path, const Limits &limits)
{
	std::unique_ptr<FILE, decltype(&std::fclose)> input(Priston::Platform::OpenFile(path, "rb"), &std::fclose);
	if (!input)
	{
		throw Error("Cannot open asset: " + path.u8string());
	}
	// Read the size from the opened file, with 64-bit offsets on both platforms.
#ifdef _WIN32
	const auto seekEnd = _fseeki64(input.get(), 0, SEEK_END);
	const auto end = seekEnd == 0 ? _ftelli64(input.get()) : -1;
#else
	const auto seekEnd = fseeko(input.get(), 0, SEEK_END);
	const auto end = seekEnd == 0 ? ftello(input.get()) : -1;
#endif
	if (end < 0 || static_cast<std::uint64_t>(end) > limits.fileBytes
		|| static_cast<std::uint64_t>(end) > std::numeric_limits<std::size_t>::max())
	{
		throw Error("Asset exceeds file budget: " + path.u8string());
	}
	std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
#ifdef _WIN32
	const auto seekStart = _fseeki64(input.get(), 0, SEEK_SET);
#else
	const auto seekStart = fseeko(input.get(), 0, SEEK_SET);
#endif
	// MSVC filebuf splits even binary reads into 4095-byte fread calls. A bulk
	// binary read preserves the exact bytes without that per-block I/O overhead.
	if (seekStart != 0 || (!bytes.empty() && std::fread(bytes.data(), 1, bytes.size(), input.get()) != bytes.size()))
	{
		throw Error("Short read: " + path.u8string());
	}
	return bytes;
}
}
