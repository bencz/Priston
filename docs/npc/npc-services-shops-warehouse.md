# NPC Services: Shops, Warehouse, Repair, Teleport, Skill Master, and Secondary Services

This document is an exhaustive reference for every NPC service implemented in the Priston Tale Classic server and client. It covers the buy/sell shop, warehouse/storage, repair, teleport/warp gate, skill master, and all secondary NPC service types. All claims are tied to explicit source file and line citations. Uncertainty is marked **UNVERIFIED**.

Cross-references:
- [docs/npc/npc-system-and-dispatch.md](npc-system-and-dispatch.md) — NPC model, spawn, packet dispatch, `smMonsterInfo` struct, wPlayClass table
- [docs/gameplay/items.md](../gameplay/items.md)
- [docs/gameplay/trade-and-warehouse.md](../gameplay/trade-and-warehouse.md)
- [docs/gameplay/skills.md](../gameplay/skills.md)

---

## 1. How NPC Services Are Activated

Every NPC service is activated through the same mechanism: the client sends an `smTRANSCODE_ATTACK_DAMAGE` packet (the standard melee-attack packet) targeting the NPC's object serial. The server recognizes that the target serial belongs to a non-player character (`lpChar`) and dispatches its services according to the flags set in `lpChar->smMonsterInfo`.

The full dispatch block lives in `src/server/Svr_Damge.cpp` starting at line 471. A 1.5-second rate limit is enforced at line 474:

```cpp
if ( abs( ( long )lpPlayInfo->dwLastAttackTime - ( long )dwTime ) > 1500 )
```

If the condition passes, `dwLastAttackTime` is updated and every service flag is checked sequentially. There is no early exit between independent service flags; the server sends all applicable service-open packets in a single player interaction. The only exception is the `QuestCode` path at line 480, which returns `TRUE` immediately if `rsProcessQuest()` returns `TRUE`.

### Service flag check order (Svr_Damge.cpp lines 478–690)

| Priority | Flag / Condition | Action |
|----------|-----------------|--------|
| 1 | `smMonsterInfo.QuestCode` | Quest NPC (early return if handled) |
| 2 | `szChatMessage[0]` | NPC dialog message whisper |
| 3 | `SellAttackItemCount\|SellDefenceItemCount\|SellEtcItemCount` | `SendShopItemList()` |
| 4 | `SkillMaster` | `SendSkillMenu()` |
| 5 | `WareHouseMaster` | `SendOpenWareHouse()` |
| 6 | `ItemMix` | `SendOpenMixItem(MixFlag)` |
| 7 | `Smelting` | `SendOpenSmelting()` |
| 8 | `Manufacture` | `SendOpenManufacture()` |
| 9 | `CollectMoney` | `SendOpenCollectMoney()` |
| 10 | `EventGift` | `SendOpenEventGift()` |
| 11 | `GiftExpress` | `smTRANSCODE_ITEM_EXPRESS` |
| 12 | `WingQuestNpc` | `smTRANSCODE_WING_NPC` (WParam=WingQuestNpc, LParam=0) |
| 13 | `TelePortNpc` | `smTRANSCODE_WING_NPC` (WParam=temp, LParam=TelePortNpc) |
| 14 | `StarPointNpc` (level gate) | `smTRANSCODE_OPEN_STARPOINT` |
| 15 | `GiveMoneyNpc` | `smTRANSCODE_OPEN_GIVEMONEY` |
| 16 | `EventNPC` | `smTRANSCODE_OPEN_COLLECT` (=5) or `SendOpenEvent()` |
| 17 | `ItemAging` | `SendOpenAgingItem()` |
| 18 | `ClanNPC` | `SendOpenClanMenu()` |
| 19 | `BlessCastleNPC` | `rsSendBlessCastInfo()` |
| 20 | `PollingNpc` | `smTRANSCODE_PUBLIC_POLLING` (via data server) |
| 21 | `szMediaPlayNPC_Title` && `szMediaPlayNPC_Path` | `smTRANSCODE_MEDIA_NPC` |
| 22 | `MixtureReset` | `SendOpenMixtureItemReset()` |

---

## 2. Shop Service (Buy and Sell)

### 2.1 NPC flags

An NPC offers a shop if any of these `smMonsterInfo` fields are non-zero:
- `SellAttackItemCount` — number of weapon-category items
- `SellDefenceItemCount` — number of armor-category items
- `SellEtcItemCount` — number of misc-category items

The corresponding arrays hold `sDEF_ITEMINFO*` pointers to pre-loaded item definitions.

### 2.2 Server sends shop inventory (`SendShopItemList`)

`SendShopItemList()` is defined at `src/server/OnSever.cpp:12553`. It sends up to three `smTRANSCODE_SHOP_ITEMLIST` (packet code `0x48470054`) packets, one per category. Each packet is built into a single `szBuff[smSOCKBUFF_SIZE]` stack buffer.

For each category (weapon=1, armor=2, misc=3):
1. The header `smTRANS_SELL_ITEM` is written at the start.
2. Each `sDEF_ITEMINFO` entry's pre-compressed blob (`DefCompressData`, length `DefCompressDataLen`) is appended sequentially.
3. The `ItemKind` field is set to 1, 2, or 3.
4. `ItemCounter` is set to the count of items packed.
5. The packet is sent via `lpsmSock->Send()`.

There is no hard limit documented in this function beyond the `smSOCKBUFF_SIZE` buffer boundary check at line 12576:
```cpp
if ( lpDefItem && (TransLen+lpDefItem->DefCompressDataLen)<smSOCKBUFF_SIZE )
```

The client `cSHOP` class (defined in `src/game/items/sinShop.h`) stores up to `ShopItem[60]` total items and displays `ShowShopItem[30]` at a time.

### 2.3 Client shop category constants (`sinShop.h`)

```
MAX_SHOP_CLASS_ITEM = 30   // items displayed per page
SINALLREPAIR = 1
SINREPAIR    = 2
SINSELL      = 3
SINBUY       = 4

SIN_WEAPON   = 1    // ItemKind=1
SIN_DEFENSE  = 2    // ItemKind=2
SIN_ETC      = 3    // ItemKind=3
```

### 2.4 Buy flow

**Client side** (`src/game/items/sinShop.cpp:1442`, `cSHOP::SendBuyItemToServer`):
1. Check inventory space: `cInvenTory.CheckSetEmptyArea(pItem)` — fails with `MESSAGE_OVER_SPACE`.
2. Check money: `sinChar->Money - (pItem->sItemInfo.Price * ItemCount) < 0` — fails with `MESSAGE_NOT_ENOUGH_MONEY`.
3. Check weight: `pItem->sItemInfo.Weight + sinChar->Weight[0] > sinChar->Weight[1]` — fails with `MESSAGE_OVER_WEIGHT`.
4. Set `BuyItemServerFlag = 1` to prevent duplicate sends.
5. Pack `TRANS_BUY_SHOPITEM` (code `smTRANSCODE_SHOPTITEM = 0x50320210`) and send to data server via `smWsockDataServer->Send2()`.

