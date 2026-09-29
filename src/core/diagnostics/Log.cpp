#include "Log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <filesystem>
#include <mutex>

#include "platform/Platform.h"

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

Log *Log::getInstance()
{
	static Log instance;
	return &instance;
}

namespace
{
	// Guards both the format scratch buffers and the shared file handle so
	// concurrent log calls cannot interleave their output or race on fopen.
	std::mutex g_logMutex;

	// Opened once on first use and kept open for the process lifetime. The CRT
	// flushes and closes it on normal exit; we fflush every line so a crash
	// still leaves the log intact. This replaces the previous fopen/fwrite/
	// fclose-per-call pattern (3 syscalls per line) with a single buffered write.
	FILE *g_logFile = nullptr;

	// Next to the executable, where the game runs, whatever the working
	// directory at the first log line: tools and tests change it freely.
	std::filesystem::path LogPath()
	{
		std::filesystem::path executable;
#ifdef _WIN32
		wchar_t buffer[32768];
		const DWORD length = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0])));
		if(length > 0 && length < sizeof(buffer) / sizeof(buffer[0]))
			executable.assign(buffer, buffer + length);
#elif defined(__APPLE__)
		char buffer[4096];
		uint32_t size = sizeof(buffer);
		if(_NSGetExecutablePath(buffer, &size) == 0)
			executable = buffer;
#else
		std::error_code error;
		executable = std::filesystem::read_symlink("/proc/self/exe", error);
#endif
		return executable.empty() ? std::filesystem::path("DemoViewer.log") : executable.parent_path() / "DemoViewer.log";
	}

	FILE *EnsureLogFile()
	{
		if(g_logFile)
			return g_logFile;
		const auto path = LogPath();
#ifdef _WIN32
		if(_wfopen_s(&g_logFile, path.c_str(), L"ab") != 0)
			g_logFile = nullptr;
#else
		g_logFile = fopen(path.c_str(), "ab");
#endif
		return g_logFile;
	}
}

void Log::output(int level, const char *format, ...)
{
	char message[2048];
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);

	char line[2200];
	int len = snprintf(line, sizeof(line), "[%s] %s\r\n", level == LOG_ERROR ? "ERROR" : "DEBUG", message);
	if(len < 0)
		return;
	if(len >= (int)sizeof(line))
		len = (int)sizeof(line) - 1;

	std::lock_guard<std::mutex> lock(g_logMutex);

#ifdef _WIN32
	OutputDebugStringA(line);
#else
	fputs(line, stderr);
#endif

	FILE *fp = EnsureLogFile();
	if(fp)
	{
		fwrite(line, 1, (size_t)len, fp);
		fflush(fp);
	}
}
