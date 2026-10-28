# Network Protocol & Packets

## Purpose

Priston Tale Classic uses a bespoke binary TCP protocol between the game client (`game.exe`) and the dedicated game server (`ServerRelease.exe` / `DebugServer.exe`). Every logical message is a flat C struct whose first two `int` fields are always `{ size, code }`. The `code` field holds one of the `smTRANSCODE_*` constants defined in `src/network/protocol/smPacket.h`. Packets are sent over Windows TCP sockets managed by the `smWINSOCK` class (`src/network/transport/smwsock.h` / `src/network/transport/smwsock.cpp`). Two stream-cipher wrappers exist — `ENCODE_PACKET` (`0x80010000` range) and `ENCODE_PACKET2` (`0x90010000` range) — for opcodes that require transport-level confidentiality. The client-side packet-receive dispatcher lives in `src/network/dispatch/netplay.cpp` (the `rsTRANS_SERVER::RecvMessage` method); the server-side dispatcher is `RecvMessage()` in `src/server/OnSever.cpp`.

---

## Key Files

| Path | Role |
|---|---|
| `src/network/protocol/smPacket.h` | **Canonical opcode table.** All `smTRANSCODE_*` constants (~490 lines), all network-level structs (`TRANS_PLAYPOS`, `TRANS_ATTACKDATA`, `smPLAYDATA`, etc.), `rsPLAYINFO` (per-connection server-side player state), `smCHAR_INFO`, `rsSERVER_CONFIG`. |
| `src/app/config/NetType.h` | Build-time feature flags: `_NEW_ITEM_FORMCODE_`, `_NEW_ITEM_FORMCODE2`, `_NEW_ITEM_FORMCODE3`, `_WINMODE_DEBUG`, `_DEBUG_SOCKET`, `USE_NEW_SQLFUNCTIONS`, `USE_NEW_FEATURES`. |
| `src/network/transport/smwsock.h` / `src/network/transport/smwsock.cpp` | `smWINSOCK` socket class (~2945 lines). Thread-pool send/recv, packet encryption functions `EncodePacket`/`DecodePacket` (v1) and `EncodePacket2`/`DecodePacket2` (v2, per-session XOR), and an embedded x86 machine-code blob for anti-tamper. |
| `src/network/dispatch/netplay.h` / `src/network/dispatch/netplay.cpp` | **Client-side** network layer (~12850 lines). `rsTRANS_SERVER::RecvMessage` dispatches all inbound packets; `SendPlayData`, `SendChatMessageToServer`, etc. are client-to-server senders. |
| `src/server/OnSever.cpp` | **Server-side** packet dispatcher (~36450 lines). `RecvMessage(smTHREADSOCK*)` entry point at line 20927; server forwarding helpers `rsSendDataServer` (line 16182), `rsSendGameServer` (line 16202), `rsSendAreaServer` (line 16222). |
| `src/server/Svr_Damge.cpp` | `rsProcessSafePacket()` — derives and installs the per-session `ENCODE_PACKET2` key into `rsPLAYINFO::dwDecPacketCode` after player login. `rsCompareSafePacket()` at line 5730 — server-side auto-detect of a pre-computed ENCODE_PACKET2 key before the key is formally sent. |
| `src/server/openlive.h` / `src/server/openlive.cpp` | Billing/OpenLive authentication handshake (opcode `0x38000000`). |
| `src/game/combat/damage.h` / `src/game/combat/Damage.cpp` | Per-attack-packet checksum (`dm_GetDamgeChkSum`, `dm_GetDamgeChkSum_S2V`) and optional dynamic encode/decode for damage packets. |
| `src/game/world/playsub.cpp` | `CheckItemForm()` at line 4211 (server) and 4260 (client) — item authentication integrity check; `rsGetItemForm_Server()` at line 3908 computes expected `ItemHeader.dwTime`. |

---

## Wire Format

### Packet Header (universal)

Every packet starts with:

```
[0] int  size  – total byte length of this packet (including the 8-byte header)
[1] int  code  – smTRANSCODE_* opcode (DWORD)
```

Both fields are in native little-endian (the game is Windows x86 only). There is no framing byte, no length prefix beyond `size`, and no checksum at the transport layer (checksums live inside individual structs when present).

`TRANS_BUFF_SIZE = 4096` (`src/network/protocol/smPacket.h:498`) is the maximum logical packet size.
`smSOCKBUFF_SIZE = 8192` (`src/network/transport/smwsock.h:99`) is the socket receive buffer.
`smTHREADSOCK::Buff` is `smSOCKBUFF_SIZE + 256 = 8448` bytes (`src/network/transport/smwsock.h:124`).

---

## Opcode Reference Table

Opcodes are 32-bit hex values. The high 16 bits indicate the namespace; the low 16 bits identify the message. The table uses the symbolic names from `src/network/protocol/smPacket.h`. All values verified against source.

### System / Connection Management (0x4847_00xx and 0x5047_xxxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_SYSTEM` | `0x48400000` | S→C | Generic system/broadcast packet sent between servers. |
| `smTRANSCODE_CONNECTED` | `0x48470080` | S→C | Server confirms character loaded; carries `dwObjectSerial` (WParam) and connect time (LParam). |
| `smTRANSCODE_RECORDDATA` | `0x48470081` | S→C | Send saved character record data to client. |
| `smTRANSCODE_GETRECORDDATA` | `0x48470082` | C→S | Client requests record data by name. |
| `smTRANSCODE_FAILRECORDDATA` | `0x48470083` | S→C | Record data retrieval failed. |
| `smTRANSCODE_RECORDRESULT` | `0x48470084` | S→C | Result of a record operation. |
| `smTRANSCODE_ID_GETUSERINFO` | `0x48470085` | C→S | Client sends login ID + character name (`smTRANS_CHAR_COMMAND2`). |
| `smTRANSCODE_ID_SETUSERINFO` | `0x48470086` | S→C | Server pushes user info back. |
| `smTRANSCODE_DELRECORDDATA` | `0x48470087` | C→S | Delete record data. |
| `smTRANSCODE_INSRECORDDATA` | `0x48470088` | C→S | Insert/update record data. |
| `smTRANSCODE_ISRECORDDATA` | `0x48470089` | C→S | Check if record data exists. |
| `smTRANSCODE_VERSION` | `0x4847008A` | S→C | Server sends version number to client for compatibility check. |
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | C→S | Client heartbeat / keepalive #1. |
| `smTRANSCODE_ADMINMODE` | `0x4847008C` | C→S | Client announces / requests admin mode with a level code. |
| `smTRANSCODE_SET_OBJSERIAL` | `0x4847008D` | — | Unused: no client sends it and the server ignores it. |
| `smTRANSCODE_CHECK_NETSTATE2`–`5` | `0x4847008E`–`0x48470091` | C↔S | Additional heartbeat variants. |
| `smTRANSCODE_FAILCONNECT` | `0x48470023` | S→C | Login/connect failure; WParam encodes reason code (0=account error, -4=debug block, positive=billing). |
| `smTRANSCODE_CLOSECLIENT` | `0x484700E6` | S→C | Server instructs client to disconnect. |
| `smTRANSCODE_SAVECLIENT` | `0x484700E8` | S→C | Request client save its state data. |
| `smTRANSCODE_CHECKIP` | `0x484700E7` | S→C | Server validates client IP. |
| `smTRANSCODE_SERVER_INFO` | `0x484700C0` | S→C | Server list info (`TRANS_SERVER_LIST`). |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | C↔S | Secondary server heartbeat. |
| `smTRANSCODE_ADMINMODE2` | `0x5047108C` | C→S | Secondary admin mode packet. |
| `smTRANSCODE_CHECK_ADMINMODE` | `0x503220A0` | C→S | Check admin mode status. |

### Character Info / Player State (0x4847_00xx and 0x5032_xxxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_PLAYERINFO` | `0x48470020` | S→C, C→S | Full `smCHAR_INFO` for a character; struct `smTRNAS_PLAYERINFO`. On the server that loaded the character's record, the name must be that character's (`rsCharacterMatchesRecord`) or the connection is closed. |
| `smTRANSCODE_GETPLAYERINFO` | `0x48470021` | C→S | Request another player's `smCHAR_INFO`. Server responds with `PLAYERINFO` or `PLAYERINFO_Q`. |
| `smTRANSCODE_PLAYERINFO2` | `0x48470032` | C→S | Alternate player info request. |
| `smTRANSCODE_PLAYERINFO_Q` | `0x4847004C` | S→C | "Quick" player info: `smTRNAS_PLAYERINFO_QUICK` (position + `smCHAR_INFO`, abbreviated to `smCHAR_INFO_QUICK_SIZE = 192` bytes for most uses, or `smCHAR_INFO_QUICK_SIZE2 = 352`). |
| `smTRANSCODE_UPDATE_CINFO` | `0x48470038` | C→S | Client reports updated character info to server; the level is bounded by the EXP the server knows (`rsAcceptedLevel`). |
| `smTRANSCODE_CONTINUEDATA` | `0x48471004` | C→S | Client requests continuation of initial area data after position confirmed. |
| `smTRANSCODE_CLIENTINFO` | `0x50321000` | C→S | Client sends OS version, module count, client version to server (`CLIENTINFO`). |

### Movement / Position (0x4847_10xx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_POSITION` | `0x48471002` | C→S | Client sends `TRANS_PLAYPOS`: `rsPLAYPOS` (area+xyz) + `Hp[2]` (current/max HP). Server stores, validates, updates party. |
| `smTRANSCODE_PLAYDATA1` | `0x48470010` | S→C | One-frame motion snapshot `smPLAYDATA` for a visible character. |
| `smTRANSCODE_PLAYDATA2` | `0x48470011` | S→C | Two-frame play data (`smPLAYDATA2`). |
| `smTRANSCODE_PLAYDATA3` | `0x48470012` | S→C | Three-frame play data (`smPLAYDATA3`). |
| `smTRANSCODE_TRANSPLAYDATA` | `0x48470013` | S→C | Transmitted play data — `smTRANS_PLAYDATA` with HP + event flags. |
| `smTRANSCODE_PLAYDATAGROUP` | `0x48470014` | S→C | Batch of multiple play data blocks (`smPLAYDATA_GROUP` header + variable payload). Can be followed by an inline `smTRANS_COMMAND` for in-band events. |
| `smTRANSCODE_PLAY_COMMAND` | `0x48470018` | S→C | In-band command appended after `PLAYDATAGROUP`; `LParam` = `smCOMMAND_PLAY_BABEL`, `smCOMMAND_PLAY_BELSS_CASTLE`, `smCOMMAND_PLAY_PK_FIELD`, or `smCOMMAND_PLAY_KELVEZU`. See `smCOMMAND_PLAY_*` constants table below. |
| `smTRANSCODE_IPLIST` | `0x48471000` | S→C | (OBSOLETE) Originally intended for P2P IP list (`TRANS_IPLIST`). The entire `PLAYLIST` handler block in `src/network/dispatch/netplay.cpp:1642` is commented out; the feature was never production-enabled. |
| `smTRANSCODE_PLAYLIST` | `0x48471003` | S→C | Player list for area. Client dispatch at `src/network/dispatch/netplay.cpp:1642` — currently a no-op (commented out). |
| `smTRANSCODE_WARPFIELD` | `0x48470040` | S→C | Server tells client to warp to a field. |
| `smTRANSCODE_ADD_STARTPOSI` | `0x48470060` | C→S | Admin adds a monster spawn start point. |
| `smTRANSCODE_DEL_STARTPOSI` | `0x48470061` | C→S | Admin removes a start point. |
| `smTRANSCODE_ADD_NPC` | `0x48470070` | C→S | Admin adds an NPC character. |
| `smTRANSCODE_DEL_NPC` | `0x48470071` | C→S | Admin removes an NPC character. |
| `smTRANSCODE_ADMIN_COPYCHAR` | `0x48470062` | C→S | Admin copies a character. |