**Server side** (`src/server/OnSever.cpp:15927`, `rsRecvBuyShopItem`):
1. Validate `CheckItemForm(&sItemInfo)` — verifies item structure integrity.
2. Validate `dwCreateTime == 0` — rejects items that are already "owned" (created items carry a timestamp).
3. Validate `sItemInfo.Price <= lpPlayInfo->ServerMoney` — checks server-side money (authoritative). Hack logged at line 15994 if failed.
4. Call `ReformItem()` to assign a new creation timestamp and checksum.
5. Call `rsAddInvenItem()` to add the item to the player's server-side inventory.
6. Call `rsRecord_ItemLog(..., ITEMLOG_BUYSHOP)` (constant = 5, defined at `OnSever.cpp:1213`).
7. Deduct money:
   - Potion items (mask `sinPM1` family): `SubServerMoney(Price * ItemCount, WHERE_BUY_POTION)` + `rsAddServerPotion()` — logged to `CurrencyLog.int64_ShopPotionMoney[0/1/2]` based on item class.
   - All other items: `SubServerMoney(Price, WHERE_BUY_ITEM)` — logged to `CurrencyLog.int64_ShopMoney`.
8. Echo the `TRANS_BUY_SHOPITEM` packet back to the client via `lpsmSock->Send2()`.

**Client receive** (`src/game/items/sinShop.cpp:1479`, `cSHOP::RecvBuyItemToServer`):
1. Clear `BuyItemServerFlag = 0`.
2. Deduct money client-side: `sinMinusMoney(Price * ItemCount, 1)`.
3. For potions, set `PotionCount = ItemCount`.
4. Call `cInvenTory.AutoSetInvenItem(pItem)` to place the item.
5. Call `SaveGameData()`.

### 2.5 Sell flow

**Client side** (`src/game/items/sinShop.cpp:1558`, `cSHOP::SellItemToShop`):
1. Validate item form with `CheckItemForm()`. If invalid, penalizes the player (hack countermeasure at line 1563).
2. Check carry limit by job level (lines 1576–1619):
   - Level ≤ 10: max on-hand gold = 200,000
   - ChangeJob = 0 (base job): max = `Level * 200,000 - 1,800,000`
   - ChangeJob = 1 (first promotion): max = 10,000,000
   - ChangeJob = 2 (second promotion): max = 50,000,000
   - ChangeJob = 3 (third promotion): max = 500,000,000
   - ChangeJob = 4 (fourth promotion): max = 700,000,000

   The limits are `GetMoneyLimit` (`sinInvenTory.cpp`, v3215 values), shared by the inventory, the
   shops and warehouse withdrawals; a sale is refused only when it would exceed the limit.
3. If the sell proceeds would exceed the carry limit, shows `MESSAGE_OVER_MONEY` and aborts.
4. Sends `smTRANSCODE_SHOP_SELLITEM` to the server (UNVERIFIED: exact send call is in `SellItemToServer()`, which is called from `SellItemToShop` at line 1637+).

**Server side** (`src/server/OnSever.cpp:16006`, `rsRecvSellShopItem`):
1. Reject potions (`sinPM1` mask) and certain special items (gold coin code `sinGF1|sin01`) — line 16017.
2. Validate `CheckItemForm()` — hack logged if invalid.
3. Call `rsDeleteInvenItem()` to remove the item from the server inventory.
4. Compute sell price (lines 16042–16065, see Section 2.6).
5. Send `smTRANSCODE_SHOP_SELLITEM` back with `EParam = sell_amount`.
6. Call `lpPlayInfo->AddServerMoney(EParam, WHERE_SELL_ITEM)`.
7. Call `SaveThrowItem()` and `rsRecord_ItemLog(..., ITEMLOG_SELLSHOP)` (constant = 7, `OnSever.cpp:1214`).

**Client receive** (`src/network/dispatch/netplay.cpp:3535`):
- Find the item in inventory by `CODE`, `Head`, `ChkSum`.
- Call `sinPlusMoney(EParam)` and `AddInvenMoney(EParam)`.

### 2.6 Sell price formula

The canonical sell price calculation appears in two places and is identical:

**Server** (`src/server/OnSever.cpp:16042–16065`):
```cpp
Dur[0] = item.Durability[0];  // current durability
Dur[1] = item.Durability[1];  // max durability
Price  = (float)item.Price;   // base item price

if(Dur[0] == 0) Dur[0] = 1;
if(Dur[1] == 0) Dur[1] = 1;

PriceDiv = 5;
Price2   = (int)((Price*(Dur[0]/Dur[1])) + (Price - (Price*(Dur[0]/Dur[1])))*0.25);
Price2   = Price2 / PriceDiv;
PriceMax = item.Price / PriceDiv;

EParam = (PriceMax < Price2) ? PriceMax : Price2;
```

Breaking this down:

- `Price * (Dur[0]/Dur[1])` — durability-proportional component (scales with remaining health)
- `(Price - Price*(Dur[0]/Dur[1])) * 0.25` — the "ruined" portion is valued at 25% residual
- `PureSellPrice = Price*(Dur[0]/Dur[1]) + (Price - Price*(Dur[0]/Dur[1]))*0.25`
- `SellPrice = PureSellPrice / 5`  — shop takes 80% of the above as commission
- `PriceMax = item.Price / 5`      — hard cap: a perfect-condition item sells for at most Price/5

The capped value `min(PriceMax, Price2)` is sent as `EParam` and added to the player's money.

**Client** (`src/game/items/sinInvenTory.cpp:6732`, `cINVENTORY::GetInvenItemPrice`):
```cpp
sinItemPrice.PureSellPrice = (int)((Price*(Dur[0]/Dur[1]))+(Price-(Price*(Dur[0]/Dur[1])))*0.25);
sinItemPrice.SellPrice     = (int)sinItemPrice.PureSellPrice / 5;
sinItemPrice.RepairCost    = (pItem->sItemInfo.Price - sinItemPrice.PureSellPrice) / 8;
```

The client version also produces `RepairCost` for UI display (see Section 4).

Note: `Dur[0]/Dur[1]` is integer division in C++ if both are integers, but they are cast to `float` via the `float Dur[2]` array declaration. With float division the result is correct.

### 2.7 Money logging constants (WHERE_ codes)

Defined in `src/server/onserver.h:55–72`:

| Constant | Value | Usage |
|----------|-------|-------|
| `WHERE_BUY_ITEM` | 200 | Buying non-potion items from shop |
| `WHERE_BUY_POTION` | 210 | Buying potions from shop |
| `WHERE_SELL_ITEM` | 220 | Selling items to shop |
| `WHERE_TRADE` | 300 | Player-to-player trade |
| `WHERE_PERSONAL_SHOP` | 320 | Personal shop (MyShop) |
| `WHERE_AGINGITEM` | 400 | Item aging/enchantment |
| `WHERE_CRAFTITEM` | 420 | Item crafting/mixing |
| `WHERE_FORECORB` | 440 | Force orb expenditure |
| `WHERE_LEARNSKILL` | 460 | Skill master purchase |
| `WHERE_WARPGATE` | 470 | Warp gate/teleport usage |
| `WHERE_OPEN_WAREHOUES` | 500 | Warehouse access (note: typo in source) |
| `WHERE_STAR_POINT` | 620 | Star point shop |
| `WHERE_CLAN_MONEY` | 630 | Clan-related money |
| `WHERE_GIVE_MONEY` | 640 | GiveMoney NPC |
| `WHERE_GIFT_EXPRESS` | 600 | Gift express service |
| `WHERE_LOAD_PLAYER` | 100 | Player load |
| `WHERE_THROW_ITEM` | 120 | Item drop |
| `WHERE_GET_ITEM` | 130 | Item pickup |

