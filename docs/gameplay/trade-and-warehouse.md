# Trade & Warehouse

> **Scope:** Player-to-player trade handshake/state machine, money and item transfer, anti-dupe/validation logic, throw-list logging (`SaveThrowItem2`), NPC shop, Personal Shop (MyShop), and warehouse deposit/withdraw flow.
>
> **Cross-links:** [inventory-and-equipment.md](inventory-and-equipment.md) | [character-system.md](character-system.md) | [items.md](items.md) | [quests-and-npc.md](quests-and-npc.md) | docs/systems/record-replay.md

---

## 1. Purpose

Priston Tale Classic provides three ways for value to change hands between players or between a player and persistent storage:

| Mechanism | Description |
|---|---|
| Player-to-player Trade | Two players agree on a set of items/money to exchange simultaneously. |
| Personal Shop (MyShop) | One player opens a street-stall; any other player may buy single items for a fixed price. |
| Warehouse | Per-account item bank; 100 slots, separate money pool, accessible at storage NPCs. |

All three are **server-authoritative**: the server validates every transfer and performs the authoritative inventory mutations. The client predicts/animates only the UI.

---

## 2. Key Files

| File | Role |
|---|---|
| `src/game/social/trade/sinTrade.h` | Client-side data structures: `sTRADE`, `sWAREHOUSE`, `cTRADE`, `cWAREHOUSE`, `cSHOP`, `cMYSHOP`, `cCHARSHOP`, related constants |
| `src/game/social/trade/sinTrade.cpp` | Client-side implementations of all trade/warehouse UI actions (8889 lines) |
| `src/game/items/sinShop.h` | `cSHOP`, `cMYSHOP`, `cCHARSHOP`, `sMYSHOP`, `sMYSHOP_ITEM_SERVER` structs |
| `src/network/dispatch/netplay.cpp` | Client packet handlers for all trade/warehouse opcodes; `SaveWareHouse`, `LoadWareHouse`, `SendTradeItem`, `SendTradeCheckItem`, `SendTradeSucessKey`, `RecvTradeItems`, `RecvTradeSucessKey`, `RecvTradeCheckItem` |
| `src/server/OnSever.cpp` | Server dispatch loop; `rsTradeInvenItem`, `rsTrade_PersonalShop`, `SendWareHouseToClient`, `SendOpenWareHouse`, `rsRecord_ItemLog_Trade`, `SaveThrowItem2` (36450 lines) |
| `src/persistence/characters/record.cpp` | Server persistence: `rsSaveWareHouseData`, `rsLoadWareHouseData`, `GetWareHouseFile`, `SaveThrowItem`/`SaveThrowItem2`, throw-list management |
| `src/network/protocol/smPacket.h` | Wire protocol structures: `TRANS_TRADEITEMS`, `TRANS_TRADE_ITEMKEY`, `TRANS_TRADE_CHECKITEM` (local), `TRANS_WAREHOUSE`, `sMYSHOP_SELL_INFO`, opcode constants; `rsPLAYINFO` server player record |
| `src/server/onserver.h` | `WHERE_TRADE` (300), `WHERE_PERSONAL_SHOP` (320), `WHERE_OPEN_WAREHOUES` (500) money-accounting codes |
| `src/server/SqlStructuresh.h` | `LogITEM_TRADE`, `LogITEM` log structs written to the ODBC log queue |
| `src/game/world/playsub.cpp` | `CheckTrade`, `ReformTrade`, `GetRefromTradeCode` – client-side integrity hash for `sTRADE` |
| `src/game/items/sinItem.cpp` | `NotSet_Item_CODE[]`, `NotSet_Item_MASK[]`, `NotSet_Item_KIND[]` – the compile-time tables of items that cannot enter the trade window |

---

## 3. Data Structures

