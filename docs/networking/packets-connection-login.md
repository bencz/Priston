# Packets: Connection, Login & Character Select

> **Cross-links:**
> - Wire format and XOR encryption: [`networking/wire-format-and-encryption.md`](wire-format-and-encryption.md)
> - Character data save/load after login: [`networking/packets-character-data.md`](packets-character-data.md) (future)
> - Anti-cheat and process checks: [`docs/systems/anticheat-and-security.md`](../systems/anticheat-and-security.md) (future)
> - Overview of all opcodes: [`networking/protocol-packets.md`](protocol-packets.md)
> - Server socket architecture: [`networking/server-architecture.md`](server-architecture.md)
> - Client receive loop: [`networking/client-netplay.md`](client-netplay.md)

---

## 1. Opcode Constants (Connection / Login Group)

All values come from `src/network/protocol/smPacket.h`.

| Constant | Hex Value | Comment |
|---|---|---|
| `smTRANSCODE_OPENLIVE` | `0x38000000` | Billing / OpenLive server packet (smPacket.h:14) |
| `smTRANSCODE_SYSTEM` | `0x48400000` | Inter-server system line (smPacket.h:16) |
| `smTRANSCODE_CONNECTED` | `0x48470080` | Server → Client: "you are in, here is your serial" (smPacket.h:18) |
| `smTRANSCODE_RECORDDATA` | `0x48470081` | Client → Data-Server: periodic character save (smPacket.h:19) |
| `smTRANSCODE_GETRECORDDATA` | `0x48470082` | Client → Data-Server: load character data (smPacket.h:20) |
| `smTRANSCODE_FAILRECORDDATA` | `0x48470083` | Server → Client: character data not found (new char) (smPacket.h:21) |
| `smTRANSCODE_RECORDRESULT` | `0x48470084` | Server → Client: save acknowledged (smPacket.h:22) |
| `smTRANSCODE_ID_GETUSERINFO` | `0x48470085` | Client → Server: request character list for account ID (smPacket.h:25) |
| `smTRANSCODE_ID_SETUSERINFO` | `0x48470086` | Server → Client: character list response (smPacket.h:26) |
| `smTRANSCODE_DELRECORDDATA` | `0x48470087` | Client → Server: delete a character (smPacket.h:27) |
| `smTRANSCODE_INSRECORDDATA` | `0x48470088` | Client → Server: create a character (smPacket.h:28) |
| `smTRANSCODE_ISRECORDDATA` | `0x48470089` | Client ↔ Server: check if character name exists (smPacket.h:29) |
| `smTRANSCODE_VERSION` | `0x4847008A` | Version / server-info check (smPacket.h:32) |
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | Heartbeat / network state check 1 (smPacket.h:34) |
| `smTRANSCODE_ADMINMODE` | `0x4847008C` | Client → Server: request admin mode (smPacket.h:36) |
| `smTRANSCODE_SET_OBJSERIAL` | `0x4847008D` | Server → Client: assign object serial (smPacket.h:38) |
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | Heartbeat 2 (smPacket.h:40) |
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | Heartbeat 3 (smPacket.h:41) |
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | Heartbeat 4 (smPacket.h:42) |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | Heartbeat 5 — echoed back with server notice (smPacket.h:43) |
| `smTRANSCODE_PLAYERINFO` | `0x48470020` | Server → Client: full player data (smPacket.h:93) |
| `smTRANSCODE_GETPLAYERINFO` | `0x48470021` | Client → Server: request another player's data (smPacket.h:94) |
| `smTRANSCODE_FAILCONNECT` | `0x48470023` | Server → Client: connection/auth failure (smPacket.h:95) |
| `smTRANSCODE_IPLIST` | `0x48471000` | Server → Client: nearby player IP list (smPacket.h:45) |
| `smTRANSCODE_PLAYLIST` | `0x48471003` | Server → Client: player list in area (smPacket.h:48) |
| `smTRANSCODE_CONTINUEDATA` | `0x48471004` | Client → Server: "send more list data" (smPacket.h:49) |
| `smTRANSCODE_SERVER_INFO` | `0x484700C0` | Server → Client: server list (smPacket.h:133) |
| `smTRANSCODE_PROCESSINFO` | `0x484700E4` | Client → Server: EXE checksum report (smPacket.h:151) |
| `smTRANSCODE_CLOSECLIENT` | `0x484700E6` | Server → Client: force disconnect / close (smPacket.h:152) |
| `smTRANSCODE_CHECKIP` | `0x484700E7` | Client → Server: sub-server IP verification (smPacket.h:153) |
| `smTRANSCODE_SAVECLIENT` | `0x484700E8` | Server → Client: request client to save state (smPacket.h:156) |
| `smTRANSCODE_ENCODE_PACKET` | `0x80010000` | Encryption envelope opcode 1 (smPacket.h:214) |
| `smTRANSCODE_ENCODE_PACKET2` | `0x90010000` | Encryption envelope opcode 2 (smPacket.h:215) |
| `smTRANSCODE_NPROTECT` | `0x50320700` | Server → Client: nProtect control command (smPacket.h:357) |
| `smTRANSCODE_GAMEGUARD_AUTH` | `0x50320710` | Client → Server: nProtect GameGuard auth response (smPacket.h:358) |
| `smTRANSCODE_XIGNCODE_PACKET` | `0x48470400` | XignCode data packet (smPacket.h:1016) |
| `smTRANSCODE_XIGNCODE_START` | `0x48470500` | XignCode start marker (smPacket.h:1017) |
| `smTRANSCODE_XTRAP_PACKET` | `0x48470300` | xTrap security packet (smPacket.h:1032; conditional on `_xTrap_GUARD` / `_XTRAP_GUARD_4_`) |
| `smTRANSCODE_ADMINMODE2` | `0x5047108C` | Admin mode variant 2 (smPacket.h:249) |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | Heartbeat 20 (smPacket.h:251) |

---

## 2. Common Packet Header

Every packet on the wire shares a two-DWORD prefix:

```
Offset  Size  Field
0       4     int  size   — total byte length of this packet
4       4     int  code   — opcode constant (smTRANSCODE_*)
8       ...   payload fields
```

The common `smTRANS_COMMAND` struct (smPacket.h:983–997) is reused for most simple commands:

```c
struct smTRANS_COMMAND {   // smPacket.h:983
    int  size;             // +0  total packet size
    int  code;             // +4  opcode
    int  LParam;           // +8
    int  WParam;           // +12
    int  SParam;           // +16
    int  EParam;           // +20
};                         // sizeof == 24 bytes
```

Encrypted packets are wrapped with `smTRANSCODE_ENCODE_PACKET` or `smTRANSCODE_ENCODE_PACKET2` as the outer `code`, and carry an inner replay-counter in the low 16 bits of the key word. See [`wire-format-and-encryption.md`](wire-format-and-encryption.md) for the full XOR+sequence scheme. The per-socket XOR byte lives in `smWINSOCK::bDecXor` / `bEncXor` (smwsock.h:200).

---

## 3. Socket / Connection Identities

The client maintains up to four simultaneous TCP connections (netplay.cpp:182–187):

| Variable | Purpose |
|---|---|
| `smWsockServer` | Main game server — NPC, monsters, items, movement |
| `smWsockDataServer` | Data/character server — save/load, character list, login auth |
| `smWsockUserServer` | User play data server — player-to-player traffic |
| `smWsockExtendServer` | Field extension server (optional) |

