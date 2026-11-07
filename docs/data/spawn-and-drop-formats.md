# Data Formats: Spawn (.spm/.spp/.spc) and Drops (.zhoon / monster .inf)

## Purpose

This document describes the three server-side field data file extensions (`.spm`, `.spp`, `.spc`) and the per-monster drop-table format embedded in `.inf` files (with a secondary localization sidecar called `.zhoon`). These files together control **which monsters appear, where they spawn, how fast they respawn, which NPCs exist**, and **what items monsters drop**. They are loaded exclusively by the server (`_W_SERVER` build) with no client-side parsing.

---

## Key Files

| Path | Role |
|------|------|
| `src/app/config/fileread.cpp` | Master parser: `DecodeOpenMonster()` parses `.spm`; `smCharDecode()` parses monster `.inf` including drop table; `Open_SODConfig()` parses Bellatra text config |
| `src/app/config/fileread.h` | Declares `rsSTG_MONSTER_LIST`, `rsSTG_MONSTER`, `sBOSS_MONSTER`, `sDEF_ITEMINFO`, `DecodeOpenMonster()`, `Open_SODConfig()` |
| `src/Server/OnSever.cpp` | `STG_AREA::LoadStage()` (line 7745) orchestrates loading all three file types; `STG_AREA::Main()` (line 7410) drives spawn ticks; `rsOpenBossMonster()` (line 17495) handles boss spawn; boss time check at line 6321; `srGetMonsterItem()` (line 2272) executes drop roll |
| `src/Server/onserver.h` | Declares `STG_AREA`, `rsSTG_MONSTER_LIST`, `sBOSS_MONSTER`, `sHCORE_MONSTER`, `_sHCORE_MONSTER`, `STG_START_POINT`, `smTRNAS_PLAYERINFO`; field constants `rsSOD_FIELD=30`, `rsBABEL_FIELD=27`, etc. |
| `src/network/protocol/smPacket.h` | Defines `smCHAR_MONSTER_INFO` (line 547), `_FALLITEM` (line 536), `smTRNAS_PLAYERINFO` (line 1863), `FALLITEM_MAX=200`, `FALLITEM2_MAX=3`, `smTRANSCODE_PLAYERINFO=0x48470020` |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Defines `fONE = 256`, `FLOATNS = 8` — the fixed-point scale factor used in all coordinate math |
| `src/Server/OnSever.cpp` (`sHCoreEvent1`, `sHCoreEvent2`, `sHCoreEvent3`) | Inline hardcoded fallback SoD round configurations used when `bellatra.ini` is absent (a second, older set of the same arrays follows inside a `/* ... */` comment) |
| `bin/Server/GameServer/Field/*.spm` | Monster spawn configuration text files (one per field .ASE) |
| `bin/Server/GameServer/Field/*.spp` | Monster spawn-point binary files (array of `STG_START_POINT`) |
| `bin/Server/GameServer/Field/*.spc` | NPC fixed-placement binary files (array of `smTRNAS_PLAYERINFO`) |
| `bin/Server/GameServer/Monster/*.inf` | Monster definition files; drop table (`*아이템`/`*아이템카운터`) lives here |
| `bin/Server/GameServer/Monster/name/*.zhoon` | Localized name sidecar files, loaded via `*연결파일` directive inside `.inf` |
| `bin/Server/GameServer/NPC/name/*.zhoon` | Localized NPC name/chat sidecar files |
| `bin/Server/GameServer/OpenItem/name/*.zhoon` | Localized item name sidecar files |

---

## The Three File Types Under `Field/`

Each field has a base filename matching its `.ASE` world mesh (e.g., `Dun-1.ase`). The three companion files share that basename with different extensions.

### 1. `.spm` — Monster Spawn Map (text, EUC-KR)

**Parser:** `DecodeOpenMonster()` in `src/app/config/fileread.cpp`
**Called from:** `STG_AREA::LoadStage()` in `src/Server/OnSever.cpp`

Text file, one directive per line. Lines beginning with `//` are comments. Keywords are Korean (with English aliases accepted by `lstrcmpi`).

#### Field-by-Field Table

| Korean Key | English Alias | Meaning | C++ Variable | Parser Location |
|-----------|---------------|---------|--------------|-----------------|
| `*최대동시출현수` | `*MAX_ACTOR_POS` | Maximum number of monsters that may be simultaneously alive in this field | `rsSTG_MONSTER_LIST::LimitMax` | `src/app/config/fileread.cpp` |
| `*출현간격` | `*DELAY` | Two values: (1) spawn-interval exponent N, (2) per-spawn-point cooldown in seconds | `OpenInterval = (1<<N)-1` (for N>0) or `1` (for N=0); `dwIntervalTime = val2 * 1000` ms | `src/app/config/fileread.cpp` |
| `*출현수` | `*MAX_ACTOR` | Maximum monsters that may be alive at one spawn point simultaneously | `rsSTG_MONSTER_LIST::OpenLimit` | `src/app/config/fileread.cpp` |
| `*출연자` | `*ACTOR` | One regular monster entry: `"Monster Name"  <frequency_weight>` | `rsSTG_MONSTER::szMonsterName`, `OpenPercentage`, `NumOpenStart` | `src/app/config/fileread.cpp` |
| `*출연자두목` | `*BOSS_ACTOR` | Boss monster entry: `"BossName" "SlaveName" <SlaveCount> <hour1> <hour2> ...` | `sBOSS_MONSTER::MasterMonster`, `SlaveMonster`, `SlaveCount`, `bOpenTime[]`, `OpenTimeCount` | `src/app/config/fileread.cpp` |

**Default values** (set before parsing, `src/app/config/fileread.cpp`):
- `OpenInterval = 0x7F` (127 — equivalent to N=7 in the formula, triggers every 128 ticks)
- `OpenLimit = 3`

**Fallback:** If `LimitMax` is still 0 after parsing, it is forced to 10 at `src/Server/OnSever.cpp`.

#### How `*출연자` Probability Works

Each `*출연자` entry specifies a relative frequency weight. The parser accumulates them into a cumulative table:

```
rsMonster[i].NumOpenStart = running_total_before_this_entry
rsMonster[i].OpenPercentage = this_entry_weight
PecetageCount = total_of_all_weights
```