### Combat / Attack (0x4847_00xx and 0x5032_2xxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_ATTACKDATA` | `0x48470030` | C→S→C | Basic melee attack. Struct `TRANS_ATTACKDATA`. Must be wrapped in encrypted packet or is silently dropped (`src/server/OnSever.cpp:21042`). Validated by `dwDamageChkSum` via `dm_GetDamgeChkSum_S2V()`. |
| `smTRANSCODE_ATTACKDATA2` | `0x50322040` | C→S→C | Extended attack: `TRANS_ATTACKDATA2` — fully distinct struct (not an extension of ATTACKDATA). Has `short Power[2]`, `short Power2[2]`, `short Critical[2]`, `SkillCode`, `dwTime`, `AttackCount`, `short MotionCount[2]`, `dwWeaponCode`, `short Area[2]`. |
| `smTRANSCODE_SKIL_ATTACKDATA` | `0x48470035` | C→S | Skill area attack (up to `SKIL_ATTACK_CHAR_MAX = 42` target serials). Struct `TRANS_SKIL_ATTACKDATA`. |
| `smTRANSCODE_SKIL_ATTACKUSER` | `0x4847004E` | C→S | Skill attack targeting players specifically. |
| `smTRANSCODE_ATTACK_DAMAGE` | `0x50322000` | S→C | Server-authoritative damage value delivered to a target. |
| `smTRANSCODE_RANGE_DAMAGE` | `0x50322010` | S→C | Server-authoritative range/AoE damage. |
| `smTRANSCODE_ATTACK_RESULT` | `0x50322020` | S→C | Result of an attack (hit/miss/etc). |
| `smTRANSCODE_DISP_DAMAGE` | `0x50322030` | S→C | Display damage number on client. |
| `smTRANSCODE_LIMIT_DAMAGE` | `0x50322050` | S→C | Server pushes max-damage cap to client (WParam=MinDamage, various). |
| `smTRANSCODE_ADDEXP` | `0x48470031` | S→C | Grant XP to client character (40-byte `TRANS_ADD_EXP`: `DWORD dwObjectSerial`, `int Reserved`, `std::int64_t Exp`, `std::int64_t Protect`, `std::int64_t ExpOutCode`). Dropped by client if not encrypted (`src/network/dispatch/netplay.cpp:1535`). |
| `smTRANSCODE_ADDEXP_PARTY` | `0x48470029` | S→C | Party XP distribution to non-killer members (same `TRANS_ADD_EXP` layout and client handler). |
| `smTRANSCODE_ATTACK_SLASH_LIST` | `0x503220E0` | S→C | List of characters in a slash-skill AoE, copied into `Trans_SplashCharList`. |
| `smTRANSCODE_FIX_ATTACK` | `0x48478700` | S→C | Correct/cancel an invalid attack position. |
| `smTRANSCODE_DEAD_PLAYER` | `0x48478800` | S→C | Another player died. |
| `smTRANSCODE_DEAD_USER` | `0x50320E00` | C→S | Local player died. |
| `smTRANSCODE_PLAYERKILLING` | `0x48470059` | C→S | PK (player killing) event. |
| `smTRANSCODE_REC_DAMAGEDATA` | `0x50320800` | C→S | Client reports damage history for audit. |
| `smTRANSCODE_SUCCESS_EVATION` | `0x50320A50` | S→C | Successful evasion event. |
| `smTRANSCODE_RESISTANCE` | `0x50320A60` | C→S | Client reports its element resistances to the server. Struct `smTRANS_RESISTANCE`. |
| `smTRANSCODE_WARNING_BLINK_ATT` | `0x50321010` | S→C | Server warns client about suspicious attack frequency. |

### Items (0x4847_00xx and 0x5032_0xxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_PLAYITEM` | `0x48470050` | S→C | Visible ground items in area (`smTRANS_ITEMS`, up to `TRANS_ITEM_MAX=16` items). |
| `smTRANSCODE_DELITEM` | `0x48470051` | S→C | Remove a ground item (by x/z position). |
| `smTRANSCODE_PUTITEM` | `0x48470052` | S→C | Item offered to client for pickup (`TRANS_ITEMINFO` with `sITEMINFO` + `dwSeCode[4]`). Dropped by client if not encrypted (`netplay.cpp:1618`). |
| `smTRANSCODE_THROWITEM` | `0x48470053` | C→S | Client drops/throws item to ground. Must be encrypted or is silently dropped by server (`OnSever.cpp:21042`). |
| `smTRANSCODE_GETITEM` | `0x4847005A` | C→S / S→D | Client confirms pickup of item (sent to DataServer via `Send2`). |
| `smTRANSCODE_SAVETHROWITEM` | `0x48470055` | C→S | Save dropped item info to data server (new drop). |
| `smTRANSCODE_SAVETHROWITEM2` | `0x48470057` | C→S | Save dropped item variant 2. |
| `smTRANSCODE_SAVETHROWITEMS` | `0x48470058` | C→S | Batch save of dropped items (`TRANS_THROW_ITEMS`, up to `THROW_ITEMS_MAX=32`). |
| `smTRANSCODE_SAVETHROWMONEY` | `0x48470056` | C→S | Save dropped money to data server. |
| `smTRANSCODE_USEITEM_CODE` | `0x4847005B` | C→S | Client uses a consumable item; server validates. |
| `smTRANSCODE_CHECKITEM` | `0x50320300` | C→S | Client audits an item's integrity (calls `CheckItemForm`). |
| `smTRANSCODE_ERRORITEM` | `0x50320310` | S→C | Server reports an item integrity error (`TRANS_ITEM_CODE`). |
| `smTRANSCODE_CLEARPOTION` | `0x50320320` | S→C | Reset potion counters on client. |
| `smTRANSCODE_INVEN_ERR_ITEM` | `0x48478910` | S→C | Inventory item error (inconsistency detected). |
| `smTRANSCODE_INVEN_ERR_MONEY` | `0x48478920` | S→C | Inventory money error. |
| `smTRANSCODE_INVEN_POSITION` | `0x48478930` | S→C | Inventory item position correction. |
| `smTRANSCODE_INVEN_POSITION2` | `0x48478931` | S→C | Inventory item position correction variant 2. |
| `smTRANSCODE_ITEM_EXPRESS` | `0x48478A80` | C→S | Gift express / item delivery request (`TRANS_POST_ITEM`). |
| `smTRANSCODE_ITEMDOC` | `0x50326008` | C→S | Item document/input dialog submission. |
| `smTRANSCODE_EFFECT_ITEM` | `0x48478000` | S→C | Item visual effect update (`smEFFECT_ITEM`). |
| `smTRANSCODE_EFFECT_WEAPON` | `0x48478002` | S→C | Weapon effect update. |
| `smTRANSCODE_EFFECT_STUN` | `0x48478004` | S→C | Stun effect. |
| `smTRANSCODE_EFFECT_CURSE` | `0x48478006` | S→C | Curse effect. |
| `smTRANSCODE_EFFECT_ICE` | `0x48478008` | S→C | Ice effect. |
| `smTRANSCODE_EFFECT_POISION` | `0x4847800A` | S→C | Poison effect (note: original typo "POISION" preserved). |
| `smTRANSCODE_EFFECT_VANISH` | `0x4847800C` | S→C | Vanish/stealth effect. |
| `smTRANSCODE_EFFECT_PERSHOP` | `0x4847800E` | S→C | Personal shop effect. |
| `smTRANSCODE_EFFECT_LOWPET` | `0x4847800F` | S→C | Low-level pet effect. |
| `smTRANSCODE_ITEM_FORCEORB` | `0x50320214` | S→C | Force orb item update. |

### Crafting, Aging, Smelting, Manufacturing (0x5032_02xx and 0x5032_5xxx–6xxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_CRAFTITEM` | `0x50320200` | C↔S | Item craft request/result (`sCRAFTITEM_SERVER`). |
| `smTRANSCODE_AGINGITEM` | `0x50320202` | C↔S | Item aging/enhancement request/result (`sAging_Recv`). |
| `smTRANSCODE_AGING_UPGRADE` | `0x50320204` | C→S | Aging upgrade confirm. |
| `smTRANSCODE_MAKE_LINKCORE` | `0x50320205` | C→S | Create LinkCore. |
| `smTRANSCODE_USE_LINKCORE` | `0x50320206` | C→S | Use/apply LinkCore. |
| `smTRANSCODE_WINGITEM` | `0x50320208` | C↔S | Wing craft data. |
| `smTRANSCODE_OPEN_SMELTING` | `0x50325000` | S→C | Open smelting NPC dialog. |
| `smTRANSCODE_SMELTINGITEM` | `0x50325001` | C↔S | Smelting operation. |
| `smTRANSCODE_OPEN_MANUFACTURE` | `0x50326000` | S→C | Open manufacture NPC dialog. |
| `smTRANSCODE_MANUFACTURE` | `0x50326001` | C↔S | Manufacture operation. |
| `smTRANSCODE_MANUFACTURE_WEIGHT_PRICE` | `0x50326002` | S→C | Price/weight info for manufacture. |
| `smTRANSCODE_MIXTURE_RESET_ITEM` | `0x50326006` | C↔S | Reset mix item. |
| `smTRANSCODE_OPEN_MIXTURE_RESET` | `0x484700A6` | S→C | Open mixture reset dialog. |
| `smTRANSCODE_EVENT_GAME` | `0x50326007` | S↔C | Event game state. |

