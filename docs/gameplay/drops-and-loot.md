# Drops & Loot Generation

## Purpose

This document covers the full lifecycle of monster item drops: how drop tables are stored, how the
server rolls the probability at monster death, how items are instantiated with randomised stats and
job specialisation, how the dropped item is placed in the field, when and to whom it becomes visible,
how it is picked up, and what anti-cheat and anti-exploit mechanisms are in play at each step.

**Authoritative side:** All drop generation is **server-side only** (`#ifdef _W_SERVER`). The client
learns about dropped items via network packets (`smTRANSCODE_PLAYITEM`, `smTRANSCODE_PUTITEM`) and
confirms pickup back to the server via `smTRANSCODE_GETITEM`. The server is the sole source of
truth; the client has no drop logic.

---

## Key Files

| Path | Role |
|------|------|
| `src/network/protocol/smPacket.h` | `_FALLITEM` struct (line 536); `FALLITEM_MAX=200`, `FALLITEM2_MAX=3` (lines 533-534); `smCHAR_MONSTER_INFO` drop fields (lines 547-585); `TRANS_ITEM_MAX=16` (line 2140); packet opcodes `smTRANSCODE_PLAYITEM=0x48470050`, `smTRANSCODE_DELITEM=0x48470051`, `smTRANSCODE_PUTITEM=0x48470052`, `smTRANSCODE_GETITEM=0x4847005A` (lines 98-108) |
| `src/server/onserver.h` | `STG_ITEMS` struct (line 104); `STG_ITEM_MAX=1024` (line 93) |
| `src/server/OnSever.cpp` | `srGetMonsterItem()` — main drop roll (line 2272); `rsOpen_MonsterItemExp()` — death handler (line 8695); bonus drop roll `FallItems_Plus` (line 8811); `FallItemMax` loop (line 8929), `srGetMonsterItem()` call (line 8931); `FallItemMax` adjustment for premium items (lines 8868–8914); `STG_AREA::AddItem()` (line 6577); `STG_AREA::DeleteItem()` (line 6647); `STG_AREA::SendStgItem()` individual-send (line 6809); `STG_AREA::SendStgItemToNearUsers()` (line 6856); item pickup handler `smTRANSCODE_PUTITEM` (line 21326); `smTRANSCODE_GETITEM` data-server handler (line 25071); `rsSaveCreateItemToHDD()` (line 30755); `STG_ITEM_WAIT_TIME=(1000*60*3)` and `STG_ITEM_WAIT_TIME_LOW=(1000*90)` (lines 725-726) |
| `src/app/config/fileread.cpp` | Drop table parser in `smCharDecode()` (lines 5036-5128); `CreateDefItem()` — item stat roller (line 5615) |
| `src/app/config/fileread.h` | `sDEF_ITEMINFO` struct (line 65); `sGenDay[2]` daily limit fields |
| `src/network/dispatch/netplay.cpp` | Client-side `smTRANSCODE_PLAYITEM` handler (line 1986); `smTRANSCODE_PUTITEM` handler (line 2047); `smTRANSCODE_GETITEM` handler (line 2132) |
| `src/game/world/playsub.cpp` | `ReformItem()` — anti-cheat stamp (line 4126); `CheckItemForm()` — integrity verification (line 4211) |
| `src/server/PartySever.cpp` | `GetPartyMoney()` — party gold split (line 565) |
| `bin/Server/GameServer/Monster/*.inf` | Per-monster drop tables; directives `*아이템`, `*아이템카운터`, `*추가아이템`, `*아이템모두` |
| `bin/Server/GameServer/OpenItem/*.txt` | Per-item stat definition files; `*발생제한` daily drop limit |

Cross-references:
- Drop table format details: `docs/data/spawn-and-drop-formats.md`
- Item stat file format: `docs/data/openitem-format.md`
- Item lifecycle (aging, crafting, anti-cheat): `docs/gameplay/items.md`
- Monster AI and death triggering: `docs/gameplay/monsters-ai.md`
- Spawn system context: `docs/data/spawn-and-drop-formats.md`

---

## Data Structures

### `_FALLITEM` (`src/network/protocol/smPacket.h:536`)

One slot in a monster's primary or bonus drop table:

```cpp
struct _FALLITEM {
    DWORD  dwItemCode;    // item CODE (0 = "nothing" slot; sinGG1|sin01 = gold slot)
    int    Percentage;    // probability weight for primary table;
                          // OR per-10000 chance for FallItems_Plus[] entries
    short  sPrice[2];     // [0]=min gold, [1]=max gold  (used only when dwItemCode=sinGG1|sin01)
};
```

Array sizes: `FALLITEM_MAX = 200` primary slots; `FALLITEM2_MAX = 3` bonus slots.

### `smCHAR_MONSTER_INFO` drop-relevant fields (`src/network/protocol/smPacket.h:547`)

These fields are populated from the monster `.inf` file at server startup by `smCharDecode()`
(`src/app/config/fileread.cpp`). They travel with every live `smCHAR` monster object.

| Field | Type | Meaning | Parsed from |
|-------|------|---------|-------------|
| `AllSeeItem` | `int` | Non-zero: any nearby player can see/pick up drops (else restricted to killer) | `*아이템모두` directive, `src/app/config/fileread.cpp:5037` |
| `FallItemCount` | `int` | Number of active entries in `FallItems[]` | Incremented at each `*아이템` parse |
| `FallItemPerMax` | `int` | Sum of all `Percentage` weights — the denominator for the primary drop roll | Accumulated at `src/app/config/fileread.cpp:5068` |
| `FallItemMax` | `int` | Maximum number of items that may drop per kill | `*아이템카운터`, `src/app/config/fileread.cpp:5043` |
| `FallItemPlusCount` | `int` | Number of active bonus drop entries | Incremented at each `*추가아이템` parse |
| `FallItems[200]` | `_FALLITEM[]` | Primary drop table | Filled by `*아이템` lines |
| `FallItems_Plus[3]` | `_FALLITEM[]` | Bonus drop table (independent per-10000 rolls) | Filled by `*추가아이템` lines |
| `PotionCount` | `int` | Virtual HP shields for special bosses | `*물약보유수`, `src/app/config/fileread.cpp:5020` |
| `PotionPercent` | `int` | Probability of potion drop (special bosses) | `*물약보유율`, `src/app/config/fileread.cpp:5027` |

### `STG_ITEMS` (`src/server/onserver.h:104`)

