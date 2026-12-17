# Packets: Items, Inventory, Trade & Shops

**Scope:** All item- and economy-related packets: ground-item pickup/drop, inventory management, player-to-player trade (3-phase state machine), NPC shop buy/sell, personal shop (MYSHOP), warehouse, item authentication (formcode / security-code), enchanting (AGING), crafting (CRAFTITEM / MANUFACTURE), wing-quest items, and premium-billing items (PRIMEITEM).

**Cross-links:**
- `docs/gameplay/items.md` — item data model, stat layout
- `docs/gameplay/trade-and-warehouse.md` — gameplay-level trade & warehouse description
- `docs/npc/npc-services-shops-warehouse.md` — NPC services overview
- `docs/networking/protocol-packets.md` — full opcode table
- `docs/networking/wire-format-and-encryption.md` — packet framing / XOR cipher

---

## 1. Wire-Format Primer (item-packet context)

Every packet starts with an 8-byte header when encrypted, or a 4-byte header when unencrypted:

```
unencrypted:  [int32 size][int32 opcode][payload…]
encrypted:    [int32 enc_len][int32 checksum_hi|checksum_lo][int32 sKey][payload_bytes…]
```

`smwsock.cpp:2553–2586` (`EncodePacket`) and `smwsock.cpp:2590–2629` (`DecodePacket`) implement the stream cipher. Key derivation per packet:

```
sKey  = (dwKey<<16) | (PacketCnt & 0xFFFF)
rKey  = sKey>>4 + plaintext_len
bNear = (BYTE)(PacketCnt + dwKey)
for each byte at offset [4..len):
    encrypted[i+8] = plain[i] ^ (BYTE)rKey ^ bNear
    rKey += i*(i>>1)
    bNear = encrypted[i+8] ^ _PACKET_PASS_XOR   // _PACKET_PASS_XOR compile-time constant
checksum = lower 16 bits of sum of all plain bytes
```

`_PACKET_PASS_XOR` is a compile-time byte constant (0xED, `src/Language/language.h`); the per-connection XOR state (`dwEncPacketCode`, `bEncXor`/`bDecXor`) is stored per-socket in `smWINSOCK`.

---

## 2. Socket Legend

| Symbol | Connection | Direction notes |
|--------|-----------|-----------------|
| `smWsockDataServer` | Client ↔ Data Server | Item security confirm, warehouse, save-throw |
| `smWsockServer` | Client ↔ Game Server | Main game traffic, THROWITEM, TRADEITEMS |
| `smWsockUserServer` | Client ↔ User/Area Server | Alternative area routing |
| `GetAreaServerSock()` | Client ↔ Area Server | Premium items, ForceOrb, skill items |

---

## 3. Core Item Structures

`sITEM` carries the client's UI image handles (`lpItem`, `lpTempItem`). They belong to the process that loaded them: every `sITEM` that leaves the client (trade window, warehouse save, crafting, aging, wing, smelting, manufacture and mixture-reset requests, shop purchase) is sent as a copy with `ClearItemImages` applied, and every one that arrives (trade, warehouse load, crafting results) has them cleared before the client assigns its own images by item code (`src/game/items/ItemTypes.h`). Every zero-run decode (`DecodeCompress`) takes the size of its destination, so a peer's or a file's compressed stream cannot write past the struct it fills.

### 3.1 `sITEMINFO` — wire item payload
**Definition:** `src/game/items/sinItem.h:427–554`

| Offset (approx) | Type | Field | Meaning |
|-----------------|------|-------|---------|
| 0x00 | `DWORD` | `dwSize` | Size of this struct |
| 0x04 | `sITEM_CREATE` | `ItemHeader` | 16-byte creation header — contains `Head`, `dwVersion`, `dwTime`, `dwChkSum` |
| 0x14 | `short[2]` | `Durability[2]` | `[0]` current / `[1]` max durability |
| 0x18 | `DWORD` | `CODE` | Item type code (see §4 below) |
| 0x1C | `char[32]` | `ItemName` | EUC-KR name string |
| … | `int` | `Weight`, `Price` | Weight, base price |
| … | `int` | `Index`, `PotionCount` | Slot index; potion stack count |
| … | `short[8]` | `Resistance[8]` | Elemental resistance values |
| … | `int` | `Sight` | Sight radius |
| … | `short[2]` | `Damage[2]` | Min/max weapon damage |
| … | Various | Combat stats | `Attack_Speed`, `Attack_Rating`, `Critical_Hit`, etc. |
| … | `float` | `fAbsorb`, etc. | Defense stats |
| … | `int[6]` | Level/stat requirements | `Level`, `Strength`, `Spirit`, `Talent`, `Dexterity`, `Health` |
| … | `short[2]` | `Mana[2]`, `Life[2]`, `Stamina[2]` | Recovery stats |
| … | `int` | `Money` | For gold items: amount |
| … | `int` | `NotUseFlag` | Cannot-use flag |
| … | `DWORD` | `BackUpKey`, `BackUpChkSum` | Anti-dupe backup key & checksum |
| … | `short[2]` | `ScaleBlink[2]` | Visual scale |
| … | `DWORD` | `UniqueItem` | Unique-item bitmask |
| … | `DWORD` | `JobCodeMask` | Job specialization mask |
| … | `sITEM_SPECIAL` | `JobItem` | Specialization stats struct |
| … | `DWORD` | `ItemKindCode` | Item kind (0=normal, 1=craft, 2=aging, etc.) |
| … | `short[2]` | `ItemAgingNum[2]` | Aging level (+N) |
| … | `short[2]` | `ItemAgingCount[2]` | Aging attempt count |
| … | `short[2]` | `ItemAgingProtect[2]` | Aging protection flags |
| … | `short[2]` | `SpecialItemFlag[2]` | Special gift/copy flags |
| … | `DWORD` | `dwCreateTime` | Unix creation timestamp |
| … | `DWORD[9]` | `dwTemp[9]` | Reserved |

### 3.2 `TRANS_ITEMINFO` — ground-item packet payload
**Definition:** `src/network/protocol/smPacket.h:2033–2058`

| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Packet size |
| `code` | `int` | Opcode |
| `Item` | `sITEMINFO` | Full item data |
| `x, y, z` | `int` | World coordinates of item (or anti-cheat keys for money items) |
| `dwSeCode[4]` | `DWORD[4]` | Item security codes (see §11) |

### 3.3 `smTRANS_COMMAND` — generic 4-param command
**Definition:** `src/network/protocol/smPacket.h:983–992`

```c
struct smTRANS_COMMAND { int size; int code; int LParam; int WParam; int SParam; int EParam; };
```

### 3.4 `smTRANS_COMMAND_EX` — extended 8-param command
**Definition:** `src/network/protocol/smPacket.h:1903–1918`

```c
struct smTRANS_COMMAND_EX {
    int size, code;
    int LParam, WParam, SParam, EParam;
    int LxParam, WxParam, SxParam, ExParam;
};
```

---

## 4. Item Code Encoding (`CODE` field)

Item codes are 32-bit values structured as:

```
Bits 31–24: Primary category (sinWA1=0x01, sinDA1=0x02, sinOA1=0x03, sinPM1=0x04, sinGG1=0x05, sinEC1=0x06, sinQT1=0x07, sinSP1=0x08, sinMA1=0x09, sinWR1=0x0A)
Bits 23–16: Sub-category (second level)
Bits 15–8:  Tertiary index (sin00–sin98, e.g. sin01=0x00000100, sin09=0x00000900)
Bits 7–0:   Reserved / item-specific
```

Masks defined in `src/game/items/sinItem.h`:
- `sinITEM_MASK1` = primary category mask
- `sinITEM_MASK2` = primary+secondary category mask
- `sinITEM_MASK3` = tertiary index mask

Gold: `CODE == (sinGG1|sin01)` = `0x05010100`.

---

## 5. Ground-Item Pickup