### Shop / Trade (0x4847_00xx and 0x5032_02xx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | S→C | NPC shop item list (`smTRANS_SELL_ITEM`). |
| `smTRANSCODE_SHOPTITEM` | `0x50320210` | C→S | Buy item from NPC shop (`TRANS_BUY_SHOPITEM`). |
| `smTRANSCODE_SHOP_SELLITEM` | `0x50320212` | C→S | Sell item to NPC (`SellItemToServer`). |
| `smTRANSCODE_TRADEITEMS` | `0x48470041` | C↔S | Player-to-player trade item exchange (`TRANS_TRADEITEMS`, 4000-byte body). |
| `smTRANSCODE_TRADE_REQUST` | `0x48470042` | C→S | Trade request sent to target player. |
| `smTRANSCODE_TRADE_ITEMKEY` | `0x48470043` | C→S | Trade item key exchange (`TRANS_TRADE_ITEMKEY`). Must be encrypted. |
| `smTRANSCODE_TRADE_READYITEM` | `0x48470044` | C→S | Trade ready confirmation. Must be encrypted. |
| `smTRANSCODE_RECORD_TRADE` | `0x48480010` | S→C | Record of a completed trade. |
| `smTRANSCODE_PAYMENT_MONEY` | `0x4847005E` | C→S | Payment/money transaction (`SendPaymentMoneyToServer`). |
| `smTRANSCODE_OPEN_MYSHOP` | `0x48478A90` | C→S | Open personal shop. |
| `smTRANSCODE_CALL_MYSHOP` | `0x48478AA0` | C→S | Browse another player's shop. |
| `smTRANSCODE_MYSHOP_ITEM` | `0x48478AB0` | S→C | Personal shop item list response. |
| `smTRANSCODE_MYSHOP_MESSAGE` | `0x48478AC0` | S→C | Personal shop chat message. |
| `smTRANSCODE_MYSHOP_TRADE` | `0x48478AD0` | C↔S | Buy from personal shop. |

### Chat / Communication (0x4847_1xxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_CHATMESSAGE` | `0x48471001` | C↔S | Public chat. Struct `TRANS_CHATMESSAGE` = `{size, code, dwIP, dwObjectSerial, szMessage[256]}`. Server truncates to 70 characters and fans out. |
| `smTRANSCODE_WHISPERMESSAGE` | `0x48471005` | S→C | Whisper / private message. |
| `smTRANSCODE_PARTY_CHATMSG` | `0x48471015` | C→S | Party-only chat message. |
| `smTRANSCODE_MESSAGEBOX` | `0x48478100` | S→C | Server shows a dialog box to client. |
| `smTRANSCODE_NOTICE_BOX` | `0x50320A80` | S→C | Notice/announcement box. |
| `smTRANSCODE_PROCESSINFO` | `0x484700E4` | C→S | Client reports executable checksum (used for client integrity); reuses `TRANS_CHATMESSAGE` struct with `dwObjectSerial=checksum`, `szMessage=path`. |
| `smTRANSCODE_COUPLERING` | `0x48471006` | C↔S | Couple ring (pluto feature). |

### Party (0x4847_00Ax)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_PARTY_UPDATE` | `0x484700A0` | S→C | Full party member list update (`TRANS_PARTY_USERS`, up to `PARTY_PLAYER_MAX=6`). |
| `smTRANSCODE_PARTY_REQUEST` | `0x484700A1` | C→S | Party invitation request. |
| `smTRANSCODE_PARTY_JOIN` | `0x484700A2` | C→S | Accept party join. |
| `smTRANSCODE_PARTY_PLAYUPDATE` | `0x484700A3` | C→S | Real-time party member position/HP update (`TRANS_PARTY_PLAYINFO`). |
| `smTRANSCODE_PARTY_RELEASE` | `0x484700A4` | C→S | Disband party. |
| `smTRANSCODE_PARTY_COMMAND` | `0x484700A5` | C→S | Generic party command. |
| `smTRANSCODE_PARTY_POTION` | `0x484700D0` | S→C | Party potion distribution. |
| `smTRANSCODE_PARTY_SKILL` | `0x50320A00` | C→S | Party skill cast (`TRANS_PARTY_SKILL`). |

### Skills (0x5032_0Axx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_SKILL_MENU` | `0x48470045` | S→C | Open skill menu. |
| `smTRANSCODE_CANCEL_SKILL` | `0x50320A10` | C↔S | Cancel a continuous skill. |
| `smTRANSCODE_PROCESS_SKILL` | `0x50320A20` | C→S | Activate a skill (process skill start). |
| `smTRANSCODE_PROCESS_SKILL2` | `0x50320A30` | C→S | Skill activation variant 2. |
| `smTRANSCODE_PROCESS_CLAN_SKILL` | `0x50320A35` | C→S | Clan skill activation. |
| `smTRANSCODE_UPDATEL_SKILL` | `0x50320A40` | C→S | Skill level update. |
| `smTRANSCODE_WARNING_SKILL` | `0x50322080` | S→C | Server warns about invalid skill usage. |

### Healing / Buffs (0x4847_00Dxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_HEALING` | `0x484700D2` | S→C | Healing skill effect. |
| `smTRANSCODE_HOLYMIND` | `0x484700D3` | S→C | Holy Mind buff. |
| `smTRANSCODE_GRAND_HEALING` | `0x484700D4` | S→C | Grand Healing. |
| `smTRANSCODE_VAMPRIC_CUSPID` | `0x484700D6` | S→C | Vampiric Cuspid (premium leech). |
| `smTRANSCODE_VAMPRIC_CUSPID_EX` | `0x484700D7` | S→C | Vampiric Cuspid EX. |
| `smTRANSCODE_MANA_RECHARGING` | `0x484700D8` | S→C | Mana Recharging premium item. |
| `smTRANSCODE_VIRTURAL_POTION` | `0x50320B00` | S→C | Virtual potion (life/mana/stamina) effect. |

### Warehouse / Storage (0x4847_00xx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | C↔S | Warehouse save/load (`TRANS_WAREHOUSE` with binary item blob). |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | S→C | Open warehouse dialog. |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | S→C | Open item-mix dialog. |
| `smTRANSCODE_OPEN_COLLECT` | `0x4847004A` | S→C | Open item-collect dialog. |
| `smTRANSCODE_COLLECTMONEY` | `0x4847004B` | C→S | Collect money from storage. |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | S→C | Open aging/enhancement dialog. |
| `smTRANSCODE_OPEN_EVENTGIFT` | `0x4847004F` | S→C | Open event gift dialog. |

### Clan (0x4847_9xxx and 0x5032_0Cxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_EFFECT_CLANMGR` | `0x48479000` | S→C | Clan manager effect. |
| `smTRANSCODE_OPEN_CLANMENU` | `0x48478A00` | S→C | Open clan menu. |
| `smTRANSCODE_CLAN_SERVICE` | `0x50320C00` | C↔S | Clan service messages (join, leave, etc.). |
| `smTRANSCODE_CLAN_UPDATE` | `0x50320C10` | C→S | Client requests clan info update. |
| `smTRANSCODE_STARPOINT` | `0x48478A12` | C→S | Spend star points. |
| `smTRANSCODE_OPEN_STARPOINT` | `0x48478A10` | S→C | Open star point dialog. |
| `smTRANSCODE_GIVEMONEY` | `0x48478A16` | C→S | Give money to clan. |
| `smTRANSCODE_OPEN_GIVEMONEY` | `0x48478A14` | S→C | Open give-money dialog. |
| `smTRANSCODE_CLANMONEY` | `0x48478A18` | C→S | Clan fund transfer. |
| `smTRANSCODE_BLESSCASTLE_INFO` | `0x503220C0` | C↔S | Bless Castle siege status. |
| `smTRANSCODE_BLESSCASTLE_TAX` | `0x503220D0` | C→S | Query castle tax rate. |

### Monster / NPC (0x4847_003x–007x)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_OPENMONSTER` | `0x48470039` | C→S | Client requests to open (reveal/spawn) monsters in view. |
| `smTRANSCODE_WING_NPC` | `0x4847005D` | S→C | Wing quest NPC interaction. |
| `smTRANSCODE_MEDIA_NPC` | `0x4847005F` | S→C | Media/video NPC. |
| `smTRANSCODE_COMMAND_USER` | `0x4847005C` | C↔S | Generic command to nearby characters (`smTRANS_COMMAND_EX`). Used for event items, warp, resurrection, etc. |

### Record / Audit (0x4847_4xxx–8xxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_SET_BLACKLIST` | `0x48470033` | C→S (to DataServer) | Server forwards hack-detection event to DataServer via `RecordHackLogFile()`. WParam=error code. Also sent server-to-server in many anti-cheat checks across `OnSever.cpp`. All three BLACKLIST variants share a single `case` fall-through at `OnSever.cpp:24371-24377`: the handler casts the packet as `smTRANS_COMMAND` and calls `RecordHackLogFile(lpPlayInfo, lpTransCommand)`. |
| `smTRANSCODE_SET_BLACKLIST2` | `0x48478400` | C→S (to DataServer) | Blacklist variant 2 — identical server handler as SET_BLACKLIST (same fall-through case at `OnSever.cpp:24372`). Sent by client-side anti-cheat (not found sent by server in reviewed code). |
| `smTRANSCODE_SET_BLACKLIST3` | `0x48478500` | C→S (to DataServer) | Blacklist variant 3 — identical server handler as SET_BLACKLIST (same fall-through case at `OnSever.cpp:24373`). Sent by client-side anti-cheat (not found sent by server in reviewed code). |
| `smTRANSCODE_SET_ITEMCOPYLIST` | `0x48470034` | S→D | Suspected item-copy log. |
| `smTRANSCODE_FINDCRACK` | `0x48470036` | C→S | Client reports suspected crack/cheater list (`TRANS_FIND_CRACKER`, up to `FIND_CRACK_LIST_MAX=64` names). |
| `smTRANSCODE_FINDCRACK2` | `0x48470046` | C→S | Crack report variant 2. |
| `smTRANSCODE_MODULE_WARNIG` | `0x48470037` | C→S | Client module warning (unauthorized DLL detected). |
| `smTRANSCODE_BAD_PLAYER` | `0x48478600` | S→C | Server marks client as bad player. |
| `smTRANSCODE_HACKTRAP` | `0x50320A90` | C→S | HackTrap check result from client. |
| `smTRANSCODE_FUNCERROR` | `0x48478200` | C→S | Client function error report. |
| `smTRANSCODE_CLIENT_ERROR` | `0x48478900` | C→S | Client error report. |
| `smTRANSCODE_WARNING_CLIENT` | `0x50322060` | S→C | Server warns client. |
| `smTRANSCODE_REC_ADMIN_COMMAND` | `0x50322090` | C→S | Record of admin command. |