At spawn time (`STG_AREA::Main`, `src/Server/OnSever.cpp`):
```cpp
rnd = rand() % rsMonsterList.PecetageCount;
for (cnt = 0; cnt < rsMonsterList.Counter; cnt++) {
    if (rsMonsterList.rsMonster[cnt].NumOpenStart > rnd) break;
}
// use rsMonster[cnt-1]
```

So monsters with higher weights appear more often proportionally to their weight vs. the sum.

**Example** (`Dun-1.ase.spm`):
```
*최대동시출현수  70
*출현간격        5    15
*출현수          2
*출연자  "스켈레톤아처"   15
*출연자  "스켈레톤워리어" 20
*출연자  "웹"             5
*출연자  "구울"           15
*출연자  "헤드커터"       20
*출연자  "부마"           25
*출연자두목 "베가 드미트리" "크립트" 7  14 15 16 17 19 20 21 22 23 24 01 02 03
```
Sum = 100. Skeleton Archer has 15% probability, Buma has 25%.

#### `*출현간격` — Spawn Interval Encoding

The actual code (`src/app/config/fileread.cpp`):
```cpp
lpStgMonList->OpenInterval = (1 << atoi(strBuff));
if (lpStgMonList->OpenInterval > 1) lpStgMonList->OpenInterval--;
```

This produces `OpenInterval = (1 << N) - 1` for N ≥ 1, or `1` for N = 0.

`STG_AREA::Main()` triggers a spawn when `(Counter & OpenInterval) == 0`, meaning every `(OpenInterval + 1)` ticks. `Counter` increments once per `STG_AREA::Main()` call, which fires once per `srAutoPlayMain()` call, at the server's 70 fps tick rate.

| `.spm` value N | `OpenInterval` | Ticks between spawns | Approximate wall time |
|---------------|---------------|---------------------|-----------------------|
| 0 | 1 | 2 | ~29 ms |
| 1 | 1 | 2 | ~29 ms |
| 3 | 7 | 8 | ~114 ms |
| 5 | 31 | 32 | ~457 ms |
| 7 | 127 | 128 | ~1.83 s |
| 9 | 511 | 512 | ~7.3 s |

The second value `M` sets `dwIntervalTime = M * 1000` ms. This is the **per-spawn-point cooldown**: after a monster spawns at a point, that point cannot spawn again for `dwIntervalTime` milliseconds (`src/Server/OnSever.cpp` area). Multiple spawn points can each produce monsters independently, so the field-level spawn rate is roughly `dwIntervalTime / activeSpawnPoints`.

#### `*출연자두목` — Boss Monster Entry

Format: `*출연자두목 "<BossName>" "<SlaveName>" <SlaveCount> <hour> [<hour> ...]`

- `BossName`: The boss monster's `szName` from its `.inf` file. Matched with `lstrcmp()` (case-sensitive) against the loaded `chrMonsterList` array (`src/app/config/fileread.cpp`).
- `SlaveName`: Escort/companion monster to spawn alongside the boss.
- `SlaveCount`: How many slave monsters to spawn.
- `hour` values (0–23): Real-world server hours at which this boss spawns (matched via `st.wHour` from `GetLocalTime()`).

The actual boss spawn fires when the server system time's minute equals `OpenBossTimeMin` (a random value 1–45, NOT 1–46 as the source comment incorrectly states — `rand()%45+1` at `src/Server/OnSever.cpp`) AND the current hour is in `bOpenTime[]` AND the 10-minute debounce has expired. See `src/Server/OnSever.cpp`.

**IMPORTANT GOTCHA:** Boss spawn is gated by `EventBossMonsterFlag` with a 10-minute debounce (`dwEventBossMonterTime + 60*1000*10 < dwPlayServTime`). Only one boss event can fire per 10-minute window globally across all fields. `OpenBossTimeMin` is re-randomized daily at midnight (when `wLastCheckDay != st.wDay`).

---

### 2. `.spp` — Spawn Points (binary)

**Parser:** `STG_AREA::LoadStartPoint()` in `src/Server/OnSever.cpp`
**Writer:** `STG_AREA::SaveStartPoint()` in `src/Server/OnSever.cpp`

A raw binary dump of exactly `STG_START_POINT_MAX = 200` records of struct `STG_START_POINT` (`src/Server/onserver.h`):

```cpp
struct STG_START_POINT {  // 12 bytes
    int state;  // 0 = inactive, nonzero = active
    int x;      // world X coordinate (integer, multiply by fONE=256 for 3D world space)
    int z;      // world Z coordinate (note: named 'x,z' together in declaration)
};
```

**File size:** Always exactly `200 × 12 = 2,400 bytes`.

Records with `state == 0` are empty slots. The server iterates all 200 slots and uses only active ones.

**Coordinate conversion:** When placed in 3D world space, spawn coordinates are multiplied by `fONE = 256` (defined in `smType.h` (removed; now `src/core/GameUnits.h`)). For example: `x = StartPoint[cnt].x * fONE` at `src/Server/OnSever.cpp`. This is confirmed.

**What spawn points do:**
- The server selects a spawn point where `StartPointNearPlay[cnt] > 0` (at least one player nearby) AND `StartPointMonCount[cnt] < rsMonsterList.OpenLimit` (under the per-point cap) AND `dwStartPoint_OpenTime[cnt] < dwPlayServTime` (cooldown expired).
- Monsters track `lpChar->OpenStartPostion` (the index into `StartPoint[]`).
- After spawning, `dwStartPoint_OpenTime[idx] = dwPlayServTime + rsMonsterList.dwIntervalTime` applies the per-point cooldown.

**Editing:** Spawn points can be added/deleted at runtime by an admin using in-game commands. Changes are immediately persisted by calling `SaveStartPoint()`. The `.spp` file on disk is the live ground truth.

