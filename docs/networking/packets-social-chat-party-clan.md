# Social, Chat, Party, Clan, Quest and Siege Packets

Reference documentation for all social-interaction network packets in the Priston Tale Classic protocol.
Covers: chat and whisper, the party subsystem, clan management, BlessCastle (siege), NPC-service windows,
and quest command packets. Every fact is cited to source with file:line. Where a detail could not be
directly confirmed from source it is marked **UNVERIFIED**.

Cross-references:
- `docs/gameplay/party-and-pvp.md`
- `docs/gameplay/clan-and-siege.md`
- `docs/npc/npc-system-and-dispatch.md`
- `docs/gameplay/quests-and-npc.md`
- `docs/networking/wire-format-and-encryption.md` (packet header, XOR cipher)
- `docs/networking/opcode-reference.md`

---

## 1. Packet Header and Common Types

All packets begin with a fixed 8-byte header:

```c
struct PACKET_HEADER {
    int size;   // total byte length of this packet
    int code;   // opcode: one of the smTRANSCODE_* constants
};
```

`smTRANS_COMMAND` is the most common small payload:

```c
struct smTRANS_COMMAND {
    int  size;
    int  code;
    DWORD WParam;
    DWORD LParam;
    DWORD SParam;
    DWORD EParam;
};
```

`smTRANS_CHAR_COMMAND` adds a character name field:

```c
struct smTRANS_CHAR_COMMAND {
    int  size;
    int  code;
    DWORD WParam;
    DWORD LParam;
    DWORD SParam;
    char  szName[32];
};
```

`smTRANS_CHAR_COMMAND2` extends with a second serial field — used for CLAN_SERVICE relay
(src/network/protocol/smPacket.h, general struct region).

All opcodes are `#define smTRANSCODE_* 0x...` constants in `src/network/protocol/smPacket.h`.

Packets on the main game server socket are XOR-stream-ciphered when sent through the encoded path (`smTRANSCODE_ENCODE_PACKET`, socket `bEncXor`/`bDecXor`).
See `docs/networking/wire-format-and-encryption.md` for cipher details.

---

## 2. Chat and Whisper Packets

### 2.1 smTRANSCODE_CHATMESSAGE — 0x48471001

**Definition:** `src/network/protocol/smPacket.h` line 46  
**Direction:** Client → Game Server, and Game Server → all nearby clients  
**Socket:** Main game server socket (`smWsockUserServer`)

**Payload struct:**

```c
struct TRANS_CHATMESSAGE {
    int   size;                 // byte 0-3
    int   code;                 // byte 4-7: 0x48471001
    DWORD dwIP;                 // byte 8-11: chat sub-type / channel discriminator
    DWORD dwObjectSerial;       // byte 12-15: sender object serial (0 for system messages)
    char  szMessage[256];       // byte 16-271: NUL-terminated, EUC-KR / CP949 encoded
};
```

Source: `src/network/protocol/smPacket.h` lines 1718–1725.

`size` is computed as `32 + lstrlen(szMessage)` (not the full 272 bytes), so the packet is
variable-length and only as long as the actual text plus the fixed 16-byte prefix and one NUL.

**dwIP field values (chat channel discriminator):**

| Value | Meaning |
|-------|---------|
| 0     | Normal area chat (visible to nearby players) |
| 1     | Whisper (private, "To>/From>" prefix) |
| 2     | System / server notice text |
| 3     | Shout / trade channel |
| 4     | Party chat (purple, "Para..." prefix in Korean) |
| 6     | Trade channel (UNVERIFIED — seen in some client branches) |

Source for dwIP=4 party case: `src/server/PartySever.cpp` line 637.  
Source for dwIP=1 whisper: `src/server/OnSever.cpp` lines 18621, 18629.  
Source for dwIP=3 shout: `src/network/dispatch/netplay.cpp` line 2278 (plays whisper sound for both 1 and 3).

**Server receive handler:** `case smTRANSCODE_CHATMESSAGE` — `src/server/OnSever.cpp` line 21100.

Server-side logic:
1. If `szMessage[0] == '/'`, forward to `RecvCommand()` (`src/server/OnSever.cpp` line 18396) which
   parses slash commands including party invite and whisper.
2. Otherwise, store message in `lpPlayInfo->szChatMessage`, reset anti-spam macro timer, and relay
   via the game server area broadcast mechanism.

**Client receive handler:** `case smTRANSCODE_CHATMESSAGE` — `src/network/dispatch/netplay.cpp` line 1629.

Client-side logic:
- Stores the message in `ChatBuff[ChatCnt]` ring buffer using `ChatBuff[ChatCnt].dwIP = IPData[2]`
  and `lstrcpy(ChatBuff[ChatCnt].szMessage, &pData->Buff[3*4])`.
- Increments `ChatBuffCnt` and sets `ChatDispCnt = 70*10` (display timer).
- If `ChatScrollPoint` is nonzero, increments it so the scroll indicator tracks new messages.

---

### 2.2 smTRANSCODE_WHISPERMESSAGE — 0x48471005

**Definition:** `src/network/protocol/smPacket.h` line 50  
**Direction:** Server → Client only (the server synthesises and sends this; the client never sends it)  
**Socket:** Main game server socket

**Payload struct:** Same layout as `TRANS_CHATMESSAGE` (code field differs):

```c
// code = 0x48471005
DWORD dwIP;           // channel type (see table above)
DWORD dwObjectSerial; // 0 or sender's object serial
char  szMessage[256]; // EUC-KR text
```

Source: `src/network/protocol/smPacket.h` lines 1705–1725; `src/server/PartySever.cpp` lines 80–103.

**Client receive handler:** `case smTRANSCODE_WHISPERMESSAGE` — `src/network/dispatch/netplay.cpp` line 2215.

Client-side logic in full:
1. Look up `lpTransChatMessage->dwObjectSerial` in the area-object table via `FindAutoPlayer()`.
2. If a matching player/NPC is found **and** `dwIP != 4`:
   - Copy message to `lpChar->szChatMessage` and set `lpChar->dwChatMessageTimer = dwPlayTime + 5000`
     (show chat bubble for 5 seconds).
   - If the char's State is `smCHAR_STATE_USER`, also insert into `ChatBuff` for the chat log.
   - If the char's State is `smCHAR_STATE_NPC`, call `FindTalkSound()` and play voice audio.
3. Otherwise (no matching char, or `dwIP == 4` party chat):
   - Insert into `ChatBuff[ChatCnt]` with the packet's `dwIP`.
   - If `dwIP == 1` or `dwIP == 3`, play whisper sound effect (sound slot 8, volume 360) via
     `esPlaySound(8, 360)` and set `cInterFace.ChatFlag = 1`.

Source: `src/network/dispatch/netplay.cpp` lines 2215–2288.

**How whisper is sent by the server:**

The client never sends WHISPERMESSAGE directly. Instead the client sends CHATMESSAGE with
`szMessage` starting with `/:name text` or `//party name`. The server's `RecvCommand()` function
(`src/server/OnSever.cpp` line 18396) parses this and constructs and sends WHISPERMESSAGE packets.

