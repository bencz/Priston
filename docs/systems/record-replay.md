# Record / Replay System

## Purpose

The "Record" system in Priston Tale Classic is NOT a gameplay replay or demo-recording system. The name is a Korean game-industry convention: "record" (레코드) means **player-data persistence** — save/load of character state between sessions. `src/shared/record.cpp` (~5,924 lines) implements the server-authoritative character-save protocol, the file-system layout for per-character `.dat` files, server-side anti-cheat validation of incoming save data, warehouse persistence, thrown-item (drop) tracking, post-box (mail) storage, premium-item timer persistence, and a dedicated background I/O thread for asynchronous disk writes.

There is no video replay, input replay, or packet replay mechanism in this subsystem. The word "record" exclusively refers to character data records saved to disk.

## Key Files

| Path | Role |
|---|---|
| `src/shared/record.h` | All public structs and free-function declarations for the record system. `rsRECORD_DBASE` class declaration, `TRANS_RECORD_DATA`, `TRANS_RECORD_DATAS`, `sGAME_SAVE_INFO`, `sRECORD_ITEM`, `RECORD_SKILL`, `sQUEST_INFO`, `sLAST_QUEST_INFO`, `sPLAY_USER_DATA`, `TRANS_USERCHAR_INFO`, `_TRANS_CHAR_INFO` |
| `src/shared/record.cpp` | All implementations. Includes both client-side helpers (`MakeRecordData`, `ResotrRecordData`, `RecordSkill`, `RestoreSkill`) and server-side file I/O (`SendRecordDataToClient`, `RecvRecordDataFromClient`, `InsertCharData`, `DeleteCharData`, warehouse/postbox/force-orb functions). Background I/O thread `RecDataThreadProc` also lives here. |
| `src/shared/playsub.cpp` | Defines `EecodeCompress` (line 3265) and `DecodeCompress` (line 3402) — the Z/NZ run-length encoding used for all item blob serialization. Also defines `DecodeCompress_ItemPotion` (line 3325), a variant that also validates potion counts. Declared in `src/shared/playsub.h`. |
| `src/shared/smPacket.h` | Packet opcode constants (`smTRANSCODE_RECORDDATA`, `smTRANSCODE_GETRECORDDATA`, etc.), `TRANS_RECORD_TRADE_ITEMS` struct, key size constants (`srRECORD_DEFAULT_SIZE`, `srRECORD_MEMORY_SIZE`, `THROW_ITEM_INFO_MAX`, `INVEN_ITEM_INFO_MAX`, `POST_ITEM_MAX`), and the `rsPLAYINFO` server-side per-connection struct (includes `lpRecordBase`, `lpRecordDataBuff`, `spExp_Start`, `RecordWarningCount`, etc.) |
| `src/shared/netplay.cpp` | Client-side record orchestration. Global `rsRecorder` (`rsRECORD_DBASE`) instance declared (extern) here (line 70), `SaveGameData()` (line 7258), `RECORD_TIME_STEP` (5 min, line 64), handling of `smTRANSCODE_RECORDDATA` / `smTRANSCODE_RECORDRESULT` / `smTRANSCODE_FAILRECORDDATA` packets. |
| `src/server/OnSever.cpp` | Server-side dispatcher. Handles `smTRANSCODE_RECORDDATA` (line 21711), `smTRANSCODE_GETRECORDDATA` (22171), `smTRANSCODE_INSRECORDDATA` (22788), `smTRANSCODE_DELRECORDDATA` (22817), `smTRANSCODE_ISRECORDDATA` (22844), `smTRANSCODE_RECORD_TRADE` (25046). All validation error handling and hack-log calls. |
| `src/client/sinbaram/sinInvenTory.h` | Defines `INVENTORY_MAXITEM = 100` (line 7) — the per-inventory slot count. Also declares `sInvenTory::InvenItem[100]` and `InvenItemTemp[100]`. |
| `src/shared/NetType.h` | Preprocessor selector: `_SERVER_MODE_OLD` (commented out — enables legacy compatibility validation bypass). |

## Important Constants

| Constant | Value | Location | Meaning |
|---|---|---|---|
| `RECORD_TIME_STEP` | `5*60*1000` (5 min in ms) | `src/shared/netplay.cpp:64` | Auto-save interval on the client |
| `srRECORD_DEFAULT_SIZE` | 16384 bytes | `src/shared/smPacket.h:944` | Minimum guaranteed size written to disk per save (inline path) |
| `srRECORD_MEMORY_SIZE` | 24576 bytes | `src/shared/smPacket.h:946` | Maximum size that fits in the in-memory fast-save buffer |
| `TRANS_RECORD_LEN` | `smSOCKBUFF_SIZE - 32` = 8160 bytes | `src/shared/record.h:6` | Per-chunk payload size for chunked network transfer |
| `RECORD_ITEM_MAX` | 200 | `src/shared/record.h:5` | Maximum items in a single record `Data[]` blob |
| `THROW_ITEM_INFO_MAX` | 64 | `src/shared/smPacket.h:755` | Max tracked dropped-items per session |
| `INVEN_ITEM_INFO_MAX` | 300 | `src/shared/smPacket.h:757` | Max inventory item fingerprints tracked server-side |
| `INVENTORY_MAXITEM` | 100 | `src/client/sinbaram/sinInvenTory.h:7` | Items per inventory (primary or secondary) |
| `sPLAY_CHAR_MAX` | 6 | `src/shared/record.h:165` | Characters per account |
| `REC_DATABUFF_MAX` | 128 | `src/shared/record.cpp:102` | Background thread write queue depth |
| `REC_DATABUFF_LIMIT` | 64 | `src/shared/record.cpp:104` | Queue fill level that wakes background thread early |
| `RECORD_ITEM_INFO_HEAD_SIZE` | 44 | `src/shared/record.cpp:2447` | Bytes of `sRECORD_ITEM` decoded for anti-cheat (partial decode optimization) |
| `SKILL_POINT_COLUM_MAX` | 16 | `src/shared/smPacket.h:949` | Number of skill-point columns in `RECORD_SKILL` arrays |
| `POST_ITEM_MAX` | 500 | `src/shared/smPacket.h:895` | Maximum items in a post-box (mail) per account |
| `szRecordHeader` | `"RC 1.50"` | `src/shared/record.cpp:27` | 8-byte magic written into `TRANS_RECORD_DATA.szHeader` |
| `dwRecordVersion` | 150 | `src/shared/record.cpp:28` | Written into `sGAME_SAVE_INFO.Head` on save |
| `CHAR_NAME_MAXLEN` | 18 (16+2) | `src/shared/record.cpp:40` | Maximum character name byte length |

## Server-Side Directory Layout

All paths are relative to the data-server process working directory. `CreateDataServerDirectory()` (`src/shared/record.cpp:440`) creates the full tree on startup:

