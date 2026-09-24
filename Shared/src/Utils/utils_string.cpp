#include "utils_string.h"

char *GetWord(char *q, char *p)
{


	while((*p == 32) || (*p == 9) || (*p == 58))
	{
		p++;
	}

	while(*p && (*p != 32) && (*p != 9) && (*p != 58))
	{
		if(*p == '\n' || *p == '\r') break;
		*q++ = *p++;
	}
	*q++ = 0;



	return p;
}

char *GetString(char *q, char *p)
{

	while(*p && *p != 34) p++;
	if(!*p) { *q = 0; return p; }

	p++;

	while((*p != 34))
	{
		if(*p == 0 || *p == 0x0D || *p == 0x0A) break;
		*q++ = *p++;
	}

	if(*p) p++;

	*q++ = 0;

	return p;
}