Whisper flow (`:name message`):
- Server sends to sender: `"To> name: text"` with `dwIP=1` (`src/server/OnSever.cpp` line 18618-18623).
- Server sends to target: `"From> senderName: text"` with `dwIP=1` (`src/server/OnSever.cpp` line 18625-18631).

Party chat flow — `smTRANSCODE_PARTY_CHATMSG` triggers `PartyChatting()`:
- Server sends WHISPERMESSAGE with `dwIP=4` and `dwObjectSerial = sender's dwObjectSerial` to every
  party member except the sender (`src/server/PartySever.cpp` lines 628–649).

System/party notification messages:
- `SendPartyMessage(szMessage, dwCode)` (`src/server/PartySever.cpp` line 78) sends WHISPERMESSAGE
  to all party members with `dwIP = dwCode` and `dwObjectSerial = 0`.

---

### 2.3 smTRANSCODE_PARTY_CHATMSG — 0x48471015

**Definition:** `src/network/protocol/smPacket.h` line 60  
**Direction:** Client → Server  
**Socket:** Main game server socket

**Payload struct:** `TRANS_CHATMESSAGE` (same as above, code = 0x48471015).

**Server receive handler:** `case smTRANSCODE_PARTY_CHATMSG` — `src/server/OnSever.cpp` line 21141.

Handler calls `lpPartyMaster->PartyChatting(lpPlayInfo)`, which sends WHISPERMESSAGE with `dwIP=4`
to all other party members. The sender does NOT receive an echo of their own party message from the
server (`lpPartyPlayers[cnt] != lpPlayInfo` condition, `src/server/PartySever.cpp` line 642).

---

## 3. Party Subsystem

### Party State Model

Per-player party state is held in `rsPLAYINFO` fields (`src/network/protocol/smPacket.h` lines 1320–1329):

| Field | Type | Meaning |
|-------|------|---------|
| `dwPartyInfo` | `DWORD` | 0=NONE, 1=MASTER, 2=MEMBER |
| `lpPartyMaster` | `rsPLAYINFO *` | Pointer to party master's PLAYINFO (NULL if solo) |
| `PartyMasterObjectCode` | `DWORD` | Object serial of party master |
| `lpPartyPlayers[6]` | `rsPLAYINFO *[6]` | All party member pointers (PARTY_PLAYER_MAX=6) |
| `dwPartyObjectCode[6]` | `DWORD[6]` | Object serials for slots |
| `PartyLevelAverage` | `DWORD` | Average level of current party |
| `PartyUserCount` | `int` | Current party member count |
| `PartyUpdateFlag` | `DWORD` | Dirty flag for update broadcasts |

State constants (`src/network/protocol/smPacket.h` lines 2282–2284):
```c
#define PARTY_STATE_NONE    0
#define PARTY_STATE_MASTER  1
#define PARTY_STATE_MEMBER  2
```

Maximum party size: `PARTY_PLAYER_MAX = 6` (all arrays above are sized 6).

---

### 3.1 smTRANSCODE_PARTY_REQUEST — 0x484700A1

