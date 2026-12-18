#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "app/config/fileread.h"
#include "game/world/playsub.h"
#include "serialization/ZeroRunCodec.h"

#include <cstdint>
#include <climits>
#include <iostream>
#include <memory>
#include <stdexcept>

extern CRITICAL_SECTION cSendingSection;
extern DWORD dwBuyItemServerTime;
int rsRecvBuyShopItem(rsPLAYINFO*, TRANS_BUY_SHOPITEM*);
int rsRecvSellShopItem(rsPLAYINFO*, TRANS_ITEMINFO*);
int srLinkNpcItem(smCHAR*);
extern sDEF_ITEMINFO* DefaultItems;
extern int DefaultItemCount;
void rsIndexDefaultItems();
extern int MessageButtonPosi;

namespace
{
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void ResetQueue(smWINSOCK& socket)
{
    // Capture the real transport's output queue without a network thread.
    ClearPacketSendQue(&socket);
    socket.PacketSendQueCnt = 0;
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
// A potion merchant selling the three potion families at 500, as the server loads one: the definitions, their
// shop form and the NPC's sell list.
struct Merchant
{
    std::unique_ptr<sDEF_ITEMINFO[]> definitions = std::make_unique<sDEF_ITEMINFO[]>(3);
    smCHAR npc{};
    sDEF_ITEMINFO* previous = DefaultItems;
    int previousCount = DefaultItemCount;

    Merchant()
    {
        const DWORD codes[] = {sinPL1 | sin01, sinPM1 | sin01, sinPS1 | sin01};
        for (int i = 0; i < 3; ++i)
        {
            sITEMINFO& item = definitions[i].Item;
            item.CODE = codes[i];
            item.Price = 500;
            item.Weight = 1;
            ReformItem(&item);
            definitions[i].DefCompressDataLen = EecodeCompress(reinterpret_cast<BYTE*>(&item),
                reinterpret_cast<BYTE*>(definitions[i].DefCompressData), sizeof(item), sizeof(definitions[i].DefCompressData));
            npc.smMonsterInfo.SellEtcItemCode[i] = codes[i];
        }
        npc.smMonsterInfo.SellEtcItemCount = 3;
        DefaultItems = definitions.get();
        DefaultItemCount = 3;
        rsIndexDefaultItems();
        Require(srLinkNpcItem(&npc), "the merchant's sell list did not link");
        // Linking again reads the codes, not the definitions linked the first time.
        Require(srLinkNpcItem(&npc) && npc.smMonsterInfo.SellEtcItem[2] == &definitions[2],
            "a second link lost the merchant's sell list");
    }
    ~Merchant()
    {
        DefaultItems = previous;
        DefaultItemCount = previousCount;
        rsIndexDefaultItems();
    }
};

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
template<class T> T Packet(smWINSOCK& socket)
{
    Require(socket.smSendState.NewData, "Missing sale packet");
    BYTE decoded[smSOCKBUFF_SIZE]{};
    DecodePacket2(reinterpret_cast<BYTE*>(socket.smSendState.Buff), decoded, socket.bEncXor);
    T packet{};
    std::memcpy(&packet, decoded, sizeof(packet));
    Require(packet.size == sizeof(packet), "Wrong sale packet size");
    return packet;
}

void SaleShortcut(smWINSOCK& socket)
{
    std::fill(std::begin(cInvenTory.InvenItem), std::end(cInvenTory.InvenItem), sITEM{});
    MouseItem = {};
    cInvenTory.OpenFlag = cShop.OpenFlag = 1;
    sinChar->Level = 50;
    sinChar->JOB_CODE = JOBCODE_MECHANICIAN;
    sinChar->Money = 100000;
    sinChar->Weight[1] = 10000;
    sinChar->ChangeJob = 3;
    UiImage icon(44, 66);
    auto prepare = [&](bool potion) -> sITEM& {
        cMessageBox.CloseMessage();
        auto& item = cInvenTory.InvenItem[0];
        item = {};
        item.Flag = 1;
        item.CODE = item.sItemInfo.CODE = potion ? (sinPM1 | sin01) : (sinDA1 | sin01);
        item.Class = potion ? ITEM_CLASS_POTION : ITEM_CLASS_ARMOR;
        item.x = item.OldX = 21;
        item.y = item.OldY = 450;
        item.w = 44; item.h = 66;
        item.lpItem = &icon;
        item.SellPrice = 100;
        item.sItemInfo.Price = 1000;
        item.sItemInfo.PotionCount = potion ? 2 : 0;
        item.sItemInfo.Durability[0] = item.sItemInfo.Durability[1] = 100;
        std::strcpy(item.sItemInfo.ItemName, "Sale fixture");
        ReformItem(&item.sItemInfo);
        if (!potion)
        {
            item.sItemInfo.ItemHeader.Head = 1;
            // Fixed authenticated equipment fixture; clients only sign potions/money.
            item.sItemInfo.ItemHeader.dwChkSum = 13270;
            Require(CheckItemForm(&item.sItemInfo), "Invalid equipment fixture");
        }
        cInvenTory.ReFormInvenItem();
        ResetInvenItemCode();
        ReformCharForm();
        ResetQueue(socket);
        CursorClass = 1;
        pCursorPos = {30, 460};
        return item;
    };
    for (bool confirm : {false, true})
    {
        auto& item = prepare(false);
        cInvenTory.RButtonDown(30, 460);
        Require(sMessageBox3[MESSAGE_SELL_HIGHRANK_ITEM].Flag, "Right click did not open equipment confirmation");
        Require(!item.Flag && !MouseItem.Flag, "Pending sale did not reserve the equipment");
        Require(!socket.smSendState.NewData, "Pending sale sent a packet before confirmation");
        Require(sinChar->Money == 100000, "Pending sale changed the gold");
        CheckInvenItemCode(); // The game loop also runs while confirmation is open.
        Require(!socket.smSendState.NewData, "Pending sale triggered an inventory-integrity report");
        MessageButtonPosi = confirm ? 1 : 2;
        cMessageBox.LButtonDown(0, 0);
        if (confirm)
        {
            Require(socket.smSendState.NewData && !MouseItem.Flag,
                "Confirmed right-click sale was not sent");
            Require(Packet<TRANS_ITEMINFO>(socket).code == smTRANSCODE_SHOP_SELLITEM,
                "Confirmation sent an integrity report instead of a sale");
        }
        else
        {
            bool restored = false;
            for (const auto& entry : cInvenTory.InvenItem)
                restored |= entry.Flag && entry.CODE == (sinDA1 | sin01);
            Require(restored && !MouseItem.Flag && !socket.smSendState.NewData,
                "Cancelling sale lost the inventory item or sent a sale");
        }
        ResetQueue(socket);
        CheckInvenItemCode();
        cInvenTory.CheckInvenItemForm();
        Require(!socket.smSendState.NewData, "Completing/cancelling sale left invalid inventory state");
        std::fill(std::begin(cInvenTory.InvenItem), std::end(cInvenTory.InvenItem), sITEM{});
    }
    auto& potion = prepare(true);
    cInvenTory.RButtonDown(30, 460);
    Require(sMessageBox2[MESSAGE_SELL_ITEM].Flag && pMessageItem == &potion && potion.Flag &&
        potion.sItemInfo.PotionCount == 2 && !socket.smSendState.NewData,
        "Potion shortcut consumed/sold the stack without quantity confirmation");
    cMessageBox.CloseMessage();
    potion = {};
    MouseItem = {};
    pMessageItem = nullptr;
    cInvenTory.OpenFlag = cShop.OpenFlag = 0;
}

void Sales(smWINSOCK& socket, rsPLAYINFO& player)
{
    BuyItemServerFlag = 0;
    sinChar->Level = 50;
    sinChar->ChangeJob = 3;
    for (bool onMouse : {false, true})
    for (DWORD size : {sin01, sin02, sin03, sin04})
    for (DWORD family : {sinPL1, sinPM1, sinPS1})
    {
        auto& item = onMouse ? MouseItem : cInvenTory.InvenItem[0];
        item = Purchase(family | size, 50).sItem;
        item.Flag = 1;
        item.SellPrice = 100;
        item.sItemInfo.PotionCount = 50;
        ReformItem(&item.sItemInfo);
        player.ServerMoney = sinChar->Money = 1000;
        const int index = family == sinPL1 ? 0 : family == sinPM1 ? 1 : 2;
        const int sizeIndex = static_cast<int>((size >> 8) - 1);
        player.ServerPotion[index][sizeIndex] = 50;
        cInvenTory.ReFormPotionNum();
        cInvenTory.ReFormMousePotionNum();
        ResetPotion();
        for (int count : {1, 2, 47})
        {
            const int before = item.sItemInfo.PotionCount;
            const int money = sinChar->Money;
            CursorClass = onMouse ? 0 : SIN_CURSOR_SELL;
            ResetQueue(socket);
            pMessageItem = &item;
            sMessageBox2[MESSAGE_SELL_ITEM].Count = count;
            Require(cMessageBox.CheckOkMessageBox(MESSAGE_SELL_ITEM), "Sale dialog failed");
            Require(cShop.HasPendingPotionSale() && item.Flag && item.sItemInfo.PotionCount == before &&
                sinChar->Money == money, "Sale changed the stack before server acknowledgment");
            auto request = Packet<TRANS_ITEMINFO>(socket);
            Require(request.x == count && request.Item.CODE == item.CODE, "Wrong sale quantity/item");
            ResetQueue(socket);
            Require(rsRecvSellShopItem(&player, &request), "Valid potion sale rejected");
            const auto reply = Packet<smTRANS_COMMAND_EX>(socket);
            Require(reply.WxParam == count && reply.EParam == count * 100, "Wrong sale price/count");
            Require(cShop.RecvPotionSale(reply), "Client rejected valid sale acknowledgment");
            Require(CursorClass == (onMouse ? (before == count ? SIN_CURSOR_DEFAULT : 0) : SIN_CURSOR_SELL),
                "Sale left the cursor hidden or changed a partial-stack/sell cursor");
            Require(!cShop.HasPendingPotionSale() && item.sItemInfo.PotionCount == before - count &&
                player.ServerPotion[index][sizeIndex] == before - count &&
                sinChar->Money == money + count * 100 && player.ServerMoney == sinChar->Money,
                "Sale desynchronized quantity or money");
            Require(!cShop.RecvPotionSale(reply) && sinChar->Money == player.ServerMoney, "Duplicate sale credited gold twice");
            ResetQueue(socket);
            cInvenTory.CheckPotionNumForm();
            cInvenTory.CheckMousePotionNumForm();
            Require(!socket.smSendState.NewData, "Sale triggered a potion mismatch/disconnect report on the next input");
        }
        Require(!item.Flag, "Whole-stack sale left an item behind");
    }
    auto& item = cInvenTory.InvenItem[0];
    item = Purchase(sinPM1 | sin01, 2).sItem;
    item.Flag = 1;
    item.SellPrice = 100;
    item.sItemInfo.PotionCount = 2;
    ReformItem(&item.sItemInfo);
    player.ServerPotion[1][0] = 0;
    const int beforeMoney = sinChar->Money;
    ResetQueue(socket);
    Require(cShop.SellItemToShop(&item, 2), "Could not send rejection fixture");
    auto request = Packet<TRANS_ITEMINFO>(socket);
    ResetQueue(socket);
    Require(!rsRecvSellShopItem(&player, &request), "Server sold potions the player did not own");
    const auto rejection = Packet<smTRANS_COMMAND_EX>(socket);
    auto unrelated = rejection;
    ++unrelated.LxParam;
    Require(!cShop.RecvPotionSale(unrelated) && cShop.HasPendingPotionSale(), "Unrelated acknowledgment released pending sale");
    Require(!cShop.RecvPotionSale(rejection) && !cShop.HasPendingPotionSale() && item.Flag &&
        item.sItemInfo.PotionCount == 2 && sinChar->Money == beforeMoney, "Rejected sale lost items or money");
    for (int count : {0, -1, INT_MAX})
    {
        ResetQueue(socket);
        request.x = count;
        Require(!rsRecvSellShopItem(&player, &request) && Packet<smTRANS_COMMAND_EX>(socket).WxParam == 0,
            "Invalid sale quantity accepted");
    }
    smWsockDataServer = nullptr;
    Require(!cShop.SellItemToShop(&item, 1) && !cShop.HasPendingPotionSale() && item.sItemInfo.PotionCount == 2,
        "Failed send lost the stack or locked the inventory");
    smWsockDataServer = &socket;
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
    Merchant merchant;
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
    // The client describes the item it buys; the server sells its own: a lowered price or raised stats do not
    // carry over, and an item no merchant sells is refused.
    ResetQueue(*socket);
    player->ServerMoney = 100000;
    auto forged = Purchase(sinPM1 | sin01, 1);
    forged.sItem.sItemInfo.Price = 1;
    forged.sItem.sItemInfo.Damage[1] = 999;
    ReformItem(&forged.sItem.sItemInfo);
    Require(rsRecvBuyShopItem(player.get(), &forged), "a purchase of a sold item was refused");
    const auto sold = Reply(*socket);
    Require(sold.sItem.sItemInfo.Price == 500 && sold.sItem.sItemInfo.Damage[1] == 0 && player->ServerMoney == 100000 - 500,
        "the server took the client's price or stats");
    ResetQueue(*socket);
    auto unsold = Purchase(sinWA1 | sin01, 1);
    Require(!rsRecvBuyShopItem(player.get(), &unsold) && Reply(*socket).ItemCount == 0 && player->ServerMoney == 100000 - 500,
        "an item no merchant sells was sold");

    auto owner = std::make_unique<smCHAR>();
    // This fixture has no character/model loader to initialize these fields.
    owner->smCharInfo = {};
    owner->MotionInfo = nullptr;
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
    Sales(*socket, *player);
    SaleShortcut(*socket);
    smWsockDataServer = nullptr;
    lpCurPlayer = nullptr;
    sinChar = nullptr;
    ClearPacketSendQue(socket.get());
    DeleteCriticalSection(&cSendingSection);
    std::cout << "Shop purchases, potion sales, quantities, acknowledgments and rejection preservation passed.\n";
    return 0;
}