Configuration (`ConnectServer_Main`, netplay.cpp:527): each pointer is set from `smConfig.szServerIP`/`szDataServerIP`/`szUserServerIP`/`szExtendServerIP`. When the configured IPs are the same the client aliases multiple pointers to the same `smWINSOCK` object; a single physical connection then serves multiple logical roles (netplay.cpp:567,575,595).

The server side identifies which logical socket a packet arrives on by comparing the incoming `smWINSOCK *` against the stored pointers in `rsPLAYINFO::lpsmSock` (smPacket.h:1157).

The `GetServerSock()` helper (netplay.cpp:855) selects the right outgoing socket by `PLAY_SERVER_CODE_*` constants.

---

## 4. Ordered Packet Sequence: Launch to In-Game

The complete flow from application start to a player standing in a field:

```
Client                                        DataServer / LoginServer
------                                        --------------------------
1. TCP connect (smConnectSock)
   → [no packet, TCP SYN/ACK only]

2. ── smTRANSCODE_PROCESSINFO ──────────────►  (EXE checksum + path)
3. ── smTRANSCODE_ID_GETUSERINFO ───────────►  (login: ID + password)

                                              ◄── smTRANSCODE_FAILCONNECT  (auth failed)
                                                 OR
                                              ◄── smTRANSCODE_ID_SETUSERINFO (char list)
                                              ◄── smTRANSCODE_SERVER_INFO   (server list)

[Character select screen]
4. ── smTRANSCODE_ISRECORDDATA ─────────────►  (optional: check name exists)
5. ── smTRANSCODE_INSRECORDDATA ────────────►  (create character)
                                              ◄── smTRANSCODE_INSRECORDDATA (echo with WParam=TRUE/FALSE)
   OR
5. ── smTRANSCODE_DELRECORDDATA ────────────►  (delete character)

[User picks a character and clicks "Start"]
6. ── smTRANSCODE_GETRECORDDATA ────────────►  (request char data: name + checksum + version)

                                              ◄── smTRANSCODE_RECORDDATA (data part 1 of N)
                                              ◄── smTRANSCODE_RECORDDATA (…)
                                              ◄── smTRANSCODE_RECORDDATA (part N, Count==Total-1)
                                                 OR
                                              ◄── smTRANSCODE_FAILRECORDDATA (new char, no data)

                                              ◄── smTRANSCODE_CONNECTED  (object serial + server time)
                                              ◄── smTRANSCODE_NPROTECT   (optional nProtect remove)
                                              ◄── smTRANSCODE_GETCLIENT_FUNCPOS (optional: request func pos)

[Anti-cheat handshake]
7.    [GameGuard / XignCode / xTrap auth exchange — see §10]

[In-game: field loading]
8. ── smTRANSCODE_CHECK_NETSTATE  ──────────►  (heartbeat)
                                              ◄── smTRANSCODE_CHECK_NETSTATE echo
9. ── smTRANSCODE_ADMINMODE (optional) ─────►
10.── smTRANSCODE_RECORDDATA ───────────────►  (autosave every ~5 min)
                                              ◄── smTRANSCODE_RECORDRESULT
```

> **Note on OPENLIVE:** `smTRANSCODE_OPENLIVE` (`0x38000000`) is not sent by the game client directly. It arrives from an external OpenLive billing daemon connecting to the game server over a separate TCP connection. The server processes it in `RecvOpenLivePacket()` (Server/openlive.cpp:28–130). The opcode value (`0x38000000`) has the top byte `0x38`; ordinary game packets use top byte `0x48`, `0x50`, etc.

---

## 5. Packet: smTRANSCODE_PROCESSINFO (EXE Checksum Report)

**Opcode:** `0x484700E4`  
**Direction:** Client → DataServer  
**Socket:** `smWsockDataServer`  
**Trigger:** Called from `SendProcessInfo()` at connect time (netplay.cpp:503–521)

**Sender:** `SendProcessInfo()`, netplay.cpp:503

**Payload struct:** Reuses `TRANS_CHATMESSAGE` (smPacket.h:1718):

```c
struct TRANS_CHATMESSAGE {
    int    size;             // +0  varies: 32 + strlen(szMessage)
    int    code;             // +4  smTRANSCODE_PROCESSINFO
    DWORD  dwIP;             // +8  = dwExeCheckSum  (EXE CRC)
    DWORD  dwObjectSerial;   // +12 = dwExeCheckSum  (duplicate)
    char   szMessage[...];   // +16 szProcessPath (NUL-terminated path of the EXE)
};
```

**Server handler:** `case smTRANSCODE_PROCESSINFO`, OnSever.cpp:21074–21098  
The server compares `dwObjectSerial` against `rsServerConfig.dwClientCheckSum[]`. If no match is found and `ClientCheckOut` is set, `DisconnectUser()` is called immediately.

---

## 6. Packet: smTRANSCODE_ID_GETUSERINFO (Login / Account Auth Request)

**Opcode:** `0x48470085`  
**Direction:** Client → DataServer  
**Socket:** `smWsockDataServer`

**Payload struct:** `smTRANS_CHAR_COMMAND2` (smPacket.h:1847):

```c
struct smTRANS_CHAR_COMMAND2 {
    int    size;    // +0  sizeof(smTRANS_CHAR_COMMAND2)
    int    code;    // +4  smTRANSCODE_ID_GETUSERINFO
    int    LParam;  // +8  (unused here)
    int    WParam;  // +12 (unused here)
    int    SParam;  // +16 (unused here)
    char   szId[32];   // +20 account ID (EUC-KR, NUL-padded)
    char   szName[32]; // +52 password (plaintext, EUC-KR, NUL-padded)
};  // total: 84 bytes
```

**Server handler:** `case smTRANSCODE_ID_GETUSERINFO`, OnSever.cpp:22709–22786

Processing sequence on the server:
1. Copy `szId` → `lpPlayInfo->szID`; compute `lpPlayInfo->dwCode_ID = GetSpeedSum(szID)`.
2. Check `rsServerConfig.Disable_LogIn2` — if set, immediately send `smTRANSCODE_FAILCONNECT` with `EParam=1`.
3. Call `rsLogAccount(lpPlayInfo, szId, szName)` (OnSever.cpp:22743) which invokes `bSql_LogOn()` (DllServer.cpp:432) via the billing DLL thread (`LogSqlDataThreadProc`).
4. On auth success: call `lpRecordBase->SendUserDataToClient(szID, lpsmSock, szServerID)` (builds `TRANS_USERCHAR_INFO` and sends it as `smTRANSCODE_ID_SETUSERINFO`), then call `rsSendServerList(lpsmSock, ClanTicket)` (OnSever.cpp:27547).
5. On auth failure: send `smTRANSCODE_FAILCONNECT` with `WParam=(int)cbCnt, EParam=2` (OnSever.cpp:27554–27560).

**Note:** Authentication runs asynchronously in `LogSqlDataThreadProc` (DllServer.cpp). The actual `bSql_LogOn()` call is at DllServer.cpp:27351, protected by `EnterCriticalSection(&cSqlSection)`.

---

## 7. Packet: smTRANSCODE_ID_SETUSERINFO (Character List Response)

**Opcode:** `0x48470086`  
**Direction:** DataServer → Client  
**Socket:** `smWsockDataServer` (same physical connection)

**Payload struct:** `TRANS_USERCHAR_INFO` (record.h:192):

