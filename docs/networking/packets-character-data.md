# Character Data & Persistence (DataServer) Protocol

> **Scope**: Every opcode that carries character save/load data, account user-info, and the
> chunked transfer wrapper that moves large blobs over the wire.  Combat, movement, and
> world-state packets are out of scope; see `docs/networking/packets-combat-skills.md` and
> `docs/networking/packets-world-movement.md`.
>
> **Cross-references**
> - `docs/systems/record-replay.md` — high-level save-system overview
> - `docs/server/database-and-sql.md` — SQL logging of save events
> - `docs/networking/wire-format-and-encryption.md` — XOR cipher, packet framing

---

## 1. Opcode Table

All opcodes are 32-bit unsigned constants defined in `src/network/protocol/smPacket.h`.

| Constant | Value | Direction | Socket |
|---|---|---|---|
| `smTRANSCODE_RECORDDATA` | `0x48470081` | bidirectional (chunked) | `smWsockDataServer` |
| `smTRANSCODE_GETRECORDDATA` | `0x48470082` | Client → DataServer | `smWsockDataServer` |
| `smTRANSCODE_FAILRECORDDATA` | `0x48470083` | DataServer → Client | `smWsockDataServer` |
| `smTRANSCODE_RECORDRESULT` | `0x48470084` | DataServer → Client | `smWsockDataServer` |
| `smTRANSCODE_ID_GETUSERINFO` | `0x48470085` | Client → DataServer | `smWsockDataServer` |
| `smTRANSCODE_ID_SETUSERINFO` | `0x48470086` | DataServer → Client | `smWsockDataServer` |
| `smTRANSCODE_DELRECORDDATA` | `0x48470087` | Client → DataServer | `smWsockDataServer` |
| `smTRANSCODE_INSRECORDDATA` | `0x48470088` | Client → DataServer | `smWsockDataServer` |
| `smTRANSCODE_ISRECORDDATA` | `0x48470089` | Client → DataServer | `smWsockDataServer` |
| `smTRANSCODE_WAREHOUSE` | `0x48470047` | Client → GameServer | `smWsockServer` |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | bidirectional | `smWsockServer` |

Source: `src/network/protocol/smPacket.h` lines 19–29, 80–82.

### Socket identity note

`smWsockDataServer` (declared `src/network/dispatch/netplay.cpp`) is the Winsock handle for the DataServer
connection.  If `smConfig.szDataServerIP` is empty, `smWsockDataServer` falls back to
`smWsockServer` (same TCP connection used for the game server).  See
`src/network/dispatch/netplay.cpp` `ConnectServer_Main()` around line 528.

---

## 2. File Layout on Disk (DataServer)

All paths are relative to the server working directory.  Functions are in `src/persistence/characters/record.cpp`.

| Type | Path template | Function |
|---|---|---|
| Character save | `DataServer\userdata\{hash}\{name}.dat` | `GetUserDataFile()` line 237 |
| Backup copy | `DataServer\userdata_backup\{hash}\{name}.dat` | `GetUserDataBackupFile()` line 364 |
| Deleted character | `DataServer\deleted\{name}.dat` | `GetDeleteDataFile()` line 356 |
| Account user-info | `DataServer\userinfo\{hash}\{id}.dat` | `GetUserInfoFile()` line 212 |
| Warehouse | `DataServer\warehouse\{hash}\{id}.war` | `GetWareHouseFile()` line 372 |
| Post box | `PostBox\{hash}\{id}.dat` | `GetPostBoxFile()` line 187 |

`{hash}` = `GetUserCode(name)` (`src/persistence/characters/record.cpp`): byte-sum of lowercase name characters
modulo 256, giving a 0–255 subdirectory that shards 256 buckets.

File names containing non-ASCII characters are hex-encoded by `EncodeFileName()`
(`src/persistence/characters/record.cpp`).

Canonical character .dat records are encoded by LegacyRecordData, with a 1788-byte
fixed header and variable Data payload; native sizeof is not the schema. Account
user-info and post-box .dat files are different formats.  `.war` files are raw `TRANS_WAREHOUSE`
structs.  There is no file header beyond what the structs contain.

---

## 3. Key Structs

### 3.1 `TRANS_RECORD_DATAS` — chunked transfer envelope

Defined in `src/persistence/characters/record.h` line 156.

```
TRANS_RECORD_DATAS {
  offset  0  int  size        // total bytes in this UDP/TCP send (header+data = TransSize+20)
  offset  4  int  code        // always smTRANSCODE_RECORDDATA (0x48470081)
  offset  8  int  Count       // zero-based fragment index
  offset 12  int  Total       // total fragment count for this transfer
  offset 16  int  TransSize   // bytes of payload in szData[] for this fragment
  offset 20  char szData[TRANS_RECORD_LEN]   // raw TRANS_RECORD_DATA bytes
}
```

`TRANS_RECORD_LEN` = `smSOCKBUFF_SIZE - 32` = `8192 - 32` = **8160 bytes**
(`smSOCKBUFF_SIZE` defined as 8192 in `src/network/transport/smwsock.h`).

Every fragment `size` field = `TransSize + 20` (the five ints before `szData`); a fragment whose `size` is smaller than that is refused.

### 3.2 `TRANS_RECORD_DATA` — full character save blob

Defined in `src/persistence/characters/record.h` line 134.

```
TRANS_RECORD_DATA {
  offset   0  int          size            // total blob size in bytes
  offset   4  int          code            // smTRANSCODE_RECORDDATA (0x48470081)
  offset   8  char         szHeader[8]     // "RC 1.50" (szRecordHeader, record.cpp:27)
  offset  16  smCHAR_INFO  smCharInfo      // full character stats (see §3.3)
  offset   ?  sGAME_SAVE_INFO GameSaveInfo // persistent game state (see §3.4)
  offset   ?  sTHROW_ITEM_INFO ThrowItemInfo[64]  // recently discarded items
  offset   ?  int          ThrowItemCount  // count of valid ThrowItemInfo entries
  offset   ?  int          ItemCount       // number of compressed item records
  offset   ?  int          ItemSubStart    // index where equipment items begin
  offset   ?  int          DataSize        // byte length of the Data[] payload
  offset   ?  BYTE         Data[sizeof(sRECORD_ITEM)*200]  // Z/NZ compressed items
}
```

