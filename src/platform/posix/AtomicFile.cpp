#include "platform/AtomicFile.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <vector>

namespace Priston
{
namespace Platform
{
	namespace
	{
		struct TemporaryFile
		{
			explicit TemporaryFile(const std::string &path)
			{
				const std::string pattern = path + ".tmp.XXXXXX";
				name.assign(pattern.begin(), pattern.end());
				name.push_back('\0');
				descriptor = mkstemp(name.data());
			}

			~TemporaryFile()
			{
				if (descriptor >= 0)
				{
					close(descriptor);
				}
				if (removeOnExit)
				{
					unlink(name.data());
				}
			}

			TemporaryFile(const TemporaryFile &) = delete;
			TemporaryFile &operator=(const TemporaryFile &) = delete;

			std::vector<char> name;
			int descriptor = -1;
			bool removeOnExit = false;
		};

		bool Fail(const char *operation, const std::string &path, int code, std::string &error)
		{
			error = std::string(operation) + " " + path + ": " + std::strerror(code);
			return false;
		}
		bool FlushParent(const std::string &path, std::string &error)
		{
			const size_t separator = path.find_last_of('/');
			const std::string directory = separator == std::string::npos ? "." : path.substr(0, separator);
			const int descriptor = open(directory.empty() ? "/" : directory.c_str(), O_RDONLY | O_DIRECTORY);
			if (descriptor < 0)
			{
				return Fail("open parent directory after commit of", path, errno, error);
			}
			int result;
			do
			{
				result = fsync(descriptor);
			} while (result != 0 && errno == EINTR);
			const int code = errno;
			close(descriptor);
			if (result != 0)
			{
				return Fail("flush parent directory after commit of", path, code, error);
			}
			return true;
		}
	}

	bool WriteFileAtomically(const std::string &path, const std::string &contents, std::string &error)
	{
		error.clear();
		TemporaryFile temporary(path);
		if (temporary.descriptor < 0)
		{
			return Fail("create temporary file for", path, errno, error);
		}
		temporary.removeOnExit = true;

		const size_t kWriteChunkSize = 1024 * 1024;
		size_t offset = 0;
		while (offset < contents.size())
		{
			const size_t count = std::min(contents.size() - offset, kWriteChunkSize);
			const ssize_t written = write(temporary.descriptor, contents.data() + offset, count);
			if (written < 0 && errno == EINTR)
			{
				continue;
			}
			if (written <= 0)
			{
				return Fail("write temporary file for", path, written < 0 ? errno : EIO, error);
			}
			offset += static_cast<size_t>(written);
		}

		int flushResult;
		do
		{
			flushResult = fsync(temporary.descriptor);
		}
		while (flushResult != 0 && errno == EINTR);
		if (flushResult != 0)
		{
			return Fail("flush temporary file for", path, errno, error);
		}

		const int closeResult = close(temporary.descriptor);
		temporary.descriptor = -1;
		if (closeResult != 0)
		{
			return Fail("close temporary file for", path, errno, error);
		}
		if (rename(temporary.name.data(), path.c_str()) != 0)
		{
			return Fail("replace", path, errno, error);
		}
		temporary.removeOnExit = false;
		return FlushParent(path, error);
	}

	bool RemoveFileIfExists(const std::string &path, std::string &error)
	{
		error.clear();
		if (unlink(path.c_str()) == 0)
		{
			return FlushParent(path, error);
		}
		if (errno == ENOENT)
		{
			return true;
		}
		return Fail("remove", path, errno, error);
	}
}
}
