#ifndef _UTILS_STRING_H_
#define _UTILS_STRING_H_


// Byte-oriented script tokens; no text transcoding. Callers provide sufficient
// output storage. GetWord splits space/tab/colon and stops at CR/LF/NUL.
// GetString extracts the next quoted value, also terminating at CR/LF/NUL.
char *GetWord(char *output, char *input);
char *GetString(char *output, char *input);

#endif