`RECORD_ITEM_MAX` = 200 (`src/persistence/characters/record.h`).

`dwRecordVersion` = 170 (`src/persistence/characters/record.cpp`). The `GameSaveInfo.Head` field stores this
version number; `SendRecordDataToClient` refuses a record of another version (logged).

### 3.3 `smCHAR_INFO` — character statistics

Defined in `src/network/protocol/smPacket.h` line 644.  Selected fields:

| Field | Type | Notes |
|---|---|---|
| `szName[32]` | char[] | EUC-KR character name |
| `szModelName[64]` | char[] | 3-D model filename |
| `szModelName2[60]` | char[] | secondary model filename |
| `ModelNameCode2` | DWORD | model code added to fix a bug |
| `dwObjectSerial` | DWORD | server-assigned unique object ID |
| `ClassClan` | int | clan membership (reset to 0 on load) |
| `State` | int | must equal `smCHAR_STATE_USER` on load |
| `SizeLevel` | int | character size tier 0–3; set to 0x1001+ during birthday event |
| `JOB_CODE` | DWORD | job/class code |
| `Level` | int | character level |
| `Strength` | int | STR stat |
| `Spirit` | int | INT stat |
| `Talent` | int | TAL stat |
| `Dexterity` | int | DEX stat |
| `Health` | int | CON stat |
| `Accuracy` | int | relative hit rate |
| `Attack_Rating` | int | hit rating |
| `Attack_Damage[2]` | int[] | [0]=min, [1]=max damage |
| `Attack_Speed` | int | attack speed |
| `Shooting_Range` | int | ranged weapon range |
| `Critical_Hit` | int | crit chance (×1.5 damage) |
| `Defence` | int | defence rating |
| `Chance_Block` | int | block rate |
| `Absorption` | int | absorption rate |
| `Move_Speed` | int | movement speed |
| `Sight` | int | sight range |
| `Weight[2]` | short[] | [0]=current, [1]=max carry weight |
| `Resistance[8]` | short[] | elemental resistance per element |
| `Attack_Resistance[8]` | short[] | elemental attack power per element |
| `Life[2]` | int[] | [0]=current HP, [1]=max HP |
| `Mana[2]` | int[] | [0]=current MP, [1]=max MP |
| `Stamina[2]` | int[] | [0]=current SP, [1]=max SP |
| `Life_Regen` | float | HP regeneration |
| `Mana_Regen` | float | MP regeneration |
| `Stamina_Regen` | float | SP regeneration |
| `Exp` | int | lower 32 bits of experience |
| `Exp_High` | int | upper 32 bits of experience |
| `Next_Exp` | int | experience required for next level |
| `Money` | int | gold held by character |
| `MonsterDefinition` | int | the server's monster definition index + 1; 0 for players |
| `Brood` | DWORD | race/brood code |
| `StatePoint` | int | unspent stat points |
| `bUpdateInfo[4]` | BYTE[] | change counter |
| `ArrowPosi[2]` | short[] | inventory arrow-slot position |
| `Potion_Space` | int | potion belt size |
| `LifeFunction` | int | HP growth function |
| `ManaFunction` | int | MP growth function |
| `StaminaFunction` | int | SP growth function |
| `DamageFunction[2]` | short[] | [0]=melee, [1]=ranged damage function |
| `RefomCode` | DWORD | reform code |
| `ChangeJob` | DWORD | secondary job transition code |
| `JobBitMask` | DWORD | job unlock bit flags |
| `wPlayerKilling[2]` | WORD[] | PK count / jail state |
| `wPlayClass[2]` | WORD[] | character tier (boss rank for monsters) |
| `dwEventTime_T` | DWORD | event time limit (birthday event) |
| `sEventParam[2]` | short[] | [0]=event code, [1]=event parameter |
| `sPresentItem[2]` | short[] | guaranteed gift item info |
| `GravityScroolCheck[2]` | short[] | gravity scroll check |
| `dwTemp[11]` | DWORD[] | reserved |
| `dwLoginServerIP` | DWORD | IP of the login server |
| `dwLoginServerSafeKey` | DWORD | server-generated login security key |
| `wVersion[2]` | WORD[] | struct version; [1] cleared to 0 on each load |

`smCHAR_INFO_QUICK_SIZE` = 192 bytes; `smCHAR_INFO_QUICK_SIZE2` = 356 bytes (through `ArrowPosi`)
(`src/network/protocol/smPacket.h`).  These abbreviated sizes are used for in-game broadcast
packets only, not for save/load.

### 3.4 `sGAME_SAVE_INFO` — persistent game state

Defined in `src/persistence/characters/record.h`.  Key fields:

