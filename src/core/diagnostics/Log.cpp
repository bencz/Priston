#include "Log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <mutex>

#include "platform/Platform.h"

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

	FILE *EnsureLogFile()
	{
		if(g_logFile)
			return g_logFile;
#ifdef _WIN32
		if(fopen_s(&g_logFile, "DemoViewer.log", "ab") != 0)
			g_logFile = nullptr;
#else
		g_logFile = fopen("DemoViewer.log", "ab");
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
