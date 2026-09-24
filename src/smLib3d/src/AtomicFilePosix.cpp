#include "FileIO.h"

#include <atomic>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace smLib3d::detail
{
void AtomicWrite(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes, bool replace)
{
	static std::atomic<std::uint64_t> sequence{0};
	const auto temporary = std::filesystem::path(path.native() + ".tmp." + std::to_string(getpid()) + "." + std::to_string(sequence.fetch_add(1)));
	int file = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
	if (file < 0)
	{
		throw Error("Cannot create temporary asset: " + temporary.u8string());
	}
	try
	{
		std::size_t offset = 0;
		while (offset < bytes.size())
		{
			const auto written = write(file, bytes.data() + offset, bytes.size() - offset);
			if (written < 0 && errno == EINTR)
			{
				continue;
			}
			if (written <= 0)
			{
				throw Error("Cannot write temporary asset: " + temporary.u8string());
			}
			offset += static_cast<std::size_t>(written);
		}
		if (fsync(file) != 0)
		{
			throw Error("Cannot flush temporary asset: " + temporary.u8string());
		}
		close(file);
		file = -1;
		if (replace)
		{
			if (rename(temporary.c_str(), path.c_str()) != 0)
			{
				throw Error("Cannot replace asset: " + path.u8string());
			}
		}
		else
		{
			if (link(temporary.c_str(), path.c_str()) != 0)
			{
				throw Error("Cannot publish asset: " + path.u8string());
			}
			unlink(temporary.c_str());
		}
		const auto parent = path.parent_path().empty() ? std::filesystem::path(".") : path.parent_path();
		const int directory = open(parent.c_str(), O_RDONLY | O_DIRECTORY);
		if (directory >= 0)
		{
			const int result = fsync(directory);
			close(directory);
			if (result != 0)
			{
				throw Error("Asset published but directory flush failed: " + path.u8string());
			}
		}
	}
	catch (...)
	{
		if (file >= 0)
		{
			close(file);
		}
		unlink(temporary.c_str());
		throw;
	}
}
}
