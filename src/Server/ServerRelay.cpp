#include "Server/ServerRelay.h"

#include "app/sinLinkHeader.h"
#include "platform/Crypto.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <vector>

namespace Priston::ServerRelay
{
namespace
{
struct State
{
    std::array<std::uint8_t, 32> Key{};
    DWORD Boot = 0;
    std::atomic<DWORD> Counter{0};
    bool Ready = false;
};

State& Relays()
{
    static State state;
    return state;
}

int HexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void EnsureReady()
{
    if (!Relays().Ready) Init({});
}

std::array<std::uint8_t, Platform::HmacSha256Size> Tag(DWORD boot, DWORD counter, DWORD route, const void* packet,
    std::size_t size)
{
    std::vector<std::uint8_t> message(sizeof(DWORD) * 3 + size);
    const DWORD fields[3] = {boot, counter, route};
    std::memcpy(message.data(), fields, sizeof(fields));
    std::memcpy(message.data() + sizeof(fields), packet, size);
    std::array<std::uint8_t, Platform::HmacSha256Size> tag{};
    Platform::HmacSha256(Relays().Key.data(), Relays().Key.size(), message.data(), message.size(), tag.data());
    return tag;
}

bool SameTag(const std::uint8_t* a, const std::uint8_t* b)
{
    std::uint8_t difference = 0;
    for (std::size_t i = 0; i < Platform::HmacSha256Size; ++i) difference |= a[i] ^ b[i];
    return difference == 0;
}
}

std::size_t HeaderSize()
{
    return offsetof(TRANS_SEND_DATASERVER, szBuff);
}

bool Init(std::string_view hexKey)
{
    State& state = Relays();
    if (hexKey.empty())
        Platform::RandomBytes(state.Key.data(), state.Key.size());
    else
    {
        if (hexKey.size() != state.Key.size() * 2) return false;
        for (std::size_t i = 0; i < state.Key.size(); ++i)
        {
            const int high = HexDigit(hexKey[i * 2]), low = HexDigit(hexKey[i * 2 + 1]);
            if (high < 0 || low < 0) return false;
            state.Key[i] = static_cast<std::uint8_t>(high << 4 | low);
        }
    }
    do Platform::RandomBytes(reinterpret_cast<std::uint8_t*>(&state.Boot), sizeof(state.Boot));
    while (state.Boot == 0);
    state.Counter = 0;
    state.Ready = true;
    return true;
}

bool IsRoute(DWORD code)
{
    switch (code)
    {
    case smTRANSCODE_SEND_DATASERVER:
    case smTRANSCODE_SEND_GAMESERVER:
    case smTRANSCODE_SEND_AREASERVER:
    case smTRANSCODE_SEND_AGAME_SERVER:
    case smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2:
    case smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA3:
    case smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA4:
        return true;
    default:
        return false;
    }
}

bool ServerOnly(DWORD code)
{
    switch (code)
    {
    case smTRANSCODE_AGING_DATA:
    case smTRANSCODE_FORCEORB_DATA:
    case smTRANSCODE_BOOSTER_DATA:
    case smTRANSCODE_SKILLDELAY_DATA:      // also smTRANSCODE_PRIMEITEM_DATA4
    case smTRANSCODE_PRIMEITEM_DATA:
    case smTRANSCODE_PRIMEITEM_DATA2:
    case smTRANSCODE_PRIMEITEM_DATA3:
    case smTRANSCODE_PCBANG_PET:
    case smTRANSCODE_PHENIX_PET:
    case smTRANSCODE_BLESSCASTLE_TAX:
    case smTRANSCODE_CHECK_ADMINMODE:
    case smTRANSCODE_CHECK_EXPDATA:
    case smTRANSCODE_PREMIUMITEM_INIT:
    case smTRANSCODE_REC_ADMIN_COMMAND:
    case smTRANSCODE_SOD_RESULT:
    case smTRANSCODE_UPDATE_SERVER_PARAM:
    case smTRANSCODE_BAD_PLAYER:
    case smTRANSCODE_USER_ID:
        return true;
    default:
        return false;
    }
}

bool Seal(DWORD route, const void* packet, TRANS_SEND_DATASERVER& relay)
{
    EnsureReady();
    const int size = *static_cast<const int*>(packet);
    if (size < static_cast<int>(sizeof(int) * 2) || size > static_cast<int>(sizeof(relay.szBuff))) return false;
    State& state = Relays();
    relay.code = static_cast<int>(route);
    relay.size = static_cast<int>(HeaderSize()) + size;
    relay.Boot = state.Boot;
    relay.Counter = ++state.Counter;
    std::memcpy(relay.szBuff, packet, static_cast<std::size_t>(size));
    const auto tag = Tag(relay.Boot, relay.Counter, route, packet, static_cast<std::size_t>(size));
    std::memcpy(relay.Tag, tag.data(), tag.size());
    return true;
}

bool Open(SERVER_RELAY_SEQUENCE& sequence, const void* data, std::size_t size, void* packet, std::size_t capacity)
{
    EnsureReady();
    if (size < HeaderSize() + sizeof(int) * 2 || size > sizeof(TRANS_SEND_DATASERVER)) return false;
    TRANS_SEND_DATASERVER relay;
    std::memcpy(&relay, data, size);
    const int inner = *reinterpret_cast<const int*>(relay.szBuff);
    if (inner < static_cast<int>(sizeof(int) * 2) || HeaderSize() + static_cast<std::size_t>(inner) != size ||
        static_cast<std::size_t>(inner) > capacity || relay.Boot == 0)
        return false;
    const auto tag = Tag(relay.Boot, relay.Counter, static_cast<DWORD>(relay.code), relay.szBuff,
        static_cast<std::size_t>(inner));
    if (!SameTag(tag.data(), relay.Tag)) return false;

    // One slot per sending server start; a counter at or below the last opened one is a replay.
    int slot = -1;
    for (int i = 0; i < 4 && slot < 0; ++i)
        if (sequence.Boot[i] == relay.Boot) slot = i;
    if (slot >= 0 && relay.Counter <= sequence.Counter[slot]) return false;
    if (slot < 0)
    {
        slot = static_cast<int>(std::find(std::begin(sequence.Boot), std::end(sequence.Boot), 0u) - std::begin(sequence.Boot));
        if (slot == 4)
        {
            std::copy(std::begin(sequence.Boot) + 1, std::end(sequence.Boot), std::begin(sequence.Boot));
            std::copy(std::begin(sequence.Counter) + 1, std::end(sequence.Counter), std::begin(sequence.Counter));
            slot = 3;
        }
        sequence.Boot[slot] = relay.Boot;
    }
    sequence.Counter[slot] = relay.Counter;
    std::memcpy(packet, relay.szBuff, static_cast<std::size_t>(inner));
    return true;
}
}