| Field | Type | Notes |
|---|---|---|
| `Head` | DWORD | record version (must equal 160; the server refuses to load any other) |
| `PlayStageNum` | int | field/zone number where character logs out |
| `CameraMode` | int | camera mode at logout |
| `PosX` | int | logout X coordinate |
| `PosZ` | int | logout Z coordinate |
| `LastMoeny` | int | unsaved money delta flag |
| `dwChkSum_CharInfo` | DWORD | `GetCharInfoCode()` weighted checksum of `smCHAR_INFO` |
| `SkillInfo` | RECORD_SKILL | offset 28: skill point allocation and mastery (see §3.5) |
| `SaveTime` | signed int32 | UTC timestamp of last server-side save |
| `PCRNo` | int | billing room number (set server-side from `Bl_RNo`) |
| `EventPlay[2]` | short[] | [0]=billing event flags, [1]=unused |
| `sPetInfo[2]` | short[] | pet data |
| `sPotionUpdate[2]` | short[] | potion monitor sync counters |
| `sPotionCount[3][4]` | short[][] | per-slot potion usage counts |
| `wForceOrbUsing[2]` | WORD[] | force orb slot usage state |
| `dwLevelQuestLog` | DWORD | level-quest progress bitmask (fed to `ReformCharStatePoint`) |
| `ShortKey_NormalAttack` | int | hotkey slot for normal attack |
| `BlessCastleTax` | int | Bless Castle tax rate (injected server-side on load) |
| `dwBlessCastleMaster` | DWORD | Bless Castle master clan ID (injected server-side on load) |
| `dwElementaryQuestLog` | DWORD | elementary quest bitmask |
| `dwTime_PrimeItem_*` | DWORD | various prime-item expiry timestamps |
| `TotalSubExp` | int | low 32 bits of the 64-bit session sub-EXP total (server-granted EXP received plus EXP lost), unmasked; see `TotalSubExp_High` |
| `TotalMoney` | int | cumulative money handled |
| `TotalExp` | int | low 32 bits of the 64-bit session EXP total, XOR'd with `PosX`; see `TotalExp_High` |
| `szMasterID[32]` | char[] | master character ID |
| `QuestInfo` | sQUEST_INFO | active quest data |
| `LastQuestInfo` | sLAST_QUEST_INFO | completed quest log |
| `TT_ServerID` | DWORD | tournament-server ID word |
| `wLifeBoosterUsing[2]` | WORD[] | life booster item state |
| `wManaBoosterUsing[2]` | WORD[] | mana booster item state |
| `wStaminaBoosterUsing[2]` | WORD[] | stamina booster item state |
| `wSkillDelayUsing[2]` | WORD[] | skill-delay item state |
| `TotalSubExp_High` | int | offset 392: high 32 bits of `TotalSubExp` (0 in older saves) |
| `TotalExp_High` | int | offset 396: high 32 bits of `TotalExp`, not XOR-masked (0 in older saves) |
| `ChangeJob5Quest` | `Priston::ChangeJob5Quest::Progress` | offset 400, 16 bytes: tier-5 quest progress (State, MonsterCode, Kills, SecondsLeft). The server overwrites the client's copy on every save (`rsChangeJob5QuestSave`) |
| `EliteQuest` | `Priston::EliteQuest::Progress` | offset 416, 20 bytes: elite skill-point quest progress (Quest, State, Kills, Flags, SecondsLeft). On every save the server overwrites it, the completed bits `0xFFFFF800` of `dwElementaryQuestLog` and bit `0x10000000` of `dwLevelQuestLog` (`rsEliteQuestSave`) |
| `dwTemp2[19]` | DWORD[] | reserved, offsets 436–511 (`sGAME_SAVE_INFO` stays 512 bytes) |

### 3.5 `RECORD_SKILL` — skill allocation

Defined in `src/persistence/characters/record.h`.

```
RECORD_SKILL {                        // 84 bytes
  BYTE  bSkillPoint[20]    // learned level per skill slot
  WORD  wSkillMastery[20]  // mastery per skill slot
  BYTE  bShortKey[20]      // hotkey (low nibble) and mouse button (high nibble) per slot
  WORD  wSelectSkill[2]    // left and right selected skill (SkillNum+1, 0 = normal attack)
}
```

Slot n (1..`SKILL_SLOT_COUNT` = 20, `src/game/skills/SkillSlots.h`) is at index n-1.

### 3.6 `sRECORD_ITEM` — single inventory item (pre-compression)

Defined in `src/persistence/characters/record.h`.

```
sRECORD_ITEM {
  int      ItemCount    // inventory slot index
  int      x, y        // inventory grid position
  int      ItemPosition // body-slot assignment (-1 = held by mouse cursor)
  sITEMINFO sItemInfo  // full item data
}
```

Items are stored in `TRANS_RECORD_DATA.Data[]` compressed with the Z/NZ algorithm via
`EecodeCompress()` / `DecodeCompress()` (`src/persistence/characters/record.cpp` around lines 1062 and in
`ResotrRecordData()`).  Inventory items come first (indices 0–`ItemSubStart-1`); equipment
items follow (indices `ItemSubStart`–`ItemCount-1`).  An item held by the mouse cursor is
appended last with `ItemPosition = -1`.

### 3.7 `smTRANS_CHAR_COMMAND` — small named command

Defined in `src/network/protocol/smPacket.h`.

```
smTRANS_CHAR_COMMAND {
  int  size       // sizeof(smTRANS_CHAR_COMMAND) = 52 bytes
  int  code       // opcode
  int  LParam
  int  WParam
  int  SParam
  char szName[32] // character name (EUC-KR)
}
```

Used by: `smTRANSCODE_GETRECORDDATA` (client→server).

### 3.8 `smTRANS_CHAR_COMMAND2` — named command with account ID

Defined in `src/network/protocol/smPacket.h`.

```
smTRANS_CHAR_COMMAND2 {
  int  size        // sizeof(smTRANS_CHAR_COMMAND2) = 84 bytes
  int  code        // opcode
  int  LParam
  int  WParam
  int  SParam
  char szId[32]    // account ID
  char szName[32]  // character name (EUC-KR)
}
```

Used by: `smTRANSCODE_ID_GETUSERINFO`, `smTRANSCODE_DELRECORDDATA`,
`smTRANSCODE_INSRECORDDATA`, `smTRANSCODE_ISRECORDDATA` (all client→server).
Responses are also cast to this type client-side (`HoLinkHeader.cpp:147`).

### 3.9 `smTRANS_COMMAND` — generic parameter command

Defined in `src/network/protocol/smPacket.h`.

```
smTRANS_COMMAND {
  int  size    // sizeof(smTRANS_COMMAND) = 24 bytes
  int  code    // opcode
  int  LParam
  int  WParam
  int  SParam
  int  EParam
}
```

Used by: `smTRANSCODE_FAILRECORDDATA`, `smTRANSCODE_RECORDRESULT`.

### 3.10 `sPLAY_USER_DATA` — account character list on disk

Defined in `src/persistence/characters/record.h`.

```
sPLAY_USER_DATA {
  char szHeader[16]         // format identifier
  char szID[32]             // account ID
  char szCharName[6][32]    // up to 6 character names (EUC-KR)
}
```

`sPLAY_CHAR_MAX` = 6 (`src/persistence/characters/record.h`).

### 3.11 `TRANS_USERCHAR_INFO` — character list packet

Defined in `src/persistence/characters/record.h`.

```
TRANS_USERCHAR_INFO {
  int  size, code            // code = smTRANSCODE_ID_SETUSERINFO (0x48470086)
  char szID[32]              // account ID
  int  PlayUserCount         // number of valid CharInfo[] entries
  _TRANS_CHAR_INFO CharInfo[6]  // per-character summary (see §3.12)
}
```

### 3.12 `_TRANS_CHAR_INFO` — per-character summary in account list