### Premium Items / Boosters (0x5032_003x)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_FORCEORB_DATA` | `0x50320030` | S→C | Force Orb premium item state. |
| `smTRANSCODE_PRIMEITEM_DATA` | `0x50320031` | S→C | Prime item (premium) state. |
| `smTRANSCODE_PRIMEITEM_DATA2` | `0x50320032` | S→C | Prime item state 2 (pluto: new items). |
| `smTRANSCODE_PRIMEITEM_DATA3` | `0x50320033` | S→C | Prime item state 3 (helper pet, vampiric cuspid EX, stamina reduce). |
| `smTRANSCODE_BOOSTER_DATA` | `0x50320034` | S→C | Instance booster (life/mana/stamina). |
| `smTRANSCODE_AGING_DATA` | `0x50320035` | S→C | Aging cheat item data. |
| `smTRANSCODE_PRIMEITEM_DATA4` | `0x50320036` | S→C | Prime item state 4 (vampiric EX variant). **CONFLICT: same value as `smTRANSCODE_SKILLDELAY_DATA` below.** |
| `smTRANSCODE_SKILLDELAY_DATA` | `0x50320036` | S→C | Skill delay item. **CONFLICT: same value as `smTRANSCODE_PRIMEITEM_DATA4` above.** (See gotchas section.) |
| `smTRANSCODE_PREMIUMITEM_INIT` | `0x50326004` | S→C | Initialize premium item cheats. |
| `smTRANSCODE_PCBANG_PET` | `0x484700B0` | S→C | PC-bang pet (Korea internet cafe pet). |
| `smTRANSCODE_PHENIX_PET` | `0x484700B1` | S→C | Phoenix/Roc pet (pluto). |
| `smTRANSCODE_HELP_PET` | `0x484700B2` | S→C | Helper pet. |
| `smTRANSCODE_EFFECT_PCBANGPET` | `0x48478AE0` | S→C | PC-bang pet visual effect. |
| `smTRANSCODE_GIFTBOX_MONEY` | `0x50326003` | S→C | Gift box money reward (pluto). |

### Server-to-Server Forwarding Wrappers (0x5032_01xx)

These packets are sent from the **game server to the client**, instructing the client to relay the inner payload to another server connection. The client dispatch is at `src/network/dispatch/netplay.cpp:3308`.

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_SEND_DATASERVER` | `0x50320100` | S→C→D | Client relays inner payload from `TRANS_SEND_DATASERVER.szBuff` to DataServer. |
| `smTRANSCODE_SEND_GAMESERVER` | `0x50320110` | S→C→G | Client relays to `smWsockServer`, `smWsockUserServer`, and `smWsockExtendServer`. |
| `smTRANSCODE_SEND_AREASERVER` | `0x50320120` | S→C→A | Client relays to area server socket (or game server as fallback). |
| `smTRANSCODE_SEND_AGAME_SERVER` | `0x50320130` | S→C→A+G | Client relays to area + main game server. Two-stage: sends to area server then separately to `smWsockServer`. |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA2` | `0x50320140` | S→C→A+G | Prime item variant 2 relay. |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA3` | `0x50320150` | S→C→A+G | Prime item variant 3 relay. |
| `smTRANSCODE_SEND_AGAME_PRIMEITEM_DATA4` | `0x50320160` | S→C→A+G | Prime item variant 4 relay. |

Server-side helpers that wrap these: `rsSendDataServer` (`src/server/OnSever.cpp:16182`), `rsSendGameServer` (line 16202), `rsSendAreaServer` (line 16222). All cap inner payload at 4096 bytes.

### Misc / UI (0x4847_8xxx and 0x5032_xxxx)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_CONT_OBJSERIAL` | `0x48478010` | C→S | Reconnect: resumes the session of serial WParam when LParam/SParam carry the key that session's client was sent and the address matches. |
| `smTRANSCODE_RECONNECT_KEY` | `0x48479030` | S→C | The session's random 64-bit reconnect key, sent when PLAYERINFO is accepted and after each reconnect; the client keeps it per server address. |
| `smTRANSCODE_FUNCTION_MEM2` | `0x48478300` | S→C | Server sends a `TRANS_FUNC_MEMORY` blob asking client to check a specific function's memory checksum. Variant 2 picks the function from `TRANS_CLIENT_FUNPOS::dwFuncValue[FuncCount-1]` (the last registered function). Client response: `smTRANSCODE_FUNCTON_RESULT` or `smTRANSCODE_FUNCTION_MEM2`. Server handler: `rsCompClientFuncMem()` (`src/server/ClientFuncPos.cpp:319`). Sender: `rsSendFuncMemToClient2()` (`src/server/ClientFuncPos.cpp:250`). |
| `smTRANSCODE_FUNCTION_MEM` | `0x50320420` | S→C | Server sends a `TRANS_FUNC_MEMORY` blob (from hardcoded `BCode_funcCheckMemSum[300]` bytes + random-length padding) for a randomly selected client function. `Param[0]` = target function address, `Param[1]` = expected length. Sender: `rsSendFuncMemToClient()` (`src/server/ClientFuncPos.cpp:213`). The server alternates between FUNCTION_MEM and FUNCTION_MEM2 on each `rsCheckClientFuncMem()` tick. |
| `smTRANSCODE_CLIENT_FUNCPOS` | `0x50320400` | C→S | Client sends function address table (`TRANS_CLIENT_FUNPOS`) containing up to `FuncCount` `{dwFunc, dwLen, dwChkSum}` entries. Server stores it via `rsRecvClientFuncPos()` in `ClientFuncPos[]` array (indexed by `ClientVersion`). Used during login at `OnSever.cpp:24909`. |
| `smTRANSCODE_GETCLIENT_FUNCPOS` | `0x50320410` | S→C | Server requests the client's function address table. Sent at login if no `TRANS_CLIENT_FUNPOS` record exists for the client's version (`OnSever.cpp:22669`). WParam = `lpPlayInfo->Client_Version`. |
| `smTRANSCODE_FUNCTON_RESULT` | `0x50320430` | C→S | Client reports a function memory checksum result. WParam = function address, EParam = computed checksum. Handler: `rsCompClientFuncMem()` (`src/server/ClientFuncPos.cpp:319`). Falls through same case as `FUNCTION_MEM2` at `OnSever.cpp:24914-24918`. |
| `smTRANSCODE_PROCESS_TIMEMAX` | `0x50320500` | C→S | Client reports max processing time (anti-speedhack). |
| `smTRANSCODE_DAMAGE_ENCODE_MEM` | `0x50322F00` | S→C | Damage packet encode key (injected machine code). |
| `smTRANSCODE_DAMAGE_ENCODE_MEM2` | `0x50322EC0` | S→C | Damage encode key variant 2. |
| `smTRANSCODE_PACKET_DYNFUNC` | `0x50323000` | S→C | Server sends a `TRANS_FUNC_MEMORY` blob containing raw x86 machine code. Client handler `RecvDynPacketModule()` (`src/game/combat/Damage.cpp:911`) copies the blob to a heap buffer and sets `fnEncodePacket = blob + Param[1]` and `fnDecodePacket = blob + Param[2]`, replacing the static packet encode/decode function pointers. This is the dynamic code-injection anti-tamper mechanism. In practice it is disabled: `Send2()` forces `fnEncodePacket = NULL` (`src/network/transport/smwsock.cpp:1605`, `//DRZ_EDIT`). |
| `smTRANSCODE_NETWORK_QUALITY` | `0x484700E0` | C→S | Client reports network quality metric. |
| `smTRANSCODE_YAHOO_MOTION` | `0x50320E10` | C→S | Emote/yahoo motion. |
| `smTRANSCODE_CHANGE_EVENT` | `0x50320F00` | S→C | Event-mode change. |
| `smTRANSCODE_COMIC_SKIN` | `0x50322070` | S→C | Comic costume skin. |
| `smTRANSCODE_QUEST_COMMAND` | `0x50320220` | C→S | Quest command (`TRANS_SEND_DATASERVER` wrapping quest code). |
| `smTRANSCODE_QUEST_MESSAGE` | `0x50320D00` | S→C | Quest status message. |
| `smTRANSCODE_CHECK_EXPMONEY` | `0x50320010` | C→S | Client reports exp/money totals for audit (64-byte `TRANS_TOTAL_EXPMONEY`, 64-bit EXP totals in `sSERVER_EXP`). |
| `smTRANSCODE_CHECK_EXPDATA` | `0x50320020` | Game server → client → data server | Game server's masked EXP total for the player (32-byte `TRANS_CHECK_EXPDATA`), relayed by the client inside `smTRANSCODE_SEND_DATASERVER`. |
| `smTRANSCODE_SOD_RESULT` | `0x50320900` | S→C | Seal of Darkness (SoD) match result (`TRANS_SOD_RESULT`). |
| `smTRANSCODE_SOD_RESULT2` | `0x50320901` | S→C | Real-time SoD result. |
| `smTRANSCODE_SOD_INFOMATION` | `0x503220B0` | S→C | SoD match information. |
| `smTRANSCODE_UPDATE_SERVER_PARAM` | `0x503220F0` | S→C | Server config parameter push. |
| `smTRANSCODE_USER_ID` | `0x50322100` | C→S | Client sends login user ID (for play-time billing, Vietnam). |
| `smTRANSCODE_AREA_SERVER_MAP` | `0x50324000` | S→C | Area server IP map (`TRANS_SEVER_MAP`). |
| `smTRANSCODE_PUBLIC_POLLING` | `0x50320A70` | C→S | Public polling vote (`smTRANS_COMMAND_POLLING`). |
| `smTRANSCODE_EXITINFO_URL` | `0x50320230` | S→C | Exit/info page URL. |
| `smTRANSCODE_EFFECT_FORCEORB` | `0x48479010` | S→C | Force Orb visual effect. |
| `smTRANSCODE_EFFECT_CURSE_QUEST` | `0x48479011` | S→C | Curse quest effect. |
| `smTRANSCODE_EFFECT_BLESS_SCORE` | `0x48479012` | S→C | Bless score effect. |
| `smTRANSCODE_EFFECT_KEEPSKILL` | `0x48479020` | S→C | Keep skill (continuous skill) effect. |

### Billing / OpenLive (0x3800_0000)

| Constant | Opcode | Direction | Description |
|---|---|---|---|
| `smTRANSCODE_OPENLIVE` | `0x38000000` | C→Login | OpenLive billing authentication packet (`_PACKET` struct). |

### Anti-Cheat Guards

| Constant | Opcode | Description |
|---|---|---|
| `smTRANSCODE_NSPRITE` | `0x50320600` | nSprite anti-cheat query from server. |
| `smTRANSCODE_NPROTECT` | `0x50320700` | nProtect GameGuard control. |
| `smTRANSCODE_GAMEGUARD_AUTH` | `0x50320710` | GameGuard authentication handshake (`smTRANS_COMMAND_DWORD`). |
| `smTRANSCODE_XTRAP_PACKET` | `0x48470300` | XTrap anti-cheat packet (v1 or v4). |
| `smTRANSCODE_XIGNCODE_PACKET` | `0x48470400` | XignCode packet (`XIGNCODE_PACKET`, 512-byte payload). |
| `smTRANSCODE_XIGNCODE_START` | `0x48470500` | XignCode start handshake. |

### Encoded-Packet Wrapper Opcodes

| Constant | Value | Description |
|---|---|---|
| `smTRANSCODE_ENCODE_PACKET` | `0x80010000` | Identifies a v1 encrypted wrapper (high 16 bits = `0x8001`). Used by `Send3()`. |
| `smTRANSCODE_ENCODE_PACKET2` | `0x90010000` | Identifies a v2 encrypted wrapper (high 16 bits = `0x9001`). Used by `Send2()`. |