One slot in the per-field item pool. Up to `STG_ITEM_MAX = 1024` items can exist simultaneously in
a single field.

```cpp
struct STG_ITEMS {
    int    state;        // 0 = empty slot; non-zero = item present
    int    x, y, z;     // world position (integer units; multiply by fONE=256 for 3D coords)
    psITEM Item;         // the item data (state + Serial + full sITEMINFO)
    DWORD  dwCreateTime; // GetCurrentTime() when placed; also used as ownership timer base
    DWORD  dwLoseTime;   // time after which item despawns
                         //   Equipment/rare items:  dwCreateTime + STG_ITEM_WAIT_TIME (3 min)
                         //   Gold/potions/pellets:  dwCreateTime + STG_ITEM_WAIT_TIME_LOW (90 s)
    DWORD  Level;        // ownership restriction:
                         //   1 = "priority owner" phase (equipment/rare items only)
                         //   0 = free-for-all (gold, potions, and after 5-second delay for others)
    int    BeginMode;    // non-zero = item was spawned from a monster kill (not placed by GM);
                         // used by RecordGetHighItem() and rsRegist_ItemSecCode()
};
```

Despawn times (`src/server/OnSever.cpp:725-726`):
- `STG_ITEM_WAIT_TIME = 1000 * 60 * 3` = **3 minutes** (equipment, weapons, armour, accessories)
- `STG_ITEM_WAIT_TIME_LOW = 1000 * 90` = **90 seconds** (gold `sinGG1`, pellets `sinPL1`, stones `sinPS1`)

`STG_AREA::Main()` calls `STG_AREA::ExpireItems(dwPlayServTime)` every tick. It scans only once the earliest
`dwLoseTime` on the ground is due (`NextItemLoss`, a `Priston::NextDeadline` from `src/Server/NextDeadline.h` that
`AddItem` feeds) and only up to `ItemSlotsUsed`, one past the highest slot an item may hold:
```cpp
if (!NextItemLoss.Due(dwTime)) return;
for (cnt = 0; cnt < ItemSlotsUsed; cnt++) {
    if (!StgItems[cnt].state) continue;
    if (StgItems[cnt].dwLoseTime < dwTime) { StgItems[cnt].state = 0; continue; }  // silent removal
    NextItemLoss.Add(StgItems[cnt].dwLoseTime);   // the next earliest
    used = cnt + 1;
}
ItemSlotsUsed = used;
```
`FindItem`, `SendStgItem` and `rsCheckStgAreaItem` stop at `ItemSlotsUsed` as well; `AddItem` still takes the lowest
free slot of the 1024.
Note: silent deletion — no `smTRANSCODE_DELITEM` is sent when the timer expires. Clients that have
rendered the item will see it until they move out of range and receive an updated item list.

### `psITEM` (`src/server/onserver.h:95`)

Thin wrapper around `sITEMINFO`:

```cpp
struct psITEM {
    int       state;
    int       Serial;
    sITEMINFO ItemInfo;   // full item struct (see docs/gameplay/items.md for sITEMINFO layout)
};
```

---

## Drop Table Format (in `.inf` files)

Drop tables live in `bin/Server/GameServer/Monster/*.inf`, parsed by `smCharDecode()` in
`src/app/config/fileread.cpp`. See `docs/data/spawn-and-drop-formats.md` for the full file-format reference.
Key directives:

| Korean directive | Meaning | C++ field set |
|-----------------|---------|---------------|
| `*아이템모두` | Flag: all nearby players can see the drop, not just the killer | `lpMonInfo->AllSeeItem = TRUE` — `src/app/config/fileread.cpp:5037` (keyword match at line 5036) |
| `*아이템카운터 <N>` | Max items per kill | `lpMonInfo->FallItemMax = N` — `src/app/config/fileread.cpp:5043` (keyword match at line 5041) |
| `*아이템 <prob> 없음` | "Nothing" slot with weight `prob` | `FallItems[n].dwItemCode=0, Percentage=prob` — `src/app/config/fileread.cpp:5080` (keyword match at line 5064) |
| `*아이템 <prob> 돈 <min> <max>` | Gold slot; rolls `[min, max]` gold | `FallItems[n].dwItemCode=sinGG1|sin01, sPrice[0]=min, sPrice[1]=max` — `src/app/config/fileread.cpp:5087` |
| `*아이템 <prob> <code1> [<code2> ...]` | Item slot(s); the codes the item catalogue knows share `prob` | `prob/N` weight per known code, the remainder to the first ones |
| `*골드 <min> <max> <percent>` | Gold on death on top of the table: in `percent` of the kills, `[min, max]` gold | `GoldMin`, `GoldMax`, `GoldPercent` |
| `*추가아이템 <p> <code>` | Bonus slot: independent roll of `Priston::Random::Below(10000) < p` | `FallItems_Plus[n].dwItemCode=code, Percentage=p` — `src/app/config/fileread.cpp:5049` (keyword match at line 5047) |

**TestSeverMode adjustment** (`src/app/config/fileread.cpp:5073-5076`): When `rsServerConfig.TestSeverMode` is true,
any "nothing" slot (`없음`) has its probability weight halved before being added to `FallItemPerMax`,
increasing effective drop rates on test servers.

**Multiple codes on one `*아이템` line**: the codes the item catalogue (`sItem[]`) knows share the line's weight,
`prob/N` each and the remainder of the division to the first ones, so the line keeps its whole weight. Repeated
codes accumulate (e.g., `pm104 pm104` → effectively double the weight of `pl104`). An unknown code is logged
(`the drop code ... is not in the item catalogue`) and left out; weight that no item takes (a line of unknown codes,
a table already holding `FALLITEM_MAX` lines) is taken out of `FallItemPerMax`, so it never rolls as nothing.

---

## Drop Roll Algorithm

### Phase 1: Event Item Overrides (pre-empt normal drops)

`srGetMonsterItem()` begins at `src/server/OnSever.cpp:2272` with a chain of event-item checks.
Each check runs only if the corresponding `rsServerConfig.Event_*` flag is set. If any event check
fires and generates an item, the function returns `TRUE` immediately, **skipping** the normal drop
table entirely.