### 2.8 Item log constants (ITEMLOG_ codes)

Defined at `src/server/OnSever.cpp:1206–1243`:

| Constant | Value | Meaning |
|----------|-------|---------|
| `ITEMLOG_GET` | 0 | Item pickup |
| `ITEMLOG_PUT` | 6 | Item drop |
| `ITEMLOG_MIXING` | 3 | Craft mix (success) |
| `ITEMLOG_MIXLOST` | 9 | Craft mix (item consumed) |
| `ITEMLOG_AGING` | 4 | Aging attempt |
| `ITEMLOG_AGINGLOST` | 10 | Aging (item destroyed) |
| `ITEMLOG_AGINGUP` | 12 | Aging (upgrade) |
| `ITEMLOG_BUYSHOP` | 5 | Bought from NPC shop |
| `ITEMLOG_SELLSHOP` | 7 | Sold to NPC shop |
| `ITEMLOG_TRADE` | 8 | Player trade |
| `ITEMLOG_USED` | 11 | Item used/consumed |
| `ITEMLOG_EXPRESS` | 13 | Gift express received |
| `ITEMLOG_GETWING` | 14 | Wing quest item obtained |
| `ITEMLOG_WINGLOST` | 15 | Wing quest item lost |
| `ITEMLOG_BUYSTAR` | 16 | Bought from star point shop |
| `ITEMLOG_AGING_2UP` | 17 | Aging +2 upgrade |
| `ITEMLOG_AGING_2DOWN` | 18 | Aging -2 downgrade |
| `ITEMLOG_AGING_1DOWN` | 19 | Aging -1 downgrade |
| `ITEMLOG_AGING_KEEP` | 20 | Aging no change |
| `ITEMLOG_PRESENT` | 21 | Gift/present |
| `ITEMLOG_MYSHOP` | 22 | Personal shop |
| `ITEMLOG_USE_ALCHMY` | 24 | Alchemy item used |
| `ITEMLOG_LOST_ALCHMY` | 25 | Alchemy item lost |
| `ITEMLOG_GET_ALCHMY` | 26 | Alchemy item obtained |
| `ITEMLOG_GET_RECON` | 27 | Recon item obtained |
| `ITEMLOG_LOST_RECON` | 28 | Recon item lost |
| `ITEMLOG_SMELTING_LOST` | 29 | Smelting input lost |
| `ITEMLOG_SMELTING_GET` | 30 | Smelting output obtained |
| `ITEMLOG_MANUFACTURE_LOST` | 31 | Manufacture input lost |
| `ITEMLOG_MANUFACTURE_GET` | 32 | Manufacture output obtained |
| `ITEMLOG_MANUFACTURE_FAIL` | 33 | Manufacture failed |
| `ITEMLOG_MIXTURE_RESET_LOST` | 34 | Mixture reset: item lost |
| `ITEMLOG_MIXTURE_RESET_FAIL` | 35 | Mixture reset: failed |
| `ITEMLOG_MIXTURE_RESET_GET` | 36 | Mixture reset: item returned |

---

## 3. Warehouse (Storage) Service

### 3.1 NPC flag

`smMonsterInfo.WareHouseMaster != 0`

### 3.2 Server open sequence

When the player clicks a warehouse NPC (`Svr_Damge.cpp:524`):
```cpp
if ( lpChar->smMonsterInfo.WareHouseMaster ) {
    SendOpenWareHouse( lpsmSock );
}
```

`SendOpenWareHouse()` is defined at `src/server/OnSever.cpp:12671`:
```cpp
smTransCommand.code   = smTRANSCODE_OPEN_WAREHOUSE;   // 0x48470048
smTransCommand.WParam = 0;
smTransCommand.LParam = 0;
smTransCommand.SParam = 0;
```

### 3.3 Client handling of OPEN_WAREHOUSE

`src/network/dispatch/netplay.cpp:3165` receives `smTRANSCODE_OPEN_WAREHOUSE`. It checks weight constraints (UNVERIFIED: exact condition), then forwards the packet to `smWsockDataServer`. The data server responds with the actual warehouse data in a `smTRANSCODE_WAREHOUSE` packet.

Handler at `src/Server/OnSever.cpp:23553`:
```cpp
case smTRANSCODE_OPEN_WAREHOUSE:
    SendWareHouseToClient( lpPlayInfo );
```

`SendWareHouseToClient()` (`OnSever.cpp:11976`) calls `rsLoadWareHouseData(lpPlayInfo)` which loads the player's saved warehouse binary data and sends it to the client.

### 3.4 Warehouse data structure

The `sWAREHOUSE` struct contains:
- `WareHouseItem[100]` — array of 100 `sITEM` slots (confirmed at `src/network/dispatch/netplay.cpp:9159` where the loop runs `cnt < 100`)
- `Money` — warehouse-deposited money (separate from character money)
- `Weight[2]` — UNVERIFIED: may track weight used vs. max

The structure is per-account: the player's account ID (`lpPlayInfo->szID`) is used as the key when saving via `rsSaveWareHouseData(lpPlayInfo->szID, ...)` (`OnSever.cpp:24715`).

### 3.5 Wire format: compression and checksumming

`SaveWareHouse()` in `src/network/dispatch/netplay.cpp:9143`:

1. Zero out any empty item slots (unflagged entries).
2. Compress the entire `sWAREHOUSE` struct into `TransWareHouse.Data` using `EecodeCompress()`. Compressed size is recorded in `CompSize` and `TransWareHouse.DataSize`.
3. Immediately decompress back and compare byte-for-byte to detect corrupt compression.
4. Compute checksum: `dwChkSum += szComp1[cnt] * (cnt+1)` (position-weighted byte sum over the original struct).
5. Build the `TRANS_WAREHOUSE` packet:
   - `code = smTRANSCODE_WAREHOUSE` (`0x48470047`)
   - `size = sizeof(TRANS_WAREHOUSE) - (sizeof(sWAREHOUSE) - CompSize)` — trimmed to actual data
   - `DataSize = CompSize`
   - `dwChkSum = dwChkSum`
   - `wVersion[0] = Version_WareHouse` (= 1, from `netplay.cpp:178`)
   - `wVersion[1] = 0`
   - `WareHouseMoney = lpWareHouse->Money ^ (dwChkSum ^ smTRANSCODE_WAREHOUSE)` — XOR-obfuscated
   - `UserMoney = sinCharInfo.Money ^ (dwChkSum ^ smTRANSCODE_WAREHOUSE)` — XOR-obfuscated
6. Send to `smWsockDataServer`.

Rationale for the XOR encoding: prevents trivial packet editing to fake money values, since the encoding key includes the checksum of the item data.

### 3.6 Load/validation (`LoadWareHouse`, netplay.cpp:9260)