---

## Key Structs

### Universal Packet Header
Every packet opens with `int size, code` at offset 0. This is not a dedicated struct; it is present in every `TRANS_*` / `sm*` struct by convention.

### `smTRANS_COMMAND` (`src/network/protocol/smPacket.h:983`)
```cpp
struct smTRANS_COMMAND {
    int size, code;
    int LParam, WParam, SParam, EParam;
};
```
Most control messages reuse this struct. `LParam`/`WParam`/`SParam`/`EParam` meaning is opcode-specific.

`smTRANS_COMMAND_EX` (`src/network/protocol/smPacket.h:1903`) adds `LxParam`, `WxParam`, `SxParam`, `ExParam`.

`smTRANS_COMMAND_DWORD` (`src/network/protocol/smPacket.h:1892`) uses `DWORD` fields instead of `int`.

### `rsPLAYPOS` (`src/network/protocol/smPacket.h:769`)
```cpp
struct rsPLAYPOS {
    DWORD Area;   // Low word = World code, High word = Area code
    int x, y, z; // Fixed-point coordinates (FLOATNS shift)
};
```

### `TRANS_PLAYPOS` (`src/network/protocol/smPacket.h:778`) — opcode `smTRANSCODE_POSITION`
```cpp
struct TRANS_PLAYPOS {
    int size, code;
    rsPLAYPOS rsPlayPos;
    short Hp[2];  // [0]=current, [1]=max
};
```
Sent by client every ~10 seconds as keepalive; server validates HP sanity and updates party.

### `TRANS_ATTACKDATA` (`src/network/protocol/smPacket.h:790`) — opcode `smTRANSCODE_ATTACKDATA`
```cpp
struct TRANS_ATTACKDATA {
    int size, code;
    DWORD dwDestObjectSerial; // attacking character serial
    DWORD dwTarObjectSerial;  // target character serial
    int x, y, z;              // position
    int AttackState;          // attribute flags
    int AttackSize;           // AoE radius
    int Power;                // damage power
    DWORD dwChkSum;           // general checksum
    short sRating[2];         // [0]=accuracy, [1]=attack rating
    DWORD dwDamageChkSum;     // verified via dm_GetDamgeChkSum_S2V()
};
```
Must arrive wrapped in an encrypted packet; unencrypted `ATTACKDATA` is silently dropped (`src/server/OnSever.cpp:21042`).

**IMPORTANT**: The field order in the source is `dwChkSum` before `sRating[2]` before `dwDamageChkSum` — different from the intuitive naming order.

### `TRANS_ATTACKDATA2` (`src/network/protocol/smPacket.h:806`) — opcode `smTRANSCODE_ATTACKDATA2`
This is a **completely different struct** from `TRANS_ATTACKDATA`, not an extension:
```cpp
struct TRANS_ATTACKDATA2 {
    int size, code;
    DWORD dwChkSum;
    DWORD dwDestObjectSerial;
    DWORD dwTarObjectSerial;
    int x, y, z;
    int AttackState;
    int AttackSize;
    short Power[2];       // min/max damage
    short Power2[2];      // additional damage
    short Critical[2];    // critical modifiers
    int SkillCode;
    DWORD dwTime;         // client timestamp
    int AttackCount;
    short MotionCount[2];
    DWORD dwWeaponCode;
    short Area[2];
    int Temp[4];
};
```

### `TRANS_SKIL_ATTACKDATA` (`src/network/protocol/smPacket.h:833`) — opcode `smTRANSCODE_SKIL_ATTACKDATA`
```cpp
struct TRANS_SKIL_ATTACKDATA {
    int size, code;
    DWORD dwDestObjectSerial;
    int x, y, z;
    int AttackState, AttackSize, Power;
    DWORD dwChkSum;
    int TargetCount;
    DWORD dwTarObjectSerial[42]; // SKIL_ATTACK_CHAR_MAX=42
};
```
`TRANS_SKIL_ATTACKDATA2` (`src/network/protocol/smPacket.h:849`) further adds `Power2[2]`, `Critical[2]`, `SkillCode`, `dwTime`, `MotionCount`, `dwWeaponCode`, `dwMainTargetObject`, and the same 42-element target array.

### `smPLAYDATA` (`src/network/protocol/smPacket.h:1753`) — opcodes `PLAYDATA1`/`TRANSPLAYDATA`
```cpp
struct smPLAYDATA {
    int size, code;
    DWORD dwObjectSerial;
    int x, y, z;
    short angle[4];      // [0–2]=xyz angle, [3]=action code
    DWORD frame;
    DWORD dwAutoCharCode; // auto-character (NPC) code
};
```
`smPLAYDATA2` (`src/network/protocol/smPacket.h:1767`) wraps `short BuffCount[2]` + `smPLAYBUFF PlayBuff[2]` + `DWORD dwTarget`.
`smPLAYDATA3` (`src/network/protocol/smPacket.h:1779`) uses 3 play buff frames.
`smPLAYBUFF` (`src/network/protocol/smPacket.h:1741`) adds `short wStickItems[4]` (equipped item IDs) and `DWORD dwTargetSerial`.

### `smTRANS_PLAYDATA` (`src/network/protocol/smPacket.h:1803`) — opcode `smTRANSCODE_TRANSPLAYDATA`

Richer motion-state update used by the server when per-character state beyond position must accompany movement.  Struct definition confirmed at `src/network/protocol/smPacket.h:1803–1819`.

**Fixed header fields** (all present in every packet):

| Offset | Field | Type | Meaning |
|--------|-------|------|---------|
| 0 | `size` | `int` | Total byte length of this packet (includes header) |
| 4 | `code` | `int` | Always `smTRANSCODE_TRANSPLAYDATA` (`0x48470013`) |
| 8 | `dwObjectSerial` | `DWORD` | Unique object serial of the character being described (`smPacket.h:1808`) |
| 12 | `dwTarget` | `DWORD` | Serial of the character's current target; `0` if none (`smPacket.h:1809`) |
| 16 | `PlayBuffCnt` | `int` | Number of `smTRANS_PLAYBUFF` entries that follow in the variable section (`smPacket.h:1811`) |
| 20 | `StartPosi` | `int` | Ring-buffer start index into the character's play-buff array (`smPacket.h:1812`) |
| 24 | `Hp[2]` | `short[2]` | `[0]` = current HP, `[1]` = maximum HP (`smPacket.h:1814`) |
| 28 | `dwAutoCharCode` | `DWORD` | Auto-character (NPC/monster) model code; `0` for player characters (`smPacket.h:1815`) |
| 32 | `wArea[2]` | `short[2]` | Area code `[0]` = low word, `[1]` = high word (replaces former `int Etc2`) (`smPacket.h:1816`) |
| 36 | `bUpdateInfo[4]` | `BYTE[4]` | Stat update counter array; non-zero byte index signals which stat category was updated (`smPacket.h:1817`) |
| 40 | `bEventInfo[4]` | `BYTE[4]` | Per-slot event notifications (indices defined by `TRANS_PLAYDATA_EVENT_*` constants at `smPacket.h:1797–1800`): `[0]` = level-up (`TRANS_PLAYDATA_EVENT_LEVEL`), `[1]` = potion use (`TRANS_PLAYDATA_EVENT_POTION`), `[2]` = skill use (`TRANS_PLAYDATA_EVENT_SKIL`), `[3]` = extended event (`TRANS_PLAYDATA_EVENT_EXT`) (`smPacket.h:1818`) |

**Variable-length section** (immediately follows the 44-byte fixed header):

`PlayBuffCnt` consecutive `smTRANS_PLAYBUFF` entries (`src/network/protocol/smPacket.h:1792–1795`):

```cpp
struct smTRANS_PLAYBUFF {   // src/network/protocol/smPacket.h:1792
    int         BuffCount;  // ring-buffer index of this frame
    smPLAYBUFF  PlayBuff;   // position + angle + stick items + target
};
```

Each `smPLAYBUFF` (`src/network/protocol/smPacket.h:1741–1748`) contains:

| Field | Type | Meaning |
|-------|------|---------|
| `x, y, z` | `int` | World coordinates |
| `frame` | `DWORD` | Animation frame identifier; `smPLAYBUFF_FRAME_NONE (0xFFFF0000)` = no frame |
| `angle[4]` | `short[4]` | `[0–2]` = XYZ angle, `[3]` = action code |
| `wStickItems[4]` | `short[4]` | Currently equipped item IDs: `[0]`=Body, `[1]`=Left hand, `[2]`=Right hand, `[3]`=Skill slot |
| `dwTargetSerial` | `DWORD` | Object serial of the current attack/action target |

### `smPLAYDATA_GROUP` (`src/network/protocol/smPacket.h:1727`) — opcode `smTRANSCODE_PLAYDATAGROUP`
```cpp
struct smPLAYDATA_GROUP {
    int size, code;
    int PlayDataCnt;      // number of per-character play-data blobs that follow
    DWORD dwSendCode;     // high bit (0x80000000) set by server; low 24 bits = SendPlayGroupCount
};
```

Wire layout after the 16-byte `smPLAYDATA_GROUP` header:
```
[smPLAYDATA_GROUP header]  // 16 bytes
[blob_0]                   // variable: one of smPLAYDATA / smPLAYDATA2 / smPLAYDATA3 / smTRANS_PLAYDATA
[blob_1]                   // ...
...
[blob_N-1]
[smTRANS_COMMAND]          // optional — only appended for in-band field events (BABEL, BELSS_CASTLE, PK_FIELD)
```

Each blob starts with `int size, int code`. The client reads exactly `PlayDataCnt` blobs, advancing by `((smPLAYDATA*)ptr)->size` each step (`src/network/dispatch/netplay.cpp:1751-1803`). Blob opcode determines the struct type (`smTRANSCODE_PLAYDATA1/2/3` or `smTRANSCODE_TRANSPLAYDATA`). If the packet ends with a `smTRANS_COMMAND` bearing code `smTRANSCODE_PLAY_COMMAND`, it delivers an in-band field event; `WParam` must equal the local player's `dwObjectSerial` for the command to be accepted.

### `TRANS_CHATMESSAGE` (`src/network/protocol/smPacket.h:1718`) — opcode `smTRANSCODE_CHATMESSAGE`
```cpp
struct TRANS_CHATMESSAGE {
    int size, code;
    DWORD dwIP;
    DWORD dwObjectSerial;
    char szMessage[256];
};
```

### `smTRNAS_PLAYERINFO` (`src/network/protocol/smPacket.h:1863`) — opcode `smTRANSCODE_PLAYERINFO`
```cpp
struct smTRNAS_PLAYERINFO {
    int size, code;
    smCHAR_INFO smCharInfo;
    DWORD dwObjectSerial;
    int x, y, z;
    int ax, ay, az;  // angle
    int state;
};
```