The level-gap suppression pattern is consistent across all event checks:
```cpp
cnt = abs(lpPlayInfo->smCharInfo.Level - lpChar->smCharInfo.Level);
if (cnt > 15 || (lpChar->smCharInfo.Level < 20 && cnt > 8)) {
    rnd = rsServerConfig.Event_*;  // forces rnd >= threshold → suppresses drop
}
if (rnd < rsServerConfig.Event_*) {
    // generate event item
}
```
This means event items have **reduced probability** when the level gap between player and monster
exceeds 15 (or 8 for low-level monsters), preventing high-level players from farming event items
in trivial zones.

Event item overrides (in order of priority in `srGetMonsterItem()`):

| Config flag | Item code(s) | Probability check | Source line |
|-------------|-------------|-------------------|-------------|
| `Event_Mandoo` | `sinSP1|sin01` (4%), `sinSP1|sin02` (2%) | `Below(100) < 4/6` | `src/server/OnSever.cpp:2287` |
| `Event_ValentineDay` | `sinCH1|sin01` (70%), `sinCH1|sin02` (30%) | `Below(10000) < Event_ValentineDay` | `2314` |
| `Event_CoupleRing` | `sinSP1|sin16` | `Below(10000) < Event_CoupleRing` | `2360` |
| `Event_Watermelon` | `sinSP1|sin15` | `Below(10000) < Event_Watermelon` | `2391` |
| `Event_Star` | `sinSP1|sin26` | `Below(10000) < Event_Star` | `2422` |
| `Event_Valentine` | `sinSP1|sin35` | `Below(10000) < Event_Valentine` | `2454` |
| `Event_PristonAlphabet` | `sinSP1|sin27..sin33` (7-way split) | `Below(10000) < Event_PristonAlphabet` | `2485` |
| `Event_WhiteContrast` | `sinPR2|sin09..sin11`, `sinDR1|sin10` | `Below(10000) < Event_WhiteContrast` | `2545` |
| `Event_Candydays` | `sinSP1|sin36` | `Below(10000) < Event_Candydays` | `2584` |
| `Event_BlackSmith` | `sinPR2|sin12..sin14`, `sinDR1|sin11` | `Below(10000) < Event_BlackSmith` | `2617` |
| `Event_MagicalGreen` | `sinSP1|sin37` (low-level fields), `sinSP1|sin38` (field limit ≥60) | `Below(10000) < Event_MagicalGreen` | `2656` |
| `Event_TearOfKara` | `sinSP1|sin39` | `Below(10000) < Event_TearOfKara` | `2699` |
| `Event_MovieBloodyBattle` | `sinSP1|sin60..sin63` | `Below(10000) < Event_MovieBloodyBattle` | `2731` |
| `Event_WhiteDay` | `sinCH1|sin03` (70%), `sinCH1|sin04` (30%) | `Below(10000) < Event_WhiteDay` | `2780` |
| `Event_Puzzle` | result of `rsOpenEventPuzzleItem()` | `Below(10000) < Event_Puzzle` | `2813` |
| `Event_NineFox` | `sinGF1|sin03` or `sinGF1|sin04` | level-adjusted probability | `2829` |
| `EVENT_Christmas` | `sinGF1|sin05` | `Below(10000) < EVENT_Christmas` | `2869` |
| `Event_GiftBox` | `sinSP1|sin05..sin10` (level-tiered) | `Below(10000) < Event_GiftBox` | `2901` |
| Field `rsACTION_FIELD=39` (Fall_Game) | `sinGF1|sin02` | `Below(10000) < 150` | `2954` |

