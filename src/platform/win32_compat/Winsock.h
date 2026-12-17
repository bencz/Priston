#pragma once

#include "platform/Types.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

using SOCKET = int;
using SOCKADDR = struct sockaddr;
using PSOCKADDR = SOCKADDR*;
using HOSTENT = struct hostent;
using PHOSTENT = HOSTENT*;

struct IN_ADDR
{
    struct Parts
    {
        union
        {
            struct { BYTE s_b1, s_b2, s_b3, s_b4; } S_un_b;
            struct { WORD s_w1, s_w2; } S_un_w;
            DWORD S_addr;
        };
    };

    union
    {
        Parts S_un;
        DWORD s_addr;
    };
};

struct SOCKADDR_IN
{
    short sin_family;
    unsigned short sin_port;
    IN_ADDR sin_addr;
    char sin_zero[8];
};

using PSOCKADDR_IN = SOCKADDR_IN*;

static_assert(sizeof(IN_ADDR) == sizeof(in_addr));
static_assert(sizeof(SOCKADDR_IN) == sizeof(sockaddr_in));

struct WSADATA
{
    WORD wVersion = 0;
    WORD wHighVersion = 0;
};

constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
constexpr long FD_READ = 0x01;
constexpr long FD_WRITE = 0x02;
constexpr long FD_OOB = 0x04;
constexpr long FD_ACCEPT = 0x08;
constexpr long FD_CONNECT = 0x10;
constexpr long FD_CLOSE = 0x20;

#ifndef MAKEWORD
#define MAKEWORD(low, high) static_cast<WORD>((static_cast<BYTE>(low)) | (static_cast<WORD>(static_cast<BYTE>(high)) << 8u))
#endif
#define WSAGETSELECTEVENT(value) LOWORD(value)
#define WSAGETSELECTERROR(value) HIWORD(value)

int PristonWSAStartup(WORD version, WSADATA* data);
int PristonWSACleanup();
int PristonWSAGetLastError();
int PristonWSAAsyncSelect(SOCKET socket, HWND window, UINT message, long events);
int PristonCloseSocket(SOCKET socket);
int PristonIoctlSocket(SOCKET socket, long command, DWORD* value);
int PristonGetSockOpt(SOCKET socket, int level, int option, char* value, int* size);
SOCKET PristonAccept(SOCKET socket, struct sockaddr* address, int* size);
int PristonRecv(SOCKET socket, char* buffer, int length, int flags);
int PristonSend(SOCKET socket, const char* buffer, int length, int flags);
PHOSTENT PristonGetHostByName(const char* name);
char* PristonInetNtoa(IN_ADDR address);

#define WSAStartup PristonWSAStartup
#define WSACleanup PristonWSACleanup
#define WSAGetLastError PristonWSAGetLastError
#define WSAAsyncSelect PristonWSAAsyncSelect
#define closesocket PristonCloseSocket
#define ioctlsocket PristonIoctlSocket
#define getsockopt PristonGetSockOpt
#define accept PristonAccept
#define recv PristonRecv
#define send PristonSend
#define gethostbyname PristonGetHostByName
#define inet_ntoa PristonInetNtoa