### `smTRNAS_PLAYERINFO_QUICK` (`src/network/protocol/smPacket.h:1877`) — opcode `smTRANSCODE_PLAYERINFO_Q`
Same fields but `smCHAR_INFO` is placed **after** position/angle (not before). Server uses `rsSendPlayerInfoQuick` by default (non-admin), `rsSendPlayerInfo` for admins.

### `TRANS_ITEMINFO` (`src/network/protocol/smPacket.h:2033`) — opcode `smTRANSCODE_PUTITEM`
```cpp
struct TRANS_ITEMINFO {
    int size, code;
    sITEMINFO Item;        // full item definition
    int x, y, z;           // ground position
    DWORD dwSeCode[4];     // security codes used for GETITEM verification
};
```

### `TRANS_TRADEITEMS` (`src/network/protocol/smPacket.h:2174`) — opcode `smTRANSCODE_TRADEITEMS`
```cpp
struct TRANS_TRADEITEMS {
    int size, code;
    DWORD dwSender;
    DWORD dwRecver;
    DWORD dwSum;
    DWORD Temp[4];
    BYTE TradeBuff[TRANS_TRADE_BUFF_SIZE]; // 4000 bytes
};
```
Max body `TRANS_TRADE_BUFF_SIZE = 4000` bytes. Must fit within the 4096 transport limit.

### `TRANS_TRADE_ITEMKEY` (`src/network/protocol/smPacket.h:2112`) — opcode `smTRANSCODE_TRADE_ITEMKEY`
```cpp
struct TRANS_TRADE_ITEMKEY {
    int size, code;
    DWORD dwSender;
    DWORD dwRecver;
    DWORD dwSum;
    DWORD dwItemCode[_MAX_TRADE_ITEM];   // up to 20 items
    DWORD dwItemKey[_MAX_TRADE_ITEM];
    DWORD dwItemSum[_MAX_TRADE_ITEM];
    int Money;
};
```

### `TRANS_WAREHOUSE` (`src/network/protocol/smPacket.h:2364`) — opcode `smTRANSCODE_WAREHOUSE`
```cpp
struct TRANS_WAREHOUSE {
    int size, code;
    DWORD dwChkSum;
    WORD wVersion[2];
    int WareHouseMoney;
    int UserMoney;
    DWORD dwTemp[5];
    int DataSize;
    BYTE Data[sizeof(sITEM)*100 + 256]; // up to 100 items
};
```

### `TRANS_SERVER_LIST` (`src/network/protocol/smPacket.h:2394`) — opcode `smTRANSCODE_SERVER_INFO`
Carries `dwServerTime_t`, `ClanTicket`, `ClanServerCount`, `ServerCount`, and up to `TRANS_SERVER_MAX=8` entries of `_TRANS_SERVER_INFO` (name, three IP strings, three ports, connection state).

### `smCHAR_INFO` (`src/network/protocol/smPacket.h:644`)
Large character state snapshot. Key fields:
- `char szName[32]`, `char szModelName[64]`, `char szModelName2[60]`, `DWORD ModelNameCode2`
- `DWORD dwObjectSerial`
- `int ClassClan`, `int State` (see `smCHAR_STATE_*` constants)
- Stats: `DWORD JOB_CODE`, `int Level`, `int Strength`, `int Spirit`, `int Talent`, `int Dexterity`, `int Health`
- Combat: `int Accuracy`, `int Attack_Rating`, `int Attack_Damage[2]`, `int Attack_Speed`, `int Shooting_Range`, `int Critical_Hit`, `int Defence`, `int Chance_Block`, `int Absorption`, `int Move_Speed`, `int Sight`
- `short Weight[2]`, `short Resistance[8]`, `short Attack_Resistance[8]`
- `short Life[2]`, `short Mana[2]`, `short Stamina[2]`
- Regen: `float Life_Regen`, `float Mana_Regen`, `float Stamina_Regen`
- `int Exp`, `int Next_Exp`, `int Money`
- `DWORD RefomCode`, `DWORD ChangeJob`, `DWORD JobBitMask`
- `WORD wPlayerKilling[2]`, `WORD wPlayClass[2]`
- Security: `DWORD dwLoginServerIP`, `DWORD dwLoginServerSafeKey`
- `WORD wVersion[2]`

`smCHAR_INFO_QUICK_SIZE = 192` bytes — only this prefix is sent in quick playerinfo. `smCHAR_INFO_QUICK_SIZE2 = 352` bytes for a larger subset.

### `rsPLAYINFO` (`src/network/protocol/smPacket.h:1094`)
Per-connection server-side session object. Key protocol-relevant fields:
- `char szID[32]`, `char szName[32]`
- `int TransInfoFlag` — `TRUE` after initial character data loaded; before this, most game packets are ignored.
- `DWORD dwDecPacketCode` — non-zero = per-session `ENCODE_PACKET2` key (high 16 bits = key namespace, embedded XOR values derived by `rsProcessSafePacket` in `src/server/Svr_Damge.cpp`).
- `BYTE bPacketXor[2]` — `[0]=bEncXor` (encrypt), `[1]=bDecXor` (decrypt) for ENCODE_PACKET2.
- `DWORD dwDecPacketTime`, `DWORD dwDecPacketTime2` — key validity window (expires after 60 seconds if `CrazyPacketMode` enabled).
- `char srPlayBuff[srPLAYBUFF_MAX+1][TRANS_BUFF_SIZE]` — outbound play data ring buffer (5 slots × 4096 bytes).
- `smWINSOCK *lpsmSock` — pointer to the owning socket.
- `DWORD dwObjectSerial` — confirmed once `smTRANSCODE_PLAYERINFO` is processed.
- `int UserPacketLoop`, `int dwPacketAttackCount` — rate-limit tracking (>251 packets / 5s → disconnect).
- Skill state: numerous `DWORD dwSkill_*_Time` and `int dwSkill_*_Param` fields for active buff tracking (Automation, Maximize, HolyBody, Vanish, Berserker, etc.).
- `smCHAR_INFO smCharInfo` — embedded copy of the character info.
- Party: `rsPLAYINFO *lpPartyMaster`, `rsPLAYINFO *lpPartyPlayers[PARTY_PLAYER_MAX]`, etc.
- `DWORD dwClanCode` — current clan.
- `int AdminMode`, `int HideMode`, `int AdminIP`.

### `rsSERVER_CONFIG` (`src/network/protocol/smPacket.h:2434`)
Loaded from server config file. Key networking fields:
- `DWORD ConnectUserMax` — maximum allowed concurrent connections.
- `int CheckProtect` — nProtect enable flag.
- `int CrazyPacketMode` — if set, the server rotates/re-derives the per-session encode code periodically (`src/server/OnSever.cpp:8495`).
- `DWORD DisableIP[DISABLE_IP_MAX][2]` / `EnableIP[ENABLE_IP_MAX][2]` / `AdminIP[ADMIN_IP_MAX][2]` — IP range filters.
- `char szClanServerIP[CLAN_SERVER_MAX][20]` / `ClanServerPort[CLAN_SERVER_MAX]`.
- `char szLinkServerIP[32]`.
- `TRANS_SEVER_MAP AreaServer` — area server IP table (up to `SERVER_MAP_MAX=64` IPs).
- `int GameGuard_Auth` — enables per-session GameGuard challenge.
- `int ClientFuncCheckMode` — enables client function-address scanning.
- `int DisableThrowItem` — prevents item dropping.

---

## Encryption / Encoding

### Overview

Two wrappers exist. The server knows which wrapper is in use by checking the high 16 bits of the received packet's second DWORD:
- `dwPacketCode = IPData[1] & 0xFFFF0000`
- If `dwPacketCode == smTRANSCODE_ENCODE_PACKET` (`0x80010000`) → v1
- If `dwPacketCode == lpPlayInfo->dwDecPacketCode` (some `0x9???0000` value) → v2

### `smTRANSCODE_ENCODE_PACKET` (`0x80010000`) — v1 cipher

Used by `smWINSOCK::Send3()` (`src/network/transport/smwsock.cpp:1631`). The encoded wire packet is 8 bytes longer than the original:

```
Wire layout (indices are 4-byte DWORD slots):
[0] DWORD  total_size    = original_size + 8
[1] DWORD  key_checksum  = (dwKey & 0xFFFF0000) | wTotal  (high16=opcode bits, low16=plaintext sum)
[2] DWORD  sKey          = (dwKey << 16) | (PacketCnt & 0xFFFF)
[8..n]    BYTE ciphertext[]   (offset from wire start)
```

`Send3` computes `dwKey` as:
```c
dwKey = ((client_ip_addr << 8) & 0xFFFF) | (rand() % 255) | smTRANSCODE_ENCODE_PACKET;
```
So `dwKey & 0xFFFF0000` will be the high 16 bits of `smTRANSCODE_ENCODE_PACKET`.

Cipher algorithm (`src/network/transport/smwsock.cpp:2645`):
```c
sKey  = (dwKey << 16) | (PacketCnt & 0xFFFF)
rKey  = sKey >> 4 + len
bNear = (BYTE)(PacketCnt + dwKey)
for each byte at plaintext offset [4..len-1]:
    ciphertext = plaintext XOR (BYTE)rKey XOR bNear
    rKey += cnt * (cnt >> 1)
#ifdef _PACKET_PASS_XOR   // not defined anywhere in the source tree; the entire
                          // zEncodePacket/zDecodePacket pair that used this define
                          // (with hardcoded value 0x33) is in a /* */ comment block
                          // at src/network/transport/smwsock.cpp:2811-2944 and is never compiled.
    bNear = ciphertext XOR 0x33
#else
    bNear = ciphertext   // ← active path in all builds
#endif
wTotal += plaintext_byte   // accumulate for checksum
```

The receiver (`DecodePacket`, `src/network/transport/smwsock.cpp:2677`) inverts this and validates the 16-bit checksum (`lpPacket[1] & 0xFFFF`).

### `smTRANSCODE_ENCODE_PACKET2` (`0x90010000`) — v2 cipher

Used by `smWINSOCK::Send2()` (`src/network/transport/smwsock.cpp:1589`). The algorithm is identical to v1 except:
- `dwKey |= smTRANSCODE_ENCODE_PACKET` is applied inside `EncodePacket2` before building `sKey`, making the high-word of wire `sKey` encode as `0x8001xxxx`.
- The `bNear` feedback term uses `bEncXor` (a per-session byte): `bNear = ciphertext XOR bEncXor`.
- `bEncXor` is stored in `smWINSOCK::bEncXor`; the receiver uses `smWINSOCK::bDecXor` in `DecodePacket2`.