After all event checks, `rsLowLevelItem()` (`src/server/OnSever.cpp:35185`) is called. This is the
"beginner present" system: if the player's `sLowLevel_PresentItem[0]` is set and the level gap is
≤8 and a probability roll passes (`Below(1000) < (level - threshold + 1) * 5`), a job-specific
present item is generated and returned. This is the only path that calls `CreateDefItem()` with a
non-zero `SpJobCode` (the player's own job code) from the drop path.

The two tables (`rsPresentItem_LevelType_1/2[MAX_JOBNUM]`, `src/Server/AutoDropItem.h`; the parity of
`dwCode_Name` picks one) give each class three weapons of its family. Table 1 equals the v3215 server and the
ePT client for all eleven classes (Assassin `WD106/108/110`, Shaman `WN106/108/110`, Martial Artist
`WV106/108/110` at levels 12/26/38). Table 2 is an older version than theirs (levels 8/20/35); for the new classes
it keeps their first two weapons (`WD104/106`, `WN105/107`, `WV104/106`) and, at level 35, the weapon one step
below their level-40 one (`WD108`, `WN108`, `WV108`), the same relation every older class has.

### Phase 2: Primary Drop Roll

After all event checks:

```cpp
rnd = Priston::Random::Below(lpMonInfo->FallItemPerMax);
```

`Priston::Random::Below` (`src/core/Random.h`) draws uniformly from a per-thread `std::mt19937` seeded from
`std::random_device`. Every roll of `srGetMonsterItem` (the event drops in the table above included), the bonus
and extra rolls of `rsOpen_MonsterItemExp`, `rsLowLevelItem` and `GetRandomPos` use it (`Below` in this document): `rand()` is 15 bits on Windows (a `% 10000`
roll favoured the low values) and the old `rand() << 7` overflowed on Linux, where about half the rolls dropped
nothing.

**Single-server "nothing" bump** (`src/server/OnSever.cpp:2998-3000`):
```cpp
if (!rsServerConfig.AreaServer.IP_Count) {
    if (!lpMonInfo->FallItems[0].dwItemCode && Priston::Random::Below(1000) < 10)
        return FALSE;
}
```
On single-server builds (no area server), if the first slot is a "nothing" slot and a 1% roll
passes, the drop is suppressed immediately. This effectively adds approximately +1% to the
"nothing" probability on single-server mode.

**Linear scan** (NOT binary search, despite the `NumOpenStart` field in `rsSTG_MONSTER`):
```cpp
rcnt = 0;
for (cnt = 0; cnt < lpMonInfo->FallItemCount; cnt++) {
    if (rnd >= rcnt && rnd < (rcnt + lpMonInfo->FallItems[cnt].Percentage)) {
        // slot cnt wins
    }
    rcnt += lpMonInfo->FallItems[cnt].Percentage;
}
```
(`src/server/OnSever.cpp:3002–3058`)

If the winning slot has `dwItemCode == 0` (nothing): return `FALSE`.

If `dwItemCode == sinGG1|sin01` (gold):
```cpp
srMakeGold(lpsItem, GetRandomPos(lpMonInfo->FallItems[cnt].sPrice[0], lpMonInfo->FallItems[cnt].sPrice[1]));
return TRUE;
```

`srMakeGold` makes the gold item (`sinGG1|sin01`, its name, `Money`, `ReformItem`) and adds it to
`rsMoneyTotalCount`. `GetRandomPos(min, max)` is `min` plus a uniform draw below `max + 1 - min` (below its size when
the range is reversed; `max` when `min` is `max + 1`), the values `GetTopPos` takes the highest of.
(`src/server/OnSever.cpp:3007–3014`)

If the slot holds an item code: scan `DefaultItems[]` for a matching `CODE` where
`UniqueItem == 0`. Unique items (`*유니크` set) are **never** matched here — they can only be
generated by explicit GM commands. If found:
1. Check daily generation limit: `sGenDay[0] > 0 && sGenDay[1] >= sGenDay[0]` → refuse (`return FALSE`). Otherwise increment `sGenDay[1]`. (`src/server/OnSever.cpp:3039–3047`)
2. Call `CreateDefItem()` with no `SpJobCode` (plain roll, no forced specialisation). (`src/server/OnSever.cpp:3048`)
3. Call `rsSaveCreateItemToHDD()` to write a `.itm` file for items tier ≥8 (equipment) or OS-category tier ≥5. (`src/server/OnSever.cpp:3051`)
4. Increment `rsItemOpenCount` (server-wide item drop counter). (`src/server/OnSever.cpp:3052`)
5. Return `TRUE`.

**Mollywolf field restriction** (`src/server/OnSever.cpp:3031`): If the monster's sound code is
`snCHAR_SOUND_NPC_MOLLYWOLF` and the item code is in category `sinFO1`, and the field state is
`FIELD_STATE_FOREST`, the drop is refused. This is a field-specific item restriction for forest
stages.

### Phase 3: Bonus Drop Roll (`FallItems_Plus[]`)

Before the primary `FallItemMax` loop, bonus drops are rolled for all `FallItems_Plus[]` entries
**independently**:

```cpp
for (cnt = 0; cnt < lpChar->smMonsterInfo.FallItemPlusCount; cnt++) {
    if (Below(10000) < lpChar->smMonsterInfo.FallItems_Plus[cnt].Percentage) {
        // generate and drop this bonus item
    }
}
```
(`src/server/OnSever.cpp:8811–8863`)

Key differences from the primary roll:
- Scale is per-10000 (a value of 20 = 0.20% chance).
- Each bonus entry is **independent** — all three can fire in the same kill.
- Bonus drops can co-exist with one primary drop in the same kill.
- Bonus drops also respect `AllSeeItem` and the `PartyFlag != rsHARDCORE_EVENT_FLAG` guard.

**Gold on death.** After the bonus drops, a monster with `*골드 min max percent` drops `GetRandomPos(min, max)`
gold in `percent` of the kills (`GoldPercent`; reversed bounds are swapped when read), on top of its table. Every
drop of a kill reaches the ground through `rsPlaceMonsterDrop` (the hardcore filter, `AllSeeItem`, the six players
who damaged the monster most or the killer at once, the others five seconds later) and every gold item is made
by `srMakeGold`.

### Phase 4: `FallItemMax` Loop and Premium Multipliers

After bonus drops, the primary drop loop runs up to `FallItemMax` times:
```cpp
int FallItemMax = lpChar->smMonsterInfo.FallItemMax;
```
(`src/server/OnSever.cpp:8868`)

Before the loop, `FallItemMax` may be incremented by premium/event bonuses:

```cpp
int FallRandom = 0;
if (lprsPlayInfo->dwTime_PrimeItem_X2 > tServerTime) {   // premium item active
    switch (lprsPlayInfo->dwPrimeItem_PackageCode) {
    case PRIME_ITEM_PACKAGE_NONE:             FallRandom = 50; break;
    case PRIME_ITEM_PACKAGE_BRONZE:           FallRandom = 20; break;
    case PRIME_ITEM_PACKAGE_SILVER:           FallRandom = 30; break;
    case PRIME_ITEM_PACKAGE_GOLD:             FallRandom = 40; break;
    case PRIME_ITEM_PACKAGE_ULTRA:            FallRandom = 50; break;
    case PRIME_ITEM_PACKAGE_NONE_50_EXPUP:    FallRandom = 50; break;
    case PRIME_ITEM_PACKAGE_NONE_100_EXPUP:   FallRandom = 50; break;
    }
}
if (lprsPlayInfo->dwTime_PrimeItem_PhenixPet > tServerTime) {
    FallRandom += 50;   // Phoenix Pet premium, while it lasts: +50% more
}
if (lprsPlayInfo->Bl_RNo > 0) {
    FallRandom += 50;   // PK player: +50% more
}
if (FallRandom && Priston::Random::Below(100) < FallRandom) {
    FallItemMax++;      // probabilistic extra drop slot
}
```
(`src/server/OnSever.cpp:8870–8914`)

**PlayTime EXP Mode 3** (`rsServerConfig.ExpGameTimeMode == 3`): game-time modifier can scale
`FallItemMax` further before the loop:
```cpp
int giCnt = rsGetExp_GameTime(lprsPlayInfo);
FallItemMax = (FallItemMax * giCnt) / 100;
if (giCnt > 0 && FallItemMax == 0) {
    if (Below(100) < giCnt) FallItemMax = 1;
}
```
(`src/server/OnSever.cpp:8920`)

The primary loop then calls `srGetMonsterItem()` once per iteration. Each call rolls the probability
independently. A monster with `FallItemMax = 1` normally drops 0 or 1 items. With premium bonuses,
it can drop 2.

### Summary Formula

For a standard kill (no events, no premium):

```
Primary drop probability:
  P(no drop) = FallItems[nothing_slot].Percentage / FallItemPerMax
  P(gold)    = FallItems[gold_slot].Percentage    / FallItemPerMax
  P(item X)  = FallItems[X].Percentage            / FallItemPerMax

Bonus drop (per slot):
  P(bonus item Y) = FallItems_Plus[Y].Percentage / 10000   (independent per slot)

Max items dropped per kill = FallItemMax (from *아이템카운터, default = 0 if not set)
```

If `FallItemMax = 0`, the primary loop never runs and no primary item drops. Bonus drops from
`FallItems_Plus[]` still roll. (This is unusual; most monsters have `FallItemMax = 1`.)

---

## Item Generation: `CreateDefItem()`

Once a slot wins, `CreateDefItem()` (`src/app/config/fileread.cpp:5615`) instantiates a live `sITEMINFO`
from the template `sDEF_ITEMINFO` stored in `DefaultItems[]`.

### Step-by-step

1. **`memcpy` baseline**: Copy `DefaultItems[cnt2].Item` → `lpsItem->ItemInfo`. All fixed fields
   (CODE, ItemName, Weight, Price, Level requirement, etc.) come from this copy.

2. **Durability roll** (`src/app/config/fileread.cpp:5629-5638`):
   ```
   Durability[1] (max) = GetRandomPos_Normal(sDurability[0], sDurability[1])
   Durability[0] (cur) = GetRandomPos_Normal(max/2, max)
   ```
   If `sDurability[1] == 0`, `Durability[1]` is fixed at `sDurability[0]`.

3. **Resistance roll** (×8 elements, `src/app/config/fileread.cpp:5641-5648`):
   Each `Resistance[i]` rolled from `[sResistance[i][0], sResistance[i][1]]`.
   If `sResistance[i][1] == 0`, the value is fixed.

4. **Damage roll** (`src/app/config/fileread.cpp:5651-5655`):
   ```
   Damage[0] (min dmg) = GetRandomPos_Normal(sDamage[0], sDamage[1])
   Damage[1] (max dmg) = GetRandomPos_Normal(sDamage[2], sDamage[3])
   ```

5. **Attack rating** (`src/app/config/fileread.cpp:5657-5661`):
   Rolled from `[sAttack_Rating[0], sAttack_Rating[1]]`.

6. **Absorb, Defence, Block, Speed, Regen values**: similar pattern — rolled from min/max range
   or fixed if `max == 0`.

7. **Job specialisation roll** (`src/app/config/fileread.cpp:5756-5926`):
   Only fires if the item has `JobCodeMask != 0` OR `JobBitCodeRandomCount > 0` OR `SpJobCode > 0`.

   ```
   cnt = rand() % 10
   if cnt <= 3 (40%) OR SpJobCode forced:
       cnt2 = rand() % 10
       if cnt2 < 3 (30%) AND JobBitCodeRandomCount > 0:
           pick random job from dwJobBitCode_Random[] pool
       else:
           keep JobCodeMask from baseline (fixed spec from **특화)
       apply sSpecialRevision[] requirement adjustments (reduces stat reqs for this job)
       Price += (Price * 2) / 10    // 20% price increase for specialised items
       roll JobItem.Add_* from fSpecial_* ranges
   else (60%):
       JobCodeMask = 0 (no spec)
   ```
   (`src/app/config/fileread.cpp:5761, 5770`)

   `NotItemSpecial` global (`src/app/config/fileread.h:240`): when set non-zero, forces `cnt = 100` (>3),
   bypassing specialisation. Cleared after use. Used by GM commands to generate plain items.

8. **Anti-cheat stamp** — `ReformItem(lpItem)` (`src/game/world/playsub.cpp:4126`):
   Server-only. Computes `ItemHeader.dwTime` and `ItemHeader.dwChkSum` based on item fields,
   `BackUpKey`, and `BackUpChkSum`. Any client-modified item will fail the `CheckItemForm()` check
   performed by the data server on pickup (`src/server/OnSever.cpp:13148`).

9. Gold items (`CODE == sinGG1|sin01`) skip `CreateDefItem()` entirely — the server sets the
   `Money` field directly and calls `ReformItem()` on the result. (`src/server/OnSever.cpp:3008-3014`)

### Distribution function

`GetRandomPos_Normal(min, max)` is used when `Random_NormalMode == 0` (the default drop path).
This draws uniformly from `[min, max]`. When `ItemNormam == 1` (passed explicitly by some admin
commands), it uses a narrower inner-50% distribution. Normal monster drops always use uniform.

---

## Placing the Drop in the Field

### `STG_AREA::AddItem()` (`src/server/OnSever.cpp:6577`)

After `srGetMonsterItem()` returns `TRUE`, the item is placed in the field:

```cpp
lpsItem->state = TRUE;
lpStgItem = ((STG_AREA *)lpChar->lpExt1)->AddItem(
    lpsItem,
    lpChar->pX >> FLOATNS, lpChar->pY >> FLOATNS, lpChar->pZ >> FLOATNS,
    TRUE   // BeginMode: TRUE = monster-spawned drop
);
```
(`src/server/OnSever.cpp:8967`)

`AddItem()` logic:
1. Tries up to 8 offsets from `ptItemSettingPosi[]` (a circular offset table, indexed by
   `ItemSettingCount & 7`) to find a free floor position near the monster's death location.
2. Scans `StgItems[]` for an empty slot (two passes: first pass seeks any empty slot; second pass
   evicts potions/pellets/gold if full).
3. Sets:
   - `x, y, z` = floor-snapped position
   - `dwCreateTime = GetCurrentTime()`
   - `BeginMode = TRUE` (marks it as a monster drop)
   - `dwLoseTime` = `dwCreateTime + STG_ITEM_WAIT_TIME` (3 min) for equipment; or
     `+ STG_ITEM_WAIT_TIME_LOW` (90 s) for `sinGG1`, `sinPL1`, `sinPS1`
   - `Level` = 1 for equipment (ownership restriction active); 0 for gold/potions/pellets
     (`src/server/OnSever.cpp:6634`)

Returns `NULL` if both passes fail (field item buffer overflow); `rsItemBuffOverCount` counter
increments.

---

## Ownership and Visibility Rules

### Priority Phase (equipment items, `Level = 1`)

Immediately after placement, the server sends the item **only to eligible players** via
`SendStgItem(lpPlayInfo, lpStgItem)`. The "eligible" player depends on `AllSeeItem`:

**`AllSeeItem = 0` (normal — most monsters):**

The item is sent **only to the killer** (or to all 6 members of the damage-top-10 list if
`DmgPlayUse` is active for large group fights):
```cpp
if (DmgPlayUse) {
    for (cnt2 = 0; cnt2 < 6; cnt2++) {
        if (lpDamagePlayInfo[cnt2])
            ((STG_AREA *)lpChar->lpExt1)->SendStgItem(lpDamagePlayInfo[cnt2], lpStgItem);
    }
} else {
    ((STG_AREA *)lpChar->lpExt1)->SendStgItem(lprsPlayInfo, lpStgItem);
}
lpStgItem->dwCreateTime += 5000;   // delay public visibility by 5 additional seconds
```
(`src/server/OnSever.cpp:8981-8993`)

The `dwCreateTime += 5000` trick: `SendStgItem()` (the bulk version, called on area-enter) only
shows items where `StgItems[cnt].dwCreateTime < dwPlayServTime`. By advancing `dwCreateTime` by
5 seconds into the future, the item is invisible to late-arriving players for 5 extra seconds.
This is the **ownership timer**: for 5 seconds after the private `SendStgItem` notification, only
the recipient(s) can pick it up.

**`AllSeeItem != 0` (e.g., bosses, event monsters):**
```cpp
((STG_AREA *)lpChar->lpExt1)->SendStgItemToNearUsers(lpStgItem);
```
Broadcasts the item to **all players** within `DIST_TRANSLEVEL_HIGH` range immediately. No
ownership delay. Any player can pick it up first-come-first-served.

### `Level` field and `SendStgItem()` filtering

The bulk `SendStgItem()` (sends all visible items to a player who enters area, at
`src/server/OnSever.cpp:6696`) has two passes:

- **Pass 1** (`Level != 0`): sends equipment/rare items **only**, with `dwCreateTime < dwPlayServTime`
  guard (i.e., only after the 5-second priority window expires).
- **Pass 2** (`Level == 0`): sends gold, potions, and pellets (free-for-all items immediately).

(`src/server/OnSever.cpp:6710` and `6756`)

The item must not be within 10 seconds of despawning: `(StgItems[cnt].dwLoseTime - 10000) > dwPlayServTime`.

### Drop visibility cutoff distance

`SendStgItem()` and `SendStgItemToNearUsers()` both check:
```cpp
dist = dx*dx + dz*dz;
if (dist < DIST_TRANSLEVEL_MHIGH && abs(dx) < TRANS_VIEW_LIMIT && abs(dz) < TRANS_VIEW_LIMIT)
```
or for `SendStgItemToNearUsers`:
```cpp
if (dist < DIST_TRANSLEVEL_HIGH && abs(rx) < TRANS_VIEW_LIMIT && abs(rz) < TRANS_VIEW_LIMIT)
```
These are the standard visibility distance constants used throughout the server. Items beyond this
range are simply not transmitted.

### SoD (Bellatra) drops

SoD (Hardcore Event) uses a separate hardcoded drop table `dwSoD_ItemDropTable[]`:
```cpp
DWORD dwSoD_ItemDropTable[8][2] = {
    { sinSD2|sin01, 20  },   // bullet
    { sinSD2|sin02, 40  },   // arrow
    { sinSD2|sin03, 60  },   // crossbow bolt
    { sinSD2|sin04, 68  },   // donkey tail
    { sinSD2|sin05, 80  },   // bull tail
    { sinSD2|sin06, 95  },   // eagle tail
    { sinSD2|sin07, 100 },   // unknown
    { 0, 0 }
};
```
(`src/server/OnSever.cpp:8625`)

The roll: `rand()%1000 < 20` (2% chance to drop anything), then `rand()%100` linear scan of the
cumulative table above. SoD drops always broadcast to all nearby players via
`SendStgItemToNearUsers()`. (`src/server/OnSever.cpp:8639-8669`)

SoD items (`sinSD2` category) picked up via `smTRANSCODE_PUTITEM` trigger `rsSoD_CatchItem()`
directly (no PUTITEM → GETITEM round-trip). (`src/server/OnSever.cpp:21347-21353`)

---

## Pickup Packet Flow

### Client-side click → `smTRANSCODE_PUTITEM`

1. Client renders an item (a `scITEM` from a `smTRANSCODE_PLAYITEM` packet). Player clicks on it.
2. Client sends `smTRANS_ACITON_ITEM` with packet code `smTRANSCODE_PUTITEM`, containing the item's
   world coordinates and the `lpStgArea` pointer.

### Server pickup handler (`src/server/OnSever.cpp:21326`)

```
case smTRANSCODE_PUTITEM:
  1. StgArea must be an index of StageArea[] (0..STAGE_AREA_MAX-1)
  2. If SoD event and player not in SoD: break
  3. FindItem(x, y, z) → lpStgItem
  4. If sinSD2 item: rsSoD_CatchItem() + DeleteItem(); break
  5. If party member AND gold (a monster's at any amount, `BeginMode`; a player's below 10000): GetPartyMoney() → distribute
  6. Else:
     a. Build TRANS_ITEMINFO with smTRANSCODE_PUTITEM
     b. For gold: compute anti-theft XOR keys (spMoney_Out ^ (dwPlayServTime + dwChkSum))
     c. rsRegist_ItemSecCode() — register security code for GETITEM verification
     d. Send2() to client (unreliable fast channel)
     e. If item tier ≥ sin09 (or OS category ≥ sin05): RecordGetHighItem() — log high-value pickup
     f. If party: send party chat message announcing who picked up the item
  7. DeleteItem(lpStgItem) → broadcast smTRANSCODE_DELITEM to all nearby players
```

### Client processes `smTRANSCODE_PUTITEM` (`src/network/dispatch/netplay.cpp:2047`)

The server sends `TRANS_ITEMINFO` with code `smTRANSCODE_PUTITEM`. The client:
1. Calls `FiltQuestItem()` — filters quest items to the quest system instead of inventory.
2. If inventory queue is available: pushes to `RecvTransItemQue`, then immediately sends
   `smTRANSCODE_GETITEM` to the **data server** (`smWsockDataServer`) with security fields.
3. If queue full: calls `ComparePotion()` (stack-combine check), then calls `CheckItemForm()` to
   validate the anti-cheat stamp. On success:
   - Gold (`sinGG1|sin01`): adds to `smCharInfo.Money` directly (client money updated immediately).
   - Quest items: handled by quest system.
   - Normal items: placed into inventory.

### Data server `smTRANSCODE_GETITEM` handler (`src/server/OnSever.cpp:25071`)

```cpp
case smTRANSCODE_GETITEM:
    // Verify EParam ^ smTRANSCODE_GETITEM ^ SParam == item amount
    cnt = lpTransCommandEx->EParam ^ smTRANSCODE_GETITEM ^ lpTransCommandEx->SParam;
    // rsCheck_ItemSecCode() validates CODE, Head, ChkSum, and registered security code
    if (rsCheck_ItemSecCode(...) > 0) {
        if (gold) {
            lpPlayInfo->AddServerMoney(cnt, WHERE_GET_ITEM);
            rsRecord_ItemLog(lpPlayInfo, sinGG1|sin01, cnt, 0, ITEMLOG_GET);
        } else {
            rsAddInvenItem(lpPlayInfo, WParam, LParam, SParam);   // add to server inventory
            rsRecord_ItemLog(lpPlayInfo, WParam, LParam, SParam, ITEMLOG_GET);
        }
        lpsmSock->Send2(reply);   // confirm to client
    }
```
(`src/server/OnSever.cpp:25071-25119`)

The data server authorises the pickup: it validates the security code registered in step 5c of the
pickup handler, then records the item in the player's server-side inventory. If `rsCheck_ItemSecCode`
fails, the item is silently ignored — no inventory add, no confirmation.

### Party gold split (`src/server/PartySever.cpp:565`)

When a party member picks up gold a monster dropped (`STG_ITEMS::BeginMode`, set by `AddItem(..., TRUE)`), at any
amount, or gold a player threw down below 10,000:
- Master gets: `Money / PartyUserCount + (Money % PartyUserCount)` (extra remainder goes to picker).
- Each nearby party member (within `PARTY_GETTING_DIST = (18*64)^2 + (18*64)^2` units, i.e. 18
  "world tiles") gets: `Money / PartyUserCount`.
- Members out of range get 0 gold.
- Each member receives their own `smTRANSCODE_PUTITEM` packet; their clients add the gold
  independently.
- Gold ≥ 10,000 goes entirely to the picker (no split).

(`src/game/actors/character.h:34` for `PARTY_GETTING_DIST = 18*64*18*64`)

---

## Item Logging and Anti-Cheat

### `rsSaveCreateItemToHDD()` (`src/server/OnSever.cpp:30755`)

Called from `srGetMonsterItem()` (line 3051) whenever a non-gold item is successfully generated.
Filters:
- Skipped for `CODE >= sinPM1` (potions, event items).
- For `sinOS1` category (special/unique items): only logged if tier ≥ `sin05`.
- For all others: only logged if tier ≥ `sin08`.

Writes `sITEMINFO` raw to `<LogItemDataDirectory>/<Head>@<ChkSum>.itm`.

This file is the backup used by `srSetItemFromLogData()` to restore a specific item instance
(e.g., admin recovery).

### `RecordGetHighItem()` (`src/server/OnSever.cpp:29643`)

Logs high-value item pickups (item tier ≥ `sin09`, or OS category ≥ `sin05`) to a dated text log
file in `HackLogDirectory`. Only fires for items with `BeginMode != 0` (monster-spawned drops).

### `CheckItemForm()` (`src/game/world/playsub.cpp:4211` server, `4260` client)

Validates the `ItemHeader.dwTime` and `ItemHeader.dwChkSum` anti-cheat stamp. Called:
- Client: when processing `smTRANSCODE_PUTITEM` (line 2081 in netplay.cpp).
- Server: on all item-involving operations (aging, mixing, trade, equip).
See `docs/gameplay/items.md` for the full stamp algorithm.

### `rsRegist_ItemSecCode()` / `rsCheck_ItemSecCode()`

Per-pickup security code system. On pickup, the server registers a one-time code in
`lpPlayInfo`'s security table. The client echoes the code in `smTRANSCODE_GETITEM`. The data server
verifies the code matches before adding the item to inventory. Prevents replay attacks where a client
sends a fabricated `smTRANSCODE_GETITEM` to claim items.

---

## Daily Generation Limit (`sGenDay`)

Certain high-value items have a `*발생제한 <N>` directive in their `.txt` file
(`src/app/config/fileread.cpp:3971`). This sets `DefaultItems[n].sGenDay[0] = N`.

At each item drop:
```cpp
if (DefaultItems[cnt2].sGenDay[0] > 0) {
    if (DefaultItems[cnt2].sGenDay[0] <= DefaultItems[cnt2].sGenDay[1])
        return FALSE;   // daily limit reached
    DefaultItems[cnt2].sGenDay[1]++;
}
```
(`src/server/OnSever.cpp:3039-3047`)

Reset at midnight when `wDay` changes:
```cpp
for each DefaultItems[]:
    if sGenDay[0]: sGenDay[1] = 0;
```
(`src/server/OnSever.cpp:6297`)

The `sGenDay[1]` counter lives **in memory only** (inside `DefaultItems[]`). It is initialised to 0
at startup and reset daily. If the server crashes mid-day, the counter resets. This is a known
limitation: the daily limit can be bypassed by server restarts.

---

## Edge Cases and Gotchas

1. **`FallItemMax = 0` drops nothing from the primary loop.** Bonus drops (`FallItems_Plus[]`)
   still roll. A monster with `*아이템카운터 0` but `*추가아이템` lines will drop bonus items only.

2. **Event item overrides pre-empt the drop table.** If any `Event_*` flag triggers, the monster's
   own `FallItems[]` table is entirely skipped. This is a hard override, not additive.

3. **Multiple codes on one `*아이템` line divide the probability.** If `percent = 300` and there
   are 3 codes, each code gets weight `100`. Division is integer; remainder is lost. With 7 codes at
   weight 301: `301/7 = 43`, so `43 * 7 = 301` but `atoi("301") = 301` then `301/7 = 43`, 2 points
   are silently dropped. This can cause `FallItemPerMax` to exceed the sum of actual stored weights.

4. **`FallItemPerMax` accumulation vs. stored weights mismatch on TestSever mode.** The "nothing"
   slot on a test server has its `FallItemPerMax` contribution halved but its stored `Percentage`
   is the halved value too. This is consistent (both halved), but the final `FallItemPerMax` will be
   lower than on live servers, making the per-ten-thousand intuition unreliable on test servers.

5. **`STG_ITEM_MAX = 1024` per field.** If 1024 items already exist in a field and a new one drops,
   `AddItem()` tries to evict a potion/gold/pellet slot. If no such slot exists, the item is silently
   dropped (not placed). `rsItemBuffOverCount` is incremented. There is no client notification.

6. **A monster's gold is split in party at any amount; gold a player threw down is split below 10,000 and goes to
   the picker at 10,000 or more** (`smTRANSCODE_PUTITEM` in `OnSever.cpp`). There is no configuration option.

7. **The `dwCreateTime += 5000` ownership trick does not prevent a malicious client from sending
   `smTRANSCODE_PUTITEM` immediately.** The server's `FindItem()` will succeed (the item is in
   `StgItems[]`). However, the `rsRegist_ItemSecCode` / `rsCheck_ItemSecCode` mechanism on the data
   server ensures only the registered player can actually receive the item. A race-condition pickup
   by another player on the game server will generate a `PUTITEM` reply but the data server will
   reject the `GETITEM` from the non-owner.

   **UNVERIFIED:** The exact mechanism by which the data server enforces ownership (whether
   `rsRegist_ItemSecCode` is player-specific or globally keyed) was not traced to its full
   implementation. The game server sends `rsRegist_ItemSecCode(lpPlayInfo, ...)` tied to a specific
   `lpPlayInfo`. Checked `src/server/OnSever.cpp:21378`.

