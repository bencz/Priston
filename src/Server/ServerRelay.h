#pragma once

#include "platform/Types.h"

#include <cstddef>
#include <string_view>

struct TRANS_SEND_DATASERVER;
struct SERVER_RELAY_SEQUENCE;

// Packets one server sends another through the player's client. The client forwards them whole and cannot read a
// forged or replayed one into the receiving server: each carries an HMAC-SHA256 over the sending server's start, its
// relay counter, the route and the packet, under a key only the servers hold.
namespace Priston::ServerRelay
{
// The bytes before the relayed packet.
std::size_t HeaderSize();

// Starts this server's relays with the key the servers of separate processes share (64 hex digits), or with a
// key of its own when none is given. False for a malformed key.
bool Init(std::string_view hexKey);

// smTRANSCODE_SEND_DATASERVER and the other routes a client forwards.
bool IsRoute(DWORD code);
// A packet only servers send: the receiving server takes it only from an opened relay.
bool ServerOnly(DWORD code);

// Seals a packet (its size is its first int) for a route; false when it does not fit.
bool Seal(DWORD route, const void* packet, TRANS_SEND_DATASERVER& relay);
// Opens a relay received on a session into packet; false for a forged, replayed or malformed one.
bool Open(SERVER_RELAY_SEQUENCE& sequence, const void* relay, std::size_t size, void* packet, std::size_t capacity);
}