```
DataServer/
  userdata/<hash>/        <characterName>.dat     (primary character save)
  userdata_backup/<hash>/ <characterName>.dat     (backup before overwrite)
  userinfo/<hash>/        <accountID>.dat         (account -> character name list)
  warehouse/<hash>/       <accountID>.war         (warehouse contents)
  deleted/                <characterName>.dat     (saves of deleted level 10+ chars)
PostBox/
  <hash>/                 <accountID>.dat         (mail / post-box text file)
```

`<hash>` is the result of `GetUserCode(szName)` (`src/shared/record.cpp:160`): sum of all bytes of the name (converting lowercase to uppercase before summing), yielding a `BYTE` (0–255). This distributes files across 256 subdirectories to avoid filesystem limits.

There is also a daily backup path (`rsServerConfig.szBackupPath/<day>/userdata/<hash>/<name>.dat`) used by `GetUserDataFile_BackupDay` for admin character restore (`SendRecordDataToClient` with `Mode > 1000`).

**Special-case path prefix**: `GetUserInfoFile` / `GetPostBoxFile` detect Windows reserved device names (`com1`–`com9`, `lpt1`–`lpt9`, `prn`, `con`) and prepend `"▣"` to the filename to avoid OS conflicts (`src/shared/record.cpp:216–234`).

### TT (Transfer) Server Support

For cross-server character migration (`TT_DataServer` in `rsServerConfig`), alternative path functions `GetUserInfoFile2` / `GetUserDataFile2` prepend a remote server path prefix. The server ID is stored in `TRANS_RECORD_DATA.GameSaveInfo.TT_ServerID` and the account ID may have `@serverID` appended. `GetRealID` strips the suffix. (`src/shared/record.cpp:245–353`)

## Core Structs

### `sRECORD_ITEM` (`src/shared/record.h:23`)

Represents one inventory item in the on-disk blob. Written compressed via `EecodeCompress`.

| Field | Type | Meaning |
|---|---|---|
| `ItemCount` | `int` | Inventory slot index (0-based within the relevant inventory array) |
| `x`, `y` | `int` | Grid position within the inventory UI |
| `ItemPosition` | `int` | Equip position code. `-1` = item currently held on mouse cursor |
| `sItemInfo` | `sITEMINFO` | Full item stat block |

### `RECORD_SKILL` (`src/shared/record.h:34`)

Saved skill state for one character.

| Field | Type | Size | Meaning |
|---|---|---|---|
| `bSkillPoint[_SIN_MAX_USE_SKILL]` | `BYTE[16]` | 16 bytes | Points allocated to each skill slot |
| `wSkillMastery[_SIN_MAX_USE_SKILL]` | `WORD[16]` | 32 bytes | Use-count (mastery) per skill, capped at 10000 |
| `bShortKey[_SIN_MAX_USE_SKILL]` | `BYTE[16]` | 16 bytes | Low nibble = shortcut key; high nibble = mouse position |
| `wSelectSkill[2]` | `WORD[2]` | 4 bytes | Active left-click and right-click skill (`SkillNum+1`, 0 = normal attack) |

`_SIN_MAX_USE_SKILL` is 16. Indexing uses `cnt & 15` — the first slot (index 0) is the normal attack and is special-cased throughout. `bSkillPoint[0]` is auto-forced to `1` on restore after the old-save compat fixup at `src/shared/record.cpp:657`.

### `sQUEST_INFO` (`src/shared/record.h:43`)

| Field | Type | Meaning |
|---|---|---|
| `wQuestCode[2]` | `WORD[2]` | Active quest code (only `[0]` actively used) |
| `Data[7]` | `DWORD[7]` | Quest state bitfield blob passed to/from `sinSaveQuest` / `sinLoadQuest` |

### `sLAST_QUEST_INFO` (`src/shared/record.h:52`)

Ring buffer of the last 32 completed quest codes.

| Field | Type | Meaning |
|---|---|---|
| `wLastQuest[32]` | `WORD[32]` | Ring buffer of completed quest codes (`LAST_QUEST_MAX=32`, mask `LAST_QUEST_MASK=31`) |
| `LastQuestCount` | `int` | Total completions ever; `& 31` gives current ring position |

Global instance: `RecordLastQuestInfo` (`src/shared/record.cpp:37`). Client appends via `Record_LastQuest` (`src/shared/record.cpp:914`); lookup via `FindLastQuestCode` (`src/shared/record.cpp:926`).

### `sGAME_SAVE_INFO` (`src/shared/record.h:61`)

The large gameplay metadata block within `TRANS_RECORD_DATA`. All fields are persisted to disk.