```c
#define sPLAY_CHAR_MAX  6

struct _TRANS_CHAR_INFO {              // record.h:179
    char   szName[32];       // +0   character name (EUC-KR)
    char   szModelName[64];  // +32  body model path
    char   szModelName2[64]; // +96  face model path
    DWORD  JOB_CODE;         // +160 job/class code
    int    Level;            // +164
    DWORD  Brood;            // +168 race
    DWORD  dwArmorCode;      // +172 armor display code
    int    StartField;       // +176 field number to enter
    int    PosX, PosZ;       // +180,+184 last logout position
    DWORD  dwTemp[13];       // +188 reserved
};  // 240 bytes each

struct TRANS_USERCHAR_INFO {           // record.h:192
    int    size;             // +0
    int    code;             // +4  smTRANSCODE_ID_SETUSERINFO
    char   szID[32];         // +8  account ID
    int    PlayUserCount;    // +40 number of valid characters (0–6)
    _TRANS_CHAR_INFO CharInfo[sPLAY_CHAR_MAX];  // +44  up to 6 entries
};  // 44 + 6*240 = 1484 bytes maximum
```

**Builder:** `rsRECORD_DBASE::SendUserDataToClient()` called from OnSever.cpp:27537 and record.cpp:3463.  
The server reads `sPLAY_USER_DATA` (record.h:170) from `userinfo\<ID>.dat`, iterates up to `sPLAY_CHAR_MAX` character names, loads `TRANS_RECORD_DATA` for each from `userdata\<name>.dat`, and fills `_TRANS_CHAR_INFO` fields (record.cpp:3463–3560). The actual struct size sent is `sizeof(TRANS_USERCHAR_INFO)` with all 6 slots (server sends the full struct even if fewer chars exist).

**Client handler:** The client stores the received list in `DownUserCharacterInfo[]` (HoBaram/HoLogin.cpp:546–552). The character select screen renders from this array.

---

## 8. Packet: smTRANSCODE_SERVER_INFO (Server/World List)

**Opcode:** `0x484700C0`  
**Direction:** DataServer → Client (sent immediately after `ID_SETUSERINFO` on successful auth)  
**Socket:** `smWsockDataServer`

**Payload struct:** `TRANS_SERVER_LIST` (smPacket.h:2394):

```c
#define TRANS_SERVER_MAX  8

struct _TRANS_SERVER_INFO {            // smPacket.h:2380
    char   szServerName[32];  // +0
    char   szServerIp1[20];   // +32  primary IP
    char   szServerIp2[20];   // +52  secondary IP
    char   szServerIp3[20];   // +72  tertiary IP
    DWORD  dwServerPort1;     // +92
    DWORD  dwServerPort2;     // +96
    DWORD  dwServerPort3;     // +100
    DWORD  ConnState;         // +104 connection status flags
};  // 108 bytes

struct TRANS_SERVER_LIST {             // smPacket.h:2394
    int    size, code;        // +0,+4  code = smTRANSCODE_SERVER_INFO
    char   szServerName[16];  // +8   this server's display name
    DWORD  dwServerTime_t;    // +24  Unix timestamp from server
    int    ClanTicket;        // +28  clan ticket code
    int    dwTemp[1];         // +32  reserved
    int    ClanServerCount;   // +36  number of clan servers in ServerInfo[]
    int    ServerCount;       // +40  number of game servers in ServerInfo[]
    _TRANS_SERVER_INFO ServerInfo[TRANS_SERVER_MAX];  // +44
};
```

**Sender:** `rsSendServerList(lpsmSock, ClanTicket)`, OnSever.cpp:27685–27699. Size sent is trimmed to exclude empty trailing `_TRANS_SERVER_INFO` entries:

```c
TransServerList.size = sizeof(TRANS_SERVER_LIST) -
    (sizeof(_TRANS_SERVER_INFO) *
     (TRANS_SERVER_MAX - (ServerCount + ClanServerCount)));
```

**Client side:** The client uses the IP/port fields from `ServerInfo[]` to establish `smWsockServer` and `smWsockUserServer` via `ConnectServer_GameMain()` (netplay.cpp:741 and netplay.cpp:742). The server name is displayed on the server selection screen (`szServerName` of the chosen entry).

**Validation / anti-cheat:** `rsCheckChildServer()` (OnSever.cpp:27702–27722) verifies that an incoming `smTRANSCODE_CHECKIP` packet's embedded IP matches one of the registered sub-server IPs from this list.

---

## 9. Packet: smTRANSCODE_FAILCONNECT (Connection / Auth Failure)

**Opcode:** `0x48470023`  
**Direction:** Server → Client  
**Socket:** `smWsockDataServer` or `smWsockServer`

**Payload:** `smTRANS_COMMAND` (24 bytes, `static_assert` in smPacket.h:976):

```
+0   int  size   = 24
+4   int  code   = smTRANSCODE_FAILCONNECT
+8   int  LParam = 0
+12  int  WParam = failure reason code (see table below)
+16  int  SParam = 0
+20  int  EParam = 1: refused before the account worker, 2: refused by the account worker
```

**Senders:**

| Location | EParam | Sent with | Cause |
|---|---|---|---|
| `ID_GETUSERINFO` case, `OnSever.cpp:22362` | 1 | `Send` (plain) | `Disable_LogIn2` |
| `ID_GETUSERINFO` case, `OnSever.cpp:22374` | 1 | `Send` (plain) | `rsLogAccount` could not queue the request (queue of 64 full, worker missing) |
| `LogAccountThreadProc`, `OnSever.cpp:26806–26816` | 2 | `Send2` (encrypted envelope) | account verification failed, `WParam = cbCnt` |

**`cbCnt` values from the account worker:**

| WParam | Cause | Evidence |
|---|---|---|
| 0 | ID is on the temporary login block list (unless the connection is an admin IP), or the IP is disabled | `OnSever.cpp:26593`, `26685` |
| -1 | unknown account (or ID longer than 32 bytes) | `AuthenticateGameAccount`, `Server/database/GameDatabase.cpp:123` |
| -2 | wrong password | same |
| -3 | account blocked or disabled; `ForeverBlockMode` block file | same; `OnSever.cpp` `rsCheckBlockUserFile` |
| -4 | another session with the same ID still has a socket and received a packet within 60 s (older sessions are disconnected first) | `OnSever.cpp:26700–26716` |

