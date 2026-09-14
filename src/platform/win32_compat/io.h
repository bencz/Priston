#pragma once

// Microsoft CRT file-descriptor names used by a few original translation
// units. The POSIX CRT provides the same operations without the underscore.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define _access access
#define _chmod chmod
#define _close close
#define _lseek lseek
#define _open open
#define _read read
#define _tell(fd) lseek((fd), 0, SEEK_CUR)
#define _unlink unlink
#define _write write