**Definition:** `src/network/protocol/smPacket.h` line 122  
**Direction:** Server → Client (invitation target)  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_CHAR_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `size` | int | sizeof(smTRANS_CHAR_COMMAND) |
| `code` | int | 0x484700A1 |
| `WParam` | DWORD | Object serial of the inviting player (or master's serial if inviting on behalf of a party master) |
| `LParam` | DWORD | 0 (unused) |
| `SParam` | DWORD | 0 (unused) |
| `szName` | char[32] | Name of the inviting player (EUC-KR) |

**How an invitation is initiated:**

There is NO client-to-server PARTY_REQUEST packet. The client sends a normal CHATMESSAGE
with text `//파티 <targetName>` (Korean), `//party <name>`, or `//PARTY <name>`. The server's
`RecvCommand()` parses this at `src/server/OnSever.cpp` lines 18463–18548.

Invitation logic:
1. Find target player by name with `FindUserFromName(szCmdBuff)`.
2. Check level difference: `abs(Level1 - Level2) < 15` (changed from 10 to 15 per comment
   at line 18494).
3. If sender is already in a party as MEMBER, route the invitation through the party master:
   send PARTY_REQUEST to the master instead, with `WParam = target's serial`.
4. Otherwise send PARTY_REQUEST to the target player's socket.
5. A feedback WHISPERMESSAGE (dwIP=0) is sent to the inviting player with a status string.

**Client receive handler:** `case smTRANSCODE_PARTY_REQUEST` — `src/network/dispatch/netplay.cpp` line 3024.

```
if (!cWareHouse.OpenFlag)
    SetInterfaceParty(lpTransCharCommand->szName, lpTransCharCommand->WParam);
```

Shows the party-invitation UI dialog. Invitation is suppressed if the warehouse window is open.

---

### 3.2 smTRANSCODE_PARTY_JOIN — 0x484700A2

**Definition:** `src/network/protocol/smPacket.h` line 123  
**Direction:** Client → Server  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Object serial of the party master to join (or 0 to accept as new party) |
| `LParam` | DWORD | 0 or target's serial — context-dependent |
| `SParam` | DWORD | 0 |
| `EParam` | DWORD | 0 |

**Server receive handler:** `case smTRANSCODE_PARTY_JOIN` — `src/server/OnSever.cpp` line 24599.

Server logic:
1. `srFindUserFromSerial(lpTransCommand->WParam)` to locate the master player.
2. If the master already has a party (`PARTY_STATE_MASTER`): call `lpPlayInfo->JoinParty(lpPlayInfo2)`.
3. If neither player has a party: call `lpPlayInfo2->CreateParty(lpPlayInfo)` to form a new 2-member
   party.

`CreateParty()` (`src/server/PartySever.cpp` line 111):
- Sets master's `dwPartyInfo = PARTY_STATE_MASTER`, `lpPartyMaster = this`.
- Sets `lpPartyPlayers[0] = this`, `lpPartyPlayers[1] = lpPlayInfo`.
- Sets joiner's `dwPartyInfo = PARTY_STATE_MEMBER`, `lpPartyMaster = this`.
- Calls `UpdatePartyPlayer()` to broadcast PARTY_UPDATE.

`JoinParty()` (`src/server/PartySever.cpp` line 746):
- Guards: if `dwPartyInfo != NONE` returns FALSE.
- Calls `lpPlayMaster->JoinPartyPlayer(this)`, which scans `lpPartyPlayers[]` for the first empty
  slot and fills it.
- On success sends a join-notification WHISPERMESSAGE (dwIP=2) to all party members.
- On failure (party full) sends a failure WHISPERMESSAGE.

---

### 3.3 smTRANSCODE_PARTY_UPDATE — 0x484700A0

**Definition:** `src/network/protocol/smPacket.h` line 121  
**Direction:** Server → All party members  
**Socket:** Main game server socket

**Payload struct:**

```c
struct _PARTY_USER {
    char  szName[32];        // character name (EUC-KR)
    char  szModelName[64];   // model name (character class model)
    char  szModelName2[64];  // secondary model name
    DWORD dwObjectSerial;    // object serial
    DWORD Level;             // character level
    short Life[2];           // [0]=current HP, [1]=max HP
    int   x, z;              // world position (fixed-point, shift right by FLOATNS to get game units)
};  // src/network/protocol/smPacket.h lines 2287-2296

struct TRANS_PARTY_USERS {
    int   size, code;        // code = 0x484700A0
    DWORD dwObjectSerial;    // master's object serial
    DWORD dwTemp[8];         // zeroed (reserved)
    int   PartyUserCount;    // number of valid PartyUser entries
    _PARTY_USER PartyUser[PARTY_PLAYER_MAX];  // 6 entries max
};  // src/network/protocol/smPacket.h lines 2298-2307
```

**Important:** The packet is size-trimmed. Unused `_PARTY_USER` entries at the end are not sent:

```c
TransPartyUsers.size = sizeof(TRANS_PARTY_USERS) - ((PARTY_PLAYER_MAX - cnt2) * sizeof(_PARTY_USER));
```

Source: `src/server/PartySever.cpp` line 285.

`PartyUser[0]` is ALWAYS the party master. Members follow in slots 1..N.

`UpdatePartyPlayer()` (`src/server/PartySever.cpp` line 237) populates the struct, computes
`PartyLevelAverage = LevelAvg / cnt2`, sets `PartyUserCount = cnt2`, and sends to all members
whose `lpsmSock` is non-NULL.

**Client receive handler:** `case smTRANSCODE_PARTY_UPDATE` — `src/network/dispatch/netplay.cpp` line 3032.

Client logic:
- If `InterfaceParty.PartyMemberCount == 0`, calls `InterfaceParty.Main_menuSet(1)` and
  `ShowParty()` (shows party UI).
- Iterates all `PartyUser` entries and calls `InterfaceParty.AddMember(&save_PM, cnt)`.
- `cnt == 0` sets `save_PM.JangFlag = TRUE` (marks the master slot).
- Calls `RequestPartyPlayers(0)` to request position data for all party characters from area servers.

State mutation: `InterfaceParty.PartyMemberCount` is updated to `PartyUserCount`.

---

### 3.4 smTRANSCODE_PARTY_PLAYUPDATE — 0x484700A3

**Definition:** `src/network/protocol/smPacket.h` line 124  
**Direction:** Bidirectional — Area server → Game server; Game server → all party members; also
  Client → Game server (for cross-server relay)  
**Socket:** Main game server socket and area server socket

**Payload struct:**

```c
struct _PARTY_PLAYINFO {
    DWORD dwObjectSerial; // object serial
    DWORD Level;          // current level
    short Life[2];        // [0]=current HP, [1]=max HP
    int   x, z;           // position (fixed-point)
};  // src/network/protocol/smPacket.h lines 2309-2314

struct TRANS_PARTY_PLAYINFO {
    int   size, code;      // code = 0x484700A3
    DWORD dwObjectSerial;  // master's object serial
    DWORD dwTemp;          // zeroed
    int   PartyUserCount;  // number of valid entries
    _PARTY_PLAYINFO PlayInfo[PARTY_PLAYER_MAX];
};  // src/network/protocol/smPacket.h lines 2316-2325
```

Note: Unlike PARTY_UPDATE, this struct is sent at full `sizeof(TRANS_PARTY_PLAYINFO)` every time
(no size trimming). Source: `src/server/PartySever.cpp` line 358.

**Server receive handler:** `case smTRANSCODE_PARTY_PLAYUPDATE` — `src/server/OnSever.cpp` line 24682.

Calls `UpdateServerPartyPlayer(lpTransPartyPlayInfo)` (`src/server/PartySever.cpp` line 373).

`UpdateServerPartyPlayer()` logic:
1. Validates membership consistency: sums all serial codes from the inbound packet and compares with
   the server's `lpPartyPlayers[]` entries. If they match and count matches, returns TRUE early
   (no update needed).
2. If mismatch: rebuilds `lpPartyPlayers[]` from the packet's serial list using
   `srFindUserFromSerial()`, resets `dwPartyInfo` and `lpPartyMaster` for all affected players.

**Server send:** `UpdatePartyPlayInfo()` (`src/server/PartySever.cpp` line 316) fills and sends the
struct to all party members periodically when `PartyUpdateFlag` is set.

**Client receive handler:** `case smTRANSCODE_PARTY_PLAYUPDATE` — `src/network/dispatch/netplay.cpp` line 3090.

Client logic:
- Calls `InterfaceParty.PARTY_PLAYUPDATE(&save_PM, cnt)` for each entry.
- **Cross-server relay:** If `PlayInfo[0].dwObjectSerial == lpCurPlayer->dwObjectSerial` (the local
  player is the party master in this packet), the client re-sends the packet to `smWsockServer`
  (game server) and to `smWsockExtendServer` (extend server) so those servers have up-to-date
  party state. Source: `src/network/dispatch/netplay.cpp` lines 3118–3126.

---

### 3.5 smTRANSCODE_PARTY_RELEASE — 0x484700A4

**Definition:** `src/network/protocol/smPacket.h` line 125  
**Direction:** Server → Client (on disband or kick); also relayed Client → Server → other servers  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Object serial of the player being released/disbanded (master's serial on full disband) |
| `LParam` | DWORD | 0 |
| `SParam` | DWORD | 0 |

**Server send — disband (ReleaseParty):** `src/server/PartySever.cpp` line 720.
```c
TransCommand.code = smTRANSCODE_PARTY_RELEASE;
TransCommand.size = sizeof(smTRANS_COMMAND);
TransCommand.WParam = dwObjectSerial;   // master's serial
TransCommand.LParam = 0;
TransCommand.SParam = 0;
```
Sent to all members. Each member's `dwPartyInfo` is set to `PARTY_STATE_NONE`, `lpPartyMaster = NULL`.

**Server send — kick (DeletePartyPlayer):** `src/server/PartySever.cpp` lines 167–197.
Sends PARTY_RELEASE to the kicked player only, then calls `UpdatePartyPlayer()` to rebroadcast the
new roster.

**Server receive handler:** `case smTRANSCODE_PARTY_RELEASE` — `src/server/OnSever.cpp` line 24694.
Resets `lpPlayInfo->dwPartyInfo = 0` and `lpPlayInfo->lpPartyMaster = NULL` for the receiving player.

**Client receive handler:** `case smTRANSCODE_PARTY_RELEASE` — `src/network/dispatch/netplay.cpp` line 3129.
- Calls `InterfaceParty.PARTY_RELEASE()` (clears party UI).
- Calls `RequestPartyPlayers(0)`.
- Relays the packet to `smWsockServer` and `smWsockExtendServer` so area servers also clear party state.

---

### 3.6 smTRANSCODE_PARTY_COMMAND — 0x484700A5

**Definition:** `src/network/protocol/smPacket.h` line 126  
**Direction:** Client → Server  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | LParam value | Meaning |
|-------|------|-------------|---------|
| `WParam` | DWORD | target's object serial (for delegate/kick) | — |
| `LParam` | DWORD | 0 | Delegate master role to WParam target |
| `LParam` | DWORD | 1 | Disband (ReleaseParty) |
| `LParam` | DWORD | 2 | Kick member (SecedeParty on target) |
| `LParam` | DWORD | 3 | Self-leave (SecedeParty on self) |

**Server receive handler:** `case smTRANSCODE_PARTY_COMMAND` — `src/server/OnSever.cpp` line 24626.

```
LParam == 0  →  lpPartyMaster->LeavePartyMaster(lpPlayInfo2)
LParam == 1  →  lpPartyMaster->ReleaseParty()
LParam == 2  →  lpPartyMaster->SecedeParty() called on target (lpPlayInfo2)
LParam == 3  →  lpPlayInfo->SecedeParty() called on self
```

`SecedeParty()` (`src/server/PartySever.cpp` line 774):
- If the leaving player is currently the master, first calls `LeavePartyMaster(0)` to hand off.
- If `PartyUserCount <= 2`, disbands the whole party via `ReleaseParty()`.
- Otherwise calls `DeletePartyPlayer(this)` and broadcasts the updated roster.

`LeavePartyMaster()` (`src/server/PartySever.cpp` line 654):
- Transfers `lpPartyPlayers[]` and `dwPartyObjectCode[]` to the new master.
- Sets every member's `lpPartyMaster = newMaster`.
- Calls `UpdatePartyPlayer()` on new master.
- Sends a WHISPERMESSAGE (dwIP=2) naming the new leader.

---

### 3.7 smTRANSCODE_PARTY_POTION — 0x484700D0

**Definition:** `src/network/protocol/smPacket.h` line 135  
**Direction:** Client → Server → all party members (relay)  
**Socket:** Main game server socket

**Payload struct:** Arbitrary (the server does not inspect the body). It is relayed as-is.

**Server receive handler:** `case smTRANSCODE_PARTY_POTION` — `src/server/OnSever.cpp` line 24687.

```c
lpPartyMaster->SendPartyData(lpPlayInfo, SockInfo->Buff);
```

The master's `SendPartyData()` retransmits the raw buffer to every party member. This is used to
broadcast shared-potion or party-HP-pack effects.

**Client receive handler:** `case smTRANSCODE_PARTY_POTION` — `src/network/dispatch/netplay.cpp` line 3568.

Calls `SetPartyPosion(...)` which applies the potion/buff effect on the local client.

---

### 3.8 smTRANSCODE_PARTY_SKILL — 0x50320A00

**Definition:** `src/network/protocol/smPacket.h` line 369  
**Direction:** Server → multiple clients (multi-cast skill hit)  
**Socket:** Main game server socket

**Payload struct:**

```c
struct TRANS_PARTY_SKILL {
    int   size, code;      // code = 0x50320A00
    DWORD dwSkillCode;     // skill identifier
    int   Point;           // skill power / level
    int   wParam;          // skill-specific param 1
    int   lParam;          // skill-specific param 2
    int   sParam;          // skill-specific param 3
    int   eParam;          // skill-specific param 4
    int   PartyCount;      // number of target players in dwPartyUser[]
    DWORD dwPartyUser[8];  // object serials of affected party members
};
```

Source: `src/network/protocol/smPacket.h` lines 2327–2337.

**Server receive handler:** `case smTRANSCODE_PARTY_SKILL` — `src/server/OnSever.cpp` line 25252.

Calls `rsRecvSkillPartyUser(lpPlayInfo, (TRANS_PARTY_SKILL *)SockInfo->Buff)` which applies the
AOE skill damage/buff to the listed target serials.

**Client receive handler:** `case smTRANSCODE_PARTY_SKILL` — `src/network/dispatch/netplay.cpp` line 3700.

Calls `RecvPartySkillFromServer(...)` which renders the skill effect on each player listed in
`dwPartyUser[]`.

---

### 3.9 EXP Packets: smTRANSCODE_ADDEXP / smTRANSCODE_ADDEXP_PARTY

**Definitions:**  
- `smTRANSCODE_ADDEXP` = 0x48470031 (`src/network/protocol/smPacket.h` line 60)  
- `smTRANSCODE_ADDEXP_PARTY` = 0x48470029 (`src/network/protocol/smPacket.h` line 58)

**Direction:** Server → Client only, always as an encoded packet (`Send2(..., TRUE)`)  
**Socket:** The game-server connection that handled the kill. The client keeps separate received-EXP totals per connection (`sServerExp[0]` for `smWsockServer`, `[1]` for `smWsockUserServer`, `[2]` for `smWsockExtendServer`).

**Payload struct:** `TRANS_ADD_EXP` (`src/network/protocol/smPacket.h` line 2111), 40 bytes (`static_assert`), native little-endian layout:

| Offset | Field | Type | Meaning |
|--------|-------|------|---------|
| 0 | `size` | `int` | `sizeof(TRANS_ADD_EXP)` = 40 |
| 4 | `code` | `int` | `smTRANSCODE_ADDEXP` / `smTRANSCODE_ADDEXP_PARTY` |
| 8 | `dwObjectSerial` | `DWORD` | Object serial of the monster killed |
| 12 | `Reserved` | `int` | 0 (value-initialised); pads `Exp` to 8-byte alignment |
| 16 | `Exp` | `std::int64_t` | EXP amount to add (after level scaling, party split, game-time ratio and bonuses) |
| 24 | `Protect` | `std::int64_t` | `GetAddExpProtectCode(Exp, dwObjectSerial)` = `(uint64(Exp)*3 + uint64(dwObjectSerial)*13) * 2002` modulo 2^64, reinterpreted as signed |
| 32 | `ExpOutCode` | `std::int64_t` | `Protect ^ recipient.spEXP_Out`, where `spEXP_Out` (`std::int64_t`) already includes this award (anti-cheat watermark) |

Writers: solo kills in `rsOpen_MonsterItemExp()` (`src/Server/OnSever.cpp` lines 9126–9187); party kills in `rsPLAYINFO::GetPartyExp()` (`src/Server/PartySever.cpp` lines 488–567). Both use `TRANS_ADD_EXP{}` so `Reserved` is zero. Values above `INT_MAX` are transmitted exactly.

**ADDEXP** is sent to the player who actually killed the monster.  
**ADDEXP_PARTY** is sent to other party members within `PARTY_GETTING_DIST`.

Party EXP table (`src/Server/PartySever.cpp` line 463):

```c
int PartyExpTable[8][2] = {
    {100,  0},  // 1 member:  100% to killer
    { 65, 65},  // 2 members: 130% total
    { 50, 50},  // 3 members: 150% total
    { 45, 45},  // 4 members: 180% total
    { 40, 40},  // 5 members: 200% total
    { 37, 37},  // 6 members: 222% total
    { 22, 21},  // (not normally reached, guard entry)
    { 20, 20},
};
```

`PartyExpTable[PartyUserCount-1][0]` = killer's share percentage.  
`PartyExpTable[PartyUserCount-1][1]` = other members' share percentage each.

Base EXP is first scaled by level difference between the monster and the party's average level (64-bit):
`Exp = srGetTotalExp(lpChar->smMonsterInfo.GetExp, lpChar->smCharInfo.Level - PartyLevelAverage)`, with
`std::int64_t srGetTotalExp(std::int64_t Exp, int Level)`.

Distance check: `dist = x*x + z*z` (using world units after FLOATNS shift), compared to
`PARTY_GETTING_DIST`. Members outside this distance get `Exp = 0` and are skipped (no packet is sent).
Source: `src/Server/PartySever.cpp` lines 507–513.

The game-time ratio and then premium-item EXP bonuses are applied per member after the base party split, before
`Protect` is computed (source: lines 516–561 in `PartySever.cpp`).

**Client receive handler:** `case smTRANSCODE_ADDEXP / case smTRANSCODE_ADDEXP_PARTY` — `src/network/dispatch/netplay.cpp` line 2518.

Client-side validation, in order:
```c
if (IPData[0] < sizeof(TRANS_ADD_EXP)) break;                       // short packet: ignored
lpChar = FindAutoPlayer(dwObjectSerial);
if (lpChar && !lpChar->RecvExp) {                                    // unknown monster / already paid: ignored
    if (Protect == GetAddExpProtectCode(Exp, dwObjectSerial)) {       // verify checksum
        CheckServerExp(sock, packet);  // InputExp += Exp; Total1 = Protect; Total2 = ExpOutCode
        AddExp(Exp);                   // std::int64_t
        lpChar->RecvExp += Exp;        // std::int64_t
        addExp = Exp;                  // checked by the post-dispatch trap
    } else
        SendSetHackUser2(1800, (int)Exp);                             // low 32 bits of Exp
}
```
If the checksum does not match, the EXP award is discarded and hack report 1800 is sent. `CheckServerExp()` raises
`SendSetHackUser(83)` (disconnect code 4) when `(Total1 ^ Total2) + 1600000 < InputExp`. See
[gameplay/experience-and-progression.md](../gameplay/experience-and-progression.md#client-side-validation-and-application)
for the post-dispatch EXP trap that disconnects the client when the observed EXP gain exceeds the awarded amount.

---

## 4. Clan Packets

### 4.1 smTRANSCODE_CLAN_SERVICE — 0x50320C00

**Definition:** `src/network/protocol/smPacket.h` line 397  
**Direction:** Client → Server → target client (relay)  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_CHAR_COMMAND2`

| Field | Type | Meaning |
|-------|------|---------|
| `size` | int | packet size |
| `code` | int | 0x50320C00 |
| `LParam` | DWORD | Object serial of the target player |
| other fields | — | clan-join/invitation specific payload |

**Server receive handler:** `case smTRANSCODE_CLAN_SERVICE` — `src/server/OnSever.cpp` line 25300.

```c
lpTransCharCommand2 = (smTRANS_CHAR_COMMAND2 *)SockInfo->Buff;
lpPlayInfo2 = srFindUserFromSerial(lpTransCharCommand2->LParam);
if (lpPlayInfo2 && lpPlayInfo2->lpsmSock)
    lpPlayInfo2->lpsmSock->Send2((char *)lpTransCharCommand2, lpTransCharCommand2->size, TRUE);
```

The server performs a pure relay: it looks up the target by `LParam` serial and forwards the
unmodified packet. No server-side clan state is mutated by this opcode.

**Client receive handler:** `case smTRANSCODE_CLAN_SERVICE` — `src/network/dispatch/netplay.cpp` line 3648.

Calls `RecvClanJoinService(smTRANS_CHAR_COMMAND2 *)` which displays the clan invitation or
join-acceptance dialog.

---

### 4.2 smTRANSCODE_CLAN_UPDATE — 0x50320C10

**Definition:** `src/network/protocol/smPacket.h` line 399  
**Direction:** Client → Server (request broadcast); Server → clan members (notification)  
**Socket:** Main game server socket

**Client-to-server payload struct:** `TRANS_CLAN_COMMAND_USER`

```c
struct TRANS_CLAN_COMMAND_USER {
    int  size, code;       // code = 0x50320C10
    int  Param[4];         // command parameters (rank change, clan code, etc.) — UNVERIFIED exact semantics
    int  UserCount;        // number of clan members in szUserBuff
    char szUserBuff[2048]; // packed list of member names and speed-sum checksums
};
```

Source: `src/network/protocol/smPacket.h` lines 2339–2345.

**Server receive handler:** `case smTRANSCODE_CLAN_UPDATE` — `src/server/OnSever.cpp` line 25310.

Calls `rsClanUpdate(lpPlayInfo, (TRANS_CLAN_COMMAND_USER *)SockInfo->Buff)`.

`rsClanUpdate()` (`src/server/OnSever.cpp` line 31829):
1. Calls `RecvClanCommand(lpTransClanUser, ClanInfomation.ClanUserInfo)` to parse `szUserBuff` into
   `_CLAN_USER_INFO` array (each entry has `szName[32]`, `dwSpeedSum`, `dwObjectSerial`, `lpPlayInfo`).
2. For each entry, `FindUserFromCodeName(szName, dwSpeedSum)` locates the live player.
3. Sends a small `smTRANS_COMMAND` (code = `smTRANSCODE_CLAN_UPDATE`, `WParam = sender's serial`)
   to each located player.

**Server-to-client payload:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Object serial of the player who triggered the update |
| LParam, SParam, EParam | DWORD | 0 |

Source: `src/server/OnSever.cpp` lines 31838–31848.

**Client receive handler:** `case smTRANSCODE_CLAN_UPDATE` — `src/network/dispatch/netplay.cpp` line 3705.

Calls `Updatecldata()` which refreshes the local clan member list and clan UI.

---

### 4.3 smTRANSCODE_OPEN_CLANMENU — 0x48478A00

**Definition:** `src/network/protocol/smPacket.h` line 218  
**Direction:** Server → Client (NPC triggers clan menu)  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND` (or minimal header — UNVERIFIED exact body fields used by
the clan menu NPC flow).

**Client receive handler:** `case smTRANSCODE_OPEN_CLANMENU` — `src/network/dispatch/netplay.cpp` line 3621.

Calls `CLANmenu_meetNPC()` which opens the clan-management NPC dialog window.

Triggered by the server when a player interacts with a Clan NPC. No client-to-server OPEN_CLANMENU
packet exists — the client sends a generic NPC interaction and the server responds with this opcode.

---

### 4.4 smTRANSCODE_CLANMONEY — 0x48478A18

**Definition:** `src/network/protocol/smPacket.h` line 226  
**Direction:** Bidirectional  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Amount or result code |
| `LParam` | DWORD | Secondary parameter |

**Server receive handler:** `case smTRANSCODE_CLANMONEY` — `src/server/OnSever.cpp` line 25517.

Calls `rsRecvSodClanCash(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff)`. This handles Clan Cash
(SoD clan currency) operations.

**Client receive handler:** `case smTRANSCODE_CLANMONEY` — `src/network/dispatch/netplay.cpp` line 3945.

Calls `sinRecvClanMoney(WParam, LParam)` which updates the clan money display.

---

### 4.5 smTRANSCODE_OPEN_STARPOINT — 0x48478A10 and smTRANSCODE_STARPOINT — 0x48478A12

**Definitions:** `src/network/protocol/smPacket.h` lines 220–221.  
**Direction:** Server → Client (OPEN_STARPOINT); Client → Server (STARPOINT request); Server → Client (STARPOINT result)  
**Socket:** Main game server socket

**OPEN_STARPOINT (0x48478A10):** Sent by server to open the Star Point NPC shop window.  
**Client receive handler:** `case smTRANSCODE_OPEN_STARPOINT` — `src/network/dispatch/netplay.cpp` line 3934.  
Calls `StarShopNPC()` to display the star-point shop.

**STARPOINT (0x48478A12):** Sent by client to request a star-point action; sent by server as result.  
**Server receive handler:** `case smTRANSCODE_STARPOINT` — `src/server/OnSever.cpp` line 25512.  
Calls `rsRecvStarPoint(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff)`.  
**Client receive handler:** `case smTRANSCODE_STARPOINT` — `src/network/dispatch/netplay.cpp` line 3939.  
Calls `sinStarPoint(WParam)`.

---

### 4.6 smTRANSCODE_OPEN_GIVEMONEY — 0x48478A14 and smTRANSCODE_GIVEMONEY — 0x48478A16

**Definitions:** `src/network/protocol/smPacket.h` lines 223–224.

**OPEN_GIVEMONEY (0x48478A14):** Server → Client.  
**Client receive handler:** `case smTRANSCODE_OPEN_GIVEMONEY` — `src/network/dispatch/netplay.cpp` line 3950.  
Shows `MESSAGE_GIVE_MONEY` dialog for player-to-player money transfer input.

**GIVEMONEY (0x48478A16):** Client → Server (transfer request).  
**Server receive handler:** `case smTRANSCODE_GIVEMONEY` — `src/server/OnSever.cpp` line 25527.  
Calls `rsRecvGiveMoney(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff)`.

Payload of GIVEMONEY (UNVERIFIED field mapping):

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Amount of money to give |
| `LParam` | DWORD | Target player's object serial (UNVERIFIED) |

---

## 5. NPC Interaction Packets

### 5.1 smTRANSCODE_WING_NPC — 0x4847005D

**Definition:** `src/network/protocol/smPacket.h` line 111  
**Direction:** Server → Client  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

**Client receive handler:** `case smTRANSCODE_WING_NPC` — `src/network/dispatch/netplay.cpp` line 3864.

The handler dispatches on both `WParam` and `LParam`:

**WParam dispatch (event/minigame type):**

| WParam | Event |
|--------|-------|
| 0 or 1 | Wing quest (UNVERIFIED sub-type distinction) |
| 2 | Puzzle event |
| 3 | Babel Tower |
| 4 | Fox event |
| 5 | Crystal event |
| 8 | Watermelon event |
| 9 | Valentine event |
| 10 | Alphabet event |
| 11 | Candy Days event |
| 12 | Magical Green event |
| 13 | Tear of Kara event |
| 14 | Find Investigator variant 1 |
| 15 | Find Investigator variant 2 |
| 16 | Find Investigator variant 3 |

**LParam dispatch (teleport type):**

| LParam | Function |
|--------|---------|
| 1 | Map teleport |
| 2 | Castle teleport |
| 3 | Dungeon teleport |

Source: `src/network/dispatch/netplay.cpp` lines 3864–3934 (UNVERIFIED exact sub-case line numbers within this range).

---

### 5.2 smTRANSCODE_MEDIA_NPC — 0x4847005F

**Definition:** `src/network/protocol/smPacket.h` line 113  
**Direction:** Server → Client  
**Socket:** Main game server socket

**Payload struct:** `TRANS_CHATMESSAGE` reused as container.

The `szMessage` field contains a title string and a file path string separated by a NUL byte:
`title\x00path\x00`.

**Client receive handler:** `case smTRANSCODE_MEDIA_NPC` — `src/network/dispatch/netplay.cpp` line 4019.

Calls `chaSiege.ShowCastlePlayMovie(title, path, 0)` to display an in-game cutscene or
movie clip. Used for siege-related cinematic events.

---

## 6. Quest Packets

### 6.1 smTRANSCODE_QUEST_COMMAND — 0x50320220

**Definition:** `src/network/protocol/smPacket.h` line 324  
**Direction:** Client → Server  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Quest code (e.g., `SIN_QUEST_CODE_LEVEL85`, `SIN_QUEST_CODE_CHANGEJOB4`, `HAQUEST_CODE_FURYOFPHANTOM`) |
| `LParam` | DWORD | Quest parameter (e.g., `QUEST_ARENA_FIELD` to trigger arena monster spawn) |
| `SParam` | DWORD | Secondary parameter (e.g., sub-type for FURY_OF_PHANTOM arena) |
| `EParam` | DWORD | 0 or auxiliary |

**Server receive handler:** `case smTRANSCODE_QUEST_COMMAND` — `src/server/OnSever.cpp` line 25675.

Calls `rsGetQuestCommand(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff)`
(`src/server/OnSever.cpp` line 13059).

`rsGetQuestCommand()` logic:

```
WParam == SIN_QUEST_CODE_LEVEL85:
    if (Level >= 85) rsPutItem(lpPlayInfo, sinQT1|sin08)   // reward item

WParam == SIN_QUEST_CODE_LEVEL90:
    if (Level >= 90) rsPutItem(lpPlayInfo, sinQT1|sin07)   // reward item

WParam == SIN_QUEST_CODE_CHANGEJOB4:
    if (Level >= 49 && LParam == QUEST_ARENA_FIELD)
        OpenMonster_QuestArena(lpPlayInfo, SIN_QUEST_CODE_CHANGEJOB4)

WParam == HAQUEST_CODE_FURYOFPHANTOM:
    if (Level >= 99 && LParam == QUEST_ARENA_FIELD)
        OpenMonster_QuestArena(lpPlayInfo, HAQUEST_CODE_FURYOFPHANTOM, SParam)
```

After the switch, additional HAQUEST logic is `#include`d from `src/server/svrHaQuest.h` at
line 13093.

---

### 6.2 smTRANSCODE_QUEST_MESSAGE — 0x50320D00

**Definition:** `src/network/protocol/smPacket.h` line 402  
**Direction:** Server → Client  
**Socket:** Main game server socket

**Payload struct:** `smTRANS_COMMAND`

| Field | Type | Meaning |
|-------|------|---------|
| `WParam` | DWORD | Quest code |
| `LParam` | DWORD | Quest parameter (sub-result or next step) |
| `SParam` | DWORD | Item code placed in inventory (if applicable) |
| `EParam` | DWORD | 0 or auxiliary |

**Server send function:** `rsProcessQuest()` — `src/server/OnSever.cpp` line 13022.

```c
smTransCommand.code = smTRANSCODE_QUEST_MESSAGE;
smTransCommand.WParam = lpChar->smMonsterInfo.QuestCode;
smTransCommand.LParam = lpChar->smMonsterInfo.QuestParam;
smTransCommand.SParam = 0;
smTransCommand.EParam = 0;
```

Special cases:
- `SIN_QUEST_CODE_CHANGEJOB2_NPC_M/D` with QuestParam==1: `SParam = rsPutItem(...)` (places reward item,
  returns item code as SParam).
- `SIN_QUEST_CODE_CHANGEJOB4` or `HAQUEST_CODE_FURYOFPHANTOM`: `WParam = QuestCode`, `LParam = QuestParam`
  (override from monster info).

Source: `src/server/OnSever.cpp` lines 13029–13053.

**Client receive handler:** `case smTRANSCODE_QUEST_MESSAGE` — `src/network/dispatch/netplay.cpp` line 3710.

```
if (WParam == SIN_QUEST_CODE_CHANGEJOB4):
    → open NPC dialog for job-change step 4

elif (WParam == HAQUEST_CODE_FURYOFPHANTOM):
    → chaQuest.RecvBattleNpcResult(1)  // fury-of-phantom battle result

else:
    → sinMorayionNpcChangeJob_Two()   // generic job-change NPC step
```

---

## 7. BlessCastle (Siege) Packets

### 7.1 smTRANSCODE_BLESSCASTLE_INFO — 0x503220C0

**Definition:** `src/network/protocol/smPacket.h` line 442  
**Direction:** Bidirectional  
**Socket:** Main game server socket

**Payload struct:**

```c
struct smTRANS_BLESSCASTLE {
    smTRANS_COMMAND smTransCommand;   // 24 bytes: size, code, WParam, LParam, SParam, EParam
    int   TaxRate;                    // current tax rate
    short Tower[12];                  // tower HP values [12 towers]
    unsigned char MercenaryNum[4];    // mercenary type counts [4 types]
    int   ClanSkill;                  // active clan skill code
    int   Price;                      // castle price (0 when querying)
    DWORD dwMasterClan;               // clan code of current castle owner
    int   Temp[4];                    // reserved (zeroed)
};
```

Source: `src/network/protocol/smPacket.h` lines 1948–1957.

**WParam semantics in server receive (`rsRecvBlessCastInfo()` — `src/server/OnSever.cpp` line 34411):**

| WParam | Meaning |
|--------|---------|
| 0 | Client querying current castle state. If client's cached tax rate differs from server's `rsBlessCastle.Tax`, server sends back BLESSCASTLE_TAX with updated values. |
| 1 | Master-clan player pushing updated castle setup (new TaxRate, towers, skills). Only accepted if `lpPlayInfo->dwClanCode == rsBlessCastle.dwMasterClan` OR `AdminMode > 3`. Calls `rsSendBlessCastleInfoToDataServer()`. |

**Server send function:** `rsSendBlessCastInfo()` — `src/server/OnSever.cpp` line 34456.

Sends the full `smTRANS_BLESSCASTLE` struct with current castle state. Mode 1 restricts sending
to the requesting player only if they are the master clan.

**Client receive handler:** `case smTRANSCODE_BLESSCASTLE_INFO` — `src/network/dispatch/netplay.cpp` line 4014.

Calls `RecvBlessCastInfo(pData->Buff)` which parses the full struct and updates local castle state,
UI elements (tower indicators, tax display), and siege mode flags.

A related `smCOMMAND_PLAY_BELSS_CASTLE` sub-case (around line 1833 in `src/network/dispatch/netplay.cpp`) handles
castle siege mode state transitions (`smTRANS_COMMAND_EX` payload).

---

### 7.2 smTRANSCODE_BLESSCASTLE_TAX — 0x503220D0

**Definition:** `src/network/protocol/smPacket.h` line 443  
**Direction:** Data server → Game server (via `rsSendBlessCastleInfoToDataServer()`);
  also Game server → Client  
**Socket:** Data server socket / main game server socket

**Payload struct (inter-server):** `smTRANS_COMMAND_EX` (extends `smTRANS_COMMAND` with four extra
DWORD fields: `WxParam`, `LxParam`, `SxParam`, `ExParam`).

**XOR-chain encoding (server-to-data-server):**

The payload fields are XOR-chained for anti-replay protection. Encoding logic
(`src/server/OnSever.cpp` line 34354):

```c
smTransCommand.WParam = rsBlessCastle.dwMasterClan
                        ^ lpPlayInfo->dwObjectSerial
                        ^ smTRANSCODE_BLESSCASTLE_TAX;

smTransCommand.LParam = rsBlessCastle.Tax ^ smTransCommand.WParam;
smTransCommand.SParam = rsBlessCastle.NextTax ^ smTransCommand.LParam;
smTransCommand.EParam = ((rsBlessCastle.SelectedSkill << 16)
                         | (rsBlessCastle.BlessCastleSetup.ClanSkill & 0xFFFF))
                        ^ smTransCommand.SParam;
smTransCommand.ExParam = rsCheck_BlessCastleTax(lpPlayInfo, &smTransCommand);  // checksum
```

**Decoding logic (data server receiving):**

`rsRecvBlessCastleInfoFromGameServer()` — `src/server/OnSever.cpp` line 34381:

```c
// Verify checksum first
if (rsCheck_BlessCastleTax(lpPlayInfo, lpTransCommand) == lpTransCommand->ExParam) {
    lpTransCommand->EParam ^= lpTransCommand->SParam;
    lpTransCommand->SParam ^= lpTransCommand->LParam;
    lpTransCommand->LParam ^= lpTransCommand->WParam;
    lpTransCommand->WParam ^= lpPlayInfo->dwObjectSerial ^ smTRANSCODE_BLESSCASTLE_TAX;
    // Extracted values:
    // WParam = rsBlessCastle.dwMasterClan
    // LParam = rsBlessCastle.Tax
    // SParam = rsBlessCastle.NextTax
    // EParam = (SelectedSkill << 16) | ClanSkill
}
```

**Server receive handler:** `case smTRANSCODE_BLESSCASTLE_TAX` — `src/server/OnSever.cpp` line 25685.

Calls `rsRecvBlessCastleInfoFromGameServer(lpPlayInfo, (smTRANS_COMMAND_EX *)SockInfo->Buff)`.

**Client receive handler:** `case smTRANSCODE_BLESSCASTLE_TAX` — `src/network/dispatch/netplay.cpp` line 2568.

When sent from server to client (simpler form without full XOR chain):
```c
cSinSiege.SetTaxRate(SParam);
```
Updates the local siege tax rate display. Source: `src/network/dispatch/netplay.cpp` line 2568.

---

## 8. Packet Directory

| Opcode Constant | Value | Direction | Summary |
|-----------------|-------|-----------|---------|
| `smTRANSCODE_CHATMESSAGE` | 0x48471001 | C↔S | Area/normal chat |
| `smTRANSCODE_WHISPERMESSAGE` | 0x48471005 | S→C | Whisper, party chat, NPC dialog |
| `smTRANSCODE_PARTY_CHATMSG` | 0x48471015 | C→S | Party chat from client |
| `smTRANSCODE_ADDEXP_PARTY` | 0x48470029 | S→C | Party member EXP award (`TRANS_ADD_EXP`, 40 bytes) |
| `smTRANSCODE_ADDEXP` | 0x48470031 | S→C | Killer EXP award (`TRANS_ADD_EXP`, 40 bytes) |
| `smTRANSCODE_WING_NPC` | 0x4847005D | S→C | Wing NPC event/teleport dispatch |
| `smTRANSCODE_MEDIA_NPC` | 0x4847005F | S→C | Play castle/event movie |
| `smTRANSCODE_PARTY_UPDATE` | 0x484700A0 | S→C | Full party roster broadcast |
| `smTRANSCODE_PARTY_REQUEST` | 0x484700A1 | S→C | Party invitation to target |
| `smTRANSCODE_PARTY_JOIN` | 0x484700A2 | C→S | Accept invitation / join party |
| `smTRANSCODE_PARTY_PLAYUPDATE` | 0x484700A3 | Bidirectional | Party HP/position tick |
| `smTRANSCODE_PARTY_RELEASE` | 0x484700A4 | S→C (relayed) | Party disband / kick |
| `smTRANSCODE_PARTY_COMMAND` | 0x484700A5 | C→S | Delegate/disband/kick/leave |
| `smTRANSCODE_PARTY_POTION` | 0x484700D0 | C→S→all members | Party potion relay |
| `smTRANSCODE_OPEN_CLANMENU` | 0x48478A00 | S→C | Open clan management NPC UI |
| `smTRANSCODE_OPEN_STARPOINT` | 0x48478A10 | S→C | Open star-point shop |
| `smTRANSCODE_STARPOINT` | 0x48478A12 | Bidirectional | Star point action/result |
| `smTRANSCODE_OPEN_GIVEMONEY` | 0x48478A14 | S→C | Open give-money dialog |
| `smTRANSCODE_GIVEMONEY` | 0x48478A16 | C→S | Transfer money to another player |
| `smTRANSCODE_CLANMONEY` | 0x48478A18 | Bidirectional | Clan cash operation |
| `smTRANSCODE_PARTY_SKILL` | 0x50320A00 | S→C | AOE party skill hit list |
| `smTRANSCODE_CLAN_SERVICE` | 0x50320C00 | C→S→C (relay) | Clan invitation relay |
| `smTRANSCODE_CLAN_UPDATE` | 0x50320C10 | Bidirectional | Clan roster update broadcast |
| `smTRANSCODE_QUEST_MESSAGE` | 0x50320D00 | S→C | Quest step result |
| `smTRANSCODE_QUEST_COMMAND` | 0x50320220 | C→S | Quest action request |
| `smTRANSCODE_BLESSCASTLE_INFO` | 0x503220C0 | Bidirectional | Castle siege setup/query |
| `smTRANSCODE_BLESSCASTLE_TAX` | 0x503220D0 | S→S (data) / S→C | Castle tax XOR relay |

---

## 9. Party State Machine

```
                  PARTY_STATE_NONE (0)
                        |
        //party <name> (CHATMESSAGE → RecvCommand)
                        |
                [PARTY_REQUEST sent to target]
                        |
               target sends PARTY_JOIN
                        |
              +---------+---------+
              |                   |
   No existing party         Existing party
   CreateParty()             JoinParty()
              |                   |
   master→MASTER            master stays MASTER
   joiner→MEMBER             new slot→MEMBER
              |                   |
         UpdatePartyPlayer() sent → PARTY_UPDATE → all members

PARTY_STATE_MASTER               PARTY_STATE_MEMBER
      |                                  |
      +-- PARTY_COMMAND(LParam=1)        +-- PARTY_COMMAND(LParam=3)
      |   ReleaseParty()                 |   SecedeParty()
      |   → PARTY_RELEASE to all         |   if count<=2: ReleaseParty()
      |                                  |   else: DeletePartyPlayer()
      +-- PARTY_COMMAND(LParam=2)        
          kick target                    
          DeletePartyPlayer(target)      
          → PARTY_RELEASE to target      
          → PARTY_UPDATE to remaining    

      +-- PARTY_COMMAND(LParam=0)        
          LeavePartyMaster(newMaster)    
          master→MEMBER, new→MASTER      
          UpdatePartyPlayer()            
```

---

## 10. Anti-Cheat Notes

1. **EXP checksum:** `TRANS_ADD_EXP::Protect = GetAddExpProtectCode(Exp, dwObjectSerial)` =
   `(uint64(Exp)*3 + uint64(dwObjectSerial)*13) * 2002` (mod 2^64) verified client-side before EXP is
   applied. Source: `src/Server/PartySever.cpp` line 564, `src/network/dispatch/netplay.cpp` line 2526.

2. **EXP watermark:** `ExpOutCode = Protect ^ spEXP_Out` where `spEXP_Out` (`std::int64_t`) is the running
   total of EXP this game server has awarded to the player, including the current award. The client keeps
   `Total1 = Protect`, `Total2 = ExpOutCode` and its own received sum `InputExp`, raises hack code 83 when
   `(Total1 ^ Total2) + 1600000 < InputExp`, and reports the three values back in
   `smTRANSCODE_CHECK_EXPMONEY` for `rsCheckTotalExpMoney()`. Duplicate application of an award is
   prevented separately by `smCHAR::RecvExp` and the encoded-packet sequence check.
   Source: `src/Server/PartySever.cpp` lines 563–565.

3. **BlessCastle TAX XOR chain:** The multi-field XOR encoding (`WParam` seeded from
   `dwMasterClan ^ dwObjectSerial ^ smTRANSCODE_BLESSCASTLE_TAX`) ensures that replayed or
   forged castle TAX updates cannot be applied to the data server.
   Source: `src/server/OnSever.cpp` lines 34354–34357 and 34385–34389.

4. **Clan mark validation:** `CallBack_ClanMarkNum` (referenced in other server modules) validates
   clan code and mark consistency. Exact source location not confirmed in files read for this
   document — **UNVERIFIED**.

5. **CLIENTINFO XOR obfuscation:** Client hardware fingerprint fields XOR'd with the player's ID
   string segments: `WParam ^= ((DWORD *)(lpPlayInfo->szID+0))[0]` etc.
   Source: `src/server/OnSever.cpp` lines 25362–25365.

---

## 11. String Encoding

All character names, chat messages, and command text use EUC-KR / CP949 (Korean Windows code page
949) encoding. The Korean source comments in the C++ files use the same encoding. When reading
these files on a non-Korean system, use `iconv -f cp949 -t utf-8` to convert. Note: `iconv -f euc-kr`
gives incomplete conversion on some files because CP949 is a proper superset of EUC-KR.

Party slash commands use Korean characters: `//파티 <name>` (UTF-8: `//\xed\x8c\x8c\xed\x8b\xb0 <name>`,
EUC-KR: `//\xc6\xc4\xc6\xf2 <name>`). The server also accepts `//party` and `//PARTY` in ASCII.
Source: `src/server/OnSever.cpp` lines 18463–18467.