1. If `DataSize == 0` (new account, no stored data), zero the struct and set `Money = 2023`, `Weight[0] = 197` (sentinel defaults).
2. Decompress `Data` into `WareHouseCheck` via `DecodeCompress()`.
3. Recompute the checksum over `WareHouseCheck`.
4. Compare against `lpTransWareHouse->dwChkSum`. If mismatch, reject.
5. Anti-duplication check: if `dwLastWareHouseChkSum` is set and differs from the incoming checksum, reject (prevents rolling back to a previous snapshot to duplicate items).
6. Copy into the live `sWAREHOUSE` buffer.
7. For each `Flag`-set item: backfill `Temp0` integrity field if missing.

### 3.7 Warehouse money tracking

Two global variables in `src/network/dispatch/netplay.cpp`:
- `CompWareHouseMoney` (line 256) — snapshot of warehouse money at last load
- `WareHouseSubMoney` (line 257) — accumulates total money moved out of warehouse

At each save, `src/network/dispatch/netplay.cpp:9195`:
```cpp
WareHouseSubMoney += (CompWareHouseMoney - lpWareHouse->Money);
CompWareHouseMoney = 0;
```

This tracks the net money flow out of warehouse across the session for audit/anti-exploit purposes.

### 3.8 Server: save on client close

`src/server/OnSever.cpp:24700`:
```cpp
case smTRANSCODE_WAREHOUSE:
    if ( lpPlayInfo->OpenWarehouseInfoFlag ) {
        rsSaveWareHouseData( lpPlayInfo->szID , (TRANS_WAREHOUSE *)SockInfo->Buff );
        lpPlayInfo->dwRecordDataTime = 1;
    }
```

`OpenWarehouseInfoFlag` must be set (indicating the warehouse UI was opened) for the save to proceed. This prevents unauthorized saves from clients that never actually opened the warehouse.

---

## 4. Repair Service

### 4.1 Architecture: client-side only

Unlike all other NPC services, repair is **entirely client-side**. There is no dedicated server packet for repair, no server deduction, and no server item durability update through a repair-specific channel. The client directly deducts the repair cost from `sinChar->Money`, restores `Durability[0] = Durability[1]`, and calls `SendSaveMoney()`.

This means the server never independently validates whether a repair happened. Money consistency is only maintained because `sinMinusMoney()` eventually causes a `SendSaveMoney()` call, and the server later validates that the player's money matches what it expects.

### 4.2 Repair cost formula

Defined at `src/game/items/sinInvenTory.cpp:6732`, `cINVENTORY::GetInvenItemPrice`:

```cpp
float Dur[2], Price;
Dur[0] = pItem->sItemInfo.Durability[0];    // current durability
Dur[1] = pItem->sItemInfo.Durability[1];    // max durability
Price  = (float)pItem->sItemInfo.Price;     // base item price

if(Dur[0] == 0) Dur[0] = 1;
if(Dur[1] == 0) Dur[1] = 1;

PureSellPrice = (Price * (Dur[0]/Dur[1]))
              + (Price - Price*(Dur[0]/Dur[1])) * 0.25;

SellPrice  = (int)PureSellPrice / 5;
RepairCost = (pItem->sItemInfo.Price - PureSellPrice) / 8;
```

Intuitively: `RepairCost` is proportional to how much durability was lost. A brand-new item (Dur[0]==Dur[1]) has `PureSellPrice == Price`, so `RepairCost = 0`. A completely worn item (Dur[0]==0, clamped to 1) has `PureSellPrice ≈ 0.25 * Price`, so `RepairCost ≈ (Price - 0.25*Price) / 8 = 0.09375 * Price`.

### 4.3 Repair execution

`src/game/items/sinInvenTory.cpp:6783`, `cINVENTORY::RepairInvenItem`:

```cpp
if(!pItem->sItemInfo.Durability[1]) return FALSE;     // Cannot repair if max dur = 0
if(sinChar->Money - RepairCost > 0) {
    if(pItem->sItemInfo.Durability[0] < pItem->sItemInfo.Durability[1]) {
        sinMinusMoney(RepairCost);
        pItem->sItemInfo.Durability[0] = pItem->sItemInfo.Durability[1];  // full restore
        ReformCharForm();
        SendSaveMoney();
        return TRUE;
    }
}
return FALSE;
```

Conditions for repair to proceed:
1. Item must have a non-zero max durability.
2. Player must have more gold than the cost (strictly positive remaining balance).
3. Item must actually be damaged (current < max durability).

For two-handed weapons (`ITEM_CLASS_WEAPON_TWO`), both `GetInvenItemPrice` and `RepairInvenItem` redirect to the primary slot item (`InvenItem[sInven[0].ItemIndex-1]`) if `pItem->ItemPosition` is non-zero.

### 4.4 Repair all

The `SINALLREPAIR` constant (= 1) in `sinShop.h` indicates a "repair all" mode. The implementation iterates all equipped/inventory items and calls `RepairInvenItem` on each (UNVERIFIED: exact location of the all-repair loop).

---

## 5. Teleport Service (Standard and Warp Gate)

There are two distinct teleport systems:

1. **Standard Teleport NPC** — uses `TelePortNpc` flag, `TeleportUseCose[]` costs, and the `sinHelp.cpp` UI system.
2. **Warp Gate NPC** — uses `WingQuestNpc` flag combined with `TelePortNpc`, `WarpGateUseCost[]` costs, and the `sinWarpGate.cpp` map UI.

Both use the same payment packet: `smTRANSCODE_PAYMENT_MONEY` (`0x4847005E`), WParam=2 for warp costs.

### 5.1 Standard Teleport NPC

**NPC flag**: `smMonsterInfo.TelePortNpc` (non-zero, value 1–3)

**Server dispatch** (`Svr_Damge.cpp:587–599`):
```cpp
if ( lpChar->smMonsterInfo.TelePortNpc ) {
    int temp = 0;
    if( lpChar->smMonsterInfo.TelePortNpc == 3)
        temp = -1;    // special: disable city teleport message
    smTransCommand.code   = smTRANSCODE_WING_NPC;
    smTransCommand.WParam = temp;      // 0 or -1
    smTransCommand.LParam = lpChar->smMonsterInfo.TelePortNpc;   // 1, 2, or 3
    smTransCommand.SParam = 0;
    lpsmSock->Send2(...);
}
```

**Client dispatch** (`src/network/dispatch/netplay.cpp:3864`, `smTRANSCODE_WING_NPC` handler): LParam value routes to different teleport UIs:
- `LParam = 1` — standard town teleport (sinHelp.cpp)
- `LParam = 2` — UNVERIFIED
- `LParam = 3` — dungeon/milter teleport (endless dungeon variant)

**Teleport destinations and costs** (`src/presentation/ui/help/sinHelp.cpp:51`):
```cpp
int TeleportUseCose[] = {100, 100, 500, 1000};
```

These are indexed 1-based via `sinTeleportMoneyIndex`:
- Index 1: cost 100
- Index 2: cost 100
- Index 3: cost 500
- Index 4: cost 1000 (level-gated at `Svr_Damge.cpp` — see `FieldLimitLevel_Table[12]`)

**Castle teleport** (Bless Castle variant): Uses `haC_TeleportMoney = sinChar->Level * 500` (`src/presentation/ui/help/sinHelp.cpp`).