| Field | Type | Meaning |
|---|---|---|
| `Head` | `DWORD` | Version check; set to `dwRecordVersion` (150) on save |
| `PlayStageNum` | `int` | Field/stage code where the character was when saved |
| `CameraMode` | `int` | Camera auto-follow flag |
| `PosX`, `PosZ` | `int` | World-space logout position |
| `LastMoeny` | `int` | Money at last server-confirmed save (anti-dupe sentinel; `+1` on store, `-1` on read) |
| `dwChkSum_CharInfo` | `DWORD` | Checksum of `smCHAR_INFO` at save time — stored but NOT checked server-side for rejection (see `GetCharInfoCode`) |
| `SkillInfo` | `RECORD_SKILL` | Full skill state (see above) |
| `SaveTime` | `int` | `time_t` of last server-side save |
| `PCRNo` | `int` | PC-bang billing room number |
| `EventPlay[2]` | `short[2]` | Event play flags |
| `sPetInfo[2]` | `short[2]` | Helper pet kind and visibility |
| `sPotionUpdate[2]` | `short[2]` | Potion counter sync keys (must match to restore potion counters) |
| `sPotionCount[3][4]` | `short[3][4]` | HP/MP/Stamina potion counts (3 types × 4 sizes) |
| `wForceOrbUsing[2]` | `WORD[2]` | Force Orb item code suffix and remaining seconds |
| `dwLevelQuestLog` | `DWORD` | Bitmask of level-milestone quest completions (affects skill/stat point totals) |
| `ShortKey_NormalAttack` | `int` | Normal attack shortcut key assignment |
| `BlessCastleTax` | `int` | Bless Castle tax rate |
| `dwBlessCastleMaster` | `DWORD` | Bless Castle master clan code |
| `dwElementaryQuestLog` | `DWORD` | Elementary quest completion bitmask |
| `dwTime_PrimeItem_X2` | `DWORD` | Expiry `time_t` for EXP ×2 premium item |
| `dwTime_PrimeItem_ExpUp` | `DWORD` | Expiry for EXP-up premium item |
| `dwTime_PrimeItem_VampCuspid` | `DWORD` | Expiry for Vampiric Cuspid premium effect |
| `dwTime_PrimeItem_ManaRecharg` | `DWORD` | Expiry for Mana Recharging premium effect |
| `dwPrimeItem_PackageCode` | `DWORD` | Which billing package is active |
| `dwTime_PrimeItem_MightofAwell` | `DWORD` | Expiry for Might of Awell (+300 carry weight bonus) |
| `dwTime_PrimeItem_MightofAwell2` | `DWORD` | Expiry for Might of Awell (+500 carry weight bonus) |
| `dwTime_PrimeItem_ManaReduce` | `DWORD` | Expiry for Mana Reduction premium |
| `dwTime_PrimeItem_PhenixPet` | `DWORD` | Expiry for Phoenix Pet billing item |
| `dwTime_PrimeItem_HelpPet` | `DWORD` | Expiry for Helper Pet billing item |
| `dwTime_PrimeItem_VampCuspid_EX` | `DWORD` | Expiry for Vampiric Cuspid EX |
| `dwTime_PrimeItem_StaminaReduce` | `DWORD` | Expiry for Stamina Reduction billing item |
| `TotalSubExp` | `int` | Party/sub-exp accumulated (used for exp-rate anti-cheat crosscheck) |
| `TotalMoney` | `int` | XOR-obfuscated total money earned since session start (XOR'd with `PosZ`) |
| `TotalExp` | `int` | XOR-obfuscated total exp earned since session start (XOR'd with `PosX`) |
| `szMasterID[32]` | `char[32]` | Account ID that owns this character (filled server-side on save) |
| `QuestInfo` | `sQUEST_INFO` | Active quest state |
| `LastQuestInfo` | `sLAST_QUEST_INFO` | Completed quest ring buffer |
| `TT_ServerID` | `DWORD` | Source server ID for cross-server transfer characters |
| `wLifeBoosterUsing[2]` | `WORD[2]` | HP Booster item code suffix and remaining minutes |
| `wManaBoosterUsing[2]` | `WORD[2]` | MP Booster item code suffix and remaining minutes |
| `wStaminaBoosterUsing[2]` | `WORD[2]` | Stamina Booster item code suffix and remaining minutes |
| `wSkillDelayUsing[2]` | `WORD[2]` | Skill Delay billing item code and remaining minutes |
| `dwTemp2[34]` | `DWORD[34]` | Reserved for future expansion |

### `TRANS_RECORD_DATA` (`src/shared/record.h:137`)

The monolithic on-wire and on-disk character save blob.

| Field | Type | Meaning |
|---|---|---|
| `size` | `int` | Actual used size in bytes (variable; min `srRECORD_DEFAULT_SIZE` = 16384 when written to disk via inline path) |
| `code` | `int` | Must equal `smTRANSCODE_RECORDDATA` (0x48470081) during transfer; cleared to 0 on receipt |
| `szHeader[8]` | `char[8]` | Magic string `"RC 1.50"` |
| `smCharInfo` | `smCHAR_INFO` | Full character stats struct |
| `GameSaveInfo` | `sGAME_SAVE_INFO` | Gameplay metadata (see above) |
| `ThrowItemInfo[THROW_ITEM_INFO_MAX]` | `sTHROW_ITEM_INFO[64]` | Items the character has dropped (not yet picked up by others); excluded on restore |
| `ThrowItemCount` | `int` | Valid entries in `ThrowItemInfo` |
| `ItemCount` | `int` | Number of compressed item entries in `Data[]` |
| `ItemSubStart` | `int` | Index in `Data[]` where secondary inventory starts (primary inventory entries are `[0, ItemSubStart)`) |
| `DataSize` | `int` | Total compressed bytes used in `Data[]` |
| `Data[sizeof(sRECORD_ITEM)*RECORD_ITEM_MAX]` | `BYTE[]` | Variable-length array of `EecodeCompress`-compressed `sRECORD_ITEM` records |

### `TRANS_RECORD_DATAS` (`src/shared/record.h:158`)

The chunked network envelope used to transfer `TRANS_RECORD_DATA` over the socket.

| Field | Type | Meaning |
|---|---|---|
| `size` | `int` | Total packet byte length (payload + 32-byte header) |
| `code` | `int` | `smTRANSCODE_RECORDDATA` (0x48470081) |
| `Count` | `int` | Zero-based chunk index |
| `Total` | `int` | Total number of chunks in this transfer |
| `TransSize` | `int` | Bytes of payload in this chunk (up to `TRANS_RECORD_LEN` = 8160) |
| `szData[TRANS_RECORD_LEN]` | `char[8160]` | Chunk payload |

### `sPLAY_USER_DATA` (`src/shared/record.h:170`)

The per-account character-list file stored under `DataServer/userinfo/<hash>/<accountID>.dat`.

| Field | Type | Meaning |
|---|---|---|
| `szHeader[16]` | `char[16]` | Magic/version string `"PS_TAILID 1.10"` |
| `szID[32]` | `char[32]` | Account ID |
| `szCharName[6][32]` | `char[6][32]` | Names of up to 6 characters; empty string = empty slot |

### `TRANS_USERCHAR_INFO` (`src/shared/record.h:192`)

Sent from server to client (code `smTRANSCODE_ID_SETUSERINFO`) during character-select screen.

| Field | Type | Meaning |
|---|---|---|
| `size`, `code` | `int` | Packet header |
| `szID[32]` | `char[32]` | Account ID |
| `PlayUserCount` | `int` | Number of valid characters |
| `CharInfo[6]` | `_TRANS_CHAR_INFO[6]` | Per-character preview data (name, model, job, level, brood, armor code, start field, position) |

### `_TRANS_CHAR_INFO` (`src/shared/record.h:179`)

One character's character-select preview.

| Field | Type | Meaning |
|---|---|---|
| `szName[32]` | `char[32]` | Character name |
| `szModelName[64]` | `char[64]` | Primary model filename |
| `szModelName2[64]` | `char[64]` | Secondary model filename (armor/costume) |
| `JOB_CODE` | `DWORD` | Job class code |
| `Level` | `int` | Character level |
| `Brood` | `DWORD` | Race/brood code |
| `dwArmorCode` | `DWORD` | Equipped armor code (for visual preview) |
| `StartField` | `int` | Logout field ID |
| `PosX`, `PosZ` | `int` | Logout world position |
| `dwTemp[13]` | `DWORD[13]` | Reserved |

### `rsRECORD_DBASE` (`src/shared/record.h:202`)

The primary class. One instance is used per active transfer. The global client-side instance is `rsRecorder` declared as `extern` in `src/shared/netplay.cpp:70`. Server-side instances are heap-allocated per request via `new rsRECORD_DBASE` in `OnSever.cpp:21731`.

| Field | Type | Meaning |
|---|---|---|
| `TransRecordData` | `TRANS_RECORD_DATA` | Buffer that accumulates incoming chunks or holds the outgoing record |
| `TransLastPartCount` | `int` | Last chunk index received, used for sequential ordering validation |
| `TransDataBlock[64]` | `BYTE[64]` | Bitmask: bit `n` set = chunk `n` received (client-side only) |
| `dwRecordTime` | `DWORD` | `dwPlayTime` when the last save was *sent* (client); 0 = no save in flight |
| `dwNextRecordTime` | `DWORD` | `dwPlayTime` threshold at which next auto-save fires |

### `sREC_DATABUFF` (`src/shared/record.cpp:93`)

Background-thread write queue entry (not declared in a header; file-local).

| Field | Type | Meaning |
|---|---|---|
| `lpPlayInfo` | `rsPLAYINFO*` | Pointer to the player info at enqueue time |
| `dwConnectCount` | `DWORD` | Connection counter at enqueue time (stale-detection) |
| `szName[32]` | `char[32]` | Character name |
| `szFileName[128]` | `char[128]` | Destination file path |
| `szBackupFileName[128]` | `char[128]` | Backup file path |
| `TransRecData` | `TRANS_RECORD_DATA` | Full copy of the save data to write |

## Item Compression: `EecodeCompress` / `DecodeCompress` (`src/shared/playsub.cpp`)

Item records in `TRANS_RECORD_DATA.Data[]` and warehouse `Data[]` are compressed/decompressed by two functions defined in `src/shared/playsub.cpp`. These are included via `#include "playsub.h"`.

**`EecodeCompress` (`src/shared/playsub.cpp:3265`)** — encodes source data into a compact Z/NZ (zero / non-zero) run-length format:

- First 4 bytes of output = total encoded size (including the 4-byte header).
- Runs of zero bytes become `(count | 0x80)` — high bit marks a zero run, low 7 bits = count (max 127 per run).
- Runs of non-zero bytes become `count` followed by `count` raw bytes.
- Returns the total encoded byte count, which is also stored as `((int*)lpDestData)[0]`.

There are two overloads:
- `int EecodeCompress(BYTE *lpSrcData, BYTE *lpDestData, int size, int DestSize)` — full form with dest-size limit.
- `int EecodeCompress(BYTE *lpSrcData, BYTE *lpDestData, int size)` — convenience wrapper calling the above with `DestSize = 0x7FFFF`.

**`DecodeCompress` (`src/shared/playsub.cpp:3402`)** — decodes Z/NZ encoded data:

- Reads the 4-byte length header, then processes run-length tokens.
- `(byte & 0x80) != 0` → zero run; `(byte & 0x7F)` = count.
- Else → non-zero run; byte = count, followed by `count` raw bytes.
- Two overloads: one with a `dCount` byte limit (stops early), one with `dCount = 0x7FFFF`.

**`DecodeCompress_ItemPotion` (`src/shared/playsub.cpp:3325`)** — specialized decoder for `MakeRecordItemList`: decodes only the `RECORD_ITEM_INFO_HEAD_SIZE` (44) bytes needed to read item fingerprint fields, then checks if the item is in the throw list and calls `rsAddServerPotion` for potion tracking.

**Scanning the blob**: Each compressed entry starts with a 4-byte integer = compressed size. Scanning `TransRecordData.Data[]` iterates `ItemCount` entries, advancing by `((int*)ptr)[0]` bytes each step. See `CheckRecordDataItem` at `src/shared/record.cpp:955`.

The first `INVENTORY_MAXITEM` (100) entries are primary inventory; entries `[ItemSubStart, ItemCount)` are secondary inventory. `ItemPosition == -1` marks the mouse-held item.

## Key Methods

### `MakeRecordData` (`src/shared/record.cpp:1022`)

**Client-side.** Serializes current game state into `TransRecordData`.

```cpp
int rsRECORD_DBASE::MakeRecordData(smCHAR_INFO *lpCharInfo, sITEM *lpItems,
    sITEM *lpItems2, sITEM *lpMouseItem = 0)
```

Steps:
1. Copies `smCharInfo` into `TransRecordData.smCharInfo` and stamps `wVersion[0] = Version_CharInfo`.
2. Calls `RecordGameData(&TransRecordData.GameSaveInfo)` to capture camera mode, position, quest state, skill data, pet state, and XOR-obfuscated exp/money totals.
3. Calculates `dwChkSum_CharInfo` via `GetCharInfoCode` (byte-sum + weighted product over the struct).
4. Iterates `lpItems` (primary inventory, 100 slots), then `lpItems2` (secondary, 100 slots), then optionally `lpMouseItem`, compressing each occupied slot via `EecodeCompress` into `Data[]` and incrementing `ItemCount`. `ItemSubStart` marks the primary/secondary boundary.
5. Sets `code = smTRANSCODE_RECORDDATA` and `size` to the exact used bytes.

### `SendRecordDataToServer` (`src/shared/record.cpp:2104`)

**Client-side.** Chunks `TransRecordData` and sends each chunk as `TRANS_RECORD_DATAS` over `lpsmSock`.

```cpp
int rsRECORD_DBASE::SendRecordDataToServer(smWINSOCK *lpsmSock)
```

Chunk size is `TRANS_RECORD_LEN` (8160 bytes). Each `TRANS_RECORD_DATAS` carries `Count` (0-based), `Total` (total chunks), and `TransSize` (bytes in this chunk). Packet `size` field = `TransSize + 32`.

### `RecvRecordDataFromServer` (`src/shared/record.cpp:2545`)

**Client-side.** Reassembles incoming `TRANS_RECORD_DATAS` chunks back into `TransRecordData`.

```cpp
int rsRECORD_DBASE::RecvRecordDataFromServer(TRANS_RECORD_DATAS *lpTransRecord)
```

Uses `TransDataBlock[]` bitmask to track arrival — accepts chunks **out of order**. Returns `TRUE` when all chunks received and `code == smTRANSCODE_RECORDDATA`.

### `ResotrRecordData` (`src/shared/record.cpp:1203`)

**Client-side.** Unpacks `TransRecordData` into live game structures after download from server.

```cpp
int rsRECORD_DBASE::ResotrRecordData(smCHAR_INFO *lpCharInfo, sITEM *lpItems,
    sITEM *lpItems2, sITEM *lpMouseItem = 0)
```

Steps:
1. Validates character form (`CheckCharForm`).
2. Copies `smCharInfo`.
3. Restores potion counters via `ResetClientRecordPotion`.
4. Iterates the compressed `Data[]` blob, decompressing each `sRECORD_ITEM` with `DecodeCompress`.
5. Weight validation (client-side, with premium allowances):
   - If `dwTime_PrimeItem_MightofAwell` active: rejects if `Weight[0] > Weight[1] + 300`.
   - Else if `dwTime_PrimeItem_MightofAwell2` active: rejects if `Weight[0] > Weight[1] + 500`.
   - Otherwise: rejects if `Weight[0] > Weight[1]`.
   - Sets `WeightError = TRUE` and calls `SendSetHackUser2(1900, ...)` on violation.
6. Anti-duplication checks: items on the "throw list" are excluded, duplicate items (by fingerprint) are skipped with `CopyItemCount++` logged.
7. Items with `ItemPosition == -1` go to `lpMouseItem`.
8. Expired event items are stripped out via `DeleteEventItem_TimeOut`.
9. Items with zero checksum headers are rejected.
10. Calls `RestoreSkill` and then `RestoreGameData` (quest state, pet state, castle info, etc.).

### `RecvRecordDataFromClient` (`src/shared/record.cpp:2622`)

**Server-side.** Reassembles and validates incoming save data from a client.

```cpp
int rsRECORD_DBASE::RecvRecordDataFromClient(TRANS_RECORD_DATAS *lpTransRecord,
    rsPLAYINFO *lpPlayInfo)
```

Returns: `TRUE` = success and data saved; negative = error code; `FALSE` = transfer still in progress.

Error codes (all verified against `src/shared/record.cpp` and `src/server/OnSever.cpp`):

| Return | Hack Log Code | Meaning | Active? |
|---|---|---|---|
| `-1` | 1600 | `CheckCharForm` failed | Yes |
| `-2` | 2300 | Character level decreased | Yes |
| `-4` | (none) | Chunk ordering violation or zero size | Yes |
| `-5` | 2400 | Item data integrity check (`CheckRecordDataItem`) failed | Yes |
| `-6` | 6600 | Negative experience (`GetExp64 < 0`) | Yes |
| `-7` | 6610 | Money/XOR mismatch | **Dead code** (commented out at line 2717–2729) — handler in OnSever.cpp:21784 still exists |
| `-8` | 6900 | `ReformCharStatePoint` detected impossible stat total | Yes |
| `-9` | 6620 | TotalSubExp vs server-exp discrepancy (exp injection) | Yes |
| `-10` | 6910 | Skill point validation failed | Yes |
| `-11` | 6920 | Weight out of bounds (server check: `Weight[0] > Weight[1] + 1500`) | Yes |
| `-12` | 2100 | Level jumped by 2+ in one save interval (only logged if `Level > 20`) | Yes |
| `-13` | — | Exp gain too large (alternate path) | **Dead code** (commented out at line 2801) |
| `-14` | 7030 | Job code changed | Yes |
| `-15` | 8030 | Character name mismatch | Yes |

When complete (final chunk received and `code == smTRANSCODE_RECORDDATA`):
1. Validates the save against `lpPlayInfo` server-tracked state (level, exp, money, job, skill points, weight).
2. If all checks pass:
   - If `lpRecordMemBuff && size <= srRECORD_MEMORY_SIZE (24576)`: `memcpy` into memory buffer (fast path).
   - Else: `CopyFile(primary → backup)`, then `fwrite(primary)` (direct disk write).
3. Writes `lpPlayInfo->szID` into `GameSaveInfo.szMasterID`.
4. Resets `TransRecordData.code = 0`.

**Note**: The background thread path (`rsSaveRecData`) is commented out at line 2918. All saves in the current build go either to the memory buffer or directly to disk.

### `SendRecordDataToClient` (`src/shared/record.cpp:2152`)

**Server-side.** Loads a character save file and sends it to the client in chunks.

```cpp
int rsRECORD_DBASE::SendRecordDataToClient(rsPLAYINFO *lpPlayInfo, char *szName,
    smWINSOCK *lpsmSock, int Mode = 0)
```

Mode values:
- `0` = normal load from `userdata/<hash>/<name>.dat`
- `1` = load from `deleted/` directory (admin restore)
- `2` = load from `userdata_backup/` (admin restore from backup)
- `> 1000` = load from daily backup at `szBackupPath/<Mode>/<name>.dat`

Performs additional server-side validations on the loaded data:
- Validates `GameSaveInfo.Head == dwRecordVersion`.
- Resets `smCharInfo.wVersion[0] = Version_CharInfo`.
- Clamps out-of-range exp.
- Calls `ReformCharStatePoint` if needed.
- Updates `dwChkSum_CharInfo`.

Then chunks and sends as `TRANS_RECORD_DATAS`.

### `MakeRecordItemList` (`src/shared/record.cpp:2450`)

**Server-side.** Called after `SendRecordDataToClient` succeeds. Scans the item blob to populate `lpPlayInfo->InvenItemInfo[]` (fingerprints for anti-duplication tracking) and `lpPlayInfo->ThrowItemInfo[]` (items previously dropped). Also initializes `lpPlayInfo->ServerPotion[]` for potion-count crosschecking.

```cpp
int rsRECORD_DBASE::MakeRecordItemList(rsPLAYINFO *lpPlayInfo)
```

Uses `DecodeCompress_ItemPotion` (if `rsServerConfig.PotionMonitor` is set) or `DecodeCompress` to decode only the first `RECORD_ITEM_INFO_HEAD_SIZE` (44) bytes per item — a performance optimization to read item fingerprints without decoding the full `sITEMINFO`.

### `InsertCharData` / `DeleteCharData` / `IsData` (`src/shared/record.cpp:3571, 3620, 3682`)

Server-side character slot management in the `userinfo/<hash>/<id>.dat` file.

- `InsertCharData`: Adds a character name to the account's `sPLAY_USER_DATA` and creates a zero-initialized `TRANS_RECORD_DATA` file of `srRECORD_MEMORY_SIZE` bytes.
- `DeleteCharData`: Removes a name from the list, deletes the `.dat` file. Characters level 20+ are copied to `deleted/` before deletion; level 10–19 overwrite any existing delete backup.
- `IsData`: Returns `TRUE` if a character name already exists (file found OR name too long OR name fails `c_CheckName(".\\CharacterNameList", szName)` — a plaintext blocklist file in the server working directory). See `src/shared/record.cpp:3682`.

### `SendUserDataToClient` (`src/shared/record.cpp:3398`)

**Server-side.** Reads `sPLAY_USER_DATA` for an account ID, loads the header of each referenced character `.dat`, and sends a `TRANS_USERCHAR_INFO` packet (code `smTRANSCODE_ID_SETUSERINFO`) to populate the character-select screen.

### `SaveThrowData` (`src/shared/record.cpp:3714`)

**Server-side.** Updates the `ThrowItemInfo[]` list and `LastMoeny` in `TransRecordData` and writes the `.dat` file. Called when a player drops an item. Reads the full `.dat` file first, patches only the throw list fields, then writes it back.

### `rsInitDataBase` / `rsCloseDataBase` / `rsTimeRecData` (`src/shared/record.cpp:4604, 4630, 4682`)

Server-side database lifecycle:
- `rsInitDataBase`: Initializes two `CRITICAL_SECTION`s (`cRecDataSection`, `cSaveDataSection`), allocates `sRecDataBuff[128]`, and creates `RecDataThreadProc` via `CreateThread(..., 0, ...)` — the thread starts **immediately running**, but calls `SuspendThread(GetCurrentThread())` on itself at line 4563, effectively waiting for the main thread to `ResumeThread` it.
- `rsCloseDataBase`: Frees `sRecDataBuff`.
- `rsTimeRecData`: Called from the server main loop every tick; if the background thread has not run in 5 seconds (`dwLastRecDataTime` gap), calls `ResumeThread` on it.

### `RecDataThreadProc` (`src/shared/record.cpp:4547`)

**Server-side background I/O thread.** Runs on self-`SuspendThread` / external-`ResumeThread` scheduling. When woken:
1. Acquires `cRecDataSection`, copies `sRecDataBuff[0..sRecDataBuffCount]` to local buffer, resets count, updates `dwLastRecDataTime`.
2. Releases `cRecDataSection`, acquires `cSaveDataSection`.
3. For each pending write: `CopyFile(primary → backup)`, then `fwrite(TransRecData)` to primary. Minimum write size is **16000 bytes** (literal constant at line 4586, NOT `srRECORD_DEFAULT_SIZE`).
4. Releases `cSaveDataSection`.

**NOTE**: `rsSaveRecData` is currently commented out of `RecvRecordDataFromClient` at `src/shared/record.cpp:2918`. All saves in the hot path either go to the in-memory buffer (`lpRecordDataBuff`) or directly to disk via inline `fwrite`. The background thread queue (`rsSaveRecData`) exists and is functional but unused in the save path. It would be active only if the commented call were restored.

The queue also wakes early when `sRecDataBuffCount >= REC_DATABUFF_LIMIT (64)` — see `rsSaveRecData` at `src/shared/record.cpp:4647`.

### `rsRecordMemoryBuffToFile` (`src/shared/record.cpp:2958`)

**Server-side.** Flushes an in-memory record buffer to disk. Called at disconnect or logout. Also calls `rsSaveServerPotion` and `rsSaveServerForce` before writing.

```cpp
int rsRecordMemoryBuffToFile(rsPLAYINFO *lpPlayInfo, char *szName,
    char *lpRecordMemBuff)
```

Writes `max(size, srRECORD_DEFAULT_SIZE)` bytes to disk.

### `rsLoadServerForce` / `rsSaveServerForce` (`src/shared/record.cpp:4041, 4238`)

**Server-side.** Load/save all timed premium-item effect expiry timestamps from/to `sGAME_SAVE_INFO` into/from `rsPLAYINFO`. These are validated against the current server time (`tServerTime`) and zeroed if expired.

### `rsLoadWareHouseData` / `rsSaveWareHouseData` (`src/shared/record.cpp:3776, 3757`)

**Server-side.** Read and write the warehouse `.war` file. The warehouse is stored as a compressed `TRANS_WAREHOUSE` struct. On load, a checksum (`dwChkSum`) is verified against a weighted-byte-sum of the decompressed `sWAREHOUSE`. Copied-item detection cross-checks warehouse items against `lpPlayInfo->InvenItemInfo[]`.

## Network Packet Opcodes

All opcodes live in `src/shared/smPacket.h`.

| Opcode | Hex | Direction | Meaning |
|---|---|---|---|
| `smTRANSCODE_RECORDDATA` | `0x48470081` | Client↔DataServer | Character save chunk (used in both directions) |
| `smTRANSCODE_GETRECORDDATA` | `0x48470082` | Client→DataServer | Request to load a character |
| `smTRANSCODE_FAILRECORDDATA` | `0x48470083` | DataServer→Client | Character file not found; send `smTRANS_CHAR_COMMAND` with new object serial |
| `smTRANSCODE_RECORDRESULT` | `0x48470084` | DataServer→Client | Save acknowledged; contains updated character serial and safe key |
| `smTRANSCODE_ID_GETUSERINFO` | `0x48470085` | Client→DataServer | Request character list for an account |
| `smTRANSCODE_ID_SETUSERINFO` | `0x48470086` | DataServer→Client | Send `TRANS_USERCHAR_INFO` (character select list) |
| `smTRANSCODE_DELRECORDDATA` | `0x48470087` | Client→DataServer | Delete a character |
| `smTRANSCODE_INSRECORDDATA` | `0x48470088` | Client→DataServer | Create a new character slot |
| `smTRANSCODE_ISRECORDDATA` | `0x48470089` | Client→DataServer | Check if character name is taken |
| `smTRANSCODE_RECORD_TRADE` | `0x48480010` | Client→GameServer | Notify server of items received in a player trade (for throw-list tracking) — body is `TRANS_RECORD_TRADE_ITEMS` |

## Data Flow and Lifecycle

### Character Load (Login)

```
Client                           DataServer (OnSever.cpp)
  |                                   |
  |--GETRECORDDATA(charName)--------->|
  |  (dwExeCheckSum, Version)         |
  |                                   | new rsRECORD_DBASE (line 21731)
  |                                   | TransLastPartCount = 0
  |                                   | rsCheckAccountChar(szID, charName)
  |                                   | SendRecordDataToClient(...)
  |                                   |   load file
  |                                   |   validate, update checksums
  |                                   |   chunk into TRANS_RECORD_DATAS
  |<--RECORDDATA(chunk 0)-------------|
  |<--RECORDDATA(chunk 1)-------------|
  |   ...                             |
  |<--RECORDDATA(chunk N)-------------|
  |                                   |
  | RecvRecordDataFromServer          |
  | (reassemble chunks via bitmask)   |
  | ResotrRecordData()                |
  |   decompresses items              |
  |   validates/restores state        |
  |                                   | MakeRecordItemList(lpPlayInfo)
  |                                   |   populates InvenItemInfo[]
  |                                   |   populates ThrowItemInfo[]
  |                                   | rsLoadServerForce()
  |                                   |   restores premium timers
```

On `FAILRECORDDATA`: A new character is being loaded for the first time (zero-byte or missing file). The client starts fresh and the server issues a new object serial.

### Character Save (Auto-save / Logout)

```
Client (netplay.cpp)             DataServer (OnSever.cpp)
  |                                   |
  | [every 5 min, or on SaveGameData()]
  | MakeRecordData()                  |
  |   serialize char + items          |
  | SendRecordDataToServer()          |
  |--RECORDDATA(chunk 0)------------>|
  |--RECORDDATA(chunk 1)------------>|
  |   ...                            |
  |--RECORDDATA(chunk N)------------>|
  |                                  | RecvRecordDataFromClient(chunk)
  |                                  | [last chunk triggers full validation]
  |                                  |   CheckCharForm
  |                                  |   level/exp/money/skill/weight checks
  |                                  |   if lpRecordMemBuff && size <= 24576:
  |                                  |     memcpy into memory buffer
  |                                  |   else:
  |                                  |     CopyFile(primary → backup)
  |                                  |     fwrite(primary)
  |<--RECORDRESULT-------------------|
  |   dwRecordTime = 0               |
  |   dwNextRecordTime += 5 min      |
```

`SaveGameData()` at `src/shared/netplay.cpp:7258` is guarded: only fires if `dwRecordTime == 0` (no save in flight), character is loaded, not trading (`!cTrade.OpenFlag`), not in warehouse (`!cWareHouse.OpenFlag`). On fire it sets `rsRecorder.dwRecordTime = dwPlayTime` and clears it only on `RECORDRESULT` receipt at `src/shared/netplay.cpp:2549`.

### In-Memory Save Buffer

`lpPlayInfo->lpRecordDataBuff` is a `srRECORD_MEMORY_SIZE`-byte (24,576 byte) server-side buffer allocated per connected player. Saves that fit in this buffer are written there instead of going straight to disk. `rsRecordMemoryBuffToFile` flushes it on disconnect. This avoids disk I/O on every periodic save.

If the save is too large (> 24576 bytes) or no memory buffer is allocated, the data is written directly to disk in `RecvRecordDataFromClient`.

## Server-Side Anti-Cheat Validation (in `RecvRecordDataFromClient`)

These checks execute on the server when the final chunk arrives (all under `#ifndef _SERVER_MODE_OLD`):

1. **Character form check** (`CheckCharForm`): Validates `smCHAR_INFO` internal consistency.
2. **Name check**: `TransRecordData.smCharInfo.szName` must match `lpPlayInfo->szName` (unless `AdminMode >= 3`). Error -15.
3. **Size check**: `TransRecordData.size <= 0` → error -4.
4. **Level non-decrease**: Incoming level cannot be less than server-tracked level. Error -2.
5. **Item data integrity**: `CheckRecordDataItem` walks the compressed item blob verifying sizes sum to `DataSize` (`src/shared/record.cpp:955`). Error -5.
6. **Level jump limit**: Cannot gain 2+ levels in one save interval if both levels ≥ 6 and admin < 3. Error -12 (only hack-logged when `Level > 20`).
7. **Exp non-negative**: `GetExp64(smCharInfo) >= 0`. Error -6.
8. **Sub-exp crosscheck**: If `TotalSubExp * 2 > TotalExp`, client's party exp is implausibly large → error -9 (hack code 6620). **Only checks when `exp > exp2` threshold**.
9. **Game-server exp cap**: Compares session exp gain against per-level bucket table (`CheckPlayExpTable`) and against `dwGameServerExp[8]` (8 game-server buckets). Excess exp is **clamped**, not rejected (when `rsServerConfig.ExpFixMode > 0`). Hack code 6600.
10. **Stat point sanity** (`ReformCharStatePoint`): Total stat points must equal formula based on level + quest bonuses. Returns `FALSE` if impossible → error -8 (hack code 6900).
11. **Skill point check** (`CheckSkillPoint`): Each skill slot <= 10, total points must be achievable for the level. Optional `rsServerConfig.Disable_DecSkillPoint` prevents skill point decreases. Error -10 (hack code 6910).
12. **Weight limit**: Server check is simple: `Weight[0] > Weight[1] + 1500` → error -11 (hack code 6920). Note this is a flat +1500 cap regardless of premium items — the +300/+500 MightOfAwell checks only apply client-side in `ResotrRecordData`.
13. **Job code immutability**: Job code cannot change (unless `AdminMode >= 2`). Error -14 (hack code 7030).
14. **Field level requirement**: If logged out in a restricted field above character level, `Life[0]` is set to 0 and respawn position is overridden to start field. Hack code 1840.

All hack events call `RecordHackLogFile(lpPlayInfo, &smTransCommand)`. The `WParam` field in `smTransCommand` is the hack log code.

## `GetCharInfoCode` (`src/shared/record.cpp:490`)

Computes a checksum of `smCHAR_INFO`:

```
dwKey = sum of all bytes in smCHAR_INFO
dwCode = sum of (dwKey + index) * byte[index]  (for each byte in smCHAR_INFO)
```

Stored in `sGAME_SAVE_INFO.dwChkSum_CharInfo`. Currently populated on both client (`MakeRecordData`) and server (`SendRecordDataToClient`) sides but **never used for rejection**. The `GetCharInfoCode` result is stored and recalculated but no validation rejects a mismatch.

## `EncodeFileName` (`src/shared/record.cpp:133`)

Encodes a character name to hex-like ASCII for use in filenames (each nibble becomes `'a'`–`'p'`). Present but **not called** from any file-path generation function in the current build. `GetUserDataFile` uses the raw character name directly in the path. **Confirmed dead code** — `grep` across all `src/` finds zero call sites for `EncodeFileName` (`src/shared/record.cpp:133` is its only occurrence). The function's existence in an older file layout cannot be verified from this repository; it is an unused artifact in the current tree.

## Warehouse Protocol

The warehouse is a separate subsystem using `TRANS_WAREHOUSE` packets and `.war` files:

- Load: `rsLoadWareHouseData` reads `DataServer/warehouse/<hash>/<id>.war`, decompresses, validates checksum, cross-checks all warehouse items against `InvenItemInfo[]` for duplication, then sends the `TRANS_WAREHOUSE` packet to the client. Sends `smTRANSCODE_CLOSECLIENT` if duplicated items are found.
- Save: `rsSaveWareHouseData` writes `TRANS_WAREHOUSE` directly to `.war` file.
- Backup admin restore: `rsLoadWareHouseData_Admin` loads from the daily backup path.
- The warehouse checksum is a weighted byte sum over the decompressed `sWAREHOUSE` struct, stored in `TRANS_WAREHOUSE.dwChkSum`.

## Post-Box (Mail System)

`rsLoadPostBox` (`src/shared/record.cpp:4707`) / `rsSavePostBox` handle the per-account mail box stored as a text file under `PostBox/<hash>/<id>.dat`. Loaded lazily on first warehouse/mail access. Items are parsed line-by-line in a custom text format. Up to `POST_ITEM_MAX` (500, defined in `src/shared/smPacket.h:895`) items. The struct `rsPOST_BOX_ITEM` holds `_POST_BOX_ITEM PostItem[500]` and is defined in `src/shared/smPacket.h:913`.

## Trade Record (`smTRANSCODE_RECORD_TRADE`, `src/shared/smPacket.h:146`)

`TRANS_RECORD_TRADE_ITEMS` is sent by the client to the GameServer after completing a player trade, listing all items received. The server-side handler `rsRecvRecordTradeItem` (`src/server/OnSever.cpp:15484`) has its entire body commented out — it unconditionally returns `FALSE` (the comment block at lines 15486–15514 shows the intended implementation: find the trade partner by `GetSpeedSum(szTradeUserName)` and call `SaveThrowItem` for each received item). The `rsRecvRecordTradeItem` path is dead code. **The alternate throw-list update mechanism is confirmed**: the main trade execution function `rsTradeInvenItem` (`src/server/OnSever.cpp:12380`) directly calls `SaveThrowItem2()` at line 12501 for each non-potion item exchanged, recording items into the throw list at the moment of the actual trade transaction rather than from the client-reported list. Potion items are handled separately via `rsAddServerPotion` / `rsAddTradePotionInfo`.

## `#ifdef` Client vs. Server Differences

| Guard | Effect |
|---|---|
| `#ifdef _W_SERVER` | `CheckPlayExpTable` has real non-zero values (enforced exp-rate cap per level bracket, `src/shared/record.cpp:2583`); else all zeros (no exp-rate cap on client or non-`_W_SERVER` builds) |
| `#ifndef _SERVER_MODE_OLD` | Full validation (level jump, exp, stat, skill, weight, job checks) is active in `RecvRecordDataFromClient`. When `_SERVER_MODE_OLD` is defined (currently commented out in `NetType.h`), these checks are skipped |
| `#ifdef _DELETE_FUCKIN_ITEM` | Additional item-specific deletion hook for certain known-bad item codes |
| `#ifdef _CHECK_MESH` | Enables a mesh checksum packet (`smTRANSCODE_CHECK_ITEMMESH`) |
| `#ifdef _LANGUAGE_ARGENTINA` | Alternate exp-rate cap based on `rsServerConfig.Event_ExpUp_latin` (`src/shared/record.cpp:2773`) |

`record.cpp` compiles for **both** client and server. Client-only functions (`MakeRecordData`, `ResotrRecordData`, `RecordSkill`, `RestoreSkill`, `RecordGameData`, `RestoreGameData`) do not use server globals. Server-only functions (`RecvRecordDataFromClient`, `SendRecordDataToClient`, `InsertCharData`, `DeleteCharData`, `rsLoad/SaveWareHouseData`, `rsLoadServerForce`, `rsSaveServerForce`, etc.) reference `rsPLAYINFO`, `dwPlayServTime`, `tServerTime`, `rsServerConfig`, and similar server-only globals.

## Non-Obvious Gotchas

1. **`TransLastPartCount` initialization**: When the first `smTRANSCODE_RECORDDATA` chunk arrives, `OnSever.cpp:21729–21734` checks if `lpRecordBase` exists; if not, it creates `new rsRECORD_DBASE` and explicitly sets `TransLastPartCount = 0`. `RecvRecordDataFromClient` at line 2650 checks `Count != TransLastPartCount` for `Count == 0`, which passes since both are 0. Subsequent chunks require strict sequential ordering.

2. **Client uses bitmask; server uses sequential check**: `RecvRecordDataFromServer` uses `TransDataBlock[]` bitmask and accepts chunks out of order. `RecvRecordDataFromClient` uses strict sequential ordering (`return -4` on gap). Out-of-order delivery from the client is rejected.

3. **Minimum disk write size**: The inline save path (`RecvRecordDataFromClient` line 2921) pads saves to `srRECORD_DEFAULT_SIZE` (16384 bytes). The background thread (`RecDataThreadProc` line 4586) uses a literal `16000` bytes minimum — a slight inconsistency. Both prevent partial-struct reads on load.

4. **`lpRecordDataBuff` memory threshold**: If the save exceeds `srRECORD_MEMORY_SIZE` (24576 bytes), it bypasses the in-memory buffer and goes directly to disk. This can happen for characters with very large inventories.

5. **`dwGameServerExp[]`**: The server maintains 8 per-bucket exp totals in `rsPLAYINFO.dwGameServerExp[8]` that accumulate from game-server kill events. The record validation compares the client-reported exp gain against the sum of these to detect client-side exp injection. A discrepancy results in exp clamping rather than disconnection (when `rsServerConfig.ExpFixMode > 0`).

6. **Skill slot 0 is always normal attack**: `bSkillPoint[0]` compatibility fixup at `src/shared/record.cpp:657`: if `bSkillPoint[0] > 0 && bSkillPoint[15] == 0`, slot 0 is zeroed (old save compatibility). Normal attack skill is always forced to `Point = 1` after restore.

7. **`UnsaveMoney` sentinel**: `lpPlayInfo->UnsaveMoney` is set to `GameSaveInfo.LastMoeny - 1` on character load. `rsSaveThrowData` writes `LastMoeny = UnsaveMoney + 1` if `smCharInfo.Money > UnsaveMoney`. This is a server-side money tracking mechanism for the throw-item flow, not a general rollback.

8. **File encoding**: `record.cpp` is ISO-8859 (with Korean EUC-KR 2-byte sequences in comments). All Korean string literals and comments will appear garbled in UTF-8 editors.

9. **`rsRECORD_DBASE` is stack/heap, not singleton**: The server allocates `new rsRECORD_DBASE` per request in `OnSever.cpp`. Each instance has its own `TransRecordData` buffer (~200 KB at max). The background thread's local buffer is a heap allocation of `REC_DATABUFF_MAX * sizeof(sREC_DATABUFF)` inside `RecDataThreadProc`.

10. **Weight check differs between client and server**: Client (`ResotrRecordData`) applies +300/+500 premium allowances; server (`RecvRecordDataFromClient`) applies a flat +1500 hard cap. This means a client with MightOfAwell2 (+500) overweight items will not trigger the server's weight check but will trigger the client's weight error at restore.

11. **`c_CheckName` uses a file, not code**: `IsData` (`src/shared/record.cpp:3696`) rejects character names by calling `c_CheckName(".\\CharacterNameList", szName)`. This reads a plaintext blocklist file from the server working directory — it is NOT a compiled-in profanity filter.

12. **`rsPOST_BOX_ITEM` and `POST_ITEM_MAX`**: Despite the function comment saying "text file", `rsLoadPostBox` uses `fgets` line-by-line parsing. `POST_ITEM_MAX = 500` (not a small number — the struct is large). The post-box is allocated as `rsPOST_BOX_ITEM* lpPostBoxItem` in `rsPLAYINFO` and lazy-allocated on first access.

## Cross-References

- `docs/systems/anticheat-and-security.md` — For `RecordHackLogFile`, `CheckCracker`, `dwFuncChkErrorFlag`, and the broader hack-detection ecosystem referenced throughout `RecvRecordDataFromClient`.
- `src/shared/character.h` / `src/shared/character.cpp` — `smCHAR_INFO` definition, `CheckCharForm`, `CheckLevelExp`, `GetExp64`, `SetExp64`.
- `src/client/sinbaram/sinItem.h` — `sITEMINFO`, `sITEM`, item code macros (`sinWA1`, `sinPM1`, etc.).
- `src/client/sinbaram/sinInvenTory.h` — `INVENTORY_MAXITEM = 100` and `sInvenTory` class.
- `src/shared/playsub.cpp` — `EecodeCompress` (line 3265), `DecodeCompress` (line 3402), `DecodeCompress_ItemPotion` (line 3325).
- `src/shared/playsub.h` — Declarations for the above compress functions.
- `src/shared/netplay.h` — `Version_CharInfo`, `Version_WareHouse` extern declarations; `rsRECORD_DBASE rsRecorder` extern declaration.
- `src/server/onserver.h` / `src/server/OnSever.cpp` — `rsPLAYINFO` definition, `smTRANSCODE_RECORDDATA` dispatch, `rsCheckAccountChar`.
- `src/shared/smwsock.h` — `smSOCKBUFF_SIZE` (8192), `smWINSOCK::Send2`.
- `src/shared/playsub.h` — `CHAR_LEVEL_MAX` (100–120 depending on build flags).
- `src/shared/fileread.cpp` — Not directly related to record.cpp, but governs game-data file parsing (`.inf`, `.npc`, etc.) which feeds monster/item tables used in item validation.