Defined in `src/persistence/characters/record.h`.

```
_TRANS_CHAR_INFO {
  char  szName[32]        // character name (EUC-KR)
  char  szModelName[64]   // 3-D model filename
  char  szModelName2[64]  // secondary model filename
  DWORD JOB_CODE          // job code
  int   Level             // character level
  DWORD Brood             // race code
  DWORD dwArmorCode       // equipped armor code
  int   StartField        // starting field/zone number
  int   PosX, PosZ        // logout coordinates
  DWORD dwTemp[13]        // reserved
}
```

### 3.13 `TRANS_WAREHOUSE` — warehouse data packet/file

Defined in `src/network/protocol/smPacket.h`.

```
TRANS_WAREHOUSE {
  int    size, code       // code = smTRANSCODE_WAREHOUSE (0x48470047)
  DWORD  dwChkSum         // weighted byte checksum of decompressed sWAREHOUSE
  WORD   wVersion[2]      // warehouse format version; [0] = Version_WareHouse
  int    WareHouseMoney   // stored = actual money + 2023 (obfuscation offset)
  int    UserMoney        // user money mirror (zeroed before send)
  DWORD  dwTemp[5]        // reserved
  int    DataSize         // byte length of compressed Data[]
  BYTE   Data[sizeof(sITEM)*100+256]  // Z/NZ compressed sWAREHOUSE
}
```

Warehouse money obfuscation: stored value = `actualMoney + 2023`; decoded as
`storedValue - 2023` (`src/persistence/characters/record.cpp`, `3917`).

Warehouse checksum: `dwChkSum = sum( byte[i] * (i+1) )` over all bytes of the decompressed
`sWAREHOUSE` (`src/persistence/characters/record.cpp`, `3237`).

---

## 4. Packet Reference

### 4.1 `smTRANSCODE_GETRECORDDATA` (0x48470082) — Request Character Load

**Direction**: Client → DataServer  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_CHAR_COMMAND` (52 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 52 | sizeof(smTRANS_CHAR_COMMAND) |
| `code` | `0x48470082` | |
| `LParam` | `FALSE` (0) | |
| `WParam` | `dwExeCheckSum` | client binary checksum (anti-tamper) |
| `SParam` | `Client_Version` | client version number |
| `szName[32]` | character name | EUC-KR encoded |

**Sender**: `SendGetRecordData()` in `src/network/dispatch/netplay.cpp`.
Called when the player selects a character in the login screen or when the game server sends
a prompt to load the character.

**Server handler**: `case smTRANSCODE_GETRECORDDATA:` in
`src/Server/OnSever.cpp`.

Server-side processing:
1. Validates no duplicate login for the same character name.
2. Allocates or reuses a `rsRECORD_DBASE` for the player connection.
3. Calls `rsRECORD_DBASE::SendRecordDataToClient()` (`src/persistence/characters/record.cpp`).
   - Reads `.dat` file from `DataServer\userdata\{hash}\{name}.dat`.
   - Validates exp range (negative exp clamped to 0; exp/level mismatch triggers level
     recalculation).
   - Applies server-side overrides: `BlessCastleTax`, `dwBlessCastleMaster`,
     `dwObjectSerial` (new serial assigned if the slot had none), login safe key
     (`rsSet_LoginServerSafeKey()`), `PlayStageNum` corrections (SoD/arena fields
     redirected to safe zones), `wVersion[1]` cleared to 0.
   - Fragments `TRANS_RECORD_DATA` into `TRANS_RECORD_DATAS` chunks and sends each
     with `code=smTRANSCODE_RECORDDATA`.
   - On file-not-found: returns `FALSE`; server sends `smTRANSCODE_FAILRECORDDATA`.
4. On success: copies char data into `lpPlayInfo`, calls `MakeRecordItemList()`,
   copies `ThrowItemInfo`, sets `spExp_Start`/`spMoney_Start`, SQL logging.

---

### 4.2 `smTRANSCODE_RECORDDATA` (0x48470081) — Chunked Character Data

**Direction**: bidirectional — each direction has distinct semantics:

- **DataServer → Client**: server sending the character data blob in response to GETRECORDDATA
- **Client → DataServer**: client sending updated character data (save)

**Socket**: `smWsockDataServer`  
**Payload struct**: `TRANS_RECORD_DATAS`

| Field | Notes |
|---|---|
| `size` | `TransSize + 20` |
| `code` | `0x48470081` |
| `Count` | 0-based fragment index |
| `Total` | total number of fragments for this transfer |
| `TransSize` | bytes of serialized LegacyRecordData payload in this fragment |
| `szData[]` | up to 8160 bytes of canonical record content |

#### 4.2.1 Fragmentation (sender side)

`rsRECORD_DBASE::SendRecordDataToServer()` (`src/persistence/characters/record.cpp`):
```
serialized = LegacyRecordData::Encode(TransRecordData)
PartTotal = ceil(serialized.size / TRANS_RECORD_LEN)
for each fragment:
    len = min(remaining, TRANS_RECORD_LEN)
    TransRecord.code       = smTRANSCODE_RECORDDATA
    TransRecord.size       = offsetof(szData) + len   // 20 + len
    TransRecord.Count      = fragment_index
    TransRecord.Total      = PartTotal
    TransRecord.TransSize  = len
    memcpy(TransRecord.szData, &serialized[offset], len)
    lpsmSock->Send2(...)
