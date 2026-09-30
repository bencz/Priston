#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/HoLinkHeader.h"

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

// Stands in for the socket or decode buffer, which the dispatcher reuses as
// soon as HoRecvMessage returns.
std::vector<char> TransientBuffer(const void *packet, std::size_t length)
{
    std::vector<char> buffer(smSOCKBUFF_SIZE, '\x7f');
    std::memcpy(buffer.data(), packet, length);
    return buffer;
}

void Scribble(std::vector<char> &buffer)
{
    std::memset(buffer.data(), 0x5a, buffer.size());
}

void TestRefusalOutlivesBuffer()
{
    smTRANS_COMMAND refusal{};
    refusal.size = sizeof(refusal);
    refusal.code = smTRANSCODE_FAILCONNECT;
    refusal.WParam = -4;
    refusal.EParam = 2;
    auto buffer = TransientBuffer(&refusal, sizeof(refusal));
    ServerLoginError = NULL;
    HoRecvMessage(smTRANSCODE_FAILCONNECT, buffer.data());
    Scribble(buffer);
    Require(ServerLoginError && static_cast<void *>(ServerLoginError) != buffer.data(),
        "Login refusal still points into the receive buffer");
    Require(ServerLoginError->WParam == -4 && ServerLoginError->EParam == 2,
        "Login refusal changed after its buffer was reused");
}

void TestCharacterReplyOutlivesBuffer()
{
    smTRANS_CHAR_COMMAND2 reply{};
    reply.size = sizeof(reply);
    reply.code = smTRANSCODE_ISRECORDDATA;
    reply.WParam = 1;
    std::strcpy(reply.szName, "Panzer");
    auto buffer = TransientBuffer(&reply, sizeof(reply));
    ServerReturn = NULL;
    HoRecvMessage(smTRANSCODE_ISRECORDDATA, buffer.data());
    Scribble(buffer);
    Require(ServerReturn && ServerReturn->WParam == 1 && std::strcmp(ServerReturn->szName, "Panzer") == 0,
        "Character command reply changed after its buffer was reused");
}

void TestServerListUsesPacketSize()
{
    TRANS_SERVER_LIST list{};
    list.code = smTRANSCODE_SERVER_INFO;
    list.ServerCount = 1;
    std::strcpy(list.szServerName, "TestServer1");
    std::strcpy(list.ServerInfo[0].szServerName, "TestServer");
    std::strcpy(list.ServerInfo[0].szServerIp1, "127.0.0.1");
    std::strcpy(list.ServerInfo[0].szServerIp2, "127.0.0.2");
    std::strcpy(list.ServerInfo[0].szServerIp3, "127.0.0.3");
    list.ServerInfo[0].dwServerPort1 = 10009;
    list.ServerInfo[0].dwServerPort2 = 10010;
    list.ServerInfo[0].dwServerPort3 = 10011;
    // The server sends only the entries in use, as rsSendServerList does.
    list.size = static_cast<int>(sizeof(list) - sizeof(_TRANS_SERVER_INFO) * (TRANS_SERVER_MAX - 1));
    auto buffer = TransientBuffer(&list, static_cast<std::size_t>(list.size));
    DownServerListInfo = NULL;
    HoRecvMessage(smTRANSCODE_SERVER_INFO, buffer.data());
    Scribble(buffer);
    Require(DownServerListInfo && DownServerListInfo->ServerCount == 1, "Server list was not retained");
    Require(DownServerListInfo->ServerInfo[1].szServerName[0] == 0 && DownServerListInfo->ServerInfo[1].dwServerPort1 == 0,
        "Bytes after the server list packet were copied");
    Require(UserServerListInfoCount == 1 && std::strcmp(UserServerListInfo[0].szServerIp2, "127.0.0.2") == 0 &&
        UserServerListInfo[0].dwServerPort3 == 10011 && std::strcmp(szConnServerName, "TestServer1") == 0,
        "Server list entry was not decoded");

    list.ServerCount = 1000;
    list.size = sizeof(list);
    std::memset(list.ServerInfo[0].szServerName, 'N', sizeof(list.ServerInfo[0].szServerName));
    buffer = TransientBuffer(&list, sizeof(list));
    HoRecvMessage(smTRANSCODE_SERVER_INFO, buffer.data());
    Require(UserServerListInfoCount == TRANS_SERVER_MAX, "Server count was not bounded by the packet layout");
    Require(std::strlen(UserServerListInfo[0].szServerName) == sizeof(UserServerListInfo[0].szServerName) - 1,
        "Unterminated server name was not bounded");
}

void TestCharacterListIsBounded()
{
    TRANS_USERCHAR_INFO characters{};
    characters.size = sizeof(characters);
    characters.code = smTRANSCODE_ID_SETUSERINFO;
    std::strcpy(characters.szID, "account");
    characters.PlayUserCount = 99;
    std::memset(characters.CharInfo[0].szName, 'A', sizeof(characters.CharInfo[0].szName));
    std::strcpy(characters.CharInfo[1].szName, "Second");
    characters.CharInfo[1].Level = 150;
    std::strcpy(UserAccount, "account");
    auto buffer = TransientBuffer(&characters, sizeof(characters));
    HoRecvMessage(smTRANSCODE_ID_SETUSERINFO, buffer.data());
    Scribble(buffer);
    Require(DownUserCharacterCount == sPLAY_CHAR_MAX, "Character count was not bounded by the packet layout");
    Require(std::strlen(DownUserCharacterInfo[0].Name) == sizeof(characters.CharInfo[0].szName),
        "Unterminated character name was not bounded");
    Require(std::strcmp(DownUserCharacterInfo[1].Name, "Second") == 0 && DownUserCharacterInfo[1].Level == 150,
        "Character entry was not decoded");
    Require(ServerUserCharacterInfo && ServerUserCharacterInfo->CharInfo[1].Level == 150,
        "Character list changed after its buffer was reused");
}
} // namespace

int RunLoginReplyTests()
{
    TestRefusalOutlivesBuffer();
    TestCharacterReplyOutlivesBuffer();
    TestServerListUsesPacketSize();
    TestCharacterListIsBounded();
    std::cout << "Login replies are retained by value and bounded by their packet layout.\n";
    return 0;
}