The per-session key for ENCODE_PACKET2 is derived and installed by `rsProcessSafePacket()` in `src/server/Svr_Damge.cpp` (called from the server at `src/server/OnSever.cpp:22699` during character login). The derivation:
```c
// Constants defined locally in src/server/Svr_Damge.cpp:5685-5687:
//   PACKET_SAFE_CODE   = 704
//   PACKET_SAFE_SHIFT1 = 2
//   PACKET_SAFE_SHIFT2 = 3
dwChkSum  = GetSpeedSum(lpPlayInfo->szName);
dwObjSum  = (lpPlayInfo->dwObjectSerial + 704) * dwChkSum;
dwEncPacketCode = (dwObjSum ^ dwChkSum) & 0x0FFF0000;
dwEncPacketCode |= smTRANSCODE_ENCODE_PACKET2;  // high bits = 0x90xx0000
bEncXor  = (BYTE)(dwObjSum ^ (dwChkSum >> 2)) & 0x7F;
bDecXor  = (BYTE)((dwObjSum >> 3) ^ dwChkSum) & 0x7F;
```
The key is then stored in `rsPLAYINFO::dwDecPacketCode` and both sockets' XOR bytes.

`rsCompareSafePacket()` (`src/server/Svr_Damge.cpp:5730`) is called during `RecvMessage` (`OnSever.cpp:21040`) when an `0x9xxx0000` packet arrives before `dwDecPacketCode` is officially set — it re-derives the expected code and auto-accepts it if it matches.

**Note on `Send2` vs `Send3`**: `Send2()` uses `EncodePacket2` (v2, per-session XOR). `Send3()` uses `EncodePacket` (v1, static). In production, `DRZ_EDIT` forces `fnEncodePacket = NULL` in `Send2()`, always taking the `EncodePacket2` branch.

### The x86 Machine-Code Blob

`smwsock_EncodePacket_AsmCode[ENC_PACKET_ASM_SIZE]` (`ENC_PACKET_ASM_SIZE = 0x150 = 336` bytes) at `src/network/transport/smwsock.cpp:2826` is a hardcoded x86 machine-code buffer containing both an encode and a decode function. Defined only when `_W_SERVER` is set (server builds). On the client, the array is zero-filled (`src/network/transport/smwsock.cpp:2856`). The server can dynamically set `fnEncodePacket` / `fnDecodePacket` function pointers to point into this blob (offsets `POS_ENC_START=0x0`, `POS_DEC_START=0xA0`). The blob implements a variant of the v1 algorithm with XOR value `0x33` (analogous to a hardcoded `_PACKET_PASS_XOR=0x33`). This anti-tamper mechanism is currently disabled in practice — both pointers are set to NULL in `Send2()`.

### Damage Packet Encoding

Separately from session-level encryption, attack data packets have per-packet integrity via `dm_GetDamgeChkSum` / `dm_GetDamgeChkSum_S2V` (`src/game/combat/Damage.cpp`). When `_USE_DYNAMIC_ENCODE` is defined (currently commented out in `NetType.h` — `DRZ_EDIT` note), the server can inject a custom encode/decode function via `smTRANSCODE_DAMAGE_ENCODE_MEM` / `DAMAGE_ENCODE_MEM2` packets (function pointers `fnEncodeDamagePacket`, `fnDecodeDamagePacket` in `src/game/combat/damage.h`). Without the define, `dm_DecodePacket` is called and `dwDamageChkSum` is verified against `dm_GetDamgeChkSum_S2V`.

---

## Server-Side Packet Dispatch

**Entry point:** `int RecvMessage(smTHREADSOCK *SockInfo)` at `src/server/OnSever.cpp:20927`.

1. Retrieve `lpPlayInfo = (rsPLAYINFO *)lpsmSock->ExtData1` (pointer to per-session state).
2. **Rate limit:** count packets in a 5s window (`dwPacketAttackCount`); if `>251` → disconnect and log (`src/server/OnSever.cpp:20980`).
3. **Encryption check** (`src/server/OnSever.cpp:21004`): extract high 16 bits of `IPData[1]`. If equals `smTRANSCODE_ENCODE_PACKET` or matches `lpPlayInfo->dwDecPacketCode`, call `DecodePacket()` or `DecodePacket2()`. Bad checksum → `goto quit`.
4. **Replay protection:** `CheckEncRecvPacket(cnt)` compares the 16-bit packet counter against a ring of `ENC_PACKET_REC_MAX=16` recent values; duplicates → `goto quit`.
5. **Unencrypted required check (`src/server/OnSever.cpp:21042`):** If packet is NOT wrapped, opcodes `ATTACKDATA`, `THROWITEM`, `TRADE_ITEMKEY`, `TRADE_READYITEM` → `goto quit`.
6. **`switch(dwTransCode)`** at `src/server/OnSever.cpp:21066`.

Under `_DEBUG` (defined when `_WINMODE_DEBUG` is set), each packet is logged as `"Recv %s (%x)"` via `GetTranscodeNameByOpcode()` (`src/network/protocol/TranscodeNames.cpp`, called from `OnSever.cpp:20754` and `netplay.cpp:1539`). The table keeps its own copy of the opcode constants rather than including `smPacket.h`; unknown codes return `"UNKNOW_TRANSCODE"`.

---

## Client-Side Packet Dispatch

**Entry point:** `rsTRANS_SERVER::RecvMessage(smTHREADSOCK *pData)` at `src/network/dispatch/netplay.cpp:1482`.

1. If `MessageLoading` (game is loading), buffer the packet in `RecvDataQue` ring buffer (except movement/attack which are discarded).
2. Decrypt if `high16 == ENCODE_PACKET` or `ENCODE_PACKET2`.
3. Verify replay counter.
4. **Special drop**: If packet is NOT encrypted and the opcode is `smTRANSCODE_PUTITEM` or `smTRANSCODE_ADDEXP`, return `FALSE` immediately (`src/network/dispatch/netplay.cpp:1618`). This prevents fake item/exp injection.
5. Snapshot `smCHAR_INFO` before processing (so it can be restored on hack detection).
6. **`switch(IPData[1])`** dispatches all client-facing opcodes.

Under `_DEBUG`, each packet is logged as `"Recv %s (%x) %d"` (`netplay.cpp:1624`).

---

## Connection Lifecycle

```
Client                                  Game Server
  |                                         |
  |-- TCP connect (port 10003/10009/etc) -->|
  |-- ID_GETUSERINFO (szId, szName) ------->|  rsLogAccount() validates DB
  |<-- FAILCONNECT (on error) --------------|
  |<-- VERSION (build number) --------------|
  |-- RECORDDATA / INSRECORDDATA ---------->|  character record exchange
  |<-- RECORDDATA (char data) --------------|
  |-- PLAYERINFO (smCHAR_INFO) ------------>|  character loaded
  |<-- RECONNECT_KEY ----------------------|  session key for CONT_OBJSERIAL
  |<-- CONNECTED (dwObjectSerial, time) ---|  TransInfoFlag = TRUE
  |<-- AREA_SERVER_MAP (optional) ---------|  area server IPs
  |   [rsProcessSafePacket called here] -->|  server derives ENCODE_PACKET2 key
  |<-- DAMAGE_ENCODE_MEM (optional) -------|  inject damage encode function
  |
  ... gameplay ...
  |
  |-- POSITION (every ~10s) -------------->|  keepalive + HP
  |<-- PLAYDATAGROUP (30Hz) --------------|  other characters' motion
  |-- ATTACKDATA (encrypted) ------------>|  combat
  |<-- ATTACK_DAMAGE ----------------------|  damage result
  |-- CHATMESSAGE ------------------------>|  chat
  |<-- CHATMESSAGE (broadcast) ------------|
  |
  |<-- CLOSECLIENT ------------------------|  server-initiated disconnect
```

**Login to DataServer (separate connection):** The client maintains `smWsockDataServer` (pointer in `src/network/dispatch/netplay.cpp`). Item pickup confirmations (`GETITEM`), save requests, premium item data, etc. are sent directly to the DataServer. The game server bridges via `smTRANSCODE_SEND_DATASERVER` wrappers when it needs to forward a message to the DataServer on behalf of the client.

---

## Item Authentication (Form Codes)

`src/app/config/NetType.h` defines three feature flags controlling item integrity:

- `_NEW_ITEM_FORMCODE_` — always enabled; basic integrity via `CheckItemForm()` at `src/game/world/playsub.cpp:4211` (server) and `4260` (client).
- `_NEW_ITEM_FORMCODE2` — complex cryptographic auth for Chinese/English servers.
- `_NEW_ITEM_FORMCODE3` — hybrid encryption for Thai/Japanese.

`CheckItemForm(sITEMINFO *lpItemInfo)` computes `rsGetItemForm_Server(lpItemInfo)` (a polynomial roll over item stat bytes, defined at `src/game/world/playsub.cpp:3908`) and compares against `lpItemInfo->ItemHeader.dwTime`. For gold/coin items it uses `GetRefromItemCode()` (line 3610) against `ItemHeader.dwChkSum`.

When an item is picked up (opcode `PUTITEM`), the client sends `GETITEM` with `dwSeCode[0..3]` security codes that the server validates before crediting the item to the character's inventory.

---

## nProtect GameGuard Integration

When `_npGAME_GUARD_AUTH` is defined, `rsPLAYINFO` embeds a `CCSAuth csa` instance (`src/nProtect/CSAuth.h`) and `npGAME_GUARD_AUTH_INFO npGameGuard`. The server sends `smTRANSCODE_GAMEGUARD_AUTH` (`smTRANS_COMMAND_DWORD`) challenges; the client must respond within the auth window (`Auth_Count`, `Auth_Retry`). Controlled by `rsSERVER_CONFIG::GameGuard_Auth`.

---

## XTrap / XignCode Integration

Two anti-cheat guards beyond GameGuard:

**XTrap v1** (`_xTrap_GUARD`):
- `smTRANSCODE_XTRAP_PACKET` = `0x48470300`
- `smXTRAP_COMMAND_LOGIN` = `0x00001000`, `smXTRAP_COMMAND_SECURITY` = `0x00001010`
- Key exchange uses `smTRANS_XTRAP_ADDR` (struct with 528-byte `Addr[]`) → server responds with `smTRANS_XTRAP_SECURITY` (1088-byte `serialkey[]`).

**XTrap v4** (`_XTRAP_GUARD_4_`): Same opcode `0x48470300` but payload is `XTRAP_CC4_BUFFERSIZE_COMMUNICATION_BASE`-sized.

**XignCode** (`_XIGNCODE_CLIENT` / `_XIGNCODE_SERVER`):
- `smTRANSCODE_XIGNCODE_START` = `0x48470500`
- `smTRANSCODE_XIGNCODE_PACKET` = `0x48470400`
- `XIGNCODE_PACKET` carries a `BYTE data[512]` opaque blob.
- Server-side state tracked in `rsPLAYINFO::Xigncode_tempdata` (`XIGNCODE_TempData`).

---

## Gotchas & Non-Obvious Conventions

