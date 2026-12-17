#include <iostream>
#include <chrono>
#include <cstdarg>
#include "GameLog.h"

namespace
{
// Taken while the program's statics initialize, before WinMain.
const std::chrono::steady_clock::time_point ProcessStart = std::chrono::steady_clock::now();
std::chrono::steady_clock::time_point PreviousStep = ProcessStart;
}

void Utils_DeleteLogFiles()
{
	::remove( "error.log");
	::remove( "debug.log");
}

void Utils_Log(DWORD type, const char* msg, ...)
{
	if(type == LOG_DEBUG)
	{
		#if !defined(_DEBUG) && !defined(DEBUG)
			return;
		#endif
	}

	char buffer[1024];
	va_list args;
    va_start (args, msg);
	vsnprintf(buffer, sizeof(buffer), msg, args);
	va_end(args);

	//Console Log
	if(type == LOG_ERROR)
		std::cout << "ERROR: " << buffer << std::endl;
	else if(type == LOG_GAME)
		std::cout << "GAME: " << buffer << std::endl;
	else if(type == LOG_DEBUG)
		std::cout << "DEBUG: " << buffer << std::endl;

	FILE *fpc_log = NULL;

	if(type == LOG_ERROR)
		fpc_log = fopen(ErrorLogFile,"a+t");
	else if(type == LOG_GAME)
		fpc_log = fopen(GameLogFile,"a+t");
	else if(type == LOG_DEBUG)
		fpc_log = fopen(DebugLogFile,"a+t");

	if( fpc_log == NULL )
		return;
	
	fprintf(fpc_log,"%s\n",buffer);
	fclose(fpc_log);
	fpc_log = NULL;
}

void Utils_LogTimeline(const char* step)
{
	const auto now = std::chrono::steady_clock::now();
	const auto milliseconds = [](std::chrono::steady_clock::duration span) {
		return std::chrono::duration<double, std::milli>(span).count();
	};
	Utils_Log(LOG_GAME, "Timeline: %s at %.1f ms (+%.1f ms)", step, milliseconds(now - ProcessStart),
		milliseconds(now - PreviousStep));
	PreviousStep = now;
}
