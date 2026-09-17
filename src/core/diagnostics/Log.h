#pragma once

enum
{
	LOG_DEBUG = 0,
	LOG_ERROR = 1
};

class Log
{
public:
	static Log *getInstance();
	void output(int level, const char *format, ...);
};