8. **Bonus drops (`FallItems_Plus[]`) are limited to `FALLITEM2_MAX = 3` entries.** The parser
   enforces this: `if (strBuff[0] && lpMonInfo->FallItemPlusCount < FALLITEM2_MAX)`. Excess
   `*추가아이템` lines are silently ignored.

9. **Unique items never drop from monsters.** The `DefaultItems` scan at line 3021 requires
   `!DefaultItems[cnt2].Item.UniqueItem`. Items with `*유니크` are only available via GM commands
   or hardcoded event paths.

10. **`rsSaveCreateItemToHDD()` does not log gold or potions.** The check `dwCode >= sinPM1`
    skips all potions. Only equipment and special items at tier ≥8 are logged to `.itm` files.

11. **Item position jitter on drop.** `AddItem()` tries 8 floor positions offset from the monster
    death position. All 8 use `GetFloorHeight()` to find a valid surface. If all 8 fail (e.g.,
    monster died in mid-air or at a terrain edge), the item may be placed at the original coordinates
    without floor-snapping (`cnt < 8` check fails, but the x/z are still updated to `dx/dz` from
    the last attempt). In practice this is rare on normal terrain.

12. **Party chat announcement on pickup.** When a party member picks up an item (non-gold, non-
    special containers) and `rsServerConfig.Enable_PartyItem` is true, the server sends a party chat
    message naming who picked up what. (`src/server/OnSever.cpp:21388-21400`)