**Laying out a field's points:** `PristonFieldSpawns <field> <output.spp>` (`tools/FieldSpawns.cpp`, run in the server
directory) walks the field's stage from its anchors (centre, start points, warp gates and the warp gate exits that lead
into it) as a player walks it: `Stage::CheckNextMove` with the player's `Stage::stepHeight`, a frame's movement (4
units) at a time to the next 32-unit cell in eight directions. It keeps the level places that are the top floor where
they stand (the server sets a monster on the stage's highest floor at its point, `Stage::GetHeight`), from the lowest
anchor floor less 250 units to the highest more, and at least 600 from an anchor, and spaces up to 200 of them at least
250 apart (wider until they fit). A field without such a place gets no file. Measured against the fields' original
points (the share of them within 600 units of a laid out one): Bamboo Forest, Sea of Abyss, Lost Temple, Iron 1 and 2,
Lost Island, Ice Mine 97-100%; Desert 3 99%, Gallubia Valley 91%, Dungeon 5 86%, Secret Laboratory 76%,
Forever Fall 1 67%; Endless Tower 3F about 60% and Ancient Weapon about 30% (areas joined by moving stage objects or
higher than the band). The test `field-spawns` holds Bamboo Forest to 90%.

---

### 3. `.spc` — Static NPC Placement (binary)

**Parser:** `STG_AREA::LoadCharInfoFixed()` in `src/Server/OnSever.cpp`
**Writer:** `STG_AREA::SaveCharInfoFixed()` in `src/Server/OnSever.cpp`

A headerless sequence of exactly `FIX_CHAR_MAX = 100` fixed disk records, decoded into native `smTRNAS_PLAYERINFO` objects (`src/network/protocol/smPacket.h`):

```cpp
struct smTRNAS_PLAYERINFO {  // logical runtime fields, NOT the x64 disk stride
    int         size;          // packet size field (used when sent over network)
    int         code;          // nonzero = active NPC record; 0 = empty slot
                               // all 211 active shipped records use smTRANSCODE_ADD_NPC = 0x48470070
                               // (written by the admin add path, AddCharInfoFixed); only != 0 is tested
    smCHAR_INFO smCharInfo;    // full character info (name, model path, stats, etc.) — 488 bytes native (x64); 464 on disk
    DWORD       dwObjectSerial;
    int         x, y, z;      // initial world position (fixed-point, units already include fONE factor)
    int         ax, ay, az;   // initial world angle
    int         state;         // NPC attribute type
};
```

**Size breakdown:**
- Serialized character bytes = 464; native smCHAR_INFO contains an eight-byte pointer on x64
- LegacyTransPlayerInfo disk record = 4 + 4 + 464 + 4 + 12 + 12 + 4 = **504 bytes**
- **File size:** `100 × 504 = 50,400 bytes`

#### Exact SPC disk offsets and conversion

The active codec is `src/Server/data/FixedNpcFile.cpp`. STG_AREA's load/save
methods delegate to it with FIX_CHAR_MAX.

| Offset | Width | Field |
| ---: | ---: | --- |
| 0 | 4 | size, signed int32 |
| 4 | 4 | code, signed int32 |
| 8 | 464 | legacy character data |
| 472 | 4 | object serial, uint32 |
| 476 | 12 | x, y, z, signed int32 fixed-point |
| 488 | 12 | ax, ay, az, signed int32 angles |
| 500 | 4 | state, signed int32 |
| 504 | — | next record |

Within the character block, bytes 0..291 copy directly. Bytes 292..303 hold
life, mana and stamina (current and maximum) as six int16 values; decode widens
them to the native ints at 292..315 and encode clamps them back to int16. Bytes
304..327 move 12 bytes on to native 316..339. The legacy pointer hole at 328..331
is discarded; the 132-byte tail at 332 moves to native offset 352 (Brood).
lpMonInfo is always null after decoding. Encode zeros the old pointer slot.

Character fields are stored at record offset = 8 + legacy (32-bit) character
offset. Fields before legacy offset 292 keep their offset in the native struct. Commonly hand-edited fields: `szName` 8 (32 bytes), `szModelName` 40
(64), `szModelName2` 104 (60, the `.npc` path), `State` 176, `Level` 192, and
`wPlayClass[0]`/`[1]` at 392/394 (16-bit each; legacy character offset 384,
native 404). `OpenNpc` keeps every field the `.npc` does not override; see
[Adding an NPC with a glTF (.glb) model](../npc/npc-system-and-dispatch.md#step-5-add-the-placement-record-to-the-fields-spc)
for a hand-editing procedure.

Load requires non-null path/output, nonzero caller-supplied recordCount, exact
physical length recordCount*504, and a complete read. It decodes into temporary
arrays and validates all entries before copying to the caller. Failure leaves the
output array unchanged. Active entries require terminated szName, szModelName
and szModelName2 strings. Inactive entries (code zero) bypass those string checks.

The disk size field is not a stride selector. Decode sets active native size to
sizeof(smTRNAS_PLAYERINFO), preserving the incoming size only for inactive
entries. Save writes 504 for active entries and zero for inactive entries.
Other scalar ranges and opcode identity are not validated by this codec.

Save validates/encodes the complete array before opening wb, then requires
complete fwrite and successful fflush. It is not atomic replacement; a write
failure after opening can damage the destination. No record-count or version
header is added, and a caller must supply the expected count. The API assumes
its recordCount is a trusted allocation parameter, not arbitrary network input.

An NPC record is **active** if and only if `code != 0`. At load time (`src/Server/OnSever.cpp`):
```cpp
for (cnt = 0; cnt < FIX_CHAR_MAX; cnt++) {
    if (TransCharFixed[cnt].code)
        OpenNpc(&TransCharFixed[cnt]);
}
dwActiveMode |= 2;
```

**IMPORTANT NAMING CONFUSION:** Despite the `.spc` extension, these files are **not** the SoD (Bellatra) text configuration files. The Bellatra event config is a completely separate text file (`Bellatra\bellatra.ini`) parsed by `Open_SODConfig()`. See the SoD section below.

---

## Drop Tables (.inf monster files + .zhoon sidecars)

Drop tables are **not** in `.zhoon` files. They live inside the per-monster `.inf` definition files under `bin/Server/GameServer/Monster/`. The `.zhoon` files are **localization name sidecars** only.

### Drop Table Format in `.inf` Files

The relevant section (parsed by `smCharDecode()`, `src/app/config/fileread.cpp`) follows this pattern:

```
//*아이템모두               (optional flag: all players can see dropped items)
*아이템카운터  <N>         (max items that can drop per kill)
*아이템  <probability>  없음                         (nothing drop slot)
*아이템  <probability>  돈  <min_gold>  <max_gold>   (gold drop slot)
*아이템  <probability>  <code1> [<code2> ...]        (item drop slot, multiple codes = probability split equally)
*추가아이템  <probability>  <code>                   (bonus drop slot; probability is out of 10000, rolled independently)
*연결파일  "name\monster.zhoon"                      (switch to zhoon file for localized name)
```

#### Drop Directives Table

| Korean Key | Meaning | C++ Variable | Parser Location |
|-----------|---------|--------------|-----------------|
| `*아이템모두` | Flag: all nearby players can see the dropped item | `lpMonInfo->AllSeeItem = TRUE` | `src/app/config/fileread.cpp` |
| `*아이템카운터` | Max number of items that can drop simultaneously per kill | `lpMonInfo->FallItemMax` | `src/app/config/fileread.cpp` |
| `*아이템` | One drop slot: `<probability> <"없음"|"돈"|item_code(s)>` | `lpMonInfo->FallItems[]` / `FallItemCount` / `FallItemPerMax` | `src/app/config/fileread.cpp` |
| `*추가아이템` | Bonus drop slot: `<probability> <item_code>` (up to `FALLITEM2_MAX=3` slots); probability is **out of 10000** | `lpMonInfo->FallItems_Plus[]` / `FallItemPlusCount` | `src/app/config/fileread.cpp` |
| `*연결파일` | Load additional keys from named file (switch file pointer) | Calls `fclose(fp); fopen(szNextFile)` | `src/app/config/fileread.cpp` |
| `*물약보유수` | Number of potions this monster "carries" (virtual HP shields for special bosses) | `lpMonInfo->PotionCount` | `src/app/config/fileread.cpp` |
| `*물약보유율` | Probability of potion drop | `lpMonInfo->PotionPercent` | `src/app/config/fileread.cpp` |

#### `_FALLITEM` Structure

```cpp
struct _FALLITEM {          // src/network/protocol/smPacket.h
    DWORD dwItemCode;       // item code (0 = empty/nothing slot)
    int   Percentage;       // probability weight for main table;
                            // OR per-10000 probability for FallItems_Plus[]
    int   sPrice[2];        // [0]=min gold, [1]=max gold (used when dwItemCode = sinGG1|sin01)
};
```

Limits:
- `FALLITEM_MAX = 200` regular drop slots (`FallItems[]`)
- `FALLITEM2_MAX = 3` bonus drop slots (`FallItems_Plus[]`)

#### How `*아이템` Probability Works (Main Table)

The parser accumulates `FallItemPerMax` as a running sum of all probability weights. Each slot stores its raw `Percentage` value. At runtime `srGetMonsterItem()` in `src/Server/OnSever.cpp` performs the actual drop roll:

```cpp
// Enhanced RNG (not plain rand() % FallItemPerMax):
rnd = (rand() << 7) | ((GetCurrentTime() >> 2) & 0x7F);
rnd = rnd % lpMonInfo->FallItemPerMax;

rcnt = 0;
for (cnt = 0; cnt < lpMonInfo->FallItemCount; cnt++) {
    if (rnd >= rcnt && rnd < (rcnt + lpMonInfo->FallItems[cnt].Percentage)) {
        // this slot wins
        if (!lpMonInfo->FallItems[cnt].dwItemCode) return FALSE;  // "nothing"
        // ...create and drop item...
    }
    rcnt += lpMonInfo->FallItems[cnt].Percentage;
}
```

This is a **linear scan with running accumulation** — NOT a binary search using `NumOpenStart`. The `FallItemPerMax` denominator is whatever the file sets; values are not normalized to any fixed base (though 10000 is a common convention).

**Single-server adjustment** (`src/Server/OnSever.cpp`): On single-server builds (`!rsServerConfig.AreaServer.IP_Count`), if `FallItems[0].dwItemCode == 0` (i.e., first slot is "nothing") and `rand()%1000 < 10`, the function returns FALSE early, adding a +1% effective "nothing" chance.

#### How `*추가아이템` Probability Works (Bonus Table)

**Completely different roll:** Each `FallItems_Plus[]` entry is rolled **independently** with `rand() % 10000`, and the entry drops if `rand() % 10000 < FallItems_Plus[cnt].Percentage`. The Percentage value is therefore out of 10000 (e.g., Percentage = 20 means 0.2% chance). Code at `src/Server/OnSever.cpp`:

```cpp
for (cnt = 0; cnt < lpChar->smMonsterInfo.FallItemPlusCount; cnt++) {
    if ((rand() % 10000) < lpChar->smMonsterInfo.FallItems_Plus[cnt].Percentage) {
        // drop this bonus item
    }
}
```

Unlike the main table (where exactly one slot wins), bonus items can all drop simultaneously. A monster can drop one main item and up to 3 bonus items in the same kill.

**Special second-argument values for `*아이템`:**
- `없음` ("nothing"): `dwItemCode = 0` (empty drop, Percentage still counted in `FallItemPerMax`)
- `돈` ("money"): `dwItemCode = sinGG1|sin01` (gold coin); followed by `<min>` and `<max>` gold values stored in `sPrice[0]` and `sPrice[1]` (int: the catalogue has ranges up to 40000; a reversed pair is swapped at load); actual gold amount is `GetRandomPos(sPrice[0], sPrice[1])` at drop time
- Any other token: treated as an item `LastCategory` code (e.g., `da114`, `ws115`). Multiple codes on the same line have the probability **divided equally** among them and each becomes a separate `FallItems[]` entry.

**Test server adjustment** (`src/app/config/fileread.cpp`): If `rsServerConfig.TestSeverMode` is true and a slot is `없음`, the `FallItemPerMax` contribution for that slot is halved (the "nothing" slot's effective weight is cut in half), increasing overall drop rates on test servers.

#### Full Drop Table Example (Chimera `102_Chimera.inf`)

```
*아이템카운터    1
*아이템  1680  없음
*아이템  3440  돈  1650 2050
*아이템  3170  pl104 pm104 pm104    ← 3 codes, each gets 3170/3 ≈ 1056 weight; pm104 appears twice
*아이템  1000  da115 da215 wa113 ...  (20 items equally weighted at 50 each)
*아이템   500  da116 da216 wa114 ...
*아이템    80  da217 da117 ...
*아이템    30  da218 da118 ...
*아이템    30  da219 da119 ...
*아이템    30  da220 da120 ...
*아이템    40  wr107 dr107 pm104 ... (20 items, 2 each)
*추가아이템  20  pr106              ← 0.2% independent bonus drop (20/10000)
*연결파일  "name\kimera_A.zhoon"
```

Total `FallItemPerMax` ≈ 10000. The 10000 base is a common convention enabling "per-ten-thousand" probability reasoning.

#### Monster Drop Stats Fields

These fields in `smCHAR_MONSTER_INFO` govern drop behavior (`src/network/protocol/smPacket.h`):

| Field | Type | Meaning | Set by |
|-------|------|---------|--------|
| `FallItemCount` | `int` | Number of active `FallItems[]` entries | Filled by parser |
| `FallItemPerMax` | `int` | Sum of all `Percentage` weights (denominator for main drop roll) | Filled by parser |
| `FallItemMax` | `int` | Max items dropped per kill (from `*아이템카운터`) | `src/app/config/fileread.cpp` |
| `FallItemPlusCount` | `int` | Number of active `FallItems_Plus[]` entries | Filled by parser |
| `PotionCount` | `int` | Number of virtual HP shields (Babel/DK/Kelvezu bosses) | `src/app/config/fileread.cpp` (`*물약보유수`) |
| `PotionPercent` | `int` | Probability of potion drop | `src/app/config/fileread.cpp` (`*물약보유율`) |
| `AllSeeItem` | `int` | If nonzero, any player can pick up the drop (not just the killer's party) | `src/app/config/fileread.cpp` (`*아이템모두`) |

---

## `.zhoon` Files — Localization Sidecars

`.zhoon` files are **plain text, EUC-KR**, loaded by the same `smCharDecode()` parser when a `*연결파일` directive is encountered. The parser closes the current file and opens the `.zhoon` file, continuing parsing from there (`src/app/config/fileread.cpp`).

They contain only localized name and NPC dialogue keys. They are **not** drop tables.

### Localized Name Keys

| Key | Language | C++ target |
|-----|----------|-----------|
| `*이름` (default) | Korean | `smCHAR_INFO::szName` or `smCHAR_MONSTER_INFO::szName` |
| `*E_NAME` | English | Same; outranks `*Name` whatever the order, empty values are skipped |
| `*Name` | English | Same; used when no `*E_NAME` is present |

Other regional keys (`*C_NAME`, `*J_NAME`, `*T_NAME`, `*TH_NAME`, `*V_NAME`, `*B_NAME`, `*A_NAME`) are not recognised and are ignored.

Parser location: `src/app/config/fileread.cpp`–`3425` (for items), `4337`–`4408` (for monsters/NPCs).

### NPC Dialogue Chat Keys

| Key | Language | C++ target |
|-----|----------|-----------|
| `*대화` | Korean | `lpMonInfo->lpNpcMessage[NpcMsgCount++]` |
| `*E_CHAT` | English | Same; the first `*E_CHAT` removes the `*대화` lines stored before it and later `*대화` lines are skipped |

Other regional keys (`*C_CHAT`, `*TH_CHAT`, ...) are not recognised and are ignored.

NPC message limit: `NPC_MESSAGE_MAX = 20` messages per NPC (`src/network/protocol/smPacket.h`). Each message string is interned into a global pool via `SetNPCMsg()` (`src/app/config/fileread.cpp`).

### zhoon File Locations

- `bin/Server/GameServer/Monster/name/*.zhoon` — monster name overrides
- `bin/Server/GameServer/NPC/name/*.zhoon` — NPC name and dialogue
- `bin/Server/GameServer/OpenItem/name/*.zhoon` — item name overrides

The `*연결파일` path in an `.inf` file is relative to the directory of the `.inf` itself (resolved by `GetDirectoryFromFile()`, `src/app/config/fileread.cpp`).

---

## SoD (Survival of Darkness / Bellatra) Event Config

The Bellatra arena uses field code `rsSOD_FIELD = 30` (defined in `src/Server/onserver.h`). Its round monsters are opened by `rsHardCoreEvent_OpenMonster()` (`src/Server/OnSever.cpp`) from the current round of `sHCoreEvent`.

The arena rounds use a special text-format configuration file `Bellatra\bellatra.ini`, parsed by `Open_SODConfig()` at `src/app/config/fileread.cpp`. This is a plain text config file, completely unrelated to the binary `.spc` NPC placement files.

### `sHCORE_MONSTER` Struct (for SoD rounds)

```cpp
struct _sHCORE_MONSTER {   // src/Server/onserver.h
    char        szName[32];     // monster name (looked up in chrMonsterList[])
    smCHAR_INFO *lpCharInfo;    // resolved pointer (set at load by a chrMonsterList name match)
    int         perCount;       // weight; made cumulative at init (see SoD Probability Selection)
};

struct sHCORE_MONSTER {    // src/Server/onserver.h
    _sHCORE_MONSTER hCoreMonster1;     // monster type 1
    _sHCORE_MONSTER hCoreMonster2;     // monster type 2
    _sHCORE_MONSTER hCoreMonster3;     // monster type 3
    _sHCORE_MONSTER hCoreMonster4;     // monster type 4
    _sHCORE_MONSTER hCoreMonsterBoss;  // boss for this round
    int             PerCount;          // total of all perCount values (computed at init, unused)
    int             StartHour;         // minutes until boss spawns after round start
    int             State;             // kill count threshold to advance to next round
    int             MaxMonster;        // max monsters per spawn wave
    int             DelayTime;         // seconds between spawn waves
};
```

Constants: `rsHARDCORE_COUNT_END = 8` (minimum rounds required for valid config), `hCORE_ROUND_MAX = 9`.

### `bellatra.ini` Key Table

| Key | Meaning | C++ target | Parser location |
|-----|---------|-----------|-----------------|
| `*BELATRA_TAX` | Tax percentage (0–99) taken from item value at the arena | `SodTax` | `src/app/config/fileread.cpp` |
| `*BELATRA_TEXT` | Display text/name for the event | `szSodText` | `src/app/config/fileread.cpp` |
| `*BELATRA_DIVSCORE` | Score divisor (used to normalize scores) | `SodScoreDiv` | `src/app/config/fileread.cpp` |
| `*BELATRA_MONSTER` | One round definition: `"mon1" <w1> "mon2" <w2> "mon3" <w3> "mon4" <w4> "boss" <MaxMonster>` | `hcMonster[round].*` | `src/app/config/fileread.cpp` |

**Validation:** If fewer than `rsHARDCORE_COUNT_END = 8` `*BELATRA_MONSTER` entries are found, `Open_SODConfig()` returns 0 and the server falls back to hardcoded defaults. Fallback code at `src/Server/OnSever.cpp`:
```cpp
if (Open_SODConfig("Bellatra\\bellatra.ini", ...) == 0) {
    memcpy(sHCoreEvent_Bellatra[0], sHCoreEvent1, ...);
    memcpy(sHCoreEvent_Bellatra[1], sHCoreEvent2, ...);
    memcpy(sHCoreEvent_Bellatra[2], sHCoreEvent3, ...);
}
```
The hardcoded fallback data is the `sHCoreEvent1`..`3` arrays in `src/Server/OnSever.cpp`.

**Confirmed absent:** The `Bellatra/bellatra.ini` file is not present in this repository. A full `find` across the repository tree returns no match for `bellatra.ini`. When the file is missing `Open_SODConfig()` returns 0 and `InitField()` (`src/Server/OnSever.cpp`) falls back to copying the inline arrays from `src/Server/OnSever.cpp` into `sHCoreEvent_Bellatra`. The hardcoded English fallback is the only SoD event data present in this repo.

### SoD Probability Selection

At load, each round's `perCount` values become cumulative: monster 2's weight adds monster 1's, monster 3's adds monster 2's, and monster 4's adds monster 3's, each only when that monster's name resolved to a `chrMonsterList` entry. `rsHardCoreEvent_OpenMonster()` then draws `cnt = rand() % 100` and takes the first of monsters 1–4 that resolved and whose cumulative weight is `>= cnt`:

```cpp
cnt = rand() % 100;
if      (hCoreMonsters[0].lpCharInfo && cnt <= hCoreMonsters[0].perCount) /* monster 1 */;
else if (hCoreMonsters[1].lpCharInfo && cnt <= hCoreMonsters[1].perCount) /* monster 2 */;
else if (hCoreMonsters[2].lpCharInfo && cnt <= hCoreMonsters[2].perCount) /* monster 3 */;
else if (hCoreMonsters[3].lpCharInfo && cnt <= hCoreMonsters[3].perCount) /* monster 4 */;
```

A draw above every cumulative weight selects nothing and leaves `lpStgCharInfo->smCharInfo` as it was. The round's boss replaces this draw for a spawn slot once that slot has opened more than `MaxMonster - 10` monsters and its boss has not appeared yet.

---

## Spawn System Lifecycle

### File Loading at Field Start

Called from `STG_AREA::LoadStage(char *szFile)` (`src/Server/OnSever.cpp`):

```
szFile = "path/to/Field.ASE"
  → SetFieldInfoPath(szStartPointFile, szFile, "spp")
  → LoadStartPoint(szStartPointFile)        // binary: 200 × STG_START_POINT (2400 bytes)
  → SetFieldInfoPath(szCharFixedFile, szFile, "spc")
  → LoadCharInfoFixed(szCharFixedFile)      // binary: 100 × smTRNAS_PLAYERINFO (50400 bytes)
      → for each TransCharFixed[cnt].code != 0: OpenNpc()
      → dwActiveMode |= 2
  → SetFieldInfoPath(szCharMonsterFile, szFile, "spm")
  → DecodeOpenMonster(szCharMonsterFile, &rsMonsterList, chrMonsterList, chrMonsterCnt)
  → if (!rsMonsterList.LimitMax) rsMonsterList.LimitMax = 10;  // fallback
```

### Per-Frame Spawn Tick

Server main loop runs at `fps = 70` (`src/Server/OnSever.cpp`), calling `srPlayMain()` which calls `srAutoPlayMain()`.

Inside `srAutoPlayMain()` (`src/Server/OnSever.cpp`):
1. Every 4th call (`srAutoPlayCount & 3 == 0`): iterate all active auto-player characters, run `srAutoCharMain()` for nearby/dead/event monsters; decrement `ReopenCount` on distant idle dead monsters.
2. Always: call `StageArea[cnt].Main()` for each loaded field.

Inside `STG_AREA::Main()` (`src/Server/OnSever.cpp`):
```
Counter++
if (Counter & OpenInterval == 0 AND MonsterCount < LimitMax):
    pick random monster type by probability
    find a spawn point (player nearby, under OpenLimit, cooldown expired)
    call OpenMonster() gGroup times
```

`gGroup = GetRandomPos(GenerateGroup[0], GenerateGroup[1])` from the monster's `.inf` file (`*조직` field), allowing groups of monsters to spawn together.

### Monster Respawn After Death

When a monster dies (`CHRMOTION_STATE_DEAD`), its `ReopenCount` is initialized to `REOPEN_COUNT_NUM = 256` (defined at `src/Server/OnSever.cpp`). In `srAutoPlayMain()`, dead monsters that have no nearby players and no event code decrement `ReopenCount` on every 4th frame call. When `ReopenCount <= 0`, `lpChar->Close()` is called, freeing the slot.

**Respawn timing:** `ReopenCount` decrements once per 4 server frames (inside the `(srAutoPlayCount&3)==0` block). At 70 fps: `256 × (4/70) ≈ 14.6 seconds` before the corpse is removed and the spawn point becomes eligible again.

**Fixed-point spawn monsters** (`lprsFixedPoint`): If a monster has a hardcoded coordinate (e.g., certain bosses), `ReopenCount = REOPEN_COUNT_NUM * 32 = 8192` (delay: `8192 × 4 / 70 ≈ 468 seconds ≈ 7.8 minutes`). See `src/Server/OnSever.cpp`.

### Boss Monster Spawn Timing

Checked inside `EventMonsterTime()` called from `srPlayMain()` (`src/Server/OnSever.cpp`):
```
if (!EventBossMonsterFlag
    && st.wMinute == OpenBossTimeMin        // random minute 1–45, chosen daily
    && dwEventBossMonterTime + 10min < now)
{
    for each field: for each sBOSS_MONSTER:
        if current hour ∈ bOpenTime[]:
            rsOpenBossMonster(field, bossMonster)
}
```

`OpenBossTimeMin` is set at midnight to `rand()%45 + 1` (range 1–45, **not** 1–46 as the source comment incorrectly states). See `src/Server/OnSever.cpp`.

`rsOpenBossMonster()` also handles special coordinate positioning for named bosses (field 27 for Babel coordinates, field 42 (Dun-6a, Cursed Temple 3F) for Fury, etc., in `src/Server/OnSever.cpp`) using hardcoded `pos3D` values.

---

## Data Structures Summary

### `rsSTG_MONSTER_LIST` (`src/app/config/fileread.h`)

```cpp
struct rsSTG_MONSTER_LIST {
    rsSTG_MONSTER rsMonster[50];      // up to 50 monster types per field (rsSTG_MONSTER_MAX)
    int           PecetageCount;      // total weight sum
    int           Counter;            // actual count of active monster entries
    int           LimitMax;           // max simultaneous monsters in field
    int           OpenInterval;       // bitmask for spawn trigger frequency
    int           OpenLimit;          // max monsters per spawn point
    DWORD         dwIntervalTime;     // per-point cooldown (ms)
    sBOSS_MONSTER sBossMonsters[16];  // boss configurations (rsBOSS_MONSTER_MAX=16)
    int           BossMonsterCount;   // number of boss entries
};
```

### `rsSTG_MONSTER` (`src/app/config/fileread.h`)

```cpp
struct rsSTG_MONSTER {
    char        szMonsterName[32];   // matched against chrMonsterList[i].szName (case-sensitive)
    int         OpenPercentage;      // weight (raw, NOT cumulative)
    smCHAR_INFO *lpCharInfo;         // resolved pointer into global monster list
    int         NumOpenStart;        // cumulative weight start (for spawn selection binary search)
};
```

### `sBOSS_MONSTER` (`src/app/config/fileread.h`)

```cpp
struct sBOSS_MONSTER {
    smCHAR_INFO *MasterMonster;    // the boss itself
    smCHAR_INFO *SlaveMonster;     // escort monsters
    int          SlaveCount;       // how many escorts to spawn
    BYTE         bOpenTime[32];    // list of hours (0–23) when boss may spawn
    int          OpenTimeCount;    // number of valid entries in bOpenTime
};
```

### `STG_START_POINT` (`src/Server/onserver.h`)

```cpp
struct STG_START_POINT {
    int state;    // 0=inactive; nonzero=active
    int x;        // world X (multiply by fONE=256 for 3D space)
    int z;        // world Z (declared as "int x,z;" together in source)
};
```

### `smCHAR_MONSTER_INFO` drop-relevant fields (`src/network/protocol/smPacket.h`)

```cpp
struct smCHAR_MONSTER_INFO {
    // ... (many other fields: skills, IQ, pattern, group, exp, etc.) ...
    int         PotionCount;              // virtual HP shields (*물약보유수)
    int         PotionPercent;            // potion drop probability (*물약보유율)
    int         AllSeeItem;              // 1 = any player can pick up (*아이템모두)
    int         FallItemCount;           // number of populated FallItems[] entries
    int         FallItemPerMax;          // total probability denominator (sum of all Percentage values)
    int         FallItemMax;             // max items per kill (*아이템카운터)
    int         FallItemPlusCount;       // number of bonus drop entries
    // ... (class code, event model, sight...) ...
    _FALLITEM   FallItems[200];          // primary drop table (FALLITEM_MAX=200)
    _FALLITEM   FallItems_Plus[3];       // bonus drop table (FALLITEM2_MAX=3)
    // ... (NPC sell lists, NPC type flags, event data, NPC messages...) ...
};
```

### `smTRNAS_PLAYERINFO` (`src/network/protocol/smPacket.h`)

```cpp
struct smTRNAS_PLAYERINFO {  // logical field order, disk encoding is explicit
    int         size;          // packet size field
    int         code;          // 0 = empty; nonzero = active (smTRANSCODE_PLAYERINFO = 0x48470020)
    smCHAR_INFO smCharInfo;    // 464 bytes: fixed legacy character bytes in the disk encoding
    DWORD       dwObjectSerial;
    int         x, y, z;      // world position
    int         ax, ay, az;   // world angle
    int         state;         // NPC type attribute
};
```

---

## Non-Obvious Conventions and Gotchas

1. **`.spc` naming collision**: The `.spc` extension is used for binary NPC placement files (`Field/*.spc`, array of `smTRNAS_PLAYERINFO`). The Bellatra SoD configuration is a completely separate text `.ini` file (`Bellatra/bellatra.ini`). Do not confuse them.

2. **Monster name matching is case-sensitive** in `.spm` files: `DecodeOpenMonster()` uses `lstrcmp()` (case-sensitive) to match `.spm` names against `chrMonsterList[i].szName` (line 5418 for regular, line 5440 for boss). If a monster's Korean name in the `.spm` doesn't exactly match the `*이름` field in the `.inf`, the `lpCharInfo` pointer remains `NULL` and the monster type is silently skipped at spawn time.

3. **Event spawn uses `lstrcmpi` (case-insensitive)**: The SoD round tables resolve their names with `lstrcmpi()` (the `sHCoreEvent` name loops in `OnSever.cpp`). This inconsistency with the `.spm` parser can cause silent failures if names differ only in case.

4. **`OpenBossTimeMin` range is 1–45, not 1–46**: The source comment at line 6306 says "1~46분 중 하나선택" (one of 1–46 minutes) but the code `rand()%45+1` produces values 1–45 only. The comment is wrong.

5. **`*추가아이템` probability scale is per-10000**: Unlike the main `*아이템` table where `FallItemPerMax` is the denominator, the `FallItems_Plus` entries use `rand()%10000 < Percentage` — so a value of 20 means 0.2% chance, and these rolls are each independent. A monster can drop both main and bonus items simultaneously.

6. **Drop RNG is not pure `rand()`**: The main drop roll uses `(rand()<<7)|((GetCurrentTime()>>2)&0x7F)` then `% FallItemPerMax`, mixing the system clock into the random value. This is intentional anti-exploit behavior.

7. **Multiple item codes on one `*아이템` line**: The probability is divided equally among all listed codes. `*아이템 3170 pl104 pm104 pm104` creates three separate entries each with weight `3170/3 ≈ 1056`. Repeated codes accumulate (pm104 appears twice → effectively twice the weight of pl104).

8. **`FALLITEM_MAX = 200` but typical monster files have ~10 entries**: The array is always fully allocated. Most entries are zero-initialized and skipped by `FallItemCount`.

9. **The `.spp` file is modified at runtime**: Admin commands can add/remove spawn points, and changes are immediately written back to the `.spp` file via `SaveStartPoint()`. The file on disk is the live ground truth, not a static asset.

10. **`StartPointNearPlay[]` is dynamic**: The array `StartPointNearPlay[STG_START_POINT_MAX]` is updated as players move. A spawn point only activates if at least one player is within range — monsters do not spawn in empty areas.

11. **`smCHAR_MONSTER_INFO::lpNpcMessage[]` holds pointers into a global pool**: `SetNPCMsg()` (`src/app/config/fileread.cpp`) interns NPC dialogue strings into `szSvr_NpcMsgs[]`, a global array limited to `SVR_NPC_MSG_MAX = 1024` entries on the server (or `32` on the client). Exceeding 1024 unique NPC lines across all files silently drops subsequent ones.

12. **Event spawn monsters bypass `OpenLimit`**: Event openers such as `rsHardCoreEvent_OpenMonster()` (Bellatra rounds, tagged with `PartyFlag = rsHARDCORE_EVENT_FLAG`) and the kill-triggered summons set `lpStageArea->EvnMonster = TRUE` before `OpenMonster()`, bypassing the normal `StartPointMonCount < OpenLimit` check: when no start point is under its limit, `STG_AREA::SetStartPosChar()` still places the monster at an active start point and clears the flag.

13. **Server-only**: All `.spm`/`.spp`/`.spc` parsing is inside `#ifdef _W_SERVER` blocks or called from server-only code paths. The client has no awareness of these files. The client only learns about monsters via network packets (`smTRANSCODE_PLAYERINFO = 0x48470020` and the play-data streams).

14. **`fONE = 256` (FLOATNS = 8)**: The active fixed-point scale. An older commented-out definition used `fONE = 512` (FLOATNS = 9). Defined in `smType.h` (removed; now `src/core/GameUnits.h`). All spawn coordinates and distances in 3D world space are in fixed-point units where integer 1 = 1/256th of a "world unit". The `.spp` integer coordinates multiplied by `fONE = 256` give actual world positions.

15. **SPC uses a fixed 504-byte disk stride, not native sizeof.** FixedNpcFile explicitly expands the four-byte lpMonInfo hole to the native pointer layout, clears the pointer and relocates the character tail. Exactly 100 records occupy 50,400 bytes.

16. **`FallItemPerMax` is not normalized during parsing**: The sum accumulates whatever weights the `.inf` specifies. Items with probability weights out of 10000 are conventional but not enforced. The test-server "nothing" probability adjustment can cause `FallItemPerMax` to be slightly less than the naive sum of all stated weights.

---

## Connection to Other Domains

- **`gameplay/maps-fields.md`**: Each field (`sFIELD`) has a `FieldCode` integer. Field constants are in `src/Server/onserver.h`: `rsSOD_FIELD=30`, `rsBABEL_FIELD=27`, `rsKELVEZU_FIELD=36`, `rsMOKOVA_FIELD=38`, `rsCASTLE_FIELD=33`. The `.spm`/`.spp`/`.spc` filenames are derived from the `.ASE` mesh filename via `SetFieldInfoPath()`. Boss-specific coordinates in `rsOpenBossMonster()` reference field codes directly.

- **`gameplay/items.md`**: Item codes in `*아이템` lines (e.g., `da114`, `ws115`) are `LastCategory` strings from the `sItem[]` table defined in `src/game/items/sinItem.cpp`. The parser resolves them to `sItem[cnt].CODE` (a `DWORD` item code) at load time. Item definition `.txt` files (parsed by `DecodeItemInfo()`) define item stats.

- **`gameplay/monsters-ai.md`**: `smCHAR_MONSTER_INFO` fields like `IQ`, `MoveRange`, `AttackPattern`, `GenerateGroup` are all parsed from the monster `.inf` files by the same `smCharDecode()` function. The drop table is part of the same parse pass.

- **`data/npc-script-format.md`**: NPC `.NPC` script files (referenced in `smCHAR_INFO::szNpcFile` inside `.spc` records) control NPC shop inventories and behavior. The `.spc` file provides position/identity; the `.NPC` file provides behavior.

- **`data/openitem-format.md`**: Item definition `.txt` files (parsed by `DecodeItemInfo()`) define item base stats. Drop tables in `.inf` files reference these items by their `*코드` value (the `LastCategory` string which resolves to `CODE`).

---

## Complete Example: Loading Dun-1 Field

```
Terrain: bin/Server/GameServer/Field/Dun-1.ase        (world mesh)
Spawns:  bin/Server/GameServer/Field/Dun-1.ase.spm    (monster spawn list)
Points:  bin/Server/GameServer/Field/dun-1.ase.spp    (spawn point coordinates, 2400 bytes)
NPCs:    (no .spc file for Dun-1 → no static NPCs)
```

`Dun-1.ase.spm` sets:
- `LimitMax = 70` (max 70 monsters simultaneously in this field)
- `OpenInterval = (1<<5)-1 = 31` → spawns every 32 ticks (~0.46s at 70fps)
- `OpenLimit = 2` → max 2 monsters per spawn point
- `dwIntervalTime = 15000` ms (15s per-point cooldown after each spawn at that point)
- 6 monster types with weights summing to 100
- 1 boss entry: "베가 드미트리" spawns with 7 escort "크립트" at hours 14,15,16,17,19,20,21,22,23,24,01,02,03

`dun-1.ase.spp` (2400 bytes): 200 spawn-point records. Non-zero `state` marks active positions. Coordinates stored as integers; multiplied by `fONE=256` when placed in world space. Players must be within range of a point for it to activate.
