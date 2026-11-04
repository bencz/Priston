# Game balance

## Purpose

How the game's numbers are designed and applied: the experience curve, monster experience and, as the balancing
grows, gold, drops, shops, monster combat stats and field level bands. The design is data in
`tools/balance/design/`; `tools/balance/balance.py` turns it into the client/server table it generates and rewrites the
server's game data (`bin/Server/GameServer`) to match. Gameplay code reads the results; it holds no balance numbers of
its own beyond the formulas described in [experience-and-progression.md](experience-and-progression.md),
[drops-and-loot.md](drops-and-loot.md) and [combat-damage.md](combat-damage.md).

## Key files

| File | Role |
|---|---|
| `tools/balance/design/experience.json` | Level cap, hours to reach the anchor levels at x1, kills an hour, a normal kill's experience by level, a boss's worth in kills, per-file overrides. |
| `tools/balance/curve.py` | The curve: minutes per level (monotone cubic through the anchors), level costs, thresholds, the `LevelTable.h` text. |
| `tools/balance/gamedata.py` | Reads and rewrites the server's CP949 data: monster definitions (`*.inf`) and spawn files (`*.spm`), the server's load order and name resolution. |
| `tools/balance/balance.py` | The commands below. |
| `tools/tests/test_balance.py` | Regression tests (CTest `game-balance`), on generated data only. |

## Commands

```
py tools/balance/balance.py curve
py tools/balance/balance.py experience --server bin/Server [--apply]
```

- `curve` writes `src/game/actors/progression/LevelTable.h` (`CHAR_LEVEL_MAX` thresholds) and prints the hours each
  anchor level takes. `CHAR_LEVEL_MAX` in `src/game/world/playsub.h` must equal the design's `level_max`; the build's
  `static_assert` and the test `game-balance` check the table.
- `experience` prints every monster whose `*경험치` differs from the design; `--apply` rewrites those values in place
  (only the digits change; every other byte of the CP949 file stays).

## Experience

The design's targets for a solo player at x1 hunting a field of their level: 2 h to level 30, about 40 h to 80, 200 h
to 120 and 1700 h to the cap of 180. The server's `*EVENT_EXPUP` multiplies every kill (the shipped
`hotuk_server.ini` gives 500, x5). The curve and its table are in
[experience-and-progression.md](experience-and-progression.md#the-curve-generated).

A monster's kill experience is the design's normal kill at its `*레벨` (300 at level 1, x1.068 a level, three
significant digits) times its role:

| Role | Which files | Kills' worth |
|---|---|---|
| Boss | The file a spawn file's `*출연자두목`/`*BOSS_ACTOR` resolves to (below) | `boss_kills` (150) |
| Override | `overrides` in the design, by file name: event monsters that appear far from their own level | The override's `kills`, at its `level` when given |
| Normal | Every other monster with experience | 1 |

A monster without `*레벨` or with no experience (siege objects, crystals) keeps its value.

### How the server resolves a spawn name

Spawn files name monsters by their Korean `*이름`, and several definitions share a name. The server loads
`GameServer/Monster/*.inf` in the order NTFS lists the folder (upper-cased names, so `_` sorts after the letters; the
portable `FindFirstFile` in `src/platform/win32_compat/FileApi.cpp` lists the same order on Linux).
`*출연자`/`*ACTOR` takes the **first** loaded file with the name and `*출연자두목` the **last**; `gamedata.py`
(`server_order`, `spawn_bosses`) follows the same rules, so the boss role lands on the file the server spawns.