### 5.1 `smTRANSCODE_PUTITEM` — Client picks up item from ground

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470052` |
| **Direction** | Client → Game Server (request), then Game Server → Client (confirmation) |
| **Socket** | `smWsockServer` |

**Client sends:** `smTRANS_ACITON_ITEM` (defined locally in `src/network/dispatch/netplay.cpp`):
```
[int size][int code=0x48470052][int state][int x][int y][int z][int StgArea]
```

**Server handler:** `src/server/OnSever.cpp:21326–21408`

Server-side flow:
1. Cast to `smTRANS_ACITON_ITEM`; `StgArea`, the index of the area in `StageArea[]` that the server sent with the ground item (`TRANS_ITEM::StgArea`), must be within `STAGE_AREA_MAX`.
2. Event/hardcore-mode area check.
3. `lpStgArea->FindItem(x>>FLOATNS, y>>FLOATNS, z>>FLOATNS)` — locate item.
4. If party and gold < 10000: distribute via `GetPartyMoney()`.
5. Otherwise, build `TRANS_ITEMINFO` reply, set `code = smTRANSCODE_PUTITEM`.
6. For gold items: embed anti-cheat keys:
   - `x = dwPlayServTime`
   - `y = Item.ItemHeader.dwChkSum`
   - `z = lpPlayInfo->spMoney_Out ^ (x+y)`
7. Call `rsRegist_ItemSecCode(lpPlayInfo, &TransItemInfo, lpStgItem->BeginMode)` to embed security codes into `dwSeCode[4]`.
8. Send `TRANS_ITEMINFO` to client via `lpsmSock->Send2()`.
9. Delete item from stage with `lpStgArea->DeleteItem(lpStgItem)`.

**Client receives (same opcode 0x48470052):** `src/network/dispatch/netplay.cpp:2047–2130`

Client-side flow:
1. If data-server connection active (`smWsockDataServer`), first send `smTRANSCODE_GETITEM` (see §5.2) to data server for two-phase pickup.
2. Otherwise process directly: `CheckItemForm()` → if gold, add to `smCharInfo.Money`; if quest item, call `sinSetQuestItem()`; else call `sinSetInvenItem()`.
3. High-value items (price ≥ 3000) trigger `SaveGameData()`.
4. Call `ResetInvenItemCode()` to reinitialise inventory codes.

### 5.2 `smTRANSCODE_GETITEM` — Two-phase pickup confirmation

| Field | Value |
|-------|-------|
| **Opcode** | `0x4847005A` |
| **Direction** | Client → Data Server (phase-1 confirm), Data Server → Game Server → Client (phase-2 confirm) |
| **Socket** | Phase 1: `smWsockDataServer`; Phase 2: `lpsmSock` (game server to client) |

**Client sends to Data Server** (`src/network/dispatch/netplay.cpp:2058–2070`):
- Struct: `smTRANS_COMMAND_EX`
- `WParam` = `Item.CODE`
- `LParam` = `Item.ItemHeader.Head`
- `SParam` = `Item.ItemHeader.dwChkSum`
- `EParam` = `Item.Money ^ smTRANSCODE_GETITEM ^ Item.ItemHeader.dwChkSum` (obfuscated money)
- `WxParam–ExParam` = security codes `dwSeCode[0..3]`

**Server handler (data-server / game-server side):** `src/server/OnSever.cpp:25071–25119`

```c
case smTRANSCODE_GETITEM:
    cnt = lpTransCommandEx->EParam ^ smTRANSCODE_GETITEM ^ lpTransCommandEx->SParam; // decode money
    rsCheck_ItemSecCode(lpPlayInfo, WParam, LParam, SParam, cnt, WxParam, LxParam, SxParam, ExParam, &len);
    if OK:
        if gold: AddServerMoney(cnt); rsRecord_ItemLog(ITEMLOG_GET)
        else: rsAddServerPotion() or rsAddInvenItem(); rsRecord_ItemLog(ITEMLOG_GET)
        lpsmSock->Send2(lpTransCommandEx, size, TRUE)  // forward to client
```

**Client receives:** `src/network/dispatch/netplay.cpp:2132–2205` — same processing as direct PUTITEM.

**Anti-dupe validation in `rsCheck_ItemSecCode`** (`src/server/OnSever.cpp:15802–15903`):
1. Decode security codes using XOR keys derived from `lpPlayInfo->dwObjectSerial`, `dwCode_Name`, server code.
2. Validate `dwSeCode[1]` == `(Head^ChkSum) ^ ((dwCode_Name&0xFFFF)|(ObjSerial<<16))`.
3. Validate `dwSeCode[2]` == `Money ^ dwSeCode[0] ^ dwSeCode[1]`.
4. Extract `SvCode` (server index 0..7) and `SndCount` (send counter) from `dwSeCode[0]`.
5. Check `SndCount` not already seen in `lpPlayInfo->RcvItemSecCodeBuff[SvCode]` — replay protection.
6. Return `1` (dropped item) or `2` (new/monster-spawned item) or `NULL` (error).

---

## 6. Item Drop (THROWITEM)

### 6.1 `smTRANSCODE_THROWITEM` — Client drops item to ground

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470053` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` (ordinary items); `GetAreaServerSock()` (ForceOrb/special items); `src/network/dispatch/netplay.cpp:6613–6617` |

**Client sends:** `TRANS_ITEMINFO` with `code = 0x48470053`, item data, and target position `(x, y, z)`.

Pre-send sequence (`src/network/dispatch/netplay.cpp:6466–6521`):
1. Guard checks: server response recent (< 4 sec), `QuitSave` flag clear, no pending throw.
2. Call `SendSaveThrowItem2(&lpItem->sItemInfo)` — send `smTRANSCODE_SAVETHROWITEM2` to data server first.
3. Stage `TransThrowItem` locally; actual `Send2()` occurs in `ThrowItemToServer()` after data-server confirmation.

**`ThrowItemToServer()`** (`src/network/dispatch/netplay.cpp:6531–6651`):
- Matches `lpTransCommand->WParam/LParam/SParam` against staged `TransThrowItem` by `CODE/Head/ChkSum`.
- Non-potion: `cInvenTory.DeleteInvenItemToServer()`, then `FindInvenItem()` anti-dupe check.
- Potion: guards against dropping ≥ 15 in batch without a save (`SaveGameData()`).
- Special items (ForceOrb, crystal, BC1): route to area server socket.
- Send `TRANS_ITEMINFO` with filled `dwSeCode[0..3]` from data-server response.

**Server handler:** `src/server/OnSever.cpp:22856–23136`

1. Call `rsCheck_ItemSecCode()` (same as pickup) — if failure, silently break.
2. Validate potion count vs stored value.
3. Handle special item-use side effects before ground-drop:
   - `sinGP1` + `PotionCount==100`: spawn monster from crystal (`OpenMonsterFromCristal`).
   - `sinCH1` + `PotionCount==100`: use love item (`rsUseLovelyItem`).
   - `sinFO1` + `PotionCount==100`: apply ForceOrb effect to `lpPlayInfo` (`dwForceOrb_Code/Time/Damage`).
   - `sinBC1` + `PotionCount==200`: siege-castle item (`rsOpenSiegeCastleItem`).
   - `CODE==(sinGG1|sin01) && ItemKindCode==smTRANSCODE_COLLECTMONEY`: event donation.
4. If `DisableThrowItem` config set: break (item vanishes).
5. Otherwise: find stage area, `new psITEM`, validate with `CheckItemForm()`, `lpStgArea->AddItem()`.
6. `lpStgArea->SendStgItemToNearUsers()` — broadcast `smTRANSCODE_DELITEM`/area item to nearby clients.

### 6.2 `smTRANSCODE_SAVETHROWITEM` — Pre-drop save (potion only)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470055` |
| **Direction** | Client → Data Server |
| **Socket** | `smWsockDataServer` |

Struct: `smTRANS_COMMAND` — `WParam=CODE`, `LParam=Head`, `SParam=ChkSum`.

Only sent when item is a potion (`(CODE&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1)`).
(`src/network/dispatch/netplay.cpp:7958–7975`)

**Server handler:** `src/server/OnSever.cpp:23139–23145`
```c
case smTRANSCODE_SAVETHROWITEM:
    SaveThrowItem(lpPlayInfo, WParam, LParam, SParam);
```

### 6.3 `smTRANSCODE_SAVETHROWITEM2` — Pre-drop save (all items)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470057` |
| **Direction** | Client → Data Server |
| **Socket** | `smWsockDataServer` |

Struct: `smTRANS_COMMAND_EX` (`src/network/dispatch/netplay.cpp:8021–8044`):
- `WParam = CODE`
- `LParam = Head`
- `SParam = ChkSum`
- `EParam = PotionCount ^ SParam ^ code` (obfuscated potion count)
- `WxParam = lpCurPlayer->smCharInfo.Money`
- `LxParam = EncodeParam(WxParam)`
- `SxParam = GetTotalMoney() ^ LxParam`
- `ExParam = Item.Money`

**Server handler:** `case smTRANSCODE_SAVETHROWITEM2` (`src/Server/OnSever.cpp:22234`)
1. `rsDeleteInvenItem(lpPlayInfo, WParam, LParam, SParam)` — remove from server inventory; log if not found.
2. Reply with `smTRANS_COMMAND_EX` back to client containing security codes via `rsRegist_ItemSecCode()`.

### 6.4 `smTRANSCODE_SAVETHROWMONEY` — Pre-drop money save

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470056` |
| **Direction** | Client → Data Server |
| **Socket** | `smWsockDataServer` |

Struct: `smTRANS_COMMAND` (`src/network/dispatch/netplay.cpp:8047–8061`):
- `WParam = Money`
- `LParam = EncodeParam(WParam)`
- `SParam = GetTotalMoney() ^ LParam`

**Server handler:** `src/server/OnSever.cpp:23933`

### 6.5 `smTRANSCODE_SAVETHROWITEMS` — Batch pre-drop save

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470058` |
| **Direction** | Client → Data Server |
| **Socket** | `smWsockDataServer` |

Struct: `TRANS_THROW_ITEMS` (`src/network/protocol/smPacket.h:2093–2099`) — header (4×int) + array of up to 32 `_TRANS_THROW_ITEM{dwCode, dwHead, dwChkSum}`.

### 6.6 `smTRANSCODE_DELITEM` — Server removes item from ground (broadcast)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470051` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` (game server → client) |

Struct: `smTRANS_ACITON_ITEM` — provides coordinates; client calls `FindScItem(x, z)` and removes it from scene.
(`src/network/dispatch/netplay.cpp:2028–2044`)