**Payment flow** (`src/presentation/ui/sinMessageBox.cpp:2007–2015`, `MESSAGE_TELEPORT` case):
```cpp
SendPaymentMoneyToServer(
    TeleportUseCose[sinTeleportMoneyIndex-1] +
    ((TeleportUseCose[sinTeleportMoneyIndex-1] * cSinSiege.GetTaxRate()) / 100),
    2    // WParam=2 -> WHERE_WARPGATE on server
);
sinMinusMoney(TeleportUseCose[sinTeleportMoneyIndex-1], 1);
WarpField2(sinTeleportIndexArray[sinTeleportMoneyIndex-1]);
```

The amount sent to the server includes the Bless Castle siege tax; the client deducts only the base cost.

### 5.2 Warp Gate NPC

**NPC flag**: `smMonsterInfo.WingQuestNpc` (non-zero)

**Server dispatch** (`Svr_Damge.cpp:578–585`):
```cpp
smTransCommand.code   = smTRANSCODE_WING_NPC;
smTransCommand.WParam = lpChar->smMonsterInfo.WingQuestNpc;
smTransCommand.LParam = 0;
smTransCommand.SParam = 0;
```

**Client**: Opens the warp gate map UI (`sinWarpGate.cpp`).

**Destination codes** (`src/game/world/sinWarpGate.cpp:20`):
```cpp
int sinWarpGateCODE[10] = {3, 21, 18, 1, 6, 9, 12, 29, 37};
```

These are field IDs for the nine gate icons shown on the map. Field `33` is Bless Castle (`haWarpGateCODE[10] = {33}` at line 25).

**Gate icon positions** (`sinWarpGate.cpp:18`, in map pixel coordinates relative to map origin):
```
{96,199}, {64,21}, {88,84}, {67,177}, {78,116}, {150,165}, {158,137}, {155,65}, {140,225}
```

**Cost array** (`src/game/world/sinWarpGate.cpp:19`):
```cpp
int WarpGateUseCost[10] = {100, 300, 500, 1000, 2000, 4000};
```

This array has 10 slots but only 6 are initialized. `GateUseIndex` controls which gates are available.

**Free warp conditions** (`sinMessageBox.cpp:1863`):
```cpp
if(sSinWarpGate.GateUseIndex > 2 && sSinWarpGate.MoveFieldNum > 1 && !sSinWarpGate.SameAreaFlag)
```

- Gates with `GateUseIndex <= 2` (first two destinations) are free — corresponding to the starting city areas Ricarden and Phillai (UNVERIFIED: exact mapping).
- `SameAreaFlag == 1` means the player is teleporting within the same area — free.
- Paid warps use `WarpGateUseCost[GateUseIndex - 4]` (offset by 4 because the first 4 destinations are always free).

**Payment flow** (`sinMessageBox.cpp:1862–1882`, `MESSAGE_WARP` case):
```cpp
SendPaymentMoneyToServer(
    WarpGateUseCost[sSinWarpGate.GateUseIndex-4] +
    ((WarpGateUseCost[sSinWarpGate.GateUseIndex-4] * cSinSiege.GetTaxRate()) / 100),
    2   // WParam=2
);
sinMinusMoney(WarpGateUseCost[sSinWarpGate.GateUseIndex-4], 1);
WingWarpGate_Field(sinWarpGateCODE[sSinWarpGate.MoveFieldNum]);
```

For Bless Castle gate entries, the same cost is charged but destination is `haWarpGateCODE[sHaWarpGate.MoveFieldNum-1]`.
The cost exists only when a wing set `GateUseIndex` to 4 or more. A castle-owner
clan member without a wing (`GateUseIndex == 2`) warps to Bless Castle free,
matching the field-gate rule that `GateUseIndex < 4` is free; both the
affordability check (`sinWarpGate.cpp`) and the payment (`sinMessageBox.cpp`)
apply this guard.

### 5.3 Payment Money packet processing

**Client sends** (`src/network/dispatch/netplay.cpp:11723`, `SendPaymentMoneyToServer`):
```cpp
smTRANS_COMMAND.code   = smTRANSCODE_PAYMENT_MONEY;   // 0x4847005E
smTRANS_COMMAND.WParam = Flag;      // 1=skill, 2=warp
smTRANS_COMMAND.LParam = Money;     // amount (inclusive of tax)
```

**Server receives** (`src/server/OnSever.cpp:32905`, `rsRecvPaymentMoney`):
```cpp
if ( lpTransCommand->LParam < 0 || lpTransCommand->LParam > 1000000 ) return FALSE;

switch( lpTransCommand->WParam ) {
    case 1:   // skill learning
        CurrencyLog.int64_LearnSkillMoney += lpTransCommand->LParam;
        lpPlayInfo->SubServerMoney(lpTransCommand->LParam, WHERE_LEARNSKILL);
        break;
    case 2:   // warp gate
        CurrencyLog.int64_WarpgateMoney += lpTransCommand->LParam;
        lpPlayInfo->SubServerMoney(lpTransCommand->LParam, WHERE_WARPGATE);
        break;
}
```

Maximum payment is capped at 1,000,000 per transaction.

---

## 6. Skill Master Service

### 6.1 NPC flag

`smMonsterInfo.SkillMaster != 0`
`smMonsterInfo.SkillChangeJob` — `*직업전환 N`, sent as `smTRANSCODE_SKILL_MENU` WParam to `sinSkillMaster(N)`: N picks which rank-up quests the master offers (1: tier 2; 2: tiers 2-3; 3: tiers 2-4; 4: tiers 2-5, the value of both hometown masters, as in the ePT client). An admin gets 2.

### 6.2 Server sends skill menu

`SendSkillMenu()` at `src/server/OnSever.cpp:12635`:
```cpp
smTransCommand.code   = smTRANSCODE_SKILL_MENU;   // 0x48470045
smTransCommand.WParam = Mode;    // = SkillChangeJob (or 2 if admin)
```

Special: if `rsServerConfig.Disable_Quest == Mode`, then `WParam` is overridden to `FALSE` (0) — used to disable skill masters for certain quest stages server-side.

Admin players always receive `Mode = 2` (granting full access).

### 6.3 Client receives skill menu

`src/network/dispatch/netplay.cpp:2685`, `smTRANSCODE_SKILL_MENU` handler:
- Checks field state and character job.
- Calls `sinSkillMaster(WParam)` where `WParam` is the `ChangeJob` value.

`sinSkillMaster(ChangeJob)` is defined in `src/app/sinSubMain.cpp:2369`:
1. Aborts if any help window is already open.
2. If `ChangeJob` is non-zero, checks for second/third/fourth job change quest items in inventory and shows the appropriate help/quest UI.
3. Sets `SkillMasterFlag = 1`.
4. Opens the `SIN_SKILL` interface.

The `ChangeJobSkillPlus` limit is set based on `ChangeJob`:
- ChangeJob 0 → +5 skill point slots available (UNVERIFIED)
- ChangeJob 1 → +9
- ChangeJob 2 → +13
- ChangeJob 3 → +17
- ChangeJob 4 → +21 (`SkillSlotsForChangeJob`)

### 6.4 Skill cost tables

Defined at `Tempskron.cpp` (removed; now `src/game/skills/tempskron/`):