```

`rsRECORD_DBASE::SendRecordDataToClient()` (`src/persistence/characters/record.cpp`) uses the same SendSerializedRecord helper;
fragmentation takes canonical bytes, not a native memory dump; see §4.1 for server-side overrides applied before sending.

#### 4.2.2 Reassembly (receiver side)

**Client receives** (DataServer → Client):  
`case smTRANSCODE_RECORDDATA:` in `src/network/dispatch/netplay.cpp`.

`rsRECORD_DBASE::RecvRecordDataFromServer()` is defined at `src/persistence/characters/record.cpp`.

Both directions use ReceiveSerializedRecord in record.cpp:

```text
reject negative Count or TransSize, TransSize > 8160
Total <= 0 means one; reject Total > 64 or Count >= Total
Count == 0: reset assembly and lastPart = -1
require Count == lastPart + 1
offset = Count * 8160
require offset + TransSize <= LegacyRecordData::Capacity
copy canonical bytes and mark this part received
on final part: Decode canonical bytes into a separate native object
require decoded opcode == RECORDDATA, then replace storage
```

TransDataBlock[64] is a byte-per-part marker array, not a bit-packed bitmap.
Sequence enforcement rejects arbitrary reorder and duplicate retransmission.
A fragment whose packet.size is smaller than the 20-byte header plus TransSize
is refused; the helper does not persist a constant Total across parts.

packet.size is TransSize+20: szData starts after five int32 fields.
SendSerializedRecord ignores Send2 return values; its successful return is not
remote delivery confirmation.

For full byte offsets and codec failure/compatibility semantics, see
[canonical record ABI](../systems/record-replay.md#canonical-character-record-abi-and-codec).

On completion (`RecvRecordDataFromServer()` returns `TRUE`):
1. Creates `lpRecorder` (`rsRECORD_DBASE`) if needed.
2. Calls `ResotrRecordData()` — decompresses items, validates headers, restores game state.
3. Calls `lpCurPlayer->SendCharInfo(smWsockServer)` to broadcast the player to the game world.
4. Sets `rsRecorder.dwNextRecordTime` (begins periodic-save timer).

**Server receives** (Client → DataServer):  
`case smTRANSCODE_RECORDDATA:` in `src/Server/OnSever.cpp`.

Calls `rsRECORD_DBASE::RecvRecordDataFromClient()` (`src/persistence/characters/record.cpp`):

1. Reassembles fragments using same `TransDataBlock` bitmap.
2. On complete, runs full anti-cheat validation:

| Code | Check |
|---|---|
| `-1` / WParam=1600 | char-form checksum mismatch (`dwChkSum_CharInfo`) |
| `-2` / WParam=2300 | level regression (saved level < previously logged level) |
| `-4` | size error or fragment sequence error |
| `-5` / WParam=2400 | item data integrity failure (`CheckRecordDataItem`) |
| `-6` / WParam=6600 | experience overflow |
| `-8` / WParam=8800 | stat point total error (`ReformCharStatePoint`) |
| `-9` / WParam=6620 | exp sub-ratio anomaly: gain since login exceeds the level threshold and `GetSaveTotalSubExp()` (64-bit) is negative or covers less than half of the gain |
| `-10` / WParam=1000 | skill point error (`CheckSkillPoint`) |
| `-11` / WParam=1100 | weight error |
| `-12` | level jump ≥2 in a single save |
| `-14` | job code changed since login |
| `-15` | character name mismatch |

3. On any negative result: logs to `RecordHackLogFile` with the corresponding WParam code;
   does not update the save file.
4. On `TRUE`: writes `.dat` file, optionally to in-memory buffer
   (`lpRecordDataBuff`, `srRECORD_MEMORY_SIZE` = 24576 bytes), updates `lpPlayInfo`
   level/exp/money, sends `smTRANSCODE_RECORDRESULT`.

**Item integrity check** (`CheckRecordDataItem`, `src/persistence/characters/record.cpp`): walks
`TRANS_RECORD_DATA.Data[]` verifying that the sum of per-record compressed sizes equals
`DataSize`.

**Checksum** (`GetCharInfoCode`, `src/persistence/characters/record.cpp`): two-pass algorithm over the raw
bytes of `smCHAR_INFO`.  Pass 1: `dwKey = sum(byte[i])` for all bytes.  Pass 2:
`dwCode = sum((dwKey + i) * byte[i])` for all bytes.  Returns `dwCode`.  Stored in
`GameSaveInfo.dwChkSum_CharInfo`.  Any mismatch triggers error code -1.

---

### 4.3 `smTRANSCODE_FAILRECORDDATA` (0x48470083) — Character Load Failure

**Direction**: DataServer → Client  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_COMMAND` (24 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 24 | |
| `code` | `0x48470083` | |
| `WParam` | `dwObjectSerial` | server-assigned object serial for new character slot |
| `LParam` | `rsGetLoginSafeKey()` | server login security key |
| `SParam` | 0 | |
| `EParam` | 0 | |

**Sent by**: server at `src/Server/OnSever.cpp` when `SendRecordDataToClient()`
returns `FALSE` (file not found).

**Client handler**: `case smTRANSCODE_FAILRECORDDATA:` in `src/network/dispatch/netplay.cpp`.

Client-side processing:
- Sets `dwObjectSerial = lpTransCommand->WParam`.
- Sets `dwLoginServerSafeKey = lpTransCommand->LParam`.
- If no `JOB_CODE` is set → disconnects (character slot does not exist; should not happen
  without INSRECORDDATA first).
- If `JOB_CODE` is set (character exists in client memory) → begins new character flow:
  calls `CheckStartCharInfo()`, then `SendCharInfo(smWsockServer)`.

---

### 4.4 `smTRANSCODE_RECORDRESULT` (0x48470084) — Save Acknowledgement

**Direction**: DataServer → Client  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_COMMAND` (24 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 24 | |
| `code` | `0x48470084` | |
| `WParam` | `TRUE` (1) on success | any non-zero = success |
| `LParam` | 0 | |
| `SParam` | `rsBlessCastle.Tax` | current Bless Castle tax rate |
| `EParam` | `rsBlessCastle.dwMasterClan` | Bless Castle master clan ID |

**Sent by**: `src/Server/OnSever.cpp` after successful `RecvRecordDataFromClient()`.

**Client handler**: `case smTRANSCODE_RECORDRESULT:` in `src/network/dispatch/netplay.cpp`.

Client-side processing:
- Clears `rsRecorder.dwRecordTime` (marks save as completed, allows next periodic save).
- On `WParam != 0` (success): resets `RecordFailCount` to 0.
- On `WParam == 0` (failure): increments `RecordFailCount`.
- Updates local `BlessCastle.Tax` from `SParam`.
- Updates local `BlessCastle.dwMasterClan` from `EParam`.

---

### 4.5 `smTRANSCODE_ID_GETUSERINFO` (0x48470085) — Request Character List

**Direction**: Client → DataServer  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_CHAR_COMMAND2` (84 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 84 | |
| `code` | `0x48470085` | |
| `LParam` | 0 | |
| `WParam` | 0 | |
| `SParam` | 0 | |
| `szId[32]` | account ID | |
| `szName[32]` | password (plaintext) | used for billing/SQL auth |

**Sender**: `TransUserCommand(smTRANSCODE_ID_GETUSERINFO, UserAccount, UserPassword)`
called from `src/presentation/ui/login/HoOpening.cpp` during the login flow.  The helper
`TransUserCommand()` is defined in `src/network/dispatch/netplay.cpp`.

**Server handler**: `case smTRANSCODE_ID_GETUSERINFO:` in
`src/Server/OnSever.cpp`.

Server-side processing:
- Stores `szID` on the connection's `lpPlayInfo`.
- Calls `rsLogAccount()` for billing validation and SQL logging.
- Sends `smTRANSCODE_ID_SETUSERINFO` (see §4.6) with the character list.

---

### 4.6 `smTRANSCODE_ID_SETUSERINFO` (0x48470086) — Character List Response

**Direction**: DataServer → Client  
**Socket**: `smWsockDataServer`  
**Payload struct**: `TRANS_USERCHAR_INFO`

| Field | Notes |
|---|---|
| `size` | sizeof(TRANS_USERCHAR_INFO) |
| `code` | `0x48470086` |
| `szID[32]` | account ID |
| `PlayUserCount` | number of characters (0–6) |
| `CharInfo[6]` | per-character summary array (see §3.12) |

**Sent by**: `rsRECORD_DBASE::SendUserDataToClient()` (`src/persistence/characters/record.cpp`).

Server construction:
1. Reads `sPLAY_USER_DATA` from `DataServer\userinfo\{hash}\{id}.dat`.
2. Iterates up to 6 character name slots.
3. For each non-empty name, reads the character's `.dat` file, extracts key fields into
   `_TRANS_CHAR_INFO` (name, model, job, level, brood, armor code, position).
4. Sends the assembled `TRANS_USERCHAR_INFO` via `lpsmSock`.

**Client handler**: `HoRecvMessage()` in `src/app/HoLinkHeader.cpp`.

Client-side processing:
- Iterates `CharInfo[]` up to `PlayUserCount`.
- Populates `DownUserCharacterInfo[]` global array with name, level, job, model names,
  start field, position.
- `ServerUserCharacterInfo` global is set for the character-selection UI.

---

### 4.7 `smTRANSCODE_INSRECORDDATA` (0x48470088) — Create New Character

**Direction**: Client → DataServer  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_CHAR_COMMAND2` (84 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 84 | |
| `code` | `0x48470088` | |
| `LParam` | 0 | |
| `WParam` | 0 | |
| `SParam` | 0 | |
| `szId[32]` | account ID | |
| `szName[32]` | desired character name | EUC-KR |

**Sender**: `TransUserCommand(smTRANSCODE_INSRECORDDATA, UserAccount, UserCharacterNewName)`
in `src/presentation/ui/login/HoLogin.cpp`.

**Server handler**: `case smTRANSCODE_INSRECORDDATA:` in
`src/Server/OnSever.cpp`.

Server-side processing:
1. Checks that the character name is not already in use (`IsData()`).
2. Calls `rsRECORD_DBASE::InsertCharData()` to write the initial `.dat` file.
3. Sends response: `smTRANS_CHAR_COMMAND2` with `WParam = TRUE` (1) on success, `FALSE`
   (0) on failure (name in use or write error).
4. SQL logging.

**Client handler**: `HoRecvMessage()` in `src/app/HoLinkHeader.cpp` (generic branch):
`ServerReturn = (smTRANS_CHAR_COMMAND2*)RecvBuff`.  The login UI (`HoLogin.cpp`) checks
`ServerReturn->WParam == 1` for success.

---

### 4.8 `smTRANSCODE_DELRECORDDATA` (0x48470087) — Delete Character

**Direction**: Client → DataServer  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_CHAR_COMMAND2` (84 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 84 | |
| `code` | `0x48470087` | |
| `LParam` | 0 | |
| `WParam` | 0 | |
| `SParam` | 0 | |
| `szId[32]` | account ID | |
| `szName[32]` | character name to delete | EUC-KR |

**Sender**: `TransUserCommand(smTRANSCODE_DELRECORDDATA, UserAccount, selectedCharName)`
in `src/presentation/ui/login/HoLogin.cpp`.

**Server handler**: `case smTRANSCODE_DELRECORDDATA:` in
`src/Server/OnSever.cpp`.

Server-side processing:
1. Validates that `szId` matches the authenticated account and that the session has no
   imported server ID.
2. Calls `rsRECORD_DBASE::DeleteCharData()`. A character whose record has a clan
   (`smCHAR_INFO::ClassClan` not 0) stays (`CHARACTER_DELETE_CLAN_MEMBER`). Otherwise, when
   the name is in the account's `sPLAY_USER_DATA`, it is removed from the list, the record is
   copied to `deleted\` from level 10 and its `.dat` file is deleted (`CHARACTER_DELETED`);
   anything else is `CHARACTER_DELETE_FAILED`.
3. Sends the command back with that result in `WParam`.
4. Only a deleted character is logged (`RecordDeleteCharacter`, SQL log).

The client waits in `SUB_SELECT_CHARACTER_DELETE_SERVER` and removes the character from the
selection only on `CHARACTER_DELETED`; `CHARACTER_DELETE_CLAN_MEMBER` shows
`ERROR_DELETE_CLAN_MEMBER`. The client does not query the clan service itself.

---

### 4.9 `smTRANSCODE_ISRECORDDATA` (0x48470089) — Check Character Existence

**Direction**: Client → DataServer  
**Socket**: `smWsockDataServer`  
**Payload struct**: `smTRANS_CHAR_COMMAND2` (84 bytes)

| Field | Value | Notes |
|---|---|---|
| `size` | 84 | |
| `code` | `0x48470089` | |
| `LParam` | 0 | |
| `WParam` | 0 | |
| `SParam` | 0 | |
| `szId[32]` | account ID | |
| `szName[32]` | character name to query | EUC-KR |

**Server handler**: `case smTRANSCODE_ISRECORDDATA:` in
`src/Server/OnSever.cpp`.

Server-side processing:
1. Calls `rsRECORD_DBASE::IsData(szName)`: checks whether `DataServer\userdata\{hash}\{name}.dat`
   exists.
2. Sends `smTRANS_CHAR_COMMAND2` response with `WParam = result` (nonzero if name taken,
   0 if available).

**Client handler**: `HoRecvMessage()` generic branch; `ServerReturn->WParam` is checked
by the character-creation UI.

---

## 5. Warehouse Protocol

### 5.1 `smTRANSCODE_OPEN_WAREHOUSE` (0x48470048) — Open Warehouse Request/Response

**Client → GameServer** (request):  
Payload: `smTRANS_COMMAND` (24 bytes) with `WParam=LParam=SParam=0`.  
Sent by the client when the player interacts with a warehouse NPC.

**GameServer → Client** (response):  
`case smTRANSCODE_OPEN_WAREHOUSE:` in `src/Server/OnSever.cpp`.
Calls `SendWareHouseToClient(lpPlayInfo)` (`src/Server/OnSever.cpp`):
- If `dwDataError & rsDATA_ERROR_WAREHOUSE` is set → returns without sending (warehouse
  data is corrupt).
- Calls `rsLoadWareHouseData(lpPlayInfo)` (`src/persistence/characters/record.cpp`):
  1. Reads `DataServer\warehouse\{hash}\{id}.war` into `TRANS_WAREHOUSE`.
  2. If file does not exist: initialises an empty `TRANS_WAREHOUSE` with
     `wVersion[0] = Version_WareHouse`.
  3. If `DataSize > 0`: decompresses `Data[]` to `sWAREHOUSE`, computes and verifies
     `dwChkSum`.  On mismatch: sets `dwDataError |= rsDATA_ERROR_WAREHOUSE`, returns 0.
  4. Cross-checks warehouse items against `lpPlayInfo->InvenItemInfo[]` for item
     duplication (item present in both inventory and warehouse).  If duplicates found:
     removes from warehouse, logs to `RecordHackLogFile`, and disconnects the client.
  5. Adds `WareHouseCheck.Money - 2023` to `lpPlayInfo->ServerMoney`.
  6. Zeroes `WareHouseMoney` and `UserMoney` in the packet.
  7. Clamps `TransWareHouse.size` to `smSOCKBUFF_SIZE` (8192).
  8. Sends `TRANS_WAREHOUSE` to client via `lpPlayInfo->lpsmSock->Send2()`.
  9. Returns the stored money value (or 0 on error).

### 5.2 `smTRANSCODE_WAREHOUSE` (0x48470047) — Save Warehouse

**Direction**: Client → GameServer  
**Socket**: `smWsockServer`  
**Payload struct**: `TRANS_WAREHOUSE`

`case smTRANSCODE_WAREHOUSE:` in `src/Server/OnSever.cpp`:
1. If `OpenWarehouseInfoFlag` is set: calls `rsSaveWareHouseData(lpPlayInfo->szID, TRANS_WAREHOUSE*)` 
   (`src/persistence/characters/record.cpp`) — writes the `TRANS_WAREHOUSE` blob verbatim to the `.war` file.
2. Sets `lpPlayInfo->dwRecordDataTime = 1` to force an immediate character-data save on
   the same tick (prevents warehouse exploit where items are duplicated by timing the
   character save separately).

---

## 6. Full Session Flow

### 6.1 Login / Character Selection

```
Client                          DataServer
  |                                  |
  |-- GETUSERINFO (szId, szPwd) ---> |  smTRANS_CHAR_COMMAND2
  |                                  |  rsLogAccount(), billing check
  |                                  |  SendUserDataToClient()
  |<-- SETUSERINFO (char list) ----  |  TRANS_USERCHAR_INFO
  |                                  |
  | (player selects character)       |
  |                                  |
  |-- GETRECORDDATA (szName) ------> |  smTRANS_CHAR_COMMAND; WParam=exe checksum
  |                                  |  SendRecordDataToClient() — load .dat
  |<-- RECORDDATA [0/N] ------------ |  TRANS_RECORD_DATAS fragment 0
  |<-- RECORDDATA [1/N] ------------ |
  |      ...                         |
  |<-- RECORDDATA [N-1/N] ---------- |  last fragment
  |                                  |
  | RecvRecordDataFromServer() TRUE  |
  | ResotrRecordData()               |
  | SendCharInfo(smWsockServer)      |
  |                                  |
```

If no `.dat` file exists:
```
  |<-- FAILRECORDDATA (serial, key) |  smTRANS_COMMAND; WParam=serial, LParam=safekey
```

### 6.2 Periodic Character Save

```
Client                          DataServer
  |                                  |
  | (SaveGameData() timer fires)     |
  | MakeRecordData()                 |
  | SendRecordDataToServer()         |
  |                                  |
  |-- RECORDDATA [0/N] ----------->  |  TRANS_RECORD_DATAS
  |-- RECORDDATA [1/N] ----------->  |
  |      ...                         |
  |-- RECORDDATA [N-1/N] -------->   |
  |                                  |  RecvRecordDataFromClient() — validate & save
  |<-- RECORDRESULT (WParam=1,       |  smTRANS_COMMAND
  |     SParam=Tax, EParam=Master)   |
  |                                  |
```

`SaveGameData()` guards (`src/network/dispatch/netplay.cpp`):
- `smWsockDataServer` not null
- `rsRecorder.dwRecordTime == 0` (no save already in flight)
- `JOB_CODE` is set (character is loaded)
- `!AdminCharDisable`
- `!cTrade.OpenFlag` (not in a trade)
- `!cWareHouse.OpenFlag` (warehouse not open)

### 6.3 Character Creation

```
Client                          DataServer
  |                                  |
  | (player types new name)          |
  |-- ISRECORDDATA (szId, szName) -> |  check name availability
  |<-- ISRECORDDATA response ------  |  WParam=0 means name is free
  |                                  |
  |-- INSRECORDDATA (szId, szName) ->|  InsertCharData()
  |<-- INSRECORDDATA response -----  |  WParam=1 success / 0 failure
  |                                  |
```

### 6.4 Character Deletion

```
Client                          DataServer
  |                                  |
  |-- DELRECORDDATA (szId, szName) ->|  DeleteCharData() — moves to deleted/
  |<-- DELRECORDDATA response -----  |  WParam=CHARACTER_DELETE_* result
  |                                  |
```

### 6.5 Warehouse Open/Save

```
Client                          GameServer
  |                                  |
  | (NPC interaction)                |
  |-- OPEN_WAREHOUSE -------------> |  smTRANS_COMMAND (request)
  |                                  |  rsLoadWareHouseData() — read .war
  |<-- WAREHOUSE (TRANS_WAREHOUSE) - |  warehouse data sent to client
  |                                  |
  | (player modifies warehouse)      |
  |-- WAREHOUSE (TRANS_WAREHOUSE) -> |  rsSaveWareHouseData() — write .war
  |                                  |
```

---

## 7. Anti-Cheat & Validation Summary

All validation is performed in `rsRECORD_DBASE::RecvRecordDataFromClient()`
(`src/persistence/characters/record.cpp`) and `rsRECORD_DBASE::SendRecordDataToClient()` (`src/persistence/characters/record.cpp`).

| Check | Function | Error Code |
|---|---|---|
| char-form checksum | `GetCharInfoCode()` / compare `dwChkSum_CharInfo` | -1 (log 1600) |
| exp < 0 | `GetExp64()` | clamped to 0 on load |
| exp/level mismatch | `CheckLevelExp()` | level recalculated on load |
| exp overflow (≥ level 80 without EXP64 mode) | inline | disabled (returns FALSE) |
| level regression | compare saved vs. session level | -2 (log 2300) |
| level jump ≥ 2 in single save | inline | -12 |
| item data integrity | `CheckRecordDataItem()` | -5 (log 2400) |
| stat point total | `ReformCharStatePoint()` | -8 (log 8800) |
| skill points | `CheckSkillPoint()` | -10 (log 1000) |
| weight | inline | -11 (log 1100) |
| job code changed | compare saved vs. login job | -14 |
| character name mismatch | string compare | -15 |
| saved field above the character's level (`FieldEntryRefused(PlayStageNum, Level)`, not `AdminMode`) | inline | saved at the start town (`StartTownPosition`), disconnect after 5 s (log 1840) |
| warehouse checksum | `dwChkSum` weighted byte sum | sets `rsDATA_ERROR_WAREHOUSE` |
| warehouse item duplication | cross-check vs. `InvenItemInfo` | disconnect |

Hack attempts are logged with `RecordHackLogFile()`.  All negative return values from
`RecvRecordDataFromClient()` cause the save to be silently rejected (no file write, no
`RECORDRESULT` reply).

---

## 8. Memory Buffer System

`rsRecordDataBuff` is a global buffer pre-allocated as
`(srRECORD_MEMORY_SIZE + 256) * CONNECTMAX` bytes at startup
(`src/persistence/characters/record.cpp`, near line 540 of the server strings output).

`srRECORD_MEMORY_SIZE` = 24576 bytes (`src/network/protocol/smPacket.h`).

Each player's `lpPlayInfo->lpRecordDataBuff` points into this block.  When
`TRANS_RECORD_DATA.size <= srRECORD_MEMORY_SIZE`, the validated save data is kept in this
in-memory buffer rather than immediately written to disk.  The periodic timer
`rsTimeRecData()` (`src/persistence/characters/record.cpp`) flushes memory buffers to disk files, reducing I/O
pressure.

Async save queue: `sREC_DATABUFF` structs in `rsRecordDataBuff`, with `REC_DATABUFF_MAX`
= 128 slots and `REC_DATABUFF_LIMIT` = 64 as the soft limit before blocking.  Each slot
contains:

```
sREC_DATABUFF {
  rsPLAYINFO*  (player info pointer)
  DWORD        dwConnectCount
  char         szName[32]
  char         szFileName[128]
  char         szBackupFileName[128]
  TRANS_RECORD_DATA  TransRecData
}
```

Thread safety: `CRITICAL_SECTION cRecDataSection` protects the record buffer;
`CRITICAL_SECTION cSaveDataSection` protects file I/O.  Both are entered/released around
all file operations and buffer accesses in `record.cpp`.

---

## 9. Post-Box Protocol

Post-box data is stored at `PostBox\{hash}\{id}.dat` (plain text, one item record per line).

`rsLoadPostBox(rsPLAYINFO*)` (`src/persistence/characters/record.cpp`): reads the post-box file and
populates `lpPlayInfo->lpPostBoxItem` (a heap-allocated `rsPOST_BOX_ITEM` holding up to
`POST_ITEM_MAX` = 500 items, `src/network/protocol/smPacket.h`).

`rsSavePostBox(rsPLAYINFO*)` (`src/persistence/characters/record.cpp`): appends the box's items to the post-box file
through the server's file write queue (`FileWriteQueue`, see [server architecture](server-architecture.md#log-files));
`rsLoadPostBox` waits for the file's queued writes before it reads and deletes it.

Post-box items are delivered separately from character saves.  `TRANS_POST_ITEM`
(`src/network/protocol/smPacket.h`) carries individual item grants:

```
TRANS_POST_ITEM {
  int    size, code       // code varies per post-box opcode
  char   szItemName[32]   // item name
  char   szDoc[128]       // delivery note text
  DWORD  dwItemCode       // item code
  DWORD  dwItemJobCode    // job restriction code
  DWORD  dwParam[4]       // item parameters
  DWORD  dwItemFlag       // item flags
  int    Weight           // billing item weight
}
```

---

## 10. Version History Notes

- Record version 170 (`dwRecordVersion = 170`, `src/persistence/characters/record.cpp`): 20 skill slots;
  life, mana and stamina (`smCHAR_INFO::Life`, `Mana`, `Stamina`, current and maximum) are 32-bit ints.
- Header string `"RC 1.50"` (`szRecordHeader`, `src/persistence/characters/record.cpp`).
- A record of another version is refused at login (`RECORD_SEND_REFUSED`: logged, the login is dropped and
  the file is left untouched).
- `smCHAR_INFO.szModelName2` was originally 64 bytes; reduced to 60 with a 4-byte
  `ModelNameCode2` DWORD inserted to fix an "얼큰이" (large-head model) bug
  (`src/network/protocol/smPacket.h`).
- `dwTemp[11]` in `smCHAR_INFO` was reduced from 12 to 11 to accommodate
  `GravityScroolCheck[2]` (`src/network/protocol/smPacket.h`).