1. **Opcode 0x50320036 is defined TWICE** (`src/network/protocol/smPacket.h:270` and `src/network/protocol/smPacket.h:279`): Both `smTRANSCODE_PRIMEITEM_DATA4` and `smTRANSCODE_SKILLDELAY_DATA` map to `0x50320036`. In C, the preprocessor `#define` simply replaces the text; both names resolve to `0x50320036` in any `switch` statement, causing a duplicate-case error or silently preferring one. The `PRIMEITEM_DATA4` case in `OnSever.cpp` is commented out (`src/server/OnSever.cpp:25659`: `// case smTRANSCODE_PRIMEITEM_DATA4:`); the active case is `smTRANSCODE_SKILLDELAY_DATA` at `OnSever.cpp:25642`. This is a copy-paste error in the original code.

2. **`SEND_DATASERVER` / `SEND_GAMESERVER` relay pattern:** The server sends a wrapper packet to the **client** instructing the client to relay an inner packet to another server connection. The inner packet is in `TRANS_SEND_DATASERVER::szBuff` (1024-byte field). This exists because the server process may not have a direct persistent socket to all DataServer/AreaServer connections for that session. Client dispatch: `src/network/dispatch/netplay.cpp:3308`.

3. **`smTRANSCODE_PUTITEM` and `smTRANSCODE_ADDEXP` rejected when not encrypted** (`src/network/dispatch/netplay.cpp:1618`): if these opcodes arrive without valid decryption on the client side, they are silently dropped (`return FALSE`). This prevents cheaters from injecting fake item/XP grants.

4. **`ATTACKDATA` and `THROWITEM` and `TRADE_ITEMKEY` and `TRADE_READYITEM` rejected when not encrypted on the server** (`src/server/OnSever.cpp:21042`): analogous server-side guard.

5. **`smCHAR_STATE_USER = 0x80`, `smCHAR_STATE_ENEMY = 1`, `smCHAR_STATE_NPC = 0`** (`src/network/protocol/smPacket.h:500-502`): the `State` field in `smCHAR_INFO` determines whether a character is a player, monster, or NPC. All packet dispatch branches check this to route AI vs. player logic.

6. **`PLAYDATAGROUP` ends with inline `smTRANS_COMMAND`** with code `smTRANSCODE_PLAY_COMMAND`. The `WParam` must equal the local player's `dwObjectSerial` for the command to be processed. This is the in-band event delivery mechanism for field transitions (Babel, Bless Castle, PK field, Kelvezu).

7. **Thread safety:** The server uses `EnterCriticalSection(&cSerSection)` at the start of every `RecvMessage()` call (`OnSever.cpp:20971`). The client uses `cSection` inside `rsTRANS_SERVER::RecvMessageQue()`. There is also `cDrawSection` and `smEnterTextureCriticalSection()` when modifying the scene graph from packet handlers.

8. **`_WINMODE_DEBUG` / `_DEBUG_SOCKET`** (both defined by default in `src/app/config/NetType.h`): enables extra logging of packet opcodes via `Utils_Log(LOG_DEBUG, ...)` before the dispatch switch in both server (`OnSever.cpp:21063`) and client (`netplay.cpp:1624`). The format is `"Recv %s (%x)"` / `"Recv %s (%x) %d"` where `%s` comes from `GetTranscodeNameByOpcode()`.

9. **Connection multiplexing:** The client holds up to four concurrent server connections — `smWsockServer`, `smWsockDataServer`, `smWsockUserServer`, `smWsockExtendServer`. `PLAY_SERVER_CODE_MAIN=1`, `PLAY_SERVER_CODE_USER=2`, `PLAY_SERVER_CODE_EXTEND=3`, `PLAY_SERVER_CODE_AREA1=11`, `PLAY_SERVER_CODE_AREA2=12` tag received play data to the correct `smCHAR::ServerCode`.

10. **Packet send queue:** `smWINSOCK::Send()` buffers into `PacketSendQue` ring (server: `CONNECTMAX=1024`; client: `CONNECTMAX=64`). `smWINSOCK::Send2()` uses v2 encryption (ENCODE_PACKET2). `smWINSOCK::Send3()` uses v1 encryption (ENCODE_PACKET).

11. **Buffer overflow footgun in `TRANS_SEND_DATASERVER`:** `TRANS_SEND_DATASERVER::szBuff` is declared as `char szBuff[1024]` (`src/network/protocol/smPacket.h:2238`), yet `rsSendDataServer()` (`src/server/OnSever.cpp:16192`) rejects only payloads `> 4096` bytes and then does `memcpy(TransSendDataServer.szBuff, szData, size)`. Any `size` between 1025 and 4096 silently overflows the 1024-byte field — a stack buffer overflow in the local `TRANS_SEND_DATASERVER TransSendDataServer` variable. The same overflow exists in `rsSendGameServer` and `rsSendAreaServer` (lines 16202, 16222). `TRANS_TRADEITEMS.TradeBuff` is 4000 bytes and must fit within the 4096 transport limit. `TRANS_WAREHOUSE.Data` can be up to `sizeof(sITEM)*100 + 256` bytes.

12. **P2P `PLAYLIST` / `IPLIST` dead code:** The entire player-to-player direct-connect flow (`smTRANSCODE_PLAYLIST` handler at `src/network/dispatch/netplay.cpp:1642`) is wrapped in a `/* ... */` block comment. It was never production-enabled in this codebase.

13. **`smTRANSCODE_KELVEZU` (`smCOMMAND_PLAY_KELVEZU=0x230`):** The constant is defined in `src/network/protocol/smPacket.h:527`. Both the server send path (`OnSever.cpp:9935-9947`) and the client receive handler (`netplay.cpp:1820-1826`) are wrapped in `/* */` block comments and are never compiled. The feature was planned (sets `dwKelvezuPlayTime` and `KelvezuPlayField`) but shipped disabled.

14. **`TRANS_ATTACKDATA` field order gotcha**: The fields in the source are `dwChkSum` then `sRating[2]` then `dwDamageChkSum` — not in the order one might intuit from names. Any code reading this struct by offset must use the struct definition directly.

15. **`EncodePacket2` internally OR's `smTRANSCODE_ENCODE_PACKET` into `dwKey`** (`src/network/transport/smwsock.cpp:2737`): so even though `Send2()` ultimately sends packets tagged as `ENCODE_PACKET2` at the session level, the sKey word embedded in the wire packet will have the `0x8001` prefix (because `smTRANSCODE_ENCODE_PACKET = 0x80010000` is OR'd into dwKey before left-shifting). The outer opcode remains `0x9xxx0000` from `dwDecPacketCode`.

---

## `smCOMMAND_USER_*` Constants

Special command codes used as `WParam`/`LParam` in `smTRANS_COMMAND` for `smTRANSCODE_COMMAND_USER` packets (`src/network/protocol/smPacket.h:516`):

| Constant | Value | Meaning |
|---|---|---|
| `smCOMMNAD_USER_WARP` | `0x100` | Warp via item/event. |
| `smCOMMNAD_USER_AGINGUP` | `0x110` | Aging-up item effect. |
| `smCOMMNAD_USER_HOLY_INCANTATION` | `0x120` | Holy Incantation skill. |
| `smCOMMNAD_USER_RESURRECTION` | `0x130` | Resurrection. |
| `smCOMMNAD_USER_FORCEORB` | `0x140` | Force Orb activation. |
| `smCOMMNAD_USER_VALENTO` | `0x150` | Valento (Valentine event). |
| `smCOMMNAD_USER_FIREFLOWER` | `0x160` | Fire Flower event item. `LParam` indexes the 20⁴ firework table (`GetTableNum`, 0..159 999; other values yield `0xFFFFFFFF`); each of its four bytes selects a `TableFireCracker` entry, and bytes outside 0..19 launch no firework. |

`smCOMMAND_PLAY_*` constants appear as `LParam` in the `smTRANS_COMMAND` appended to `PLAYDATAGROUP` (`src/network/protocol/smPacket.h:524`):

| Constant | Value | Meaning |
|---|---|---|
| `smCOMMAND_PLAY_BABEL` | `0x200` | Enter Babel Tower. |
| `smCOMMAND_PLAY_BELSS_CASTLE` | `0x210` | Bless Castle state update. |
| `smCOMMAND_PLAY_PK_FIELD` | `0x220` | Enter PK field. |
| `smCOMMAND_PLAY_KELVEZU` | `0x230` | Enter Kelvezu — both the server send path (`OnSever.cpp:9935-9947`) and the client receive handler (`netplay.cpp:1820-1826`) are in `/* */` comment blocks; the feature is compiled out and never fires at runtime. |

---

## Character State Constants (`src/network/protocol/smPacket.h:500`)

| Constant | Value | Meaning |
|---|---|---|
| `smCHAR_STATE_NPC` | `0` | NPC or scripted character. |
| `smCHAR_STATE_ENEMY` | `1` | Monster / enemy. |
| `smCHAR_STATE_USER` | `0x80` | Player character. |
| `smCHAR_MONSTER_NATURAL` | `0x80` | Natural monster alignment. |
| `smCHAR_MONSTER_GOOD` | `0x81` | Good alignment. |
| `smCHAR_MONSTER_EVIL` | `0x82` | Evil alignment. |
| `smCHAR_MONSTER_UNDEAD` | `0x90` | Undead subtype. |
| `smCHAR_MONSTER_MUTANT` | `0x91` | Mutant subtype. |
| `smCHAR_MONSTER_DEMON` | `0x92` | Demon subtype. |
| `smCHAR_MONSTER_MECHANIC` | `0x93` | Mechanic subtype. |
| `smCHAR_MONSTER_USER` | `0xA0` | Player-controlled monster. |

---

## Port Numbers

Defined in `src/network/transport/smwsock.h` by language macro:

| Language | `TCP_SERVPORT` |
|---|---|
| Korean | `10003` (test: `10009`) |
| Chinese | `10004` |
| Taiwan | `10005` |
| Japanese | `10006` |
| English | `10009` (Philippines: `10010`) |
| Vietnam | `10011` |
| Brazil | `10012` |
| Argentina | `10014` |
| Thai | `10008` |
| Game (client P2P, unused) | `TCP_GAMEPORT = 8180` |

Connection limits:
- Server (DataServer): `CONNECTMAX = 4096`
- Server (game server): `CONNECTMAX = 1024`
- Client: `CONNECTMAX = 64`

---

## Cross-Links

- **Server architecture overview:** `docs/networking/server-architecture.md` — covers the `STG_AREA`, `STG_ITEMS`, `rsPLAYINFO` lifecycle, SQL layer, and multi-process topology.
- **Client netplay:** `docs/networking/client-netplay.md` — covers `rsTRANS_SERVER`, socket threading, `RecvPlayData` / `RecvPlayData2` on `smCHAR`, and area transition logic.
- **Character system:** `docs/gameplay/character-system.md` — `smCHAR_INFO`, skill state, the `smCHAR` class, and how `PLAYERINFO` data maps to rendered characters.
- **Item system / `sITEMINFO`:** `docs/data/` — `CheckItemForm`, item codes, `sinitem.h`, form code computation.
- **Anti-cheat systems:** `docs/systems/anticheat-and-security.md` — deep dive on blacklisting, module checks, `ClientFuncPos`, memory scanning, `HACKTRAP`.