### 6.7 `smTRANSCODE_PLAYITEM` — Item visible on ground

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470050` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Sent when a new item appears on the ground (monster drop, other player drop). Client renders the item at position.
(`src/network/dispatch/netplay.cpp:1986–2027`, `src/network/dispatch/netplay.cpp:1438`)

---

## 7. Inventory Error Reporting

### 7.1 `smTRANSCODE_INVEN_ERR_ITEM` — Inventory item copy detected

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478910` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

Struct: `smTRANS_COMMAND` — `LParam=CODE`, `SParam=Head`, `EParam=ChkSum`.

**Server handler:** `src/server/OnSever.cpp:25051–25059` — logs to hack log file.

### 7.2 `smTRANSCODE_INVEN_ERR_MONEY` — Inventory money copy detected

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478920` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

**Server handler:** `src/server/OnSever.cpp:25061–25069` — logs.

### 7.3 `smTRANSCODE_INVEN_POSITION` / `smTRANSCODE_INVEN_POSITION2` — Equipped-item position check

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478930` / `0x48478931` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

Struct: `TRANS_USINGITEM` (`src/network/protocol/smPacket.h:2255–2259`) — `ItemListCount` + array of `_TRANS_USINGITEM{dwCode; short Performance[8]}` (up to 16 entries).

**Server handler:** `src/server/OnSever.cpp:25179–25186` — calls `CheckInvenItemPosition[2]()`.

`CheckInvenItemPosition()` (`src/server/OnSever.cpp:15195–15320`) validates:
- Each item's `Performance[0]&0xFF` = slot position is legal for that item class.
- Slot positions: `1`=right hand, `2`=left hand, `3`=armor, `4`=amulet, `5`/`6`=rings, `7`=sheltom, `8`=armlet, `9`=gloves, `10`=boots, `11–13`=potions.

---

## 8. Player-to-Player Trade (3-Phase State Machine)

### Overview

Trade uses four opcodes in a strict sequence. All four are relayed peer-to-peer through the game server (not the data server).

```
Phase 0 – Request:     TRADE_REQUST       (A→server→B, B→server→A)
Phase 1 – Item sync:   TRADEITEMS         (A→server→B, both directions)
Phase 2 – Lock/ready:  TRADE_READYITEM    (A→server→B, both directions)
Phase 3 – Key/commit:  TRADE_ITEMKEY      (A→server, server validates, server→B)
```

State variables (`src/network/dispatch/netplay.cpp` globals):
- `TradeItemSucessFlag` — own lock set
- `TradeRecvItemKeyFlag` — received partner's key
- `TradeSendSucessFlag` — sent own key
- `cTrade.OpenFlag` — trade window open

### 8.1 `smTRANSCODE_TRADE_REQUST` — Trade invitation

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470042` |
| **Direction** | Client → Game Server → Peer Client |
| **Socket** | `smWsockServer` |

Struct: `smTRANS_COMMAND`

| Param | Meaning |
|-------|---------|
| `WParam` | Target player `dwObjectSerial` |
| `LParam` | Sub-command: `0`=invite, `1`=accept, `2`=open window, `3`=cancel |
| `SParam` | Sender's `dwObjectSerial` |

**Server handler:** `case smTRANSCODE_TRADE_REQUST` (`src/Server/OnSever.cpp:23432`)
- Guards: no `szServerID[0]` (multi-server link), no `DisableThrowItem`.
- Finds target with `srFindUserFromSerial(WParam)`, forwards to target's socket.

**Client handler:** `src/network/dispatch/netplay.cpp:2931–3010`
- Sub-command `0`: checks distance, opens `EachPlayer` display.
- Sub-command `2`: sets `cTrade.OpenFlag=TRUE`, opens trade window, stores `cTrade.TradeCharCode`.
- Sub-command `3`: cancel — calls `cTrade.CancelTradeItem()`.

### 8.2 `smTRANSCODE_TRADEITEMS` — Live trade window item/money sync

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470041` |
| **Direction** | Client → Game Server → Peer Client (both directions, simultaneously) |
| **Socket** | `smWsockServer` |