```cpp
int sinMasterSkill_Money[16] = {
    500, 1000, 1500, 2000, 3000, 5000, 7000, 9000,
    10000, 12000, 15000, 20000, 25000, 30000, 35000, 40000
};

int sinMasterSkill_PlusMoney[16] = {
    500, 600, 700, 800, 1000, 1200, 1400, 1600,
    2000, 2500, 3000, 4000, 5000, 6000, 7000, 8000
};
```

Both arrays are indexed by `pSkill->Skill_Info.SkillNum` (range 0–15).

**Total cost to learn/upgrade one skill point:**
```
BaseCost  = sinMasterSkill_Money[SkillNum]
PerPoint  = sinMasterSkill_PlusMoney[SkillNum]
TotalCost = BaseCost + (PerPoint * currentPoint)
```

Where `currentPoint` is `pMasterSkill->Point` (the current learned level of that skill).

This means skill costs increase linearly with current level: upgrading from level 0 costs `BaseCost`, from level 1 costs `BaseCost + PerPoint`, from level 2 costs `BaseCost + 2*PerPoint`, etc.

Example for SkillNum=0 (cheapest):
- Level 0→1: 500
- Level 1→2: 500 + 500 = 1,000
- Level 2→3: 500 + 1,000 = 1,500
- Level N→N+1: 500 + N*500

Example for SkillNum=15 (most expensive):
- Level 0→1: 40,000
- Level 1→2: 40,000 + 8,000 = 48,000
- Level 2→3: 40,000 + 16,000 = 56,000

### 6.5 Skill purchase execution

`src/presentation/ui/sinMessageBox.cpp:1596`, `MESSAGE_MASTER_SKILL` case:

1. Check money: `sinChar->Money >= TotalCost`. If insufficient, shows `MESSAGE_NOT_ENOUGH_MONEY`.
2. Send to server:
   ```cpp
   SendPaymentMoneyToServer(
       TotalCost + (TotalCost * cSinSiege.GetTaxRate()) / 100,
       1    // WParam=1 -> WHERE_LEARNSKILL
   );
   ```
3. Deduct client-side: `sinMinusMoney(TotalCost, 1)`.
4. Increment `pMasterSkill->Point++`.
5. Decrement skill point pool:
   - elite slot (`IsEliteSkillSlot(Skill4ButtonIndex-1)`, slots 13–20) → `sinSkill.SkillPoint4--`
   - otherwise → `sinSkill.SkillPoint--` (tiers 1–3)
6. Call `ReformCharForm()`, `SendSaveMoney()`, play coin sound.
7. For certain skills (passive masteries, attributes), call `pUseSkill->Skill_Info.FuncPointer()` to apply the effect immediately.
8. Reduce skill use count: `pMasterSkill->UseSkillCount /= 2` or set to `(10000 - TalentFactor*100)/2`.
9. Call `SaveGameData()`.

**Bless Castle tax**: `cSinSiege.GetTaxRate()` returns the current castle siege tax rate (0–100). The server receives `TotalCost + tax`, so the tax amount is deducted from the player at server level in addition to the base cost. The client-side `sinMinusMoney(TotalCost, 1)` only deducts the base; the tax is deducted separately by `rsRecvPaymentMoney` on the server.

### 6.6 Skill point pools

From `sinMessageBox.cpp:1618–1625`:
- Slots 1–12 (tiers 1–3): use `sinSkill.SkillPoint`
- Slots 13–20 (tiers 4 and 5): use `sinSkill.SkillPoint4`

---

## 7. Identify / Appraise Service

No identify or appraise NPC service was found in the codebase. The `smMonsterInfo` struct contains no `Identify` or `Appraise` flag. Grepping for `IDENTIFY`, `APPRAISE`, `identify`, and `appraise` across the server and client sources returned no results. **This service does not exist in PTClassic.**

---

## 8. Item Crafting / Mixing Service (ItemMix)

### 8.1 NPC flag

`smMonsterInfo.ItemMix` — non-zero; the value is passed as `MixFlag` to the client.

### 8.2 Server dispatch

`Svr_Damge.cpp:529`:
```cpp
if ( lpChar->smMonsterInfo.ItemMix ) {
    SendOpenMixItem( lpsmSock , lpChar->smMonsterInfo.ItemMix );
}
```

`SendOpenMixItem()` (`OnSever.cpp:12685`):
```cpp
smTransCommand.code   = smTRANSCODE_OPEN_MIXITEM;
smTransCommand.WParam = MixFlag;
```

Known `MixFlag` values:
- `1` — standard crafting/item mixing
- `200` — alchemy (special recipe system)

The client opens the appropriate crafting UI based on `WParam`.

---

## 9. Smelting Service

### 9.1 NPC flag

`smMonsterInfo.Smelting != 0`

### 9.2 Server dispatch

`Svr_Damge.cpp:535`:
```cpp
if( lpChar->smMonsterInfo.Smelting ) {
    SendOpenSmelting( lpsmSock );
}
```

`SendOpenSmelting()` (`OnSever.cpp:12699`):
```cpp
smTransCommand.code   = smTRANSCODE_OPEN_SMELTING;
smTransCommand.WParam = 0;
smTransCommand.LParam = 0;
smTransCommand.SParam = 0;
```

Item log constants for smelting: `ITEMLOG_SMELTING_LOST = 29`, `ITEMLOG_SMELTING_GET = 30`.

---

## 10. Manufacture Service

### 10.1 NPC flag

`smMonsterInfo.Manufacture != 0`

### 10.2 Server dispatch

`Svr_Damge.cpp:540`:
```cpp
if( lpChar->smMonsterInfo.Manufacture ) {
    SendOpenManufacture( lpsmSock );
}
```

`SendOpenManufacture()` (`OnSever.cpp:12712`):
```cpp
smTransCommand.code   = smTRANSCODE_OPEN_MANUFACTURE;
smTransCommand.WParam = 0;
smTransCommand.LParam = 0;
smTransCommand.SParam = 0;
```

Item log constants: `ITEMLOG_MANUFACTURE_LOST = 31`, `ITEMLOG_MANUFACTURE_GET = 32`, `ITEMLOG_MANUFACTURE_FAIL = 33`.

---

## 11. Mixture Reset Service

### 11.1 NPC flag

`smMonsterInfo.MixtureReset != 0`

### 11.2 Server dispatch

`Svr_Damge.cpp:687`:
```cpp
if( lpChar->smMonsterInfo.MixtureReset ) {
    SendOpenMixtureItemReset( lpsmSock );
}
```

The client opens a window allowing the player to reset/un-mix a previously crafted item, recovering original components at some loss rate. Item log constants: `ITEMLOG_MIXTURE_RESET_LOST = 34`, `ITEMLOG_MIXTURE_RESET_FAIL = 35`, `ITEMLOG_MIXTURE_RESET_GET = 36`.

---

## 12. Item Aging / Enchantment Service

### 12.1 NPC flag

`smMonsterInfo.ItemAging != 0`

### 12.2 Server dispatch

`Svr_Damge.cpp:645`:
```cpp
if ( lpChar->smMonsterInfo.ItemAging ) {
    SendOpenAgingItem( lpsmSock );
}
```