### 3.1 `sTRADE` (client)
`src/game/social/trade/sinTrade.h:31`
```
struct sTRADE {
    sITEM  TradeItem[MAX_TRADE_ITEM];  // 20 slots, see sinTrade.h:7
    int    Money;        // obfuscated: wire value = actual gold + 193
    int    Weight;       // cached total weight of offered items
    int    CheckFlag;    // 1 when this side has locked the offer
    int    CheckMoney;   // anti-tamper hash produced by ReformTrade()
};
```
Two global instances: `sTrade` (local offer) and `sTradeRecv` (partner's offer).

### 3.2 `sWAREHOUSE` (client)
`src/game/social/trade/sinTrade.h:40`
```
struct sWAREHOUSE {
    sITEM WareHouseItem[100];  // 100 item slots
    int   Money;               // obfuscated: wire value = actual gold + 2023
    short Weight[2];           // [0]=current, [1]=max (UNVERIFIED – fields read but not logged)
    int   BuyAreaCount;        // how many warehouse expansions are purchased
    int   FakeMoney;           // unused dummy field
};
```

### 3.3 `TRANS_TRADE_ITEMKEY` (wire, shared)
`src/network/protocol/smPacket.h:2112`
```
struct TRANS_TRADE_ITEMKEY {
    int   size, code;          // code = smTRANSCODE_TRADE_ITEMKEY (0x48470043)
    DWORD dwSender;
    DWORD dwRecver;
    DWORD dwSum;
    DWORD dwItemCode[20];      // item CODE fields
    DWORD dwItemKey[20];       // item Header.Head fields
    DWORD dwItemSum[20];       // item Header.dwChkSum (or encoded potion count)
    int   Money;               // offer money (actual gold + 193)
};
```

### 3.4 `TRANS_TRADEITEMS` (wire)
`src/network/protocol/smPacket.h:2174` – carries the compressed full `sTRADE` blob.
```
struct TRANS_TRADEITEMS {
    int   size, code;          // code = smTRANSCODE_TRADEITEMS (0x48470041)
    DWORD dwSender;
    DWORD dwRecver;
    DWORD dwSum;
    DWORD Temp[4];
    BYTE  TradeBuff[4000];     // EecodeCompress-ed sTRADE
};
```

### 3.5 `TRANS_TRADE_CHECKITEM` (local struct, not in smPacket.h as of checked version)
`src/network/dispatch/netplay.cpp:305`
```
struct TRANS_TRADE_CHECKITEM {
    int   size, code;          // code = smTRANSCODE_TRADE_READYITEM (0x48470044)
    DWORD dwSender;
    DWORD dwRecver;
    DWORD dwSum;
    DWORD dwSendItemCode[20];  // items this player sends
    DWORD dwSendItemSum[20];
    DWORD dwRecvItemCode[20];  // items this player expects to receive
    DWORD dwRecvItemSum[20];
};
```

### 3.6 `TRANS_WAREHOUSE` (wire)
`src/network/protocol/smPacket.h:2364`
```
struct TRANS_WAREHOUSE {
    int   size, code;              // code = smTRANSCODE_WAREHOUSE (0x48470047)
    DWORD dwChkSum;                // running checksum of decompressed sWAREHOUSE bytes
    WORD  wVersion[2];             // [0] = Version_WareHouse (1), [1] = 0
    int   WareHouseMoney;          // obfuscated: Money XOR (dwChkSum ^ 0x48470047)
    int   UserMoney;               // obfuscated: player Money XOR (dwChkSum ^ 0x48470047)
    DWORD dwTemp[5];               // reserved
    int   DataSize;                // compressed size
    BYTE  Data[sizeof(sITEM)*100 + 256];  // EecodeCompress-ed sWAREHOUSE
};
```

### 3.7 `rsPLAYINFO` relevant fields (server)
`src/network/protocol/smPacket.h:1125–1220`
```
int    OpenWarehouseInfoFlag;           // TRUE once warehouse data is loaded for this session
sTHROW_ITEM_INFO  WareHouseItemInfo[120]; // server-side copy of warehouse item keys
int    ThrowItemCount;                  // number of items in throw-list
sTHROW_ITEM_INFO  ThrowItemInfo[64];    // throw-list (THROW_ITEM_INFO_MAX = 64)
sTHROW_ITEM_INFO  InvenItemInfo[INVEN_ITEM_INFO_MAX+16]; // inventory item keys
DWORD  dwLastTradeTime;                 // server tick of last completed trade
DWORD  dwLastTradeChksum;              // checksum of last completed trade (replay guard)
DWORD  dwTradePotionInfo[16];          // potion codes traded in this session
int    TradePotionInfoCount;           // count of above
sMYSHOP_SELL_INFO sMyShopList[32];     // personal shop recent-trade ring buffer
int    MyShopListCount;                // ring index
DWORD  dwMyShopTradeTime;              // cooldown timestamp for personal shop
int    ServerMoney;                    // authoritative gold (not obfuscated on server)
```

---

## 4. Packet Opcodes

| Opcode Constant | Value | Direction | Meaning |
|---|---|---|---|
| `smTRANSCODE_TRADEITEMS` | `0x48470041` | C→S→C | Compressed trade offer blob |
| `smTRANSCODE_TRADE_REQUST` | `0x48470042` | C→S→C | Handshake: request / accept / open / cancel |
| `smTRANSCODE_TRADE_ITEMKEY` | `0x48470043` | C→S→C | Commitment key (locks offer, triggers server transfer) |
| `smTRANSCODE_TRADE_READYITEM` | `0x48470044` | C→S→C | Both-sides-locked confirmation cross-check |
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | C↔S (bidirectional) | Upload warehouse save / download warehouse data |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | C→S | Request warehouse data from NPC |
| `smTRANSCODE_OPEN_MYSHOP` | `0x48478A90` | C→nearby-C | Broadcast personal shop open |
| `smTRANSCODE_CALL_MYSHOP` | `0x48478AA0` | C→S | Request seller's item list |
| `smTRANSCODE_MYSHOP_ITEM` | `0x48478AB0` | S→C | Deliver compressed `sMYSHOP` to buyer |
| `smTRANSCODE_MYSHOP_TRADE` | `0x48478AD0` | C→S→C | Execute personal shop purchase |
| `smTRANSCODE_MYSHOP_MESSAGE` | `0x48478AC0` | C→S→C | Fetch seller's trade advertisement text |

Server socket topology: `smWsockUserServer` carries trade-request relay; `smWsockDataServer` carries warehouse and final trade key; `smWsockServer` (NPC server) carries item key relay.

---

## 5. Player-to-Player Trade State Machine

### 5.1 State Flags (client-local)

| Variable | Type | Meaning |
|---|---|---|
| `cTrade.OpenFlag` | `int` | Trade window is open |
| `cTrade.TradeCharCode` | `DWORD` | Object serial of the partner |
| `sTrade.CheckFlag` | `int` | Local side has pressed the lock button |
| `sTradeRecv.CheckFlag` | `int` | Remote side has pressed the lock button |
| `TradeItemSucessFlag` | `int` | Server acknowledged both sides locked (`smTRANSCODE_TRADE_READYITEM` received with own lock set) |
| `TradeRecvItemKeyFlag` | `int` | Server confirmed via `TRANS_TRADE_ITEMKEY` and key validated |
| `TradeSendSucessFlag` | `int` | This side has already sent its key (prevents double-send) |
| `TradeItemCancelCount` | `int` | Count of automatic cancels due to partner re-editing after lock (max 3) |

### 5.2 Handshake Flow

```
Player A                        Server                       Player B
  │                               │                               │
  │──TRADE_REQUST(LParam=0)──────>│──TRADE_REQUST(LParam=0)──────>│  A requests trade
  │                               │                               │
  │<─TRADE_REQUST(LParam=1)───────│<──TRADE_REQUST(LParam=1)──────│  B accepts, sends acceptance back
  │  (sinRequestTrade displayed)  │                               │
  │──TRADE_REQUST(LParam=2)──────>│──TRADE_REQUST(LParam=2)──────>│  A confirms open (or B sends 2)
  │<─TRADE_REQUST(LParam=2)───────│                               │  window opens on both
  │  (OpenFlag=TRUE)              │                               │
  │                               │                               │
  │[drag items into trade box]    │                [drag items]   │
  │──TRADEITEMS──────────────────>│──TRADEITEMS───────────────────>│  offer blob (compressed)
  │<─TRADEITEMS───────────────────│<──TRADEITEMS──────────────────│  partner's offer blob
  │                               │                               │
  │[press Lock button]            │           [press Lock button] │
  │  CheckFlag=1                  │             CheckFlag=1       │
  │──TRADEITEMS──────────────────>│──TRADEITEMS───────────────────>│  final offer blobs
  │<─TRADEITEMS───────────────────│<──TRADEITEMS──────────────────│
  │  (CheckTradeButtonOk:         │                               │
  │   both CheckFlags set →       │                               │
  │   SendTradeCheckItem)         │                               │
  │──TRADE_READYITEM─────────────>│──TRADE_READYITEM──────────────>│  cross-validation packet
  │<─TRADE_READYITEM──────────────│<──TRADE_READYITEM─────────────│
  │  (RecvTradeCheckItem validates│                               │
  │   partner sent matching keys) │                               │
  │──TRADE_ITEMKEY───────────────>│  rsTradeInvenItem()           │  commitment key
  │                               │──TRADE_ITEMKEY────────────────>│  server forwards after transfer
  │<─TRADE_ITEMKEY────────────────│                               │  partner validates own-side
  │  (RecvTradeSucessKey OK →     │                               │
  │   CheckOkTradeItem)           │                               │
```

### 5.3 `TRADE_REQUST` LParam values

`src/network/dispatch/netplay.cpp:2939`

| LParam | Meaning |
|---|---|
| `0` | A initiates: check distance, weight; send to B |
| `1` | B accepts: send back to A |
| `2` | Open trade window on recipient |
| `3` | Cancel/close trade on both sides |

Server-side checks before relaying `TRADE_REQUST` (`src/server/OnSever.cpp:24588`):
- `lpPlayInfo->dwFuncChkErrorFlag || lpPlayInfo2->dwFuncChkErrorFlag` → drop (anti-cheat)
- `lpPlayInfo->szServerID[0] || rsServerConfig.DisableThrowItem` → drop (party-server accounts or disabled trading)

### 5.4 Trade Window Anti-Cheat: CheckTrade / ReformTrade

Before sending any offer (`SendTradeItem`, `src/network/dispatch/netplay.cpp:8634`) the client calls `CheckTrade`:

```
// src/game/world/playsub.cpp:4391
int CheckTrade( void *lpTrade ) {
    DWORD dwCode = GetRefromTradeCode( (sTRADE *)lpTrade , 84 );
    if ( ((sTRADE *)lpTrade)->CheckMoney == (int)dwCode ) return TRUE;
    SendSetHackUser2( 4000 , 0 );   // flag as hacker
    return FALSE;
}
```

`GetRefromTradeCode` (`src/game/world/playsub.cpp:4035`) iterates over every item's `CODE` and `dwChkSum`, plus `Money`, and accumulates a hash via `ReformStateCode`. This hash is stored in `sTrade.CheckMoney` by `ReformTrade` (`src/game/world/playsub.cpp:4377`) and re-verified on every send. If an external process modifies `sTrade` in memory (memory hack), the hash will not match and the client notifies the server.

On receive: `RecvTradeItems` checks the decoded `sTradeRecv` through `CheckTrade` and sends cancel if it fails (`src/network/dispatch/netplay.cpp:8714`).

### 5.5 Money Obfuscation

Wire format uses `Money = actual_gold + 193` for trade money (`src/network/dispatch/netplay.cpp:2870`, `src/server/OnSever.cpp:12430`). The constant 193 is a trivial XOR-avoidance offset. On the server:

```cpp
// src/server/OnSever.cpp:12428
if ( lpTransTradeItemKey->Money ) {
    money = lpTransTradeItemKey->Money - 193;
    if ( lpPlayInfo->ServerMoney < money ) { /* log hack, return FALSE */ }
    lpPlayInfo->SubServerMoney( money , WHERE_TRADE );   // WHERE_TRADE = 300
    lpPlayInfo2->AddServerMoney( money , WHERE_TRADE );
}
```

### 5.6 Potion Special Encoding in TRADE_ITEMKEY

Potions (items where `(CODE & sinITEM_MASK1) == (sinPM1 & sinITEM_MASK1)`) use a different encoding in `TRANS_TRADE_ITEMKEY.dwItemSum`:

```cpp
// src/network/dispatch/netplay.cpp:8790-8794
dwItemSum[cnt]  = PotionCount & 0xFFFF;
dwItemSum[cnt] |= (ItemHeader.dwChkSum) << 16;
dwItemSum[cnt] ^= (dwItemSum[cnt] >> 16) ^ 0x5cbc;
```

Server decodes (`src/server/OnSever.cpp:12481`):
```cpp
PotionCount = 0x5cbc ^ (dwItemSum[cnt] >> 16) ^ dwItemSum[cnt];
PotionCount &= 0xFFFF;
```

This prevents potion quantity duplication by cross-referencing the count in both halves of the DWORD.

### 5.7 `TRADE_READYITEM` Cross-Validation

When local `CheckFlag` is set and a `TRADEITEMS` arrives (partner also locked), the client sends `TRADE_READYITEM` (via `cTrade.CheckTradeButtonOk` → `SendTradeCheckItem`, `src/network/dispatch/netplay.cpp:6232`).

`SendTradeCheckItem` (`src/network/dispatch/netplay.cpp:8913`):
1. Calls `SendSaveMoney()` if money is offered (logs money deduction).
2. Calls `CheckItemForm` on each offered item (format integrity).
3. Fills `dwSendItemCode`/`dwSendItemSum` from `sTrade` and `dwRecvItemCode`/`dwRecvItemSum` from `sTradeRecv`.
4. Sends via `smWsockServer` AND `smWsockUserServer` (both paths, since either may reach the partner's socket).

On receipt, `RecvTradeCheckItem` (`src/network/dispatch/netplay.cpp:8988`) verifies:
- `dwRecvItemCode[cnt]` matches `sTrade.TradeItem[cnt].sItemInfo.CODE` (the partner claims to be receiving what we offered).
- `dwSendItemCode[cnt]` matches `sTradeRecv.TradeItem[cnt].sItemInfo.CODE` (the partner's offer matches what we see).
- Potions (masked by `sinPM1`) skip the `dwChkSum` comparison.

If all checks pass, `SendTradeSucessKey` is called.

### 5.8 `TRADE_ITEMKEY` – Server Transfer (`rsTradeInvenItem`)

`src/server/OnSever.cpp:12380`

The server is the sole authority for the actual item/money transfer.

**Duplicate-trade guard:**
```cpp
dwTradeCode = ( lpTransTradeItemKey->Money * lpPlayInfo->dwObjectSerial + lpPlayInfo2->dwObjectSerial );
for (cnt=0; cnt<MAX_TRADE_ITEM; cnt++)
    if (dwItemCode[cnt])
        dwTradeCode += (dwItemCode[cnt] + dwItemKey[cnt] + dwItemSum[cnt]) * (cnt+2);

if ( (dwTradeTime - lpPlayInfo->dwLastTradeTime) < 8000 &&
      lpPlayInfo->dwLastTradeChksum == dwTradeCode )
{
    // same trade within 8 s → detect re-execution
    // check if items still exist and log hack if yes
    return TRUE;  // silently ignore double
}
```

This 8-second window guard uses a checksum of all item codes, keys, checksums, money, and both player serials. If the same packet arrives again within 8 seconds (network duplicate or replay), the server detects items were already removed (`rsDeleteInvenItem` returns ≥0) and logs a hack event (`*TRADE CHECKING ERROR*`, error code 8000/31).

**Transfer sequence:**
1. Check `ServerMoney >= money` or log hack (code 8010/30) and return FALSE.
2. `SubServerMoney(money, WHERE_TRADE=300)` from sender, `AddServerMoney(money, WHERE_TRADE)` to recipient.
3. For each non-potion item: `rsDeleteInvenItem(lpPlayInfo, CODE, Head, ChkSum)` – removes from sender's server-side inventory set. If not found, logs hack (8000/30, `*TRADE ITEM*`) and zeroes `dwItemKey[cnt]`.
4. For potion items: `rsAddServerPotion(lpPlayInfo, CODE, -PotionCount)` — fails → `rsServerPotionErrorLog` and return FALSE. Then `rsAddServerPotion(lpPlayInfo2, CODE, +PotionCount)`.
5. If `dwItemKey[cnt]` is non-zero: `rsAddInvenItem(lpPlayInfo2, CODE, Key, ChkSum)` — adds to recipient.
6. `SaveThrowItem2(lpPlayInfo, CODE, Key, ChkSum)` — records transferred-away item in sender's throw-list.
7. Stores `dwLastTradeTime` and `dwLastTradeChksum` for future duplicate detection.
8. Calls `rsRecord_ItemLog_Trade(lpPlayInfo, lpPlayInfo2, lpTransTradeItemKey)`.

After server validates, it forwards the `TRANS_TRADE_ITEMKEY` packet to the receiver's socket (`smWsockDataServer->Send2`).

### 5.9 Client Item Receipt (`CheckOkTradeItem`)

`src/game/social/trade/sinTrade.cpp:2927`

Called after both `TradeItemSucessFlag` and `TradeRecvItemKeyFlag` are set:
1. Calls `RecvTradeSucessKey` to validate item keys from the server-forwarded packet.
2. For each item in `sTradeRecv`, calls `cInvenTory.AutoSetInvenItem` to place it.
3. If inventory is full, calls `sinThrowItemToFeild` to drop the item on the ground.
4. If `sTradeRecv.Money > 0`: `sinPlusMoney(sTradeRecv.Money - 193)` adds gold; calls `SendSaveMoney`.
5. Closes trade window, calls `SaveGameData()`.

### 5.10 Cancel Path

`cTrade.CancelTradeItem()` (`src/game/social/trade/sinTrade.cpp:2961`):
- If `TradeItemSucessFlag` was set (server already transferred), zeroes both `sTrade` and `sTradeRecv` first.
- Returns all items in `sTrade.TradeItem` back to inventory via `AutoSetInvenItem` (or drop on ground if full).
- Returns `sTrade.Money - 193` gold to player.
- Clears window and flags.
- `MESSAGE_TRADE_CANCEL` message box shown.

Cancel is also triggered on disconnect (`SendRequestTrade(dwCode, 3)` fired from multiple disconnect hooks, `src/network/dispatch/netplay.cpp:5787, 5803, 5817, 5831`).

### 5.11 Item Restrictions (Cannot Enter Trade Window)

Checked in `cWAREHOUSE::SetWareHouseItemAreaCheck` (`src/game/social/trade/sinTrade.cpp:3113`) and analogous trade check. Items are rejected (set `TradeColorIndex = NOT_SETTING_COLOR`) if:

1. `ItemKindCode == ITEM_KIND_QUEST` – quest items.
2. `(CODE & sinITEM_MASK2) == sinMA1` or `sinMA2` – map items.
3. `(CODE & sinITEM_MASK2) == sinQW1` – quest weapon type.
4. `CODE == (sinGF1|sin01)` – hardcoded single item exclusion.
5. `NotSet_Item_CODE[]` – currently `{(sinQT1|sin07), (sinQT1|sin08)}` (two specific quest tokens), `src/game/items/sinItem.cpp:59`.
6. `NotSet_Item_MASK[]` – currently empty, `src/game/items/sinItem.cpp:60`.
7. `NotSet_Item_KIND[]` – currently `{ITEM_KIND_QUEST_WEAPON}`, `src/game/items/sinItem.cpp:61`.
8. `ItemKindCode == ITEM_KIND_EVENT` – event items blocked.
9. `(CODE & sinITEM_MASK2) == sinCH1` – cash/billing items.

These lists are loaded at startup (`src/game/items/sinItem.cpp:1465-1476`). Unique items (`sItemInfo.UniqueItem != 0`) are also dropped by several inventory functions (`src/game/items/sinInvenTory.cpp:7554, 7577, 7597`).

### 5.12 Distance Check

`GetTradeDistance` (`src/network/dispatch/netplay.cpp:935`):
```cpp
x = (lpCurPlayer->pX - lpChar->pX) >> FLOATNS;
y = (lpCurPlayer->pY - lpChar->pY) >> FLOATNS;
z = (lpCurPlayer->pZ - lpChar->pZ) >> FLOATNS;
dist = x*x + y*y + z*z;
if ( dist < (256*256) ) return TRUE;
```
Maximum trade range: 256 units (after fixed-point scaling). Checked before sending the request (LParam=0) and before accepting (LParam=1).

---

## 6. Throw-List Logging (`SaveThrowItem2`)

The throw-list is an anti-duplication mechanism: every item that leaves a player's possession (by trade, drop, craft, etc.) is recorded server-side in `rsPLAYINFO::ThrowItemInfo[64]`. The server can then verify that an item cannot exist in two places at once.

### 6.1 `SaveThrowItem2`
`src/server/OnSever.cpp:11950`

Called specifically after each item is successfully transferred in `rsTradeInvenItem` (`src/server/OnSever.cpp:12501`):
```cpp
SaveThrowItem2( lpPlayInfo, dwItemCode, dwItemKey, dwItemSum );
```

Differences from `SaveThrowItem` (line 11911):
- `SaveThrowItem` calls `SendSaveClientData` when the list is near full (line 11942) to flush to client.
- `SaveThrowItem2` does not trigger that flush (line 11974–11976); it just appends quietly.

Both skip potions: `if ((dwCode & sinITEM_MASK1) == (sinPM1 & sinITEM_MASK1)) return TRUE`.

When the throw-list buffer is full (`ThrowItemCount >= THROW_ITEM_INFO_MAX-1 = 63`), `SaveThrowItemOver` replaces the lowest-priority item (by `sinITEM_MASK3` rank) to keep the most valuable items tracked.

### 6.2 Usage in Server Inventory Lookup

`rsDeleteInvenItem` and `rsFindInvenItem` also check `WareHouseItemInfo[100]` if the warehouse is open (`OpenWarehouseInfoFlag == TRUE`). This prevents an item from being traded away while simultaneously sitting in the warehouse (cross-storage dupe check). See `src/server/OnSever.cpp:12093-12103`.

### 6.3 Trade Item Log (`rsRecord_ItemLog_Trade`)
`src/server/OnSever.cpp:30503`

Fills a `LogITEM_TRADE` struct (`src/server/SqlStructuresh.h:27`):
```
LogITEM_TRADE {
    size, UserID[32], CharName[24], IP (LONG),
    Flag (= 8 = ITEMLOG_TRADE),
    TUserID[32], TCharName[24], TIP,
    Money (= Money-193),
    ItemCount, Item[32] { dwCode, dwINo[0]=Head, dwINo[1]=ChkSum }
}
```
Pushed to a log queue via `b_PushLogItemQue(2, size, &LogItem)` and ultimately submitted to the SQL database via `ACCOUNTDB::LogITEMTradeRecord` (`src/server/gameSQL.cpp:354`, currently stub returning 0 in this build). The flag value 8 maps to `#define ITEMLOG_TRADE 8` (`src/server/OnSever.cpp:1215`).

---

## 7. Warehouse (Storage) System

### 7.1 Overview

The warehouse is per-account (keyed on `szID`, the login account name, not the character name). Up to 100 items can be stored. The warehouse has its own money pool separate from the character's gold.

### 7.2 File Layout

`src/persistence/characters/record.cpp:33`, `src/persistence/characters/record.cpp:372`
```
DataServer/warehouse/<GetUserCode(szID)>/<szID>.war
```
`GetUserCode` is a hash bucketing the account name into 0..255 directories. Special handling for `com0`-`com9`, `lpt0`-`lpt9`, `prn`, `con` reserved names (prefixes the filename to avoid OS conflicts).

### 7.3 Open Warehouse Flow

**Client side** (`src/network/dispatch/netplay.cpp:3165`):
1. NPC dialogue triggers `smTRANSCODE_OPEN_WAREHOUSE` → client forwards to `smWsockDataServer`.
2. Weight overload is checked first; if `Weight[0] > Weight[1]` the request is blocked.
3. Guards: must not have trade or warehouse already open.

**Server side** (`src/server/OnSever.cpp:24720`):
```
case smTRANSCODE_OPEN_WAREHOUSE:
    if ( !lpPlayInfo->dwFuncChkErrorFlag )
        SendWareHouseToClient( lpPlayInfo );
```
`SendWareHouseToClient` (`src/server/OnSever.cpp:12656`):
- Returns FALSE if `dwDataError & rsDATA_ERROR_WAREHOUSE` (checksum error on load).
- Calls `rsLoadWareHouseData(lpPlayInfo)`.

**`rsLoadWareHouseData`** (`src/persistence/characters/record.cpp:3776`):
1. Constructs filename via `GetWareHouseFile(szID, szFileName)`.
2. Reads `TRANS_WAREHOUSE` from disk.
3. Decompresses `Data` into `WareHouseCheck`.
4. Computes checksum: `dwChkSum += szComp[cnt] * (cnt+1)` for all bytes.
5. If checksum mismatch: sets `lpPlayInfo->dwDataError |= rsDATA_ERROR_WAREHOUSE`, returns 0.
6. **Anti-dupe check**: iterates all 100 warehouse items; for each, searches `lpPlayInfo->InvenItemInfo` for the same `(CODE, Head, ChkSum)`. If found in inventory: logs hack (code 8070/2, `*WAREHOUSE`), increments `CopiedItemFlag`. This means the same item is in BOTH the inventory AND the warehouse (impossible legitimately).
7. If no copies found: sends `TRANS_WAREHOUSE` to client and populates `lpPlayInfo->WareHouseItemInfo[100]`.
8. If copies found: sends `smTRANSCODE_CLOSECLIENT` to disconnect the cheating client.
9. Money integration: `lpPlayInfo->AddServerMoney(WareHouseCheck.Money - 2023, WHERE_OPEN_WAREHOUES=500)` adds warehouse gold to the server-side total for this session.
10. Sets `OpenWarehouseInfoFlag = TRUE`.
11. Returns the warehouse money (decoded: `Money - 2023`).

**Client receipt** (`src/network/dispatch/netplay.cpp:3152`):
```
case smTRANSCODE_WAREHOUSE:
    if (!cWareHouse.OpenFlag && !cTrade.OpenFlag && !cMyShop.OpenFlag) {
        if (LoadWareHouse(data, &sWareHouse) == TRUE) {
            cWareHouse.LoadWareHouseItemIamge();
            cWareHouse.BackUpInvenItem();
            ResetInvenItemCode();
            ResetInvenMoney();
        }
    }
```
`LoadWareHouse` client-side (`src/network/dispatch/netplay.cpp:9260`) also validates the checksum, version, and applies `DeleteEventItem_TimeOut` (removes expired event items). If `dwLastWareHouseChkSum` is non-zero and does not match the incoming checksum, the load is refused (prevents replaying a stale warehouse snapshot).

Empty warehouse initialization: if `DataSize == 0`, `Money = 2023`, `Weight[0] = 197` (actual gold = 0, actual weight overhead = 197 offset). `src/network/dispatch/netplay.cpp:9268-9273`.

### 7.4 Save Warehouse Flow

**Client side** (`src/game/social/trade/sinTrade.cpp:3239`, `cWAREHOUSE::CloseWareHouse`):
1. Called when warehouse window is closed.
2. If `WareHouseSaveFlag` is set (at least one change was made): calls `SaveWareHouse(&sWareHouse)`.
3. If save fails: calls `RestoreInvenItem()` to revert the inventory backup made at open time.
4. On success: frees `BackUpInvenItem2`/`BackUpInvenTempItem2`/`BackUpsInven` backup buffers.

**`SaveWareHouse`** (`src/network/dispatch/netplay.cpp:9142`):
1. Zeroes items with `Flag==0`.
2. `EecodeCompress(sWareHouse, Data, sizeof(sWAREHOUSE))` – compresses the struct.
3. Verifies by decompressing again and comparing byte-by-byte; computes checksum.
4. Tracks money delta: `WareHouseSubMoney += (CompWareHouseMoney - lpWareHouse->Money)` (used for session money audit).
5. Obfuscates money: `WareHouseMoney = Money XOR (dwChkSum XOR 0x48470047)`.
6. Sends `TRANS_WAREHOUSE` to `smWsockDataServer`.

**Server receipt** (`src/server/OnSever.cpp:24700`):
```
case smTRANSCODE_WAREHOUSE:
    if (lpPlayInfo->dwFuncChkErrorFlag) {
        // log hack 1130, disconnect
    }
    if (lpPlayInfo->OpenWarehouseInfoFlag) {
        rsSaveWareHouseData(lpPlayInfo->szID, (TRANS_WAREHOUSE*)buff);
        lpPlayInfo->dwRecordDataTime = 1;  // trigger early character save
    }
```

**`rsSaveWareHouseData`** (`src/persistence/characters/record.cpp:3757`): Simple `fwrite(lpTransWareHouse, size, 1, fp)` to the `.war` file.

### 7.5 Warehouse Money

- Wire value: `actual_gold + 2023`. The constant 2023 distinguishes warehouse money from trade money (193).
- On open: server integrates warehouse money into `ServerMoney` (`WHERE_OPEN_WAREHOUES = 500`).
- On close: `SaveWareHouse` subtracts from `WareHouseSubMoney` to track the net money flow for session auditing.
- `GetTotalMoney()` (`src/network/dispatch/netplay.cpp:9115`) includes `WareHouseSubMoney` in the session accounting:
  ```cpp
  m = sServerMoney[0].InputMoney + sServerMoney[1].InputMoney + sServerMoney[2].InputMoney
      + WareHouseSubMoney + TotalAddMoney - TotalSubMoney;
  ```

### 7.6 Warehouse Item Capacity

The `sWAREHOUSE.BuyAreaCount` field tracks purchased warehouse expansions. The base is 100 slots (`src/game/social/trade/sinTrade.h:40`). The field exists but the expansion logic is UNVERIFIED (no expansion purchase handler found in this source tree; the field may be legacy from a billing feature).

### 7.7 Mutual Exclusion

The server prevents opening the warehouse when `dwFuncChkErrorFlag` is set (anti-cheat failure). The client prevents opening while trade is open (`!cTrade.OpenFlag`) and vice versa (`src/network/dispatch/netplay.cpp:3155`). The server also rejects warehouse save if the flag is set.

---

## 8. Personal Shop (MyShop)

### 8.1 Overview

One player ("seller") opens a street stall advertising up to 30 items. Any other player ("buyer") can browse and buy individual items for the seller's fixed price.

### 8.2 Key Structs

`src/game/items/sinShop.h:26`
```
sMYSHOP_ITEM { sITEMINFO sItem; int Price; short Posi[2]; DWORD dwTemp[3]; }
sMYSHOP     { DWORD CHAR_CODE; DWORD dwTemp[6]; sMYSHOP_ITEM sMyShopItem[30]; }
sMYSHOP_ITEM_SERVER { DWORD CODE, CkSum, Head, sTime, Price, SendFlag, Buyer; DWORD Temp[4]; }
```

### 8.3 Open Shop Flow

1. Seller calls `SendOpenPersonalTrade` (`src/network/dispatch/netplay.cpp:11864`) which broadcasts `smTRANSCODE_OPEN_MYSHOP` (a chat-style broadcast containing the shop advertisement text) and `smTRANSCODE_MYSHOP_ITEM` (compressed `sMYSHOP` list).
2. Nearby clients receive the broadcast, display the shop icon over the seller.

### 8.4 Buy Flow

1. Buyer clicks on seller → sends `smTRANSCODE_CALL_MYSHOP` to server.
2. Server relays to seller: `Send_MyShopItemList` (`src/network/dispatch/netplay.cpp:11780`) sends `TransTradeItems_MyShop` (compressed `sMYSHOP`) to buyer.
3. Buyer receives `smTRANSCODE_MYSHOP_ITEM` → `Recv_MyShopItemList` → `cCharShop.RecvShopItem`.
4. Buyer selects item, sends `smTRANSCODE_MYSHOP_TRADE` with `sMYSHOP_ITEM_SERVER.SendFlag = 1` (purchase request) to server (directed at the seller).
5. Server `rsTrade_PersonalShop` case 1 (`src/server/OnSever.cpp:33091`):
   - Price limit: `Price > 100000000` rejected immediately.
   - Cooldown: `dwMyShopTradeTime > dwPlayServTime` (500ms throttle from prior buy attempt).
   - Verifies item still exists in seller's inventory (`rsFindInvenItem`).
   - Checks buyer has enough money: `lpPlayInfo->ServerMoney >= Price`.
   - If all checks pass: sets cooldown, adds entry to buyer's `sMyShopList` ring buffer, returns TRUE (server relays `SendFlag=1` packet to seller so seller can confirm).
   - If item not found but buyer has enough money: sends `SendFlag=3` back directly to buyer (item already sold), returns FALSE.
6. Seller receives `smTRANSCODE_MYSHOP_TRADE` with `SendFlag = 1` → confirms and sends back with `SendFlag = 2` to server.
7. Server `rsTrade_PersonalShop` case 2 (`src/server/OnSever.cpp:33165`):
   - Finds matching entry in buyer's (`lpPlayInfo2`) `sMyShopList[32]` ring (matches `CODE, Head, CkSum, Price`).
   - For potions: `rsAddServerPotion(seller, -count)` then `rsAddServerPotion(buyer, +count)`.
   - `rsDeleteInvenItem(lpPlayInfo [seller], CODE, Head, ChkSum)` — fails → returns FALSE.
   - `SubServerMoney(Price, WHERE_PERSONAL_SHOP=320)` from buyer (`lpPlayInfo2`).
   - `AddServerMoney(Price, WHERE_PERSONAL_SHOP)` to seller (`lpPlayInfo`).
   - `rsAddInvenItem(lpPlayInfo2 [buyer], CODE, Head, ChkSum)`.
   - Calls `rsRecord_ItemLog_MyShop`; returns TRUE (server relays packet to buyer to finalize UI).

**Server-authoritative**: the actual item delete/add and money transfer happen entirely server-side. The client only updates its local inventory upon receiving the forwarded packet.

---

## 9. Edge Cases and Gotchas

### 9.1 Trade Cancel Race Condition
If partner edits the trade offer after this side has locked (`CheckFlag = 1`), the server will receive a new `TRADEITEMS` (with `CheckFlag = 0`). Client code resets `sTrade.CheckFlag = 0` and increments `TradeItemCancelCount` (`src/network/dispatch/netplay.cpp:8721-8733`). After 3 such events the trade is forcibly cancelled.

### 9.2 Disconnect Mid-Trade
Four separate places in `src/network/dispatch/netplay.cpp` send `SendRequestTrade(code, 3)` on disconnect events (lines 5787, 5803, 5817, 5831) to inform the partner. However, if the disconnect packet is lost, the partner will have a stale open trade window. The server does not track active trades; cleanup is purely client-driven.

### 9.3 Double-Transfer Replay Guard
The 8-second guard in `rsTradeInvenItem` uses `dwLastTradeTime` and `dwLastTradeChksum` to detect if the exact same `TRADE_ITEMKEY` packet is processed twice. If the items were already deleted from inventory (`rsDeleteInvenItem` returns `>= 0` on second call), the server logs a hack event but still returns TRUE silently (no harm done because the item is already gone).

### 9.4 Inventory Full on Receipt
If a received trade item cannot fit in inventory (`AutoSetInvenItem` fails), `sinThrowItemToFeild` drops it on the ground (`src/game/social/trade/sinTrade.cpp:2934`). The server-side transfer is already complete at this point; dropped items may be picked up by anyone.

### 9.5 Warehouse Save During Disconnect
If a player disconnects while the warehouse is open, `lpPlayInfo->dwRecordDataTime = 1` causes an immediate character save on the next server tick, but the warehouse data may not have been saved. This is a known data-loss risk — the warehouse save only happens when the client sends `smTRANSCODE_WAREHOUSE`, which requires the client to properly close the window.

### 9.6 Concurrent Warehouse and Trade Prohibited
The client enforces `!cWareHouse.OpenFlag` before opening trade and vice versa. This prevents the anti-dupe system from being bypassed (an item could appear in `WareHouseItemInfo` and `InvenItemInfo` simultaneously if both were open at once).

### 9.7 Personal Shop Disabled on Party-Server Accounts
```cpp
// src/server/OnSever.cpp:24593
if (lpPlayInfo->szServerID[0] || rsServerConfig.DisableThrowItem) break;
```
`szServerID` is populated for accounts on the area (party) server. These accounts cannot initiate or receive trade requests or participate in personal shops.

### 9.8 Version_WareHouse
`src/network/dispatch/netplay.cpp:178`: `int Version_WareHouse = 1`. The `TRANS_WAREHOUSE.wVersion[0]` field exists for future migration. The commented-out migration code in `rsLoadWareHouseData` (`src/persistence/characters/record.cpp:3821-3844`) shows an old migration path (applying `rsReformItem_Server` and re-saving) that was present but was disabled. Any future format change must bump this version and implement migration.

---

## 10. Anti-Dupe System Summary

| Layer | Mechanism | Location |
|---|---|---|
| Client trade offer hash | `CheckTrade`/`ReformTrade` on every send | `src/game/world/playsub.cpp:4391` |
| Cross-validation packet | `TRADE_READYITEM` → `RecvTradeCheckItem` mutual code/checksum check | `src/network/dispatch/netplay.cpp:8988` |
| Server inventory lookup | `rsDeleteInvenItem` must find the item before granting it to recipient | `src/server/OnSever.cpp:12452` |
| Replay guard | `dwLastTradeTime + dwLastTradeChksum` 8-second window | `src/server/OnSever.cpp:12401` |
| Throw-list | `SaveThrowItem2` records every transferred item; prevents transfer/drop being re-claimed | `src/server/OnSever.cpp:11950` |
| Warehouse/inventory cross-check | On warehouse open: every warehouse item checked against `InvenItemInfo` | `src/persistence/characters/record.cpp:3887-3914` |
| Warehouse checksum | `dwChkSum = sum(byte[i] * (i+1))` both on save and load; mismatch → `rsDATA_ERROR_WAREHOUSE` | `src/persistence/characters/record.cpp:3874`, `src/network/dispatch/netplay.cpp:9184` |
| Money obfuscation | Wire value = actual + 193 (trade) or + 2023 (warehouse) | `src/server/OnSever.cpp:12430`, `src/network/dispatch/netplay.cpp:9271` |
| Personal shop cooldown | 500ms per-buyer throttle; ring buffer dedup | `src/server/OnSever.cpp:33095, 33126` |

---

## 11. Cross-Links

- **Inventory/Equipment internals** (item struct, `sITEMINFO`, slot layout): [inventory-and-equipment.md](inventory-and-equipment.md)
- **Item codes, masks, compression**: [items.md](items.md)
- **Character save/load (record system)**: docs/systems/record-replay.md
- **NPC interaction and shop dialogue**: [quests-and-npc.md](quests-and-npc.md)
- **Server architecture and tick rate**: docs/networking/server-architecture.md
- **Character stats and weight**: [players-classes-stats.md](players-classes-stats.md)