---

## Complete Drop Flow Sequence Diagram

```
Monster death (CHRMOTION_STATE_DEAD, FrameCounter > 128)
  └─ srAutoCharMain() / srAutoPlayMain()
       └─ rsOpen_MonsterItemExp(lpChar, lprsPlayInfo)   src/server/OnSever.cpp:9300
            │
            ├─ [Bonus drops] for each FallItems_Plus[]:     line 8811
            │    rand()%10000 < Percentage → CreateDefItem() → AddItem() → SendStgItem/ToNearUsers
            │
            ├─ [Gold on death] Below(100) < GoldPercent → srMakeGold() → rsPlaceMonsterDrop()
            ├─ FallItemMax = lpChar->smMonsterInfo.FallItemMax    line 8868
            ├─ [Premium/event adjustments to FallItemMax]         lines 8870-8924
            │
            └─ for cnt = 0..FallItemMax:                           line 8929 (loop), 8931 (call)
                 srGetMonsterItem(lprsPlayInfo, lpChar, lpsItem)
                   ├─ [Event override checks] → CreateDefItem() → return TRUE/FALSE
                   ├─ rsLowLevelItem() → job-specific present item
                   ├─ rnd = Below(FallItemPerMax)
                   ├─ [Single-server 1% nothing bump]
                   ├─ Linear scan FallItems[]:
                   │    nothing → return FALSE
                   │    gold   → srMakeGold(), return TRUE
                   │    item   → CreateDefItem() → ReformItem → rsSaveCreateItemToHDD → return TRUE
                   └─ return FALSE (no match)
                 if TRUE:
                   AddItem(lpsItem, monster_pos, BeginMode=TRUE)   line 8967
                   if AllSeeItem: SendStgItemToNearUsers()
                   else:          SendStgItem(killer)
                                  lpStgItem->dwCreateTime += 5000  (ownership delay)

Client receives smTRANSCODE_PLAYITEM → renders item on floor
Player clicks item → sends smTRANSCODE_PUTITEM to game server

Game server smTRANSCODE_PUTITEM:                                   line 21326
  FindItem(x,y,z) → lpStgItem
  [gold + party] → GetPartyMoney() → split PUTITEM to each member
  [normal]       → TRANS_ITEMINFO with smTRANSCODE_PUTITEM → Send2() to client
  rsRegist_ItemSecCode()
  DeleteItem(lpStgItem) → smTRANSCODE_DELITEM to all nearby

Client receives smTRANSCODE_PUTITEM:                               netplay.cpp:2047
  CheckItemForm() → validate anti-cheat stamp
  if gold: Money += amount
  else: place in inventory
  send smTRANSCODE_GETITEM to data server

Data server smTRANSCODE_GETITEM:                                   line 25071
  rsCheck_ItemSecCode() → verify one-time code
  rsAddInvenItem() / AddServerMoney()
  rsRecord_ItemLog()
  Send2() confirmation to client
```

---

## Cross-Links

- `docs/data/spawn-and-drop-formats.md` — Complete `.inf` file format; `*아이템` / `*추가아이템`
  directive table; `_FALLITEM` and `smCHAR_MONSTER_INFO` field reference; example drop table
  from Chimera.
- `docs/data/openitem-format.md` — `sDEF_ITEMINFO` struct; `CreateDefItem()` parameter reference;
  `sGenDay` daily limit; `*발생제한`; job specialisation fields.
- `docs/gameplay/items.md` — `sITEMINFO` layout; `ReformItem()` / `CheckItemForm()` anti-cheat
  system; aging and crafting; inventory management; item CODE encoding.
- `docs/gameplay/monsters-ai.md` — Monster death state machine; `CHRMOTION_STATE_DEAD`;
  `FrameCounter`; `lpExt2` killer tracking; `lpExpAttackPlayInfo` alternate killer.
- `docs/gameplay/combat-damage.md` — `lpAttackDamageList`; `SelectDamageTop10()` (determines
  which players get drop visibility on high-HP bosses).
- `docs/networking/server-architecture.md` — Server tick rate (70 fps); `srAutoPlayMain()`;
  `srPlayMain()` call chain; area server vs single-server distinction.