Currency logged under `WHERE_AGINGITEM = 400`. Item log constants: `ITEMLOG_AGING = 4`, `ITEMLOG_AGINGLOST = 10`, `ITEMLOG_AGINGUP = 12`, `ITEMLOG_AGING_2UP = 17`, `ITEMLOG_AGING_2DOWN = 18`, `ITEMLOG_AGING_1DOWN = 19`, `ITEMLOG_AGING_KEEP = 20`.

---

## 13. CollectMoney Service

### 13.1 NPC flag

`smMonsterInfo.CollectMoney != 0`

### 13.2 Server dispatch

`Svr_Damge.cpp:544`:
```cpp
if ( lpChar->smMonsterInfo.CollectMoney ) {
    SendOpenCollectMoney( lpsmSock );
}
```

The client handler sends `smTRANSCODE_COLLECTMONEY`. The server handler at `OnSever.cpp:24726` receives it:
```cpp
lpPlayInfo->UnsaveMoney = lpTransCommand->LParam;   // money remaining
lpPlayInfo->spMoney_In += lpTransCommand->WParam;   // income counter
rsEnterHardCoreEvent( lpPlayInfo , lpTransCommand->WParam );
```

This is used for special event money collection mechanics (UNVERIFIED: exact game context).

---

## 14. Star Point NPC

### 14.1 NPC flag

`smMonsterInfo.StarPointNpc` — value is a minimum level requirement

### 14.2 Server dispatch

`Svr_Damge.cpp:602`:
```cpp
if ( lpChar->smMonsterInfo.StarPointNpc &&
     lpPlayInfo->smCharInfo.Level >= lpChar->smMonsterInfo.StarPointNpc ) {
    smTransCommand.code   = smTRANSCODE_OPEN_STARPOINT;
    smTransCommand.WParam = 0;
}
```

The level gate is `StarPointNpc` value (e.g., if `StarPointNpc = 20`, only level 20+ players can access). Currency logged under `WHERE_STAR_POINT = 620`. Item log: `ITEMLOG_BUYSTAR = 16`.

---

## 15. GiveMoney NPC

### 15.1 NPC flag

`smMonsterInfo.GiveMoneyNpc != 0`

### 15.2 Server dispatch

`Svr_Damge.cpp:612`:
```cpp
smTransCommand.code   = smTRANSCODE_OPEN_GIVEMONEY;
smTransCommand.WParam = 0;
```

Client handling: prompts the player to enter an amount. On confirmation (`MESSAGE_GIVE_MONEY_CHECK` in `sinMessageBox.cpp:1904`):
```cpp
sinMinusMoney2(sinGiveMoneyAmount);
SendGiveMoneyToServer(sinGiveMoneyAmount);
```

Currency logged under `WHERE_GIVE_MONEY = 640`.

---

## 16. Event Gift NPC

### 16.1 NPC flag

`smMonsterInfo.EventGift != 0`

### 16.2 Server dispatch

`Svr_Damge.cpp:563`:
```cpp
if ( lpChar->smMonsterInfo.EventGift ) {
    SendOpenEventGift( lpsmSock );
}
```

Opens a gift collection interface for timed events (UNVERIFIED: specific event mechanics).

---

## 17. Gift Express NPC

### 17.1 NPC flag

`smMonsterInfo.GiftExpress != 0`

### 17.2 Server dispatch

`Svr_Damge.cpp:567`:
```cpp
smTransCommand.code   = smTRANSCODE_ITEM_EXPRESS;
smTransCommand.WParam = 0;
smTransCommand.LParam = 0;
rsSendDataServer( lpsmSock , &smTransCommand );
```

This routes through the data server rather than directly to the client, indicating the gift express data (pending gifts/parcels) lives on the data server. The client (message handler `MESSAGE_MYSHOP_ITEM_BUY` at `sinMessageBox.cpp:1919`) manages item express state.

---

## 18. Clan NPC

### 18.1 NPC flag

`smMonsterInfo.ClanNPC != 0`

### 18.2 Server dispatch

`Svr_Damge.cpp:650`:
```cpp
if ( lpChar->smMonsterInfo.ClanNPC ) {
    SendOpenClanMenu( lpsmSock );
}
```

Currency logged under `WHERE_CLAN_MONEY = 630`.

---

## 19. Bless Castle NPC

### 19.1 NPC flag

`smMonsterInfo.BlessCastleNPC != 0`

### 19.2 Server dispatch

`Svr_Damge.cpp:655`:
```cpp
if ( lpChar->smMonsterInfo.BlessCastleNPC ) {
    rsSendBlessCastInfo( lpPlayInfo , lpChar->smMonsterInfo.BlessCastleNPC );
}
```

Unlike other NPCs, this sends siege/castle information to the player rather than opening a UI directly. Supports the Bless Castle siege event system.

---

## 20. Polling (Survey) NPC

### 20.1 NPC flag

`smMonsterInfo.PollingNpc` — value is the polling index (which survey to show)

### 20.2 Server dispatch

`Svr_Damge.cpp:660`:
```cpp
smTransCommand.code   = smTRANSCODE_PUBLIC_POLLING;
smTransCommand.WParam = lpChar->smMonsterInfo.PollingNpc;
rsSendDataServer( lpsmSock , &smTransCommand );
```

Routed through the data server. The client `cSINHELP::SendResearch()` (`sinHelp.cpp:2928`) sends back the player's answers:
```cpp
SendPublicPollingToServer(haResearch.Index, haResearch.Number, haResearch.bSendPollingData);
```

---

## 21. Media NPC

### 21.1 NPC flags

`smMonsterInfo.szMediaPlayNPC_Path` and `smMonsterInfo.szMediaPlayNPC_Title` — string pointers to a file path and display title.

### 21.2 Server dispatch

`Svr_Damge.cpp:672`:
```cpp
if ( lpChar->smMonsterInfo.szMediaPlayNPC_Title && lpChar->smMonsterInfo.szMediaPlayNPC_Path ) {
    lstrcpy( TransChatMessage.szMessage , lpChar->smMonsterInfo.szMediaPlayNPC_Path );
    len = lstrlen(TransChatMessage.szMessage);
    lstrcpy( TransChatMessage.szMessage+len+1 , lpChar->smMonsterInfo.szMediaPlayNPC_Title );
    TransChatMessage.code = smTRANSCODE_MEDIA_NPC;
    TransChatMessage.size = 34 + len + lstrlen(lpChar->smMonsterInfo.szMediaPlayNPC_Title);
    lpsmSock->Send(...);
}
```

The path and title are packed into a single message buffer with a null-byte separator at position `len`. The client receives this and plays a media file (audio or video, UNVERIFIED).

---

## 22. EventNPC

### 22.1 NPC flag

`smMonsterInfo.EventNPC` — non-zero integer (type code)

### 22.2 Server dispatch

`Svr_Damge.cpp:624`:
```cpp
if ( lpChar->smMonsterInfo.EventNPC ) {
    if ( lpChar->smMonsterInfo.EventNPC == 5 ) {
        // SOD (Seal of Darkness) collection
        smTransCommand.code   = smTRANSCODE_OPEN_COLLECT;
        smTransCommand.WParam = 5;
        smTransCommand.LParam = 0;
        lpsmSock->Send2(...);
    }
    else {
        SendOpenEvent( lpChar , lpPlayInfo , lpChar->smMonsterInfo.EventNPC );
    }
    if ( lpChar->MotionInfo->State < 0x100 )
        lpChar->SetMotionFromCode(CHRMOTION_STATE_ATTACK);
}
```