The temporary block list is described in
[Temporary login block](server-architecture.md#temporary-login-block).

**Client action:** `HoRecvMessage` (`app/HoLinkHeader.cpp:194`) stores the reply
by value. Encrypted replies are decoded into a `smTHREADSOCK` on the stack of
`rsTRANS_SERVER::RecvMessage` (`network/dispatch/netplay.cpp:1492`), and the
login screen reads the reply on a later frame, so the ID, server list, refusal
and character-command replies are all copied (`KeepReceivedPacket`,
`HoLinkHeader.cpp:168`). The copy uses the packet's own `size`, zero-fills the
rest and bounds the character and server counts and every string to their
array sizes. `HoOpening::Main` (`presentation/ui/login/HoOpening.cpp:1717–1767`)
closes the connection and maps `WParam` to a message: 0 → `ERROR_CONNECT`,
-1 → `ERROR_NO_ACCOUNT`, -2 → `ERROR_NO_PASSWORD`, -3 → `ERROR_NO_BETA_TESTER`,
-4 → `ERROR_NO_ACCOUNT_IN`, -5, -6, -8, -12, -13, -16 to -19, -23 and -24 to
their messages, and any other value to `ERROR_CONNECT`. A refusal therefore
always ends the attempt with a message; the login is retried only by a new
Enter press.

Earlier the reply pointer referenced the dead stack frame. The login screen
read an arbitrary `WParam`, cleared `StartConnectServerFlag` without setting an
error, and the Enter state that was still armed started a new login on the next
frame: the connect sound repeated rapidly and every frame opened a new
connection that the server refused again.

---

## 10. Packet: smTRANSCODE_INSRECORDDATA (Create Character)

**Opcode:** `0x48470088`  
**Direction:** Client → DataServer (send); DataServer → Client (echo with result)  
**Socket:** `smWsockDataServer`

**Payload (both directions):** `smTRANS_CHAR_COMMAND2` (smPacket.h:1847):

```
+0   int  size    = sizeof(smTRANS_CHAR_COMMAND2) = 84
+4   int  code    = smTRANSCODE_INSRECORDDATA
+8   int  LParam  (unused)
+12  int  WParam  = 0 on send; TRUE/FALSE on echo (creation success)
+16  int  SParam  (unused)
+20  char szId[32]   = account ID
+52  char szName[32] = new character name (EUC-KR)
```

**Client sender:** `TransUserCommand(smTRANSCODE_INSRECORDDATA, UserAccount, UserCharacterNewName)` called from HoBaram/HoLogin.cpp:2216 when user confirms character creation.

**Server handler:** `case smTRANSCODE_INSRECORDDATA`, OnSever.cpp:22788–22815:
1. Validates the client's session ID matches `lpTransCharCommand2->szId`.
2. Checks that no connected player already has the same name (`FindUserFromName2`).
3. Calls `lpRecordBase->InsertCharData(szID, szName)` to create the `userdata\<name>.dat` file and add the name to `userinfo\<ID>.dat`.
4. Echo the entire `smTRANS_CHAR_COMMAND2` back with `WParam=TRUE` (success) or `WParam=FALSE` (fail) (OnSever.cpp:22803).
5. On success: logs to SQL (`LOG_SQL_NEWCHAR`), stores `szName` in `lpPlayInfo->szName`, sets start-item flag if `rsServerConfig.StartUser_PresentItem` is set.

**Client receiver:** `WParam==TRUE` triggers removal of the creation UI and refresh of the character list. The new character appears in the list after the server sends `ID_SETUSERINFO` (which is not re-sent; the client typically re-requests via `ID_GETUSERINFO` or the server sends back the `smTRANS_CHAR_COMMAND2` echo directly and the client interprets it).

---

## 11. Packet: smTRANSCODE_DELRECORDDATA (Delete Character)

**Opcode:** `0x48470087`  
**Direction:** Client → DataServer  
**Socket:** `smWsockDataServer`

**Payload:** `smTRANS_CHAR_COMMAND2` (smPacket.h:1847), same layout as §10 with `szName` = character to delete.

**Client sender:** `TransUserCommand(smTRANSCODE_DELRECORDDATA, UserAccount, DownUserCharacterInfo[...].Name)` called from HoBaram/HoLogin.cpp:2157, after the message-box confirm ("OK" path).

**Server handler:** `case smTRANSCODE_DELRECORDDATA`, OnSever.cpp:22817–22842:
1. Verifies `lpPlayInfo->szID == lpTransCharCommand2->szId` (session match).
2. Refuses if `lpPlayInfo->szServerID[0]` is set (cross-server account — not managed here).
3. Calls `lpRecordBase->DeleteCharData(szID, szName)` — removes `userdata\<name>.dat`, moves it to `deleted\` backup folder, and removes the name from `userinfo\<ID>.dat`.
4. Logs to SQL (`LOG_SQL_DELCHAR`) with job code, exp, level, money.
5. Logs a `RecordDeleteCharacter()` file entry.
6. No explicit echo packet is sent; the client refreshes by re-displaying the character select.

---

## 12. Packet: smTRANSCODE_ISRECORDDATA (Check Character Name Exists)

**Opcode:** `0x48470089`  
**Direction:** Client → DataServer (query); DataServer → Client (echo with result)  
**Socket:** `smWsockDataServer`

**Payload (both directions):** `smTRANS_CHAR_COMMAND2` (smPacket.h:1847):

```
+12  int WParam  = 0 on query; result on echo: 0=does not exist, non-zero=exists
+52  char szId[32]   = account ID
+52  char szName[32] = name to check
```

**Server handler:** `case smTRANSCODE_ISRECORDDATA`, OnSever.cpp:22844–22853:
```c
lpTransCharCommand2->WParam = lpRecordBase->IsData(lpTransCharCommand2->szName);
lpsmSock->Send((char *)lpTransCharCommand2, lpTransCharCommand2->size, TRUE);
```
`IsData()` returns 0 if the name's dat file does not exist, non-zero if it does.

**Client usage:** The result flows into `ServerReturn` (polled in HoBaram/HoLogin.cpp state machine) and gates the creation UI's confirm dialog.

---

## 13. Packet: smTRANSCODE_GETRECORDDATA (Request Character Data / Select Character)

**Opcode:** `0x48470082`  
**Direction:** Client → DataServer  
**Socket:** `smWsockDataServer`  
**Trigger:** User double-clicks or confirms a character in the select screen (HoBaram/HoLogin.cpp:1329–1337, then game loading state transition)

**Payload:** `smTRANS_CHAR_COMMAND` (smPacket.h:1834):

```c
struct smTRANS_CHAR_COMMAND {
    int    size;     // +0  sizeof(smTRANS_CHAR_COMMAND) = sizeof(int)*5 + 32
    int    code;     // +4  smTRANSCODE_GETRECORDDATA
    int    LParam;   // +8  = 0 normally; non-zero = admin copy-mode
    int    WParam;   // +12 = dwExeCheckSum (client EXE CRC, anti-cheat)
    int    SParam;   // +16 = Client_Version (e.g. 3000 for Korean)
    char   szName[32]; // +20 character name to load
};  // 52 bytes total
```

**Server handler:** `case smTRANSCODE_GETRECORDDATA`, OnSever.cpp:22171–22706 (very long handler).

Key checks:
- Refuses if `!lpPlayInfo->szID[0]` (not logged in) — OnSever.cpp:22176.
- Version check: `lpTransCharCommand->SParam > rsServerConfig.LimitVersionMax` → refuse (OnSever.cpp:22178).
- EXE checksum: compares `WParam` against `rsServerConfig.dwClientCheckSum[]` (OnSever.cpp:22192–22204). On mismatch, logs a hack warning; if `ClientCheckOut` is set, disconnects.
- Calls `lpRecordBase->SendRecordDataToClient(lpPlayInfo, szName, lpsmSock, LParam)` which sends the character data in one or more `smTRANSCODE_RECORDDATA` parts (see §14), or sends `smTRANSCODE_FAILRECORDDATA` if no data file exists (new character path, OnSever.cpp:22321).
- On successful data load: fills `lpPlayInfo->smCharInfo` from the loaded record (OnSever.cpp:22399–22434), logs DB entry (`LOG_SQL_LOGIN`), then continues to send `smTRANSCODE_CONNECTED` (OnSever.cpp:21459), optional `smTRANSCODE_NPROTECT` (OnSever.cpp:22683), `smTRANSCODE_GETCLIENT_FUNCPOS` (OnSever.cpp:22669), and `SendFindCrack()` (OnSever.cpp:22679).

---

## 14. Packet: smTRANSCODE_RECORDDATA (Chunked Character Data)

**Opcode:** `0x48470081`  
**Direction:** DataServer → Client (during load); Client → DataServer (during autosave)  
**Socket:** `smWsockDataServer`

The full character record (`TRANS_RECORD_DATA`, record.h:137) is too large to fit in a single packet. It is split into chunks of at most `TRANS_RECORD_LEN = smSOCKBUFF_SIZE - 32` bytes.

**Chunk struct:** `TRANS_RECORD_DATAS` (record.h:158):

```c
struct TRANS_RECORD_DATAS {
    int    size;       // +0  actual size of this packet
    int    code;       // +4  smTRANSCODE_RECORDDATA
    int    Count;      // +8  0-based index of this chunk
    int    Total;      // +12 total number of chunks
    int    TransSize;  // +16 number of data bytes in szData[]
    char   szData[TRANS_RECORD_LEN]; // +20 raw chunk data
};
```

**TRANS_RECORD_DATA layout** (record.h:137) — what is chunked across multiple packets:

```c
struct TRANS_RECORD_DATA {
    int            size, code;       // +0,+4
    char           szHeader[8];      // +8  "RC 1.50" version tag
    smCHAR_INFO    smCharInfo;       // +16 full character status (large)
    sGAME_SAVE_INFO GameSaveInfo;    // after smCharInfo
    sTHROW_ITEM_INFO ThrowItemInfo[THROW_ITEM_INFO_MAX]; // dropped-item log
    int            ThrowItemCount;
    int            ItemCount;
    int            ItemSubStart;
    int            DataSize;
    BYTE           Data[sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX]; // inventory
};
```

**Server sender:** `rsRECORD_DBASE::SendRecordDataToClient()` (record.h:228) called from `GETRECORDDATA` handler.  
**Client receiver:** `rsRECORD_DBASE::RecvRecordDataFromServer()` (record.h:231). When `Count == Total-1`, reassembly is complete (record.cpp:2559,2571).

**Autosave (Client → DataServer):** Called from `SendRecordDataToServer()` (record.h:228). The autosave timer is 5 minutes (`RECORD_TIME_STEP = 5*60*1000`, netplay.cpp:60).

**Server save handler:** `case smTRANSCODE_RECORDDATA`, OnSever.cpp:21711–22167. Calls `RecvRecordDataFromClient()` (record.h:234). On save completion (`val==TRUE`):
- Sends `smTRANSCODE_RECORDRESULT` with `WParam=TRUE`, `SParam=rsBlessCastle.Tax`, `EParam=rsBlessCastle.dwMasterClan` (OnSever.cpp:22140–22146).
- Also validates checksum, level, money sanity; can disconnect on hack detection.

---

## 15. Packet: smTRANSCODE_FAILRECORDDATA (Character Data Not Found)

**Opcode:** `0x48470083`  
**Direction:** DataServer → Client  
**Socket:** `smWsockDataServer`

Sent when a newly created character has no saved data file yet (first-ever login of this character). Payload is a `smTRANS_CHAR_COMMAND` echoed back with:

```
+4   code    = smTRANSCODE_FAILRECORDDATA
+12  WParam  = lpPlayInfo->dwObjectSerial  (newly assigned)
+16  SParam  (LoginSafeKey low part, from rsGetLoginSafeKey())
```

**Server sender:** OnSever.cpp:22321–22329. After sending, the server also calls `SendSaveClientData()` to establish an initial empty record.

**Client action:** Receiving this code means "character exists but has no saved data" → this is a new character's first login. The client proceeds past the loading screen as if the data loaded successfully (the in-game defaults come from `smCHAR_INFO` defaults set server-side).

---

## 16. Packet: smTRANSCODE_RECORDRESULT (Save Acknowledged)

**Opcode:** `0x48470084`  
**Direction:** DataServer → Client  
**Socket:** `smWsockDataServer`

**Payload:** `smTRANS_COMMAND` (smPacket.h:983):

```
+8   LParam = 0
+12  WParam = TRUE (1) = success, FALSE (0) = failure
+16  SParam = rsBlessCastle.Tax          (current siege tax rate)
+20  EParam = (int)rsBlessCastle.dwMasterClan  (clan owning the castle)
```

**Sender:** OnSever.cpp:22140 (success), OnSever.cpp:21915 (failure).

**Client action:** On `WParam==TRUE`, the client updates the local siege-tax display and BlessCastle owner info. On `WParam==FALSE`, a retry save is queued.

---

## 17. Packet: smTRANSCODE_CONNECTED (Enter World Confirmation)

**Opcode:** `0x48470080`  
**Direction:** Server → Client

**Clock authority:** Only the `smWsockServer` connection initializes world time.

**Trigger:** The server's character-entry path sends the command after loading and validating the character (`src/Server/OnSever.cpp`, `smTRANSCODE_CONNECTED` sender).

**Payload:** `smTRANS_COMMAND` (smPacket.h:983):

```
+0   size   = 24
+4   code   = smTRANSCODE_CONNECTED
+8   LParam = dwTime (server GetCurrentTime() milliseconds)
+12  WParam = lpPlayInfo->dwObjectSerial  (unique 32-bit object ID for this session)
+16  SParam = not assigned by this sender; not used by this clock handler
+20  EParam = not assigned by this sender; not used by this clock handler
```

**Client action:** `rsTRANS_SERVER::RecvMessage` in
`src/network/dispatch/netplay.cpp` handles this opcode directly. The active
identity assignment uses `lpCurPlayer->smCharInfo.dwObjectSerial`; the older
assignment from WParam is commented out. On the main-server socket it converts
LParam to game minutes by division by 800, calls `UpdateGameClockFromWorldTime`
and stores the connected client/server timestamps. The signed int32 command
slots retain 32-bit timestamp bits through DWORD conversion. The server also
checks for duplicate character names with `FindUserFromName` and disconnects
the prior same-name session. See [world clock ownership](client-netplay.md#world-clock-ownership)
for heartbeat resynchronization and presentation interpolation.

**Server sender:** `lpsmSock->Send2(...)` in `src/Server/OnSever.cpp`.

---

## 18. Packet: smTRANSCODE_SYSTEM (Inter-Server System Packet)

**Opcode:** `0x48400000`  
**Direction:** Server ↔ Server (system line — not client-facing)  
**Socket:** `lpsmSock_SerToServer[]` (internal server-to-server connections, OnSever.cpp:1396)

**Payload:** `smTRANS_SYSTEM_COMMAND` (OnSever.cpp:1373):

```c
struct smTRANS_SYSTEM_COMMAND {
    int    size, code;          // +0,+4  code = smTRANSCODE_SYSTEM
    int    tCode;               // +8   sub-command (smTRANS_SYSCODE_*)
    DWORD  dwObjectSerial;      // +12
    DWORD  dwNameCode;          // +16
    int    x, y, z;            // +20,+24,+28
    DWORD  Param[32];           // +32  parameter block (128 bytes)
};  // 160 bytes
```

**Sub-command constants** (OnSever.cpp:1379):

| Constant | Value | Meaning |
|---|---|---|
| `smTRANS_SYSCODE_CONNECT` | `0x1000` | Server handshake |
| `smTRANS_SYSCODE_KILL_MONSTER` | `0x1100` | Propagate monster kill |
| `smTRANS_SYSCODE_GET_MONEY` | `0x1110` | Money drop propagation |
| `smTRANS_SYSCODE_GET_ITEM` | `0x1112` | Item drop propagation |
| `smTRANS_SYSCODE_DMG_USER_LIST` | `0x1120` | Damage-recipient list |
| `smTRANS_SYSCODE_NETSTATE` | `0x1200` | Net-state ping |
| `smTRANS_SYSCODE_NETSUCCESS` | `0x1250` | Net-state pong |
| `smTRANS_SYSCODE_CONNECT_USER` | `0x1300` | User connected on sub-server |
| `smTRANS_SYSCODE_USER_FAILED` | `0x1302` | User connection failed |
| `smTRANS_SYSCODE_EXP_INFO` | `0x1310` | EXP info forwarding |

**Server handler:** `case smTRANSCODE_SYSTEM`, OnSever.cpp:21069–21072 → `rsRecvSystemInfo(lpPlayInfo, SockInfo->Buff)`.

---

## 19. Packet: smTRANSCODE_OPENLIVE (Billing Server Packet)

**Opcode:** `0x38000000`  
**Direction:** OpenLive billing daemon → Game Server (external billing system, not client)  
**Socket:** Billing daemon connects over a separate TCP connection

**Payload:** `PACKET` struct (openlive.h — not shown in smPacket.h; raw structure read in `RecvOpenLivePacket`):

```c
// openlive.cpp:28 — PACKET contains:
//   int OpenLiveCode          sub-command
//   JUNGDATA jungdata {
//     char UserID[...]        account ID
//     char GPCode[...]        game-pay code
//     char Guid[...]          GUID
//     char DisuseDay[...]     billing expiry date string
//     char UsePeriod[...]     usage period (seconds as string)
//     char PCRno[...]         PC room record number
//   }
```

**Sub-commands** (openlive.cpp):

| OpenLiveCode | Action |
|---|---|
| 1 | User login: find user by ID, set `GpCode`, `DisuseDay`, `UsePeriod` in `rsPlayInfo[]`; send `RPACKET{code=1}` ACK back to billing daemon |
| 2 | Billing change request: calls `bSql_ChangeUserIdGpCodeGame()`; sends `RPACKET{code=1}` ACK |
| 100428 | Admin: clear admin IP whitelist |
| 100418 | Admin: add an IP to the admin whitelist |
| 100438 | Admin: remote shutdown if caller IP matches |

**Server handler:** `case smTRANSCODE_OPENLIVE`, OnSever.cpp:25533–25541 → `RecvOpenLivePacket(lpsmSock, SockInfo->Buff)` (openlive.cpp:28).

---

## 20. Packet: smTRANSCODE_SERVER_INFO — Payload Detail (already in §8)

See §8. Additional note: the `dwServerTime_t` field (Unix `time_t` cast to `DWORD`) is used by the client to compute `dwTime_ServerT` (netplay.cpp:208) for session timing.

---

## 21. Anti-Cheat / Security Packets

### 21.1 smTRANSCODE_NPROTECT (nProtect GameGuard Remove)

**Opcode:** `0x50320700`  
**Direction:** Server → Client  
**Socket:** `smWsockDataServer`  
**Trigger:** Sent after character data loads if `rsServerConfig.RemoveNProtectTime > 0` (OnSever.cpp:22682–22690)

**Payload:** `smTRANS_COMMAND`:

```
+12  WParam = 100   (remove command)
+16  SParam = 0
+20  EParam = 0
```

The client is expected to unload the nProtect DLL from memory after receiving this command.

### 21.2 smTRANSCODE_GAMEGUARD_AUTH (nProtect GameGuard Auth)

**Opcode:** `0x50320710`  
**Direction:** Client → Server (response); Server → Client (challenge, using `smTRANS_COMMAND_DWORD`)  
**Conditional:** Only compiled when `_npGAME_GUARD_AUTH` is defined (smPacket.h:9)

The GameGuard challenge is a DWORD value sent to the client. The client processes it through the CSAuth library and sends back a response `smTRANS_COMMAND_DWORD` with `WParam` = the computed auth value.

**Server handler:** `case smTRANSCODE_GAMEGUARD_AUTH`, OnSever.cpp:25208–25221:

```c
case smTRANSCODE_GAMEGUARD_AUTH:
    if (lpPlayInfo->csa.CheckAuthDword(
            ((smTRANS_COMMAND_DWORD *)SockInfo->Buff)->WParam) == FALSE) {
        // log hack, schedule disconnect in 10 seconds
    }
    lpPlayInfo->npGameGuard.Auth_Time =
        dwPlayServTime + rsServerConfig.GameGuard_Auth * (60*1000*3);
```

**`npGAME_GUARD_AUTH_INFO` struct** (smPacket.h:953):

```c
struct npGAME_GUARD_AUTH_INFO {
    DWORD Auth_Value;   // verification code received
    DWORD Auth_Time;    // time of last check
    DWORD Auth_Count;   // total checks sent
    DWORD Auth_Retry;   // retry count (if no response in 60s)
};
```

### 21.3 XignCode Packets

**Opcode START:** `smTRANSCODE_XIGNCODE_START` = `0x48470500`  
**Opcode DATA:** `smTRANSCODE_XIGNCODE_PACKET` = `0x48470400`  
**Conditional:** Only compiled when `_XIGNCODE_CLIENT` / `_XIGNCODE_SERVER` defined  
**Direction:** Both directions (handshake)

**Payload:** `XIGNCODE_PACKET` (smPacket.h:999):

```c
typedef struct _XIGNCODE_PACKET {
    int   size;             // +0
    int   code;             // +4  smTRANSCODE_XIGNCODE_PACKET or _START
    BYTE  data[512];        // +8  XignCode SDK opaque data
} XIGNCODE_PACKET;  // 520 bytes
```

Server functions (OnSever.cpp:1278–1282, conditional on `_XIGNCODE_SERVER`):
- `rsXignCode_selected_code_SendPacket(lpPlayInfo)` — sends challenge
- `rsXignCode_resultCode_Verify(lpPlayInfo, packet)` — verifies response

### 21.4 xTrap Packets

**Opcode:** `smTRANSCODE_XTRAP_PACKET` = `0x48470300`  
**Sub-commands:** `smXTRAP_COMMAND_LOGIN` = `0x00001000`, `smXTRAP_COMMAND_SECURITY` = `0x00001010`  
**Conditional:** `_xTrap_GUARD` or `_XTRAP_GUARD_4_`

**Payload structs** (smPacket.h:1036–1089 — two variant structs depending on compile flag):

```c
// _xTrap_GUARD variant:
struct smTRANS_XTRAP_ADDR {
    smTRANS_COMMAND smTransCommand;
    char Addr[528];   // CREATEKF_IN_SIZE client addr buffer
};

struct smTRANS_XTRAP_SECURITY {
    smTRANS_COMMAND smTransCommand;
    char serialkey[1088];  // CREATEKF_OUT_SIZE client output
};
```

Login sequence: Server calls `rsXTrap_Login(lpPlayInfo)` (OnSever.cpp:22702). Client receives an `ADDR` packet; the xTrap SDK processes it and returns a `SECURITY` packet. The server verifies via `rsXTrap_VerifyKey()`.

### 21.5 smTRANSCODE_CHECKIP (Sub-Server IP Verification)

**Opcode:** `0x484700E7`  
**Direction:** Client → DataServer  
**Socket:** `smWsockDataServer`

**Payload:** `smTRANS_CHAR_COMMAND` (smPacket.h:1834):

```
+8   LParam  = 0
+12  WParam  = local port or context
+16  SParam  = 0
+20  char szName[32] = IP address string being verified
```

**Server handler:** `case smTRANSCODE_CHECKIP`, OnSever.cpp:24748–24765:
- Calls `rsCheckChildServer(lpTransCharCommand->szName)`.
- If the IP is not in `TRANS_SERVER_LIST.ServerInfo[]`, logs a hack entry and sends `smTRANSCODE_CLOSECLIENT`.

---

## 22. Heartbeat / Network State Packets

Five heartbeat variants exist; they share the `smTRANS_COMMAND` structure and are echoed or acknowledged by the server.

| Opcode | Hex | Server handler |
|---|---|---|
| `smTRANSCODE_CHECK_NETSTATE` | `0x4847008B` | Echo back (no side effects) |
| `smTRANSCODE_CHECK_NETSTATE2` | `0x4847008E` | Echo back |
| `smTRANSCODE_CHECK_NETSTATE3` | `0x4847008F` | Echo back |
| `smTRANSCODE_CHECK_NETSTATE4` | `0x48470090` | Echo back |
| `smTRANSCODE_CHECK_NETSTATE5` | `0x48470091` | Sends server notice message if pending; echo (OnSever.cpp:24202–24211) |
| `smTRANSCODE_CHECK_NETSTATE20` | `0x5047008E` | Echo (variant) |

`CHECK_NETSTATE5` server response detail (OnSever.cpp:24209):

```c
lpTransCommand->size = sizeof(TRANS_ATTACKDATA);   // deliberate size mismatch to confuse packet analyzers
lpsmSock->Send2((char *)lpTransCommand, lpTransCommand->size, TRUE);
```

The `sizeof(TRANS_ATTACKDATA)` size is intentionally set as anti-sniffing camouflage — the echoed packet size does not match `smTRANS_COMMAND`.

---

## 23. Packet: smTRANSCODE_ADMINMODE (Admin Mode Handshake)

**Opcode:** `0x4847008C` / also `smTRANSCODE_ADMINMODE2` = `0x5047108C`  
**Direction:** Client → Server  
**Socket:** `smWsockServer` or `smWsockDataServer`

**Payload:** `smTRANS_COMMAND`:

```
+8   LParam = 0 = request mode; non-zero = some admin sub-command
+12  WParam = (unused on receive)
+16  SParam = HideMode flag (0 or 1)
```

**Server handler:** `case smTRANSCODE_ADMINMODE: case smTRANSCODE_ADMINMODE2:`, OnSever.cpp:24230–24246:
1. Sets `lpPlayInfo->AdminMode = 1`, `HideMode = SParam`.
2. Calls `rsCheckAdminPlayer()` which verifies the IP against `rsServerConfig.AdminIP[]` and `szAdminPassword[]`.
3. Forwards a `smTRANSCODE_CHECK_ADMINMODE` packet to the data server via `rsSendDataServer()`.

The client also receives `smTRANSCODE_CHECK_ADMINMODE` (`0x4847008C` with `WParam` = result) as an echo — UNVERIFIED whether this uses a separate opcode or the same value.

---

## 24. Packet: smTRANSCODE_ENCODE_PACKET / ENCODE_PACKET2 (Encryption Wrapper)

**Opcode 1:** `0x80010000`  
**Opcode 2:** `0x90010000`  
**Direction:** Both directions (all encrypted packets use one of these as the outer `code` word)

When XOR encryption is active, every outgoing packet is wrapped:

- `Send()` sends plaintext.
- `Send2()` / `Send3()` encrypt using the per-socket `bEncXor` / `dwEncPacketCode` (smwsock.h:198–200) and set the outer `code` to `smTRANSCODE_ENCODE_PACKET` or `smTRANSCODE_ENCODE_PACKET2`.
- The outer header's low 16 bits carry an incrementing sequence counter (`EncPacketSendCount`) used to detect replay attacks (`CheckEncRecvPacket`, smwsock.h:306–308).

**Server decode path** (OnSever.cpp:21004–21048):
```
if (dwPacketCode == ENCODE_PACKET)       → DecodePacket(Buff, DecBuff)
if (dwPacketCode == ENCODE_PACKET2 + x) → DecodePacket2(Buff, DecBuff, bDecXor)
```

`DecodePacket` / `DecodePacket2` functions are declared in smwsock.h:310–317. `ENCODE_PACKET2` is used after the server sends `rsProcessSafePacket()` (OnSever.cpp:22699) which negotiates a per-session XOR byte (`bDecXor`). From that point on, the server matches against `lpPlayInfo->dwDecPacketCode` rather than the static `ENCODE_PACKET` constant.

**See also:** [`wire-format-and-encryption.md`](wire-format-and-encryption.md) for full XOR algorithm and sequence-counter details.

---

## 25. Client-Side Receive Dispatch

### 25.1 rsTRANS_SERVER::RecvMessage (netplay.cpp:1482)

This is the **client-side** packet dispatcher. It receives all packets on `smWsockServer`, `smWsockDataServer`, `smWsockUserServer`, and `smWsockExtendServer`. It runs in the Winsock receive thread.

The function first handles the `MessageLoading` state (queuing certain packets while loading) (netplay.cpp:1523–1557), then checks for `ENCODE_PACKET` headers and decrypts (netplay.cpp:1573–1605), then dispatches on `IPData[1]` (the opcode at offset 4).

**Login / connect `case` entries visible in netplay.cpp:**

| Opcode | Handler location |
|---|---|
| `smTRANSCODE_PLAYLIST` | netplay.cpp:1642 — area player-list (commented out, no-op) |
| `smTRANSCODE_PLAYERINFO` | netplay.cpp:1687 — receive another player's full data |
| `smTRANSCODE_PLAYERINFO_Q` | netplay.cpp:1705 — quick player data |
| `smTRANSCODE_PLAYDATAGROUP` | netplay.cpp:1716 — grouped movement data |

**Dispatch ownership:** `CONNECTED`, `FAILCONNECT`, `SERVER_INFO`,
`ID_SETUSERINFO` and `RECORDDATA` have explicit cases in
`rsTRANS_SERVER::RecvMessage` in `src/network/dispatch/netplay.cpp`. Do not route
clock synchronization through an assumed separate UI-only handler: the main
connection's CONNECTED case initializes time directly, as described in section 17.

### 25.2 Server-Side: RecvMessage (OnSever.cpp:20927)

The server's `RecvMessage(smTHREADSOCK *SockInfo)` function (OnSever.cpp:20927) is the main incoming packet handler for all client connections. It:

1. Looks up `lpPlayInfo` from `SockInfo->smMySock` (the per-connection data).
2. Checks packet-rate limiting (`dwPacketAttackCount`, OnSever.cpp:20985–20994).
3. Decrypts `ENCODE_PACKET*` envelopes (OnSever.cpp:21004–21048).
4. Dispatches on `dwTransCode = IPData[1]` via a giant `switch` statement starting at OnSever.cpp:21066.

---

## 26. State Diagram

```
[App Start]
    │
    ▼ ConnectServer_InfoMain() — TCP connect to DataServer
[TCP Connected]
    │
    ▼ SendProcessInfo() → smTRANSCODE_PROCESSINFO
    │
    ▼ (user enters ID+password in login UI)
    │   smTRANSCODE_ID_GETUSERINFO ──────────────► [DataServer]
    │                                                     │ bSql_LogOn() (async)
    │   ◄── smTRANSCODE_FAILCONNECT (fail)               │
    │                OR                                   │
    │   ◄── smTRANSCODE_ID_SETUSERINFO (char list)       │
    │   ◄── smTRANSCODE_SERVER_INFO (server list)        │
    ▼
[Character Select Screen]
    │ optional: smTRANSCODE_ISRECORDDATA (check name)
    │ optional: smTRANSCODE_INSRECORDDATA (create char)
    │ optional: smTRANSCODE_DELRECORDDATA (delete char)
    │
    ▼ ConnectServer_GameMain() — TCP connect to GameServer (from SERVER_INFO)
    │
    ▼ (user selects char, clicks Start)
    │   smTRANSCODE_GETRECORDDATA ───────────────► [DataServer]
    │                                                     │
    │   ◄── smTRANSCODE_RECORDDATA × N (chunks)         │
    │        OR                                          │
    │   ◄── smTRANSCODE_FAILRECORDDATA (new char)       │
    │                                                     │
    │   ◄── smTRANSCODE_CONNECTED (serial + time)       │
    │   ◄── smTRANSCODE_NPROTECT (optional, remove GG)  │
    │   ◄── smTRANSCODE_GETCLIENT_FUNCPOS (optional)    │
    ▼
[Anti-cheat handshake: GameGuard/XignCode/xTrap auth exchange]
    ▼
[In-Game Field]
    │   periodic smTRANSCODE_CHECK_NETSTATE* (heartbeats)
    │   periodic smTRANSCODE_RECORDDATA (autosave every 5 min)
    │   ◄── smTRANSCODE_RECORDRESULT (save ack)
    ▼
[Logout: smTRANSCODE_RECORDDATA (final save) → smTRANSCODE_RECORDRESULT → TCP close]
```

---

## 27. Character Data Structures Involved

### smCHAR_INFO (smPacket.h:644)

The central character status struct embedded in `TRANS_RECORD_DATA` and `smTRNAS_PLAYERINFO`. Selected fields relevant to login:

| Field | Type | Offset | Meaning |
|---|---|---|---|
| `szName[32]` | char[] | +0 | Character name (EUC-KR) |
| `szModelName[64]` | char[] | +32 | Body model .ini path |
| `szModelName2[60]` | char[] | +96 | Face model .ini path |
| `ModelNameCode2` | DWORD | +156 | Model code |
| `dwObjectSerial` | DWORD | +160 | Unique session object ID |
| `JOB_CODE` | DWORD | +180 | Job/class code |
| `Level` | int | +184 | Character level |
| `dwLoginServerIP` | DWORD | near end | IP of the login server |
| `dwLoginServerSafeKey` | DWORD | near end | Anti-cheat login key |
| `wVersion[2]` | WORD[2] | near end | Struct version |

### rsPLAYINFO (smPacket.h:1095)

Server-side per-connection state struct (lives in `rsPlayInfo[]` array, OnSever.cpp:808):

| Field | Meaning |
|---|---|
| `szID[32]` | Account ID (set at ID_GETUSERINFO) |
| `szName[32]` | Character name (set at GETRECORDDATA) |
| `dwCode_ID` | `GetSpeedSum(szID)` — fast hash for lookup |
| `dwCode_Name` | `GetSpeedSum(szName)` |
| `dwDecPacketCode` | Per-session dynamic XOR packet code |
| `bPacketXor[2]` | XOR bytes for packet decryption |
| `smCharInfo` | Live smCHAR_INFO copy |
| `lpsmSock` | Owning socket pointer |
| `dwObjectSerial` | Unique object ID |
| `AdminMode` | 0=normal, 1+=admin |
| `ClanTicketCode` | Issued after successful login |

---

## 28. Version Checking

**Client version constants** (netplay.cpp:89–170):

| Build flavor | `CLIENT_VERSION_NUM` |
|---|---|
| Korean | 3000 |
| Chinese | 1031 (debug: 15031) |
| Japanese | 4100 (debug: 15100) |
| Taiwan | 3003 |
| English | 3122 (debug: 15122) |
| Vietnam | 10565 (debug: 15565) |
| Thai | 3223 (debug: 15223) |
| Brazil | 4135 (debug: 15135) |
| Argentina | 4005 (debug: 15005) |

`Client_Version` (netplay.cpp:174) = `CLIENT_VERSION_NUM`.  
`CLIENT_VERSION_CHECK` = `-CLIENT_VERSION_NUM * 2`.

`CheckServerInfo()` (netplay.cpp:487):
```c
if ((-Client_Version*2) != CLIENT_VERSION_CHECK) → SetGameError(1)  // version mismatch
if (Client_Version < lpTransCommand->WParam)      → SetGameError(1)  // too old
if (lpTransCommand->LParam > 0)                   → SetGameError(2)  // server full
```

`Server_LimitVersion = 167` (netplay.cpp:175) — server's minimum required client version.

The server checks `lpTransCharCommand->SParam > rsServerConfig.LimitVersionMax` in the `GETRECORDDATA` handler (OnSever.cpp:22178).

---

## 29. OpenLive (openlive.h) Structures

The `openlive.cpp` file uses `PACKET` and `RPACKET` structs defined in `Server/openlive.h` (not fully visible in the studied source). From the code in openlive.cpp:

- `PACKET::OpenLiveCode` — int, sub-command
- `PACKET::jungdata.UserID` — char[], account ID
- `PACKET::jungdata.GPCode` — char[], game-pay group code
- `PACKET::jungdata.Guid` — char[], billing GUID
- `PACKET::jungdata.DisuseDay` — char[], expiry timestamp as decimal string
- `PACKET::jungdata.UsePeriod` — char[], remaining seconds as decimal string
- `PACKET::jungdata.PCRno` — char[], PC-room record number as decimal string

Response:
```c
struct RPACKET {
    int   size;
    int   code;   // 1 = success
    char  UserID[...];
};
```

---

## 30. Known Gaps / UNVERIFIED Items

- `smTRANSCODE_VERSION` (`0x4847008A`) is defined but no send or receive handler was located in the studied source. It may be dead code or part of an older protocol variant — **UNVERIFIED**.
- `smTRANSCODE_SET_OBJSERIAL` (`0x4847008D`) is defined (smPacket.h:38) but no explicit handler was found — **UNVERIFIED**.
- `SendUserDataToClient()` (record.h:228, record.cpp) sends `smTRANSCODE_ID_SETUSERINFO`; the exact `Send` / `Send2` call site in `record.cpp` around line 3463–3560 was reviewed but not shown in full detail here.
- The `openlive.h` struct definitions are partially inferred from openlive.cpp usage; the header was not directly read.
- XignCode `_XIGNCODE_CLIENT` / `_XIGNCODE_SERVER` conditional compile is not set in the studied `NetType.h` — these code paths are disabled in this build.
- `rsProcessSafePacket()` / `rsCompareSafePacket()` which enable per-session `ENCODE_PACKET2` are referenced (OnSever.cpp:22699, 21040) but their implementations were not located — **UNVERIFIED**.