Struct: `TRANS_TRADEITEMS` (`src/network/protocol/smPacket.h:2174–2182`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `dwSender` | `DWORD` | Sender's object serial |
| `dwRecver` | `DWORD` | Receiver's object serial |
| `dwSum` | `DWORD` | Checksum |
| `Temp[4]` | `DWORD[4]` | Reserved |
| `TradeBuff[4000]` | `BYTE[4000]` | Compressed trade item data (up to 4000 bytes) |

**Server handler:** `src/server/OnSever.cpp:24557–24563`
- Find receiver `srFindUserFromSerial(dwRecver)`, forward raw packet via `lpPlayInfo2->lpsmSock->Send()`.

**Client handler:** `src/network/dispatch/netplay.cpp:2851–2857`
- Guard: `cTrade.OpenFlag && cTrade.TradeCharCode==dwSender`.
- Call `RecvTradeItems((TRANS_TRADEITEMS*)Buff)`.

### 8.3 `smTRANSCODE_TRADE_READYITEM` — Trade lock (both sides confirm contents)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470044` |
| **Direction** | Client → Game Server → Peer Client |
| **Socket** | `smWsockServer` |

Struct: `TRANS_TRADEITEMS` (same as above, but used as `TRANS_TRADE_CHECKITEM` by client).

`TRANS_TRADE_CHECKITEM` (defined locally in `src/network/dispatch/netplay.cpp:305–316`):
```c
struct TRANS_TRADE_CHECKITEM {
    int size, code;
    DWORD dwSender, dwRecver, dwSum;
    // ...
    DWORD dwSendItemCode[MAX_TRADE_ITEM];   // items sender is offering
    DWORD dwSendItemSum[MAX_TRADE_ITEM];
    DWORD dwRecvItemCode[MAX_TRADE_ITEM];   // items receiver is offering
    DWORD dwRecvItemSum[MAX_TRADE_ITEM];
    int Money;
};
```

**Server handler:** `src/server/OnSever.cpp:24577–24585`
- Forward raw packet to peer's socket.

**Client handler:** `src/network/dispatch/netplay.cpp:2891–2928`
1. Guard: `!DisconnectFlag`, `!TradeItemSucessFlag`, `sTrade.CheckFlag` must be set.
2. Set `TradeItemSucessFlag = TRUE`, `sTradeRecv.CheckFlag = TRUE`.
3. Call `RecvTradeCheckItem()` — validate partner's item list.
4. If valid, send own key: `SendTradeSucessKey(dwSender)`.
5. If both flags set: `cTrade.CheckOkTradeItem()`, `SaveGameData()`.

### 8.4 `smTRANSCODE_TRADE_ITEMKEY` — Final trade key / server-side commit

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470043` |
| **Direction** | Client → Game Server (with server validation), Game Server → Peer Client |
| **Socket** | `smWsockServer` |

Struct: `TRANS_TRADE_ITEMKEY` (`src/network/protocol/smPacket.h:2112–2123`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `dwSender` | `DWORD` | Sender's object serial |
| `dwRecver` | `DWORD` | Receiver's object serial |
| `dwSum` | `DWORD` | Integrity checksum |
| `dwItemCode[20]` | `DWORD[20]` | Item codes being transferred |
| `dwItemKey[20]` | `DWORD[20]` | Item `Head` (backup key) |
| `dwItemSum[20]` | `DWORD[20]` | Item `ChkSum` (for potions: encoded count) |
| `Money` | `int` | Gold being transferred (`actual_gold + 193` obfuscation) |

**Server handler:** `src/server/OnSever.cpp:24566–24574`
1. Find peer with `srFindUserFromSerial(dwRecver)`.
2. Call `rsTradeInvenItem(lpPlayInfo, lpPlayInfo2, lpTransTradeItemKey)`.
3. If returns `TRUE`, forward packet to peer.

**`rsTradeInvenItem()` validation** (`src/server/OnSever.cpp:12380–12513`):
1. Compute `dwTradeCode = Money*ObjSerialA + ObjSerialB + Σ(code+key+sum)*(i+2)`.
2. Replay guard: if `(dwTradeTime-dwLastTradeTime)<8000 && dwLastTradeChksum==dwTradeCode` → already traded, just verify items gone and return TRUE.
3. Money: `actual = Money-193`. Check `lpPlayInfo->ServerMoney >= actual`. `SubServerMoney(A)`, `AddServerMoney(B)`.
4. Per item (up to 20): non-potion → `rsDeleteInvenItem(A)`, `rsAddInvenItem(B)`, `SaveThrowItem2(A)`. Potion: decode count from `dwItemSum` via `0x5cbc ^ (sum>>16) ^ sum`, adjust server potion counts.
5. Record trade in log.
6. `lpPlayInfo->dwLastTradeTime = dwTradeTime`, `dwLastTradeChksum = dwTradeCode`.

**Client handler:** `src/network/dispatch/netplay.cpp:2859–2888`
1. Call `RecvTradeSucessKey()` — validates contents against what client offered.
2. Set `TradeRecvItemKeyFlag = TRUE`.
3. If `TradeItemSucessFlag` also set: finalize — `cTrade.CheckOkTradeItem()`, `SaveGameData()`.

**Trade record:** `smTRANSCODE_RECORD_TRADE` (`0x48480010`) sent to data server via `SendRecordTradeItems()` (`src/network/dispatch/netplay.cpp:7993–8017`) — logs item codes/heads/checksums and partner name.

---

## 9. NPC Shop

### 9.1 `smTRANSCODE_SHOP_ITEMLIST` — NPC sends item list to client

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470054` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Struct: `smTRANS_SELL_ITEM` (`src/network/protocol/smPacket.h:2165–2170`) header, followed by variable-length compressed item data.

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `ItemKind` | `int` | 0=attack, 1=defense, 2=misc |
| `ItemCounter` | `int` | Count of items in list |
| `Ext[4]` | `int[4]` | Reserved |
| Followed by | `DefCompressData[]` | Compressed `sDEF_ITEMINFO` per item |

**Server sender:** `SendShopItemList()` `src/server/OnSever.cpp:12553–12675`
- Loops over `lpChar->smMonsterInfo.SellAttackItem[]` (attack), `SellDefenceItem[]` (defense), `SellEtcItem[]` (misc).
- Appends each item's `DefCompressData` blob.
- Sends three packets, one per category (`ItemKind = 0, 1, 2`).

**Client handler:** `src/network/dispatch/netplay.cpp:2661` — fills `cShop.ShopItem[]`.

### 9.2 `smTRANSCODE_SHOPTITEM` — Client buys from NPC shop

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320210` |
| **Direction** | Client → Game Server (validated), Game Server → Client (confirmation) |
| **Socket** | `smWsockServer` |

Struct: `TRANS_BUY_SHOPITEM` (`src/network/protocol/smPacket.h:2242–2247`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `sItem` | `sITEM` | The item being purchased (with full `sITEMINFO`) |
| `ItemCount` | `int` | Quantity (for potions) |

**Server handler:** `rsRecvBuyShopItem()` (`src/Server/OnSever.cpp`)
1. The server sells its own item: it looks the code up in the shop stock (`rsShopItemForm`: every item an NPC
   sells, recorded by `srLinkNpcItem` when the NPC loads) and replaces the client's `sItemInfo` with the shop form
   the shop list showed. An item no NPC sells is refused; the client's price and stats never carry over.
2. Validate the quantity (one, or a potion count), `Price * ItemCount <= ServerMoney` and `dwCreateTime==0`.
3. Call `ReformItem()` to sign the item.
4. `rsAddInvenItem(lpPlayInfo, CODE, Head, ChkSum)`.
5. Deduct money: potions → `Price * ItemCount`; others → `Price`.
6. Add potions to server-side potion counter.
7. Forward `TRANS_BUY_SHOPITEM` back to client as confirmation.

**Client receives:** `src/network/dispatch/netplay.cpp:3518–3533`
- `cShop.RecvBuyItemToServer(&sItem, ItemCount)` — adds to inventory display.
- Resets potion count if potion.
- `ResetInvenItemCode()`.

### 9.3 `smTRANSCODE_SHOP_SELLITEM` — Client sells item to NPC shop

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320212` |
| **Direction** | Client → Game Server (validated), Game Server → Client (money confirmation) |
| **Socket** | `smWsockServer` |

**Client sends:** `TRANS_ITEMINFO` with `code=0x50320212`, full item in `Item` field, client-expected sell price in `y`.

**Server handler:** `rsRecvSellShopItem()` `src/server/OnSever.cpp:16006–16109`
1. Block potions and gift-vouchers (`sinGF1|sin01`).
2. `CheckItemForm()` — reject forged items (hack log entry).
3. `rsDeleteInvenItem()` — remove from server inventory.
4. Calculate sell price: `Price2 = (Price * (Dur[0]/Dur[1]) + (Price - Price*(Dur[0]/Dur[1]))*0.25) / 5`. Cap at `Price/5`.
5. Reply: `smTRANS_COMMAND` with `code=smTRANSCODE_SHOP_SELLITEM`, `WParam=CODE`, `LParam=Head`, `SParam=ChkSum`, `EParam=sell_price`.
6. `AddServerMoney(sell_price)`, `SaveThrowItem()`, `rsRecord_ItemLog(ITEMLOG_SELLSHOP)`.

**Client receives:** `src/network/dispatch/netplay.cpp:3535–3549`
- Checks `FindInvenItem(WParam, LParam, SParam) == 0` (item gone from inventory).
- `sinPlusMoney(EParam)` — add sell proceeds.
- `AddInvenMoney(EParam)`.

---

## 10. Warehouse

### 10.1 `smTRANSCODE_OPEN_WAREHOUSE` — Open warehouse (NPC trigger → server→client trigger)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470048` |
| **Direction** | Server → Client (trigger), Client → Data Server (data request) |
| **Socket** | Trigger: `lpsmSock`; Request: `smWsockDataServer` |

**NPC opens warehouse:** `SendOpenWareHouse()` `src/server/OnSever.cpp:12670–12682` — sends `smTRANS_COMMAND` with `code=0x48470048` to client.

**Client receives:** `src/network/dispatch/netplay.cpp:3165–3177`
- Weight-check guard.
- Forwards same `smTRANS_COMMAND` to `smWsockDataServer` — requests data.

**Data server** (record.cpp): calls `rsLoadWareHouseData(lpPlayInfo)` which reads the warehouse file and sends `TRANS_WAREHOUSE` back.

### 10.2 `smTRANSCODE_WAREHOUSE` — Warehouse data transfer

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470047` |
| **Direction** | Data Server → Client (load), Client → Data Server / Game Server (save) |
| **Socket** | Load: `smWsockDataServer`; Save: `smWsockDataServer` |

Struct: `TRANS_WAREHOUSE` (`src/network/protocol/smPacket.h:2364–2375`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `dwChkSum` | `DWORD` | Checksum of data |
| `wVersion[2]` | `WORD[2]` | Version — `[0]` current version, `[1]` sub-version |
| `WareHouseMoney` | `int` | Gold stored in warehouse |
| `UserMoney` | `int` | Player's gold (used during load to sync) |
| `dwTemp[5]` | `DWORD[5]` | Reserved |
| `DataSize` | `int` | Size of compressed data that follows |
| `Data[]` | `BYTE[sizeof(sITEM)*100+256]` | Compressed `sWAREHOUSE` structure |

`sWAREHOUSE` (`src/game/social/trade/sinTrade.h:40–47`):
```c
struct sWAREHOUSE {
    sITEM WareHouseItem[100];  // 100 item slots
    int Money;
    short Weight[2];
    int BuyAreaCount;          // expanded warehouse slot count
    int FakeMoney;
};
```

**Client receives (server→client load):** `src/network/dispatch/netplay.cpp:3152–3163`
- Guard: not `cWareHouse.OpenFlag`, not `cTrade.OpenFlag`, not `cMyShop.OpenFlag`.
- `LoadWareHouse(TRANS_WAREHOUSE*, &sWareHouse)` — decode/decompress.
- `cWareHouse.LoadWareHouseItemIamge()`, `BackUpInvenItem()`.
- `ResetInvenItemCode()`, `ResetInvenMoney()`.

**Client saves (client→data server):** Client sends `TRANS_WAREHOUSE` to `smWsockDataServer`.

**Server handler (save):** `case smTRANSCODE_WAREHOUSE` (`src/Server/OnSever.cpp:23544`)
- Guard: `lpPlayInfo->OpenWarehouseInfoFlag` must be set.
- `rsSaveWareHouseData(szID, TRANS_WAREHOUSE*)` — write to file.
- Set `lpPlayInfo->dwRecordDataTime = 1` for immediate record-save trigger.

**Anti-dupe in load:** `rsLoadWareHouseData()` `src/persistence/characters/record.cpp:3776–3960`
- Reads file, decodes/decompresses via `DecodeCompress()`.
- Iterates warehouse items vs `lpPlayInfo->InvenItemInfo[]` — flags duplicates.
- Sets `lpPlayInfo->dwDataError |= rsDATA_ERROR_WAREHOUSE` on anomaly.

---

## 11. Item Security / Anti-Dupe Codes

### Item FormCode Authentication

All item `sITEMINFO` contains `ItemHeader` (`sITEM_CREATE`):
```c
struct sITEM_CREATE {
    DWORD Head;       // creation key (server-computed)
    DWORD dwVersion;  // item version
    DWORD dwTime;     // creation unix time
    DWORD dwChkSum;   // item checksum
};
```

`CheckItemForm()` (`src/server/OnSever.cpp:15574` calls → `src/app/config/fileread.cpp`) verifies these fields using the FORMCODE algorithm.

**`_NEW_ITEM_FORMCODE_`** (`src/app/config/NetType.h:5`): enabled in this build.

**ItemForm constants** per locale (`src/game/items/ItemForm.h`):
```
ITEM_FORM_ADD1, ITEM_FORM_ADD2, ITEM_FORM_MULT (37 for Korean)
ITEM_FORM_START_MASK (0xFF65), ITEM_FORM_CODE_MASK (0xF3F), ITEM_FORM_CODE_SHIFT (13)
```

Verification formula (conceptual):
```
seed = (Head & ITEM_FORM_START_MASK)
expected_code = ((seed * ITEM_FORM_MULT + ITEM_FORM_ADD1) >> ITEM_FORM_CODE_SHIFT) & ITEM_FORM_CODE_MASK
```
If computed code does not match the item's embedded code, the item is flagged as forged.

### Item Security Code (`rsRegist_ItemSecCode` / `rsCheck_ItemSecCode`)

**Purpose:** Prevent item duplication by attaching server-computed per-player, per-send codes to every `TRANS_ITEMINFO` or `smTRANS_COMMAND_EX` the server sends.

**Registration** (`src/server/OnSever.cpp:15751–15793`, `rsRegist_ItemSecCode` for `TRANS_ITEMINFO`):
```
Key = (dwPlayServTime & 0xFFFF) ^ (Head ^ ChkSum)
Key = Key ^ (Key << 10)
// For potions: embed potion count in Key low 16 bits
dwSeCode[0] = (ServerCode<<16) | (SndItemSecCodeCount & 0xFFFF)
              | (NewItem ? 0x8000000 : 0)
dwSeCode[1] = (Head^ChkSum) ^ ((dwCode_Name&0xFFFF) | (dwObjectSerial<<16))
dwSeCode[2] = Item.Money ^ dwSeCode[0] ^ dwSeCode[1]
dwSeCode[3] = Key
// XOR obfuscate first three with dynamic key:
dwSeCode[0] ^= (XOR_ITEM_SeCode_0 ^ rsRegist_EnterKey(Key ^ dwObjectSerial, 0))
dwSeCode[1] ^= (XOR_ITEM_SeCode_1 ^ rsRegist_EnterKey(Key ^ dwObjectSerial, 1))
dwSeCode[2] ^= (XOR_ITEM_SeCode_2 ^ rsRegist_EnterKey(Key ^ dwObjectSerial, 2))
```
`XOR_ITEM_SeCode_*` are compiled-in constants. `SndItemSecCodeCount` increments per send.

**Verification** (`src/server/OnSever.cpp:15802–15903`, `rsCheck_ItemSecCode`):
1. Recover Key from `dwSeCode_3`.
2. Decode `dwSeCode[0..2]` by XOR-ing with same key function.
3. Check `dwSeCode[1] == expected_name_serial_XOR`.
4. Check `dwSeCode[2] == Money ^ decoded[0] ^ decoded[1]`.
5. Extract `SvCode`, `SndCount` from `decoded[0]`.
6. Anti-replay: check `SndCount` against `lpPlayInfo->RcvItemSecCodeBuff[SvCode][0..15]`.
7. Return `1` (existing item), `2` (new item), or `NULL` (fail → drop packet).

### 11.1 `smTRANSCODE_CHECKITEM` — Client sends suspicious item to server for verification

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320300` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

Struct: `TRANS_ITEMINFO` — full item data.

**Server handler:** `src/server/OnSever.cpp:24904–24907`
- `rsCheckItemCode(lpPlayInfo, &Item)` — runs `CheckItemForm()` + `CheckMixItem()`.
- If valid: `rsCheckItemTempCode()`.
- If invalid: sends `smTRANSCODE_ERRORITEM` to client and hack-logs.

### 11.2 `smTRANSCODE_ERRORITEM` — Server notifies client of invalid item

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320310` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Struct: `TRANS_ITEM_CODE` (`src/network/protocol/smPacket.h:2060–2069`):
```c
struct TRANS_ITEM_CODE {
    int size, code;
    DWORD dwFlag;       // TRUE=re-authenticated, FALSE=remove item
    DWORD dwItemCode;
    DWORD dwHead;
    DWORD dwChkSum;
    DWORD dwTime;
};
```

Client handler: `RecvCheckItemFromServer()` at `src/network/dispatch/netplay.cpp:3551–3555` — removes/re-authenticates item.

### 11.3 `smTRANSCODE_CLEARPOTION` — Server resets potion stack

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320320` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Struct: `TRANS_ITEM_CODE`. Client handler: same as `ERRORITEM` — calls `RecvCheckItemFromServer()`.

---

## 12. Enchanting (AGING)

### 12.1 `smTRANSCODE_OPEN_AGING` — NPC opens aging window

| Field | Value |
|-------|-------|
| **Opcode** | `0x4847004D` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

**Server sender:** `SendOpenAging()` `src/server/OnSever.cpp:12951–12964` — sends `smTRANS_COMMAND` with `code=0x4847004D`.

**Client receives:** `src/network/dispatch/netplay.cpp:3221–3228` — `cInterFace.CheckAllBox(SIN_AGING)`.

### 12.2 `smTRANSCODE_AGINGITEM` — Aging request/result

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320202` |
| **Direction** | Client → Game Server (request), Game Server → Client (result) |
| **Socket** | `smWsockServer` |

Struct: `sCRAFTITEM_SERVER` (`src/game/social/trade/sinTrade.h:58–72`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `DocIndex` | `int` | Aging recipe index |
| `Result` | `int` | 0=fail, 1=success (server fills this) |
| `DesCraftItem` | `sITEM` | Item being enchanted |
| `SheltomCode[12]` | `DWORD[12]` | Sheltom codes used |
| `Head[12]` | `DWORD[12]` | Sheltom `Head` values |
| `CheckSum[12]` | `DWORD[12]` | Sheltom checksums |
| `Index` | `int` | NPC index |
| `Money` | `int` | Fee paid |
| `A_StoneItemCode/Head/CheckSum` | `DWORD[3]` | Aging-stone item |

**Server handler:** `rsRecvAgingItem()` `src/server/OnSever.cpp:13178–13464`
1. Log sheltoms used: `rsRecord_ItemLost()`.
2. For each sheltom: `rsDeleteInvenItem()`, `SaveThrowItem()`.
3. Perform aging logic (`cAGING::Calculate()`).
4. Build `sCRAFTITEM_SERVER` response with `Result=1/0`, new stats in `DesCraftItem`.
5. Send to client.

**Client receives:** `src/network/dispatch/netplay.cpp:3428–3458`
- `cAging.sinRecvAgingItemResult()` — update inventory display.
- If success: `DeleteInvenItemToServer()` for the original, anti-dupe `FindInvenItem()` check.
- `SaveGameData()`.

### 12.3 `smTRANSCODE_AGING_UPGRADE` — Aging upgrade confirmation (item stat upgrade)

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320204` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Struct: `TRANS_ITEMINFO` — contains the upgraded item.

**Server handler:** `rsRecvAgingUpgradeItem()` `src/server/OnSever.cpp:24874–24876`.

**Client receives:** `src/network/dispatch/netplay.cpp:3460–3484`
- `sinRecvAgingIncreStateItem(&Item)` — apply stat increase.
- `TransAgingItemFlag = FALSE`.
- Send `smCOMMNAD_USER_AGINGUP` event to nearby players.
- If equipped item changed, re-apply to character model.

---

## 13. Item Mixing / Crafting

### 13.1 `smTRANSCODE_OPEN_MIXITEM` — NPC opens craft window

| Field | Value |
|-------|-------|
| **Opcode** | `0x48470049` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` |

Struct: `smTRANS_COMMAND`; `WParam=200` means alchemist (force mode).

**Client receives:** `src/network/dispatch/netplay.cpp:3179–3196`.

### 13.2 `smTRANSCODE_CRAFTITEM` — Crafting request/result (mixture)

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320200` |
| **Direction** | Client → Game Server (request), Game Server → Client (result) |
| **Socket** | `smWsockServer` |

Struct: `sCRAFTITEM_SERVER` (same as aging, see §12.2).

**Server handler:** `rsRecvCraftItem()` `src/server/OnSever.cpp:13465–~14000`
- Validates sheltoms via `rsDeleteInvenItem()`.
- Applies craft formula.
- Sends result back with `Result=TRUE/FALSE` and new `DesCraftItem`.

**Client receives:** `src/network/dispatch/netplay.cpp:3396–3426`
- Success: `cCraftItem.sinRecvCraftItemResult()`, `DeleteInvenItemToServer()`, anti-dupe check.
- Failure: `cCraftItem.sinRecvCraftItemResult()` (shows failure message).
- `SaveGameData()`.

### 13.3 `smTRANSCODE_OPEN_SMELTING` / `smTRANSCODE_SMELTINGITEM` — Item smelting

| Field | Value |
|-------|-------|
| **Opcode open** | `0x50325000` |
| **Opcode item** | `0x50325001` |
| **Direction** | Server→Client (open), bidirectional (item) |
| **Socket** | `lpsmSock` / `smWsockServer` |

Struct: `sSMELTINGITEM_SERVER` (`src/game/social/trade/sinTrade.h:151–165`) — similar to `sCRAFTITEM_SERVER` but with 5 items max.

### 13.4 `smTRANSCODE_OPEN_MANUFACTURE` / `smTRANSCODE_MANUFACTURE` — Item manufacture

| Field | Value |
|-------|-------|
| **Opcode open** | `0x50326000` |
| **Opcode request** | `0x50326001` |
| **Opcode weight/price** | `0x50326002` |
| **Direction** | Server→Client (open), bidirectional (request) |
| **Socket** | `lpsmSock` / `smWsockServer` |

Struct: `SManufactureItem_Server` (`src/game/social/trade/sinTrade.h:176–191`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `DocIndex` | `int` | Recipe index |
| `Result` | `int` | Success/fail |
| `DesManufactureItem` | `sITEM` | Result item |
| `RuneCode[4]` | `DWORD[4]` | Rune codes used |
| `Head[4]`, `CheckSum[4]` | `DWORD[4]×2` | Rune authentication |
| `Index, Money` | `int[2]` | NPC index, fee |
| `A_StoneItemCode/Head/CheckSum` | `DWORD[3]` | Augmentation stone |

**Server handler:** `rsRecvManufactureItem()` `src/server/OnSever.cpp:25756–25759`.
**Weight/price:** `ManufactureItemInfo(lpPlayInfo)` → sends `SManufacture_ResultItemInfo_Server`.

**Client:**
- `smTRANSCODE_MANUFACTURE`: `ManufactureItem.RecvManufactureItemResult()` `src/network/dispatch/netplay.cpp:4071`.
- `smTRANSCODE_MANUFACTURE_WEIGHT_PRICE`: `ManufactureItemResultInfo()` `src/network/dispatch/netplay.cpp:4082`.

---

## 14. Wing Items

### `smTRANSCODE_WINGITEM` — Wing quest item grant

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320208` |
| **Direction** | Client → Game Server (request), Game Server → Client (result) |
| **Socket** | `smWsockServer` |

Struct: `sCRAFTITEM_SERVER`.

**Server handler:** `rsRecvWingItem()` (`src/Server/OnSever.cpp`). Validates quest state, gives wing item. The
server prices both crafts itself and returns the fee in `Money`, which the client deducts: a force orb
(`DesCraftItem.CODE == 1000`) costs `Priston::Fees::ForceOrbFee` per sheltom (`src/game/economy/Fees.h`, sheltoms
01-14 and magic 21-34), taken before the sheltoms turn into orbs (`WHERE_FORECORB`); a wing quest costs its
`sWingQuest[Index].Money` when it makes that row's item (`WHERE_WINGQUEST`). An `Index` outside `sWingQuest`
makes nothing.

**Client receives:** `src/network/dispatch/netplay.cpp:3498–3509`
- `RecvWingItem((sCRAFTITEM_SERVER*)Buff)`.
- `ResetInvenItemCode()`, `SaveGameData()`.

---

## 15. ForceOrb / Sheltom Items

### `smTRANSCODE_ITEM_FORCEORB` — ForceOrb acquisition packet (group)

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320214` |
| **Direction** | Server → Client |
| **Socket** | `lpsmSock` / area server |

Struct: `TRANS_ITEMINFO_GROUP2` (`src/network/protocol/smPacket.h:2019–2030`) — header + array of up to 16 `sITEMINFO` in a char buffer.

**Server sender:** `src/server/OnSever.cpp:14711` — `TransItemGroup2.code = smTRANSCODE_ITEM_FORCEORB`.

**Client receives:** `src/network/dispatch/netplay.cpp:3511–3516` — `RecvForceOrbItem()`.

---

## 16. Personal Shop (MYSHOP)

### 16.1 `smTRANSCODE_OPEN_MYSHOP` — Open personal shop (declare)

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478A90` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

Struct: `TRANS_CHATMESSAGE` — `szMessage` contains shop description text, `dwIP` contains shop type code.

**Server handler:** `src/server/OnSever.cpp:25571–25577`
- Guard: no multi-server link (`szServerID[0]`), no `DisableThrowItem`.
- Copies message to `lpPlayInfo->szTradeMessage`, code to `lpPlayInfo->dwTradeMsgCode`.

### 16.2 `smTRANSCODE_CALL_MYSHOP` — Browse another player's shop

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478AA0` |
| **Direction** | Client → Game Server → Shop owner |
| **Socket** | `smWsockServer` |

Struct: `smTRANS_COMMAND` — `LParam` = target player `dwObjectSerial`.

**Server handler:** `src/server/OnSever.cpp:25579–25587`
- Find owner `srFindUserFromSerial(LParam)`, forward to owner's socket.

**Client (shop owner) receives:** `src/network/dispatch/netplay.cpp:3970–3974`
- If `lpCurPlayer->dwTradeMsgCode` is set, call `Send_MyShopItemList()` to send item list back.

### 16.3 `smTRANSCODE_MYSHOP_ITEM` — Shop owner sends item list

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478AB0` |
| **Direction** | Shop owner → Game Server → Browser |
| **Socket** | `smWsockServer` |

Struct: `TRANS_TRADEITEMS` (same as trade — `dwSender`=owner serial, `dwRecver`=browser serial, `TradeBuff`=compressed `sMYSHOP` data).

`sMYSHOP` (`src/game/items/sinShop.h:33–37`):
```c
struct sMYSHOP {
    DWORD CHAR_CODE;
    DWORD dwTemp[6];
    sMYSHOP_ITEM sMyShopItem[30];  // up to 30 items
};
```

`sMYSHOP_ITEM` (`src/game/items/sinShop.h:26–30`):
```c
struct sMYSHOP_ITEM {
    sITEMINFO sItem;   // full item data
    int Price;          // seller's asking price
    short Posi[2];      // inventory slot position
    DWORD dwTemp[3];
};
```

**Server handler:** `src/server/OnSever.cpp:25589–25594` — find browser, forward raw packet.

**Client (browser) receives:** `src/network/dispatch/netplay.cpp:3976–3979` — `Recv_MyShopItemList()`.

### 16.4 `smTRANSCODE_MYSHOP_MESSAGE` — Retrieve shop description text

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478AC0` |
| **Direction** | Browser → Game Server → Browser reply |
| **Socket** | `smWsockServer` |

**Browser sends:** `smTRANS_COMMAND` — `LParam`=owner serial, `SParam`=shop code.

**Server handler:** `src/server/OnSever.cpp:25610–25623`
- Validates `lpPlayInfo2->dwTradeMsgCode == SParam`.
- Sends `TRANS_CHATMESSAGE` with shop message back to browser.

**Client receives:** `src/network/dispatch/netplay.cpp:3981–3995` — finds owner `FindAutoPlayer(dwObjectSerial)`, copies message to `lpChar->szTradeMessage`.

### 16.5 `smTRANSCODE_MYSHOP_TRADE` — Buy item from personal shop

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478AD0` |
| **Direction** | Browser → Game Server (validated), Game Server → Shop owner |
| **Socket** | `smWsockServer` |

**Browser sends:** `smTRANS_COMMAND_BUFF` — `LParam`=owner serial; `Buff` contains `sMYSHOP_ITEM_SERVER`.

`sMYSHOP_ITEM_SERVER` (`src/game/items/sinShop.h:39–50`):
```c
struct sMYSHOP_ITEM_SERVER {
    DWORD CODE;       // item code
    DWORD CkSum;      // item checksum
    DWORD Head;       // item Head
    DWORD sTime;      // timestamp
    DWORD Price;      // purchase price
    DWORD SendFlag;   // transfer status
    DWORD Buyer;      // buyer object serial
    DWORD Temp[4];
};
```

**Server handler:** `src/server/OnSever.cpp:25597–25607`
- Guard: no multi-server, no `DisableThrowItem`.
- `rsTrade_PersonalShop(lpPlayInfo, lpPlayInfo2, lpTransCommandBuff)` — performs item/money transfer.
- If success, forward `smTRANS_COMMAND` to shop owner.

`sMYSHOP_SELL_INFO` in `rsPLAYINFO` (`src/network/protocol/smPacket.h:961–966`):
```c
struct sMYSHOP_SELL_INFO {
    DWORD dwCode, dwHead, dwChkSum;
    int Price;
};
rsPLAYINFO.sMyShopList[MYSHOP_LIST_MAX]  // 32 entries
```

**Client (browser) receives:** `src/network/dispatch/netplay.cpp:3998–4004` — `cMyShop.RecvMyShopItem(SParam, sMYSHOP_ITEM_SERVER*)`.

---

## 17. Donation / Event Money

### `smTRANSCODE_COLLECTMONEY` — Donate gold to NPC (event entrance)

| Field | Value |
|-------|-------|
| **Opcode** | `0x4847004B` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

Struct: `smTRANS_COMMAND` — `WParam`=amount donated, `LParam`=remaining player money.

**Server handler:** `src/server/OnSever.cpp:24726–24745`
- `lpPlayInfo->UnsaveMoney = LParam`.
- `lpPlayInfo->spMoney_In += WParam`.
- `rsEnterHardCoreEvent(lpPlayInfo, WParam)` — event entry logic.

### `smTRANSCODE_PAYMENT_MONEY` — Billing/usage fee payment

| Field | Value |
|-------|-------|
| **Opcode** | `0x4847005E` |
| **Direction** | Client → Game Server |
| **Socket** | `smWsockServer` |

**Client sends:** `SendPaymentToServer(Priston::Fees::Payment, index)` on `smWsockDataServer`: `WParam` names the
service (`SkillLearning` 1, `WarpGate` 2, `Teleport` 3, `Repair` 4) and `LParam` the skill slot (0-19), the gate
(`GateUseIndex - 4`), the teleport destination or the repaired item's code. No amount travels; a repair
(`SendRepairToServer`) adds the item's price (`SParam`) and durability (`EParam`, current in the low word and
maximum in the high word), which the server checks against the item's definition before it charges
`Fees::Repair` without the castle tax.

**Server handler:** `rsRecvPaymentMoney()` charges `Priston::Fees` (`src/game/economy/Fees.h`, the table the client
shows) with the Bless Castle tax (`WithTax(fee, rsBlessCastle.Tax)`). A skill is charged at the point the server
knows for that slot (`rsPLAYINFO::bSkillPoint`, from the record), which it then counts, so the server knows the
skill's level before the next save; a slot at its tenth point, or a service or index outside the tables, is
refused. A skill point reset saves the character at once (`cSKILL::InitSkillPoint`).

**Every fee the server charges** comes from `src/game/economy/Fees.h`, the table the client shows; the client never
sends an amount the server takes:

| Service | Fee | Charged by |
|---|---|---|
| Skill learning | `SkillLearning(slot, point)` + castle tax | `rsRecvPaymentMoney` |
| Warp gate, teleport | `WarpGate[i]`, `Teleport[i]` + castle tax | `rsRecvPaymentMoney` |
| Force orb | `ForceOrbFee` per sheltom | `rsRecvWingItem`, returned in `Money` |
| Wing quest | `sWingQuest[Index].Money` | `rsRecvWingItem`, returned in `Money` |
| Smelting | `Smelting(first slot)`: `SmeltingOre` 25,000 or `SmeltingCrystal` 50,000, made or failed | `rsRecvSmeltingItem`, returned in `Money` |
| Manufacture | `Manufacture(price of the item the runes make)` = a third, made or failed | `rsRecvManufactureItem`, returned in `Money` |
| Shop purchase | the shop item's own `Price` | `rsRecvBuyShopItem` |

A craft whose fee exceeds the server's money for the player fails and charges nothing. Replies carry the whole
structure so the client deducts the `Money` the server charged.

---

## 18. Item Express (Gift Delivery)

### `smTRANSCODE_ITEM_EXPRESS` — Trigger gift delivery

| Field | Value |
|-------|-------|
| **Opcode** | `0x48478A80` |
| **Direction** | Client → Game Server (request), Server → Client (item delivery) |
| **Socket** | `smWsockServer` |

**Client sends:** `smTRANS_COMMAND` — `WParam`=item code, `LParam`=pass code.

**Server handler:** `src/server/OnSever.cpp:25501–25504`
- `SendOpenGiftExpress(lpPlayInfo, WParam, LParam)`.

**Server delivery:** `SendOpenGiftExpress()` `src/server/OnSever.cpp:12754–12787`
- Builds `TRANS_POST_ITEM` (`src/network/protocol/smPacket.h:920–931`) and sends to client.

---

## 19. Premium / Billing Items (PRIMEITEM)

Premium items use an area-server relay path. The data server detects item activation, then broadcasts timing data to all game/area servers via the `SEND_AGAME_PRIMEITEM_DATA*` wrappers.

### 19.1 `smTRANSCODE_PRIMEITEM_DATA` — Third-eye / EXP boost timers

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320031` |
| **Direction** | Area Server → Game Server → Client (via SEND_AGAME_PRIMEITEM_DATA relay) |
| **Socket** | Area server → game server |

Struct: `smTRANS_COMMAND_EX` — all 8 params carry XOR-masked expiry timestamps.

Encoding (`src/server/OnSever.cpp:16477–16486`):
```
dwMaskKey = dwObjectSerial * (dwCode_Name<<3) ^ dwCodeKey
WParam  = dwTime_PrimeItem_X2 ^ dwMaskKey        // Third-Eye timer
LParam  = dwTime_PrimeItem_ExpUp ^ dwMaskKey      // EXP potion timer
SParam  = (WParam_plain + LParam_plain + code) ^ dwMaskKey
EParam  = dwCodeKey                               // decode key
WxParam = dwTime_PrimeItem_VampCuspid ^ dwMaskKey
LxParam = dwTime_PrimeItem_ManaRecharg ^ dwMaskKey
SxParam = (WxParam_plain + LxParam_plain + code) ^ dwMaskKey
ExParam = dwPrimeItem_PackageCode ^ (WParam+LParam) ^ dwMaskKey
```

**Server handler (game server side):** `src/server/OnSever.cpp:25646–25648`
- `rsRecvGameServer_PrimeItem(lpPlayInfo, smTRANS_COMMAND_EX*)` — decodes and applies timers to `lpPlayInfo`.

**Client handler:** `src/network/dispatch/netplay.cpp:4085` (`smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2`) — forwards to area server and updates client premium-item state.

### 19.2 `smTRANSCODE_PRIMEITEM_DATA2` — Mana Reduce / Might of Awell / Phoenix Pet

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320032` |
| **Direction** | Area Server → Game Server → Client |

Carries: `dwTime_PrimeItem_ManaReduce`, `dwTime_PrimeItem_MightofAwell`, `dwTime_PrimeItem_MightofAwell2`, `dwTime_PrimeItem_PhenixPet`.

### 19.3 `smTRANSCODE_PRIMEITEM_DATA3` — Helper pet / VampCuspid EX / Stamina Reduce

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320033` |

Carries: `dwTime_PrimeItem_HelpPet`, `dwTime_PrimeItem_VampCuspid_EX`, `dwTime_PrimeItem_StaminaReduce`.

### 19.4 `smTRANSCODE_PRIMEITEM_DATA4` — Vampiric Cuspid EX (장별 extension)

| Field | Value |
|-------|-------|
| **Opcode** | `0x50320036` |

### 19.5 Relay Wrappers

| Opcode | Hex | Purpose |
|--------|-----|---------|
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2` | `0x50320140` | Area relay for DATA2 |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA3` | `0x50320150` | Area relay for DATA3 |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA4` | `0x50320160` | Area relay for DATA4 |

**Client handler for relays:** `src/network/dispatch/netplay.cpp:4085–4242` — updates premium-item UI state, checks expiry, then re-broadcasts to area server socket.

### 19.6 `smTRANSCODE_PREMIUMITEM_INIT` — Admin cheat: reset premium item

| Field | Value |
|-------|-------|
| **Opcode** | `0x50326004` |
| **Direction** | Client → Game Server |

`WParam` codes: `1`=Third-Eye, `2`=EXP potion, `3`=VampCuspid, `4`=Mana Recharging, `6`=Mana Reduce, `7`=Phoenix Pet, `8–11`=Helper Pet variants, `12`=VampCuspid EX, `13`=Stamina Reduce.

---

## 20. Mixture Reset Item

### `smTRANSCODE_MIXTURE_RESET_ITEM` — Reset mixed stats on item

| Field | Value |
|-------|-------|
| **Opcode** | `0x50326006` |
| **Direction** | Client → Game Server (request), Game Server → Client (result) |
| **Socket** | `smWsockServer` |

Struct: `sMIXTURE_RESET_ITEM_SERVER` (`src/game/social/trade/sinTrade.h:92–104`):

| Field | Type | Meaning |
|-------|------|---------|
| `size, code` | `int[2]` | Header |
| `DocIndex` | `int` | Reset recipe index |
| `Result` | `int` | 0=fail, 1=success |
| `Index` | `int` | NPC index |
| `DesMixtureResetItem` | `sITEM` | Target item (after reset) |
| `dwMixtureResetStoneItemCode/Head/CheckSum` | `DWORD[3]` | Reset stone used |

**Client receives:** `src/network/dispatch/netplay.cpp:4076–4080` — `cMixtureReset.sinRecvMixtureItemResetResult()`.

---

## 21. NPC Service Triggers

These opcodes are sent by the server to the client to open UI windows:

| Opcode | Hex | Purpose | Sender | Client handler |
|--------|-----|---------|--------|----------------|
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | Open warehouse UI | `SendOpenWareHouse()` OnSever.cpp:12670 | netplay.cpp:3165 |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | Open craft/mix UI | `SendOpenMixItem()` OnSever.cpp:12684 | netplay.cpp:3179 |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | Open aging UI | `SendOpenAging()` OnSever.cpp:12951 | netplay.cpp:3221 |
| `smTRANSCODE_OPEN_SMELTING` | `0x50325000` | Open smelting UI | `SendOpenSmelting()` OnSever.cpp:12699 | netplay.cpp:3229 |
| `smTRANSCODE_OPEN_MANUFACTURE` | `0x50326000` | Open manufacture UI | `SendOpenManufacture()` OnSever.cpp:12712 | netplay.cpp:3238 |
| `smTRANSCODE_OPEN_COLLECT` | `0x4847004A` | Open donation/SOD event | `SendOpenCollectMoney()` OnSever.cpp:12726 | netplay.cpp:3198 |
| `smTRANSCODE_OPEN_EVENTGIFT` | `0x4847004F` | Open event gift | `SendOpenEventGift()` OnSever.cpp:12740 | netplay.cpp:3210 |
| `smTRANSCODE_OPEN_MIXTURE_RESET` | `0x484700A6` | Open mixture-reset UI | OnSever.cpp:12965 | netplay.cpp:4076 |

---

## 22. Complete Opcode Reference Table

| Opcode Name | Hex Value | Dir | Socket | Struct |
|-------------|-----------|-----|--------|--------|
| `smTRANSCODE_PLAYITEM` | `0x48470050` | S→C | game | area item broadcast |
| `smTRANSCODE_DELITEM` | `0x48470051` | S→C | game | `smTRANS_ACITON_ITEM` |
| `smTRANSCODE_PUTITEM` | `0x48470052` | C→S, S→C | game | `smTRANS_ACITON_ITEM` / `TRANS_ITEMINFO` |
| `smTRANSCODE_THROWITEM` | `0x48470053` | C→S | game/area | `TRANS_ITEMINFO` |
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | S→C | game | `smTRANS_SELL_ITEM` + compressed |
| `smTRANSCODE_SAVETHROWITEM` | `0x48470055` | C→S | data | `smTRANS_COMMAND` |
| `smTRANSCODE_SAVETHROWMONEY` | `0x48470056` | C→S | data | `smTRANS_COMMAND` |
| `smTRANSCODE_SAVETHROWITEM2` | `0x48470057` | C→S | data | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_SAVETHROWITEMS` | `0x48470058` | C→S | data | `TRANS_THROW_ITEMS` |
| `smTRANSCODE_GETITEM` | `0x4847005A` | C→S(data), S→C | data→game | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_TRADEITEMS` | `0x48470041` | C↔C(via S) | game | `TRANS_TRADEITEMS` |
| `smTRANSCODE_TRADE_REQUST` | `0x48470042` | C↔C(via S) | game | `smTRANS_COMMAND` |
| `smTRANSCODE_TRADE_ITEMKEY` | `0x48470043` | C→S→C | game | `TRANS_TRADE_ITEMKEY` |
| `smTRANSCODE_TRADE_READYITEM` | `0x48470044` | C↔C(via S) | game | `TRANS_TRADEITEMS` |
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | C↔DataS | data | `TRANS_WAREHOUSE` |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | S→C, C→DataS | game/data | `smTRANS_COMMAND` |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_OPEN_COLLECT` | `0x4847004A` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_COLLECTMONEY` | `0x4847004B` | C→S | game | `smTRANS_COMMAND` |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_OPEN_EVENTGIFT` | `0x4847004F` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_PAYMENT_MONEY` | `0x4847005E` | C→S | game | `smTRANS_COMMAND` |
| `smTRANSCODE_ITEM_EXPRESS` | `0x48478A80` | C→S, S→C | game | `smTRANS_COMMAND` / `TRANS_POST_ITEM` |
| `smTRANSCODE_OPEN_MYSHOP` | `0x48478A90` | C→S | game | `TRANS_CHATMESSAGE` |
| `smTRANSCODE_CALL_MYSHOP` | `0x48478AA0` | C→S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_MYSHOP_ITEM` | `0x48478AB0` | C→S→C | game | `TRANS_TRADEITEMS` |
| `smTRANSCODE_MYSHOP_MESSAGE` | `0x48478AC0` | C↔S↔C | game | `TRANS_CHATMESSAGE` |
| `smTRANSCODE_MYSHOP_TRADE` | `0x48478AD0` | C→S→C | game | `smTRANS_COMMAND_BUFF` |
| `smTRANSCODE_INVEN_ERR_ITEM` | `0x48478910` | C→S | game | `smTRANS_COMMAND` |
| `smTRANSCODE_INVEN_ERR_MONEY` | `0x48478920` | C→S | game | `smTRANS_COMMAND` |
| `smTRANSCODE_INVEN_POSITION` | `0x48478930` | C→S | game | `TRANS_USINGITEM` |
| `smTRANSCODE_INVEN_POSITION2` | `0x48478931` | C→S | game | `TRANS_USINGITEM` |
| `smTRANSCODE_RECORD_TRADE` | `0x48480010` | C→DataS | data | `TRANS_RECORD_TRADE_ITEMS` |
| `smTRANSCODE_CRAFTITEM` | `0x50320200` | C↔S | game | `sCRAFTITEM_SERVER` |
| `smTRANSCODE_AGINGITEM` | `0x50320202` | C↔S | game | `sCRAFTITEM_SERVER` |
| `smTRANSCODE_AGING_UPGRADE` | `0x50320204` | S→C | game | `TRANS_ITEMINFO` |
| `smTRANSCODE_MAKE_LINKCORE` | `0x50320205` | C→S | game | `TRANS_ITEMINFO` |
| `smTRANSCODE_USE_LINKCORE` | `0x50320206` | C→S | game | `TRANS_ITEMINFO` |
| `smTRANSCODE_WINGITEM` | `0x50320208` | C↔S | game | `sCRAFTITEM_SERVER` |
| `smTRANSCODE_SHOPTITEM` | `0x50320210` | C↔S | game | `TRANS_BUY_SHOPITEM` |
| `smTRANSCODE_SHOP_SELLITEM` | `0x50320212` | C→S, S→C | game | `TRANS_ITEMINFO` / `smTRANS_COMMAND` |
| `smTRANSCODE_ITEM_FORCEORB` | `0x50320214` | S→C | game/area | `TRANS_ITEMINFO_GROUP2` |
| `smTRANSCODE_CHECKITEM` | `0x50320300` | C→S, S→C | game | `TRANS_ITEMINFO` / `TRANS_ITEM_CODE` |
| `smTRANSCODE_ERRORITEM` | `0x50320310` | S→C | game | `TRANS_ITEM_CODE` |
| `smTRANSCODE_CLEARPOTION` | `0x50320320` | S→C | game | `TRANS_ITEM_CODE` |
| `smTRANSCODE_OPEN_SMELTING` | `0x50325000` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_SMELTINGITEM` | `0x50325001` | C↔S | game | `sSMELTINGITEM_SERVER` |
| `smTRANSCODE_OPEN_MANUFACTURE` | `0x50326000` | S→C | game | `smTRANS_COMMAND` |
| `smTRANSCODE_MANUFACTURE` | `0x50326001` | C↔S | game | `SManufactureItem_Server` |
| `smTRANSCODE_MANUFACTURE_WEIGHT_PRICE` | `0x50326002` | C→S, S→C | game | `SManufacture_ResultItemInfo_Server` |
| `smTRANSCODE_PREMIUMITEM_INIT` | `0x50326004` | C→S | game | `smTRANS_COMMAND` |
| `smTRANSCODE_MIXTURE_RESET_ITEM` | `0x50326006` | C↔S | game | `sMIXTURE_RESET_ITEM_SERVER` |
| `smTRANSCODE_PRIMEITEM_DATA` | `0x50320031` | AreaS→GameS→C | area | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_PRIMEITEM_DATA2` | `0x50320032` | AreaS→GameS→C | area | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_PRIMEITEM_DATA3` | `0x50320033` | AreaS→GameS→C | area | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_PRIMEITEM_DATA4` | `0x50320036` | AreaS→GameS→C | area | `smTRANS_COMMAND_EX` |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2` | `0x50320140` | DataS→C | data→client | `TRANS_SEND_DATASERVER` wrap |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA3` | `0x50320150` | DataS→C | data→client | `TRANS_SEND_DATASERVER` wrap |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA4` | `0x50320160` | DataS→C | data→client | `TRANS_SEND_DATASERVER` wrap |

---

## 23. State Mutation Summary

| Operation | Client-side state changed | Server-side state changed |
|-----------|--------------------------|--------------------------|
| Pickup (PUTITEM/GETITEM) | `smCharInfo.Money`, inventory array | `ServerMoney`, `InvenItemInfo[]`, item log |
| Drop (THROWITEM/SAVETHROWITEM2) | Inventory array removed | `InvenItemInfo[]` deleted, ground item added |
| Trade commit (TRADE_ITEMKEY) | `sTrade`, `sTradeRecv` cleared | Both `ServerMoney` adjusted, `InvenItemInfo` swapped, `ThrowItemInfo` updated |
| Shop buy (SHOPTITEM) | Inventory array, money | `ServerMoney`, `InvenItemInfo`, potion counter |
| Shop sell (SHOP_SELLITEM) | Inventory array, money | `ServerMoney`, `InvenItemInfo`, item log |
| Warehouse save (WAREHOUSE→DataS) | `sWareHouse` struct | Warehouse file written |
| Warehouse load (OPEN_WAREHOUSE→DataS→C) | `sWareHouse` loaded | `OpenWarehouseInfoFlag` set |
| Aging (AGINGITEM) | Item stats updated in inventory | `InvenItemInfo` modified, sheltom records deleted |
| Craft (CRAFTITEM) | New item in inventory, sheltoms removed | `InvenItemInfo` modified |
| Personal shop buy (MYSHOP_TRADE) | Buyer: item added, money deducted; Owner: item removed, money added | `rsPLAYINFO.sMyShopList`, both `ServerMoney` |

---

## 24. Anti-Dupe / Security Notes

1. **Item SecurityCode (`dwSeCode[4]`):** Every `TRANS_ITEMINFO` and `smTRANS_COMMAND_EX` sent by the server for item pickup carries four DWORD codes. The server refuses to credit any item unless these codes verify correctly (§11). Replay is prevented by `RcvItemSecCodeBuff[8][16]` per player.

2. **Two-phase pickup:** The client does not credit an item until data-server confirmation (`GETITEM` round-trip). An item sits in a temporary queue (`FindRecvTransItemQue`) during this phase.

3. **Pre-drop save (`SAVETHROWITEM2`):** The client must receive server acknowledgement before the actual `THROWITEM` is sent. The data server records the item, then responds with security codes embedded in the reply `smTRANS_COMMAND_EX`.

4. **Trade checksum:** `dwTradeCode = Money*ObjA + ObjB + Σ items` is cached as `dwLastTradeChksum`. If the same checksum arrives within 8 seconds, the server treats it as a duplicate and verifies items are already gone.

5. **Item FormCode:** `CheckItemForm()` (Korean: MULT=37, ADD1=5, ADD2=3, MASK=0xFF65, SHIFT=13) runs on every item received via THROWITEM, trade, and CHECKITEM. Failure logs to hack file and may send `smTRANSCODE_ERRORITEM` to strip the item from the client.

6. **`DisableThrowItem` / `szServerID[0]`:** Config flags that block drop, trade, and personal-shop operations on multi-server relay nodes.