Type 5 opens a "collect" UI (SOD exchange event). Other types open event-specific dialogs. The NPC also plays an attack animation on interaction.

---

## 23. NPC Dialog Messages

Not a separate service flag but part of every NPC interaction. Checked at `Svr_Damge.cpp:484`:
```cpp
if ( lpChar->szChatMessage[0] && (!lpChar->smMonsterInfo.EventNPC || lpChar->smMonsterInfo.EventNPC==5) )
```

If `szChatMessage` is set:
- Multiple messages (`NpcMsgCount > 1`): picks one at random via `rand() % NpcMsgCount`.
- Single message: sends it directly.
- Packet: `smTRANSCODE_WHISPERMESSAGE`, `dwObjectSerial = lpChar->dwObjectSerial`, `dwIP = 0`.

The `NpcMsgCount` and `lpNpcMessage[]` arrays are loaded from the NPC data files. EventNPC type 5 is an exception that allows dialog even on event NPCs.

---

## 24. Personal Shop (MyShop)

Personal shops are player-operated storefronts, not NPC services. They are activated via a different system (`cCharShop`, `cMyShop`). Key structures:

- `sMYSHOP` — client personal shop state
- `sMYSHOP_ITEM_SERVER` — server-side shop item with `Price`, `CODE`, `Buyer` fields (from `sinShop.h`)

Currency logged under `WHERE_PERSONAL_SHOP = 320`. Item log: `ITEMLOG_MYSHOP = 22`.

Buying from a personal shop: `sinMessageBox.cpp:1919` (`MESSAGE_MYSHOP_ITEM_BUY`):
```cpp
Send_PersonalShopItem(sRecvMyShop.CHAR_CODE, &sMyShop_Server);
```

---

## 25. WingQuestNpc — Wing Quest Submission NPC

### 25.1 NPC flag

`smMonsterInfo.WingQuestNpc` — non-zero

### 25.2 Server dispatch

`Svr_Damge.cpp:578`:
```cpp
smTransCommand.code   = smTRANSCODE_WING_NPC;
smTransCommand.WParam = lpChar->smMonsterInfo.WingQuestNpc;
smTransCommand.LParam = 0;
```

This NPC type overlaps with the warp gate (the same `smTRANSCODE_WING_NPC` packet code is used, distinguished by `LParam = 0` for wing quest vs. `LParam = TelePortNpc` for teleport). The client handler at `netplay.cpp:3864` dispatches based on `LParam`:
- `LParam = 0` with `WParam = WingQuestNpc value` → wing quest UI
- `LParam = 1/2/3` with `WParam = 0 or -1` → teleport UI

The wing quest submits special event items: `SendWingQuestItem()` is called on confirmation (e.g., `sinMessageBox.cpp:1915` for `MESSAGE_PUZZLE_SEND`).

---

## 26. Currency Log Struct

Defined and commented at `src/server/OnSever.cpp:815–828`:

```cpp
struct rsCURRENCY_LOG {
    INT64 int64_CraftMoney;
    INT64 int64_AgingMoney;
    INT64 int64_ShopMoney;
    INT64 int64_ShopPotionMoney[3];   // [0]=large, [1]=medium, [2]=small
    INT64 int64_ForceOrbMoney;
    INT64 int64_WarpgateMoney;
    INT64 int64_LearnSkillMoney;
};
rsCURRENCY_LOG CurrencyLog;
```

This global accumulates all currency flows for server-side statistical logging. It is not persisted per-player but server-wide.

---

## 27. Key Packet Codes Summary

Defined in `src/network/protocol/smPacket.h`:

| Packet Code | Hex Value | Direction | Purpose |
|-------------|-----------|-----------|---------|
| `smTRANSCODE_PAYMENT_MONEY` | `0x4847005E` | C→S | Pay for skill/teleport |
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | C↔S | Save/load warehouse data |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | C→S, S→C | Request/confirm warehouse open |
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | S→C | NPC shop item list |
| `smTRANSCODE_SHOPTITEM` | `0x50320210` | C→S, S→C | Buy item from shop |
| `smTRANSCODE_SHOP_SELLITEM` | `0x50320212` | C→S, S→C | Sell item to shop |
| `smTRANSCODE_SKILL_MENU` | `0x48470045` | S→C | Open skill master UI |
| `smTRANSCODE_WING_NPC` | (see smPacket.h) | S→C | Warp gate / wing quest / teleport |
| `smTRANSCODE_OPEN_MIXITEM` | (see smPacket.h) | S→C | Open crafting/alchemy UI |
| `smTRANSCODE_OPEN_SMELTING` | (see smPacket.h) | S→C | Open smelting UI |
| `smTRANSCODE_OPEN_MANUFACTURE` | (see smPacket.h) | S→C | Open manufacture UI |
| `smTRANSCODE_OPEN_STARPOINT` | (see smPacket.h) | S→C | Open star point shop |
| `smTRANSCODE_OPEN_GIVEMONEY` | (see smPacket.h) | S→C | Open give money UI |
| `smTRANSCODE_OPEN_COLLECT` | (see smPacket.h) | S→C | Open collection/SOD UI |
| `smTRANSCODE_COLLECTMONEY` | (see smPacket.h) | C→S | Report collected money |
| `smTRANSCODE_PUBLIC_POLLING` | (see smPacket.h) | C↔S (data) | Survey NPC |
| `smTRANSCODE_MEDIA_NPC` | (see smPacket.h) | S→C | Media playback NPC |
| `smTRANSCODE_ITEM_EXPRESS` | (see smPacket.h) | S→data | Gift express |
| `smTRANSCODE_WHISPERMESSAGE` | (see smPacket.h) | S→C | NPC dialog whisper |

---

## 28. Anti-Cheat and Validation Summary

| Service | Server-Side Validation |
|---------|----------------------|
| Shop Buy | `CheckItemForm()`, `dwCreateTime==0`, `Price<=ServerMoney`, hack log on fail |
| Shop Sell | `CheckItemForm()`, item must exist in server inventory, potion exclusion |
| Payment Money | `LParam` range check: `0 < amount <= 1,000,000` |
| Warehouse | `OpenWarehouseInfoFlag` must be set; checksum verification; anti-rollback via `dwLastWareHouseChkSum` |
| Rate Limiting | 1.5-second cooldown on all NPC interactions (`dwLastAttackTime` check) |
| Warehouse Money | XOR-obfuscated `WareHouseMoney` and `UserMoney` fields in wire packet |
| Skill Buy | Client-only money check; server deducts via `PAYMENT_MONEY` with server-side money |
| Warp Gate | Client-only payment; server deducts via `PAYMENT_MONEY` with server-side money |

Note: Repair and warp/skill payments share a structural weakness: the server trusts that `rsRecvPaymentMoney` is called when the client claims it is. The server cannot independently verify that a warp or repair actually happened before deducting money, because there is no separate "did action succeed" packet. The amount deduction is guarded by the `1,000,000` ceiling, but the verification that the cost matches the specific service is **not** done server-side (the amount is computed entirely on the client and forwarded).
