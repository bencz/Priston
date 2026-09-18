#include "common.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"

#include <climits>
#include <iostream>
#include <memory>
#include <stdexcept>

extern CRITICAL_SECTION cSendingSection;
extern DWORD dwBuyItemServerTime;
int rsRecvBuyShopItem(rsPLAYINFO*, TRANS_BUY_SHOPITEM*);

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void ResetQueue(smWINSOCK& socket)
{
    // Capture the real transport's output queue without a network thread.
    socket.sock = 1;
    socket.acc_sin = {};
    socket.hSendThread = nullptr;
    socket.EncPacketSendCount = 0;
    socket.bEncXor = 0;
    socket.smSendState = {};
    socket.smSendState.Sucess = TRUE;
}
TRANS_BUY_SHOPITEM Reply(smWINSOCK& socket)
{
    Require(socket.smSendState.NewData && socket.smSendState.BuffCnt > 0, "Shop did not acknowledge the request");
    // Decode into a full transport buffer (DecodePacket2 writes its trailer).
    BYTE decoded[smSOCKBUFF_SIZE]{};
    DecodePacket2(reinterpret_cast<BYTE*>(socket.smSendState.Buff), decoded, socket.bEncXor);
    TRANS_BUY_SHOPITEM reply{};
    std::memcpy(&reply, decoded, sizeof(reply));
    Require(reply.code == smTRANSCODE_SHOPTITEM && reply.size == sizeof(reply), "Invalid shop response");
    return reply;
}
TRANS_BUY_SHOPITEM Purchase(DWORD code, int count)
{
    TRANS_BUY_SHOPITEM request{};
    request.code = smTRANSCODE_SHOPTITEM;
    request.size = sizeof(request);
    request.ItemCount = count;
    request.sItem.CODE = request.sItem.sItemInfo.CODE = code;
    request.sItem.Class = ITEM_CLASS_POTION;
    request.sItem.w = request.sItem.h = 22;
    request.sItem.sItemInfo.Price = 500;
    request.sItem.sItemInfo.Weight = 1;
    ReformItem(&request.sItem.sItemInfo);
    return request;
}
}

int RunShopPurchaseTests()
{
    InitializeCriticalSection(&cSendingSection);
    smTransThreadMode = 0;
    auto socket = std::make_unique<smWINSOCK>();
    auto player = std::make_unique<rsPLAYINFO>();
    player->lpsmSock = socket.get();
    rsServerConfig.TestSeverMode = FALSE;
    rsServerConfig.ServerInventoryMode = TRUE;
    rsServerConfig.PotionMonitor = TRUE;
    const DWORD families[] = {sinPL1, sinPM1, sinPS1};
    for (int family = 0; family < 3; ++family)
        for (int count : {1, 2, 50})
        {
            ResetQueue(*socket);
            player->ServerMoney = 100000;
            const int before = player->ServerPotion[family][0];
            auto request = Purchase(families[family] | sin01, count);
            Require(rsRecvBuyShopItem(player.get(), &request), "Normal-mode potion purchase was rejected");
            const auto reply = Reply(*socket);
            Require(reply.ItemCount == count && reply.sItem.sItemInfo.CODE == request.sItem.sItemInfo.CODE,
                    "Purchase acknowledgment changed the item or quantity");
            Require(player->ServerMoney == 100000 - 500 * count, "Shop charged the wrong total");
            Require(player->ServerPotion[family][0] == before + count, "Server did not grant the purchased potions");
        }
    for (int count : {0, -1, INT_MAX, 50})
    {
        ResetQueue(*socket);
        player->ServerMoney = 1000;
        const int before = player->ServerPotion[1][0];
        auto request = Purchase(sinPM1 | sin01, count);
        Require(!rsRecvBuyShopItem(player.get(), &request), "Invalid/unaffordable purchase was accepted");
        Require(Reply(*socket).ItemCount == 0, "Rejected purchase did not release the client");
        Require(player->ServerMoney == 1000 && player->ServerPotion[1][0] == before, "Rejected purchase changed money or items");
    }
    ResetQueue(*socket);
    auto forged = Purchase(sinPM1 | sin01, 1);
    forged.sItem.sItemInfo.ItemHeader.dwChkSum ^= 1;
    Require(!rsRecvBuyShopItem(player.get(), &forged) && Reply(*socket).ItemCount == 0, "Invalid item authentication was accepted");

    auto owner = std::make_unique<smCHAR>();
    lpCurPlayer = owner.get();
    sinChar = &owner->smCharInfo;
    sinChar->Money = 100000;
    sinChar->Weight[1] = 1000;
    BuyItemServerFlag = 1;
    dwBuyItemServerTime = 35;
    Require(!cShop.RecvBuyItemToServer(nullptr, 0), "Rejected purchase was treated as an item grant");
    Require(!BuyItemServerFlag && !dwBuyItemServerTime && sinChar->Money == 100000, "Rejected purchase kept the client pending or charged gold");
    auto request = Purchase(sinPM1 | sin01, 2);
    smWsockDataServer = nullptr;
    Require(!cShop.SendBuyItemToServer(&request.sItem, 2) && !BuyItemServerFlag, "Failed send left the shop blocked");
    ResetQueue(*socket);
    smWsockDataServer = socket.get();
    Require(cShop.SendBuyItemToServer(&request.sItem, 2) && BuyItemServerFlag, "Next purchase stayed blocked");
    Require(Reply(*socket).ItemCount == 2, "Client sent the wrong quantity");
    smWsockDataServer = nullptr;
    lpCurPlayer = nullptr;
    sinChar = nullptr;
    DeleteCriticalSection(&cSendingSection);
    std::cout << "Shop quantities, normal-mode mana, rejection acknowledgment and retry passed.\n";
    return 0;
}
