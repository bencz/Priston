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
| `tools/balance/design/drops.json` | A normal kill's income by level (`income_per_kill`, written by `income`), the potions' share of it, the gear's share of a band's income, its gold share and spread, a boss's gold in kills, the hours a class takes to find a piece of gear, how far under a monster its sale equipment drops, and the special items (premium, time-limited, boss and event equipment) that stay out of the equipment chains. |
| `tools/balance/drops.py` | Drop tables read as the server reads them, their repairs, the gold, find and sale plan and the equipment chains. |
| `tools/balance/design/potions.json` | Every potion's restore range and NPC price. |
| `tools/balance/design/content.json` | The monsters of the fields that had none (each made from a template monster) and those fields' spawns. |
| `tools/balance/content.py` | Monster definitions from a template and the design's values, spawn files as the originals are written. |
| `tools/FieldSpawns.cpp` | `PristonFieldSpawns`: a field's spawn points (`.spp`) laid out on the floor its players walk ([spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md#2-spp--spawn-points-binary)). |
| `tools/balance/design/levels.json` | The stretch of the Korean levels above 110 to the level cap, and every stretched monster file's level. |
| `tools/balance/levels.py` | The level plan: a spawned monster's level on the stretched scale. |
| `tools/balance/design/combat.json` | Curves of life, attack, defence, absorption and accuracy by level, the bands a normal monster keeps within, the level it starts at, a boss's life and least attack, and the calibration's targets. |
| `tools/balance/combat.py` | The combat plan: each stat of a monster against its curve. |
| `tools/balance/design/fields.json` | Every field's entry level (the fields it does not name are open). |
| `tools/balance/fields.py` | Field numbers and stages from `src/game/world/fields/*.cpp`, the spawns' weighted median level, the `FieldLevelTable.h` text. |
| `tools/balance/shops.py` | NPC shop lists (`*무기판매`, `*방어구판매`, `*잡화판매` in `GameServer/NPC/*.npc`). |
| `tools/balance/design/players.json` | Each class's typical build: its gear families, its stat weights, the share of the points kept for them, the skills it trains and those it attacks with, the tier from each level; the monsters an area skill strikes; how the client sends each attack skill (`casts`). |
| `tools/balance/players.py` | Runs the builds through `PristonBalanceModel`, measures them against the monsters of each field and calibrates a level's monster life and attack to them. |
| `tools/balance/economy.py` | What a field's kills pay (gold and the NPC sale of their drops) against the potions they cost, the price of the gear the classes wear and the gear they find; the potion plan; the income a level's kill pays. |
| `tools/BalanceModel.cpp` | `PristonBalanceModel`, a console build of the server role: the game's own stat pipeline, item definitions and combat rules, asked one request a line. |
| `tools/balance/gamedata.py` | Reads and rewrites the server's CP949 data: monster definitions (`*.inf`) and spawn files (`*.spm`), the server's load order and name resolution. |
| `tools/balance/balance.py` | The commands below. |
| `tools/tests/test_balance.py` | Regression tests (CTest `game-balance`), on generated data only. |
| `tools/tests/test_balance_model.py` | `PristonBalanceModel` on the original data of `tests/assets_test/Server` (CTest `balance-model`); `tests/CombatRulesTests.cpp` holds the shared damage rules and hit chances (CTest `combat-rules`). |

## Commands

```
py tools/balance/balance.py curve
py tools/balance/balance.py content --server bin/Server [--apply]
py tools/balance/balance.py levels --server bin/Server [--apply]
py tools/balance/balance.py experience --server bin/Server [--apply]
py tools/balance/balance.py drops --server bin/Server [--apply]
py tools/balance/balance.py combat --server bin/Server [--apply]
py tools/balance/balance.py fields --server bin/Server
py tools/balance/balance.py shops --server bin/Server [--apply]
py tools/balance/balance.py potions --server bin/Server [--apply]
py tools/balance/balance.py players --server bin/Server [--variant shop|roll|perfect] [--builds]
py tools/balance/balance.py calibrate --server bin/Server [--variant shop|roll|perfect] [--apply]
py tools/balance/balance.py income --server bin/Server [--variant shop|roll|perfect] [--apply]
py tools/balance/balance.py economy --server bin/Server [--variant shop|roll|perfect]
py tools/balance/balance.py verify --server bin/Server
```

- `curve` writes `src/game/actors/progression/LevelTable.h` (`CHAR_LEVEL_MAX` thresholds) and prints the hours each
  anchor level takes. `CHAR_LEVEL_MAX` in `src/game/world/playsub.h` must equal the design's `level_max`; the build's
  `static_assert` and the test `game-balance` check the table.
- `content` prints the monsters and spawn files of `design/content.json` the server lacks (below); `--apply` writes
  them and the spawn points of its fields that have none (`PristonFieldSpawns`, built into `bin/Server`). Run
  `levels`, `experience`, `drops` and `combat` after it.
- `levels` prints every monster whose `*레벨` is not the level design's (below); `--apply` rewrites them and adds the
  newly stretched files to the design. Run `experience`, `drops` and `combat` after it.
- `drops` repairs every table, then plans its gold and equipment (below); `--apply` writes them and plans again until
  nothing is left.
- `combat` prints every monster whose combat stats leave the design (below) with the values it would write;
  `--apply` writes them.
- `fields` writes `src/game/world/FieldLevelTable.h` (`FieldLimitLevel_Table`) and prints each field's entry level
  beside its spawns' median level.
- `shops` rewrites the NPC shop lists (below).
- `potions` prints every potion whose restore or price is not `design/potions.json`'s; `--apply` rewrites them.
- `players` prints, for every field with spawns, each class's attacks a kill takes, kills one life lasts and kills
  one mana pool pays for with its quickest attack, and the attack (below); `--builds` also prints each build every ten
  levels. It runs `PristonBalanceModel` from the server directory (built into `bin/Server`; `--model` names another).
- `calibrate` prints each calibration level's life and attack against the targets (below); `--apply` writes them
  into `design/combat.json`.
- `income` prints, at levels 1, 5 and each calibration level, the income a normal kill pays (below); `--apply` writes
  it into `design/drops.json`. Run `drops --apply` after it.
- `economy` prints, for every field with spawns, what a kill pays against the potions and gear of the classes
  (below).
- `verify` fails when the server lacks a monster or spawn file of the content design, a monster's level is not the
  level design's, a spawn file names a monster that no definition
  has, a spawn boss's name belongs to more than one definition, a monster's experience, drops or combat stats are not
  the design's, a shop list needs `shops`, a potion is not the design's, the field design names a field that is not
  configured, or `FieldLevelTable.h` is not the design's. Run it after
  editing `GameServer`.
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
| Override | `overrides` in the design, by file name: event monsters that appear far from their own level (Spooky and its skeletons spawn as a boss in fields of levels 117-143) | The override's `kills`, at its `level` when given |
| Normal | Every other monster with experience | 1 |

A monster without `*레벨` or with no experience (siege objects, crystals) keeps its value.

## Content

Deep Sea Temple, Heart of Fire, Crystal Nest and Land of Nurwn had stages and monster models but no monsters.
`design/content.json` gives each the seven monsters and the boss of the official Korean guide, at their Korean levels
(which `levels` stretches, so the fields' median spawn levels are 143, 150, 157 and 171), and `content` writes them:

| Field | Monsters (Korean level) | Boss and slaves |
|---|---|---|
| Deep Sea Temple | Wounded Koon and Wounded Dey 122, Insane Crios 123, Broken Arhdyra 124, Wounded Sathla 125, Insane Faugn 126, Insane Witch Lord 127 | Midranda with two Wounded Sathla |
| Heart of Fire | Igniculus and Lava Armor 126, Lava Archer 127, Insec 128, Lava Golem 129, Lava Giant 130, Flamo 131 | Flame Maiden 132 with two Ignis |
| Crystal Nest | Amesyst and Quartz Bat 129, Korpion and Quartz Saurus 130, Amonk 132, Undead Slave 133, Crystal Wraith 134 | Aragonian 135 with two Quartz Saurus |
| Land of Nurwn | Toos and Tees 134, Raeda 135, Grangium 136, Roblanko 137, Oblanko 138, Sylers 139 | Deius 140 with two Oblanko |

A monster is a template monster of the same kind (a melee one, a ranged one, a flier, an insect, an undead, a boss)
with the design's names, level, model, sound and keys (`content.py`): its name file (`*연결파일`) and class code
(`*구별코드`, which quests count kills by) go. `experience`, `drops` and `combat` give it its numbers. Every monster's
sound is its own folder's (the content test checks the server names each), and its particle scripts are those the
client plays by sound code ([effects](../engine/effects-hobaram.md#monster-particle-scripts)). A spawn file lists the
actors with their weights and the boss four times a day; the spawn points are `PristonFieldSpawns`'s. Nothing that
exists is overwritten.

## Levels

The data's monsters follow the Korean service's scale, whose content above level 110 ends with Land of Nurwn at 140.
The level cap is 180, so `design/levels.json` stretches that range in proportion: a level L from 111 to 140 becomes
110 + (L - 110) x 70/30, rounded (`scale`: `above` 110, `from_top` 140, `to_top` 180). The fields keep their order and
every level up to the cap has its band: Ice Mine 112-133, Secret Laboratory 117-133, Ancient Weapon 122-136, Sea of
Abyss 131-143, the spawn bosses of level 130 at 157; Deep Sea Temple (Korean 122-127) lands at 135-150, Heart of Fire
(126-131) at 147-159, Crystal Nest (129-134) at 154-166 and Land of Nurwn (134-139) at 166-178 once they have
monsters. Brazil's service (Sea of Abyss 145-150, Heart of Fire 172-179) spreads the same maps but leaves bands without
a field for ours, and Korea's leaves 140-180 empty.

The scale covers the fields: the files a spawn file brings (an actor's first loaded definition, a boss's and its
slave's last, `gamedata.spawned_definitions`), not quest monsters (`Fury_QUEST1.inf`), event variants or crystal
summons. `monsters` holds each stretched file's level; a spawned file in the Korean range without an entry (a newly
added monster, at its Korean level) gets the stretched level once, and the design records it. Entry levels follow the
same rule (below).

## Drops

The server's rules for a table are in [drops-and-loot.md](drops-and-loot.md); the tool reads a table the same way
(codes outside the item catalogue, `sItem[]` in `src/game/items/catalog/*.cpp`, are left out, and a line of unknown
codes weighs nothing). Catalogue entries with a comment before the name (eleven in `SpecialItems.cpp`) are read too.

**Repairs** come first, so a table says what it was written to say: `*아이템 카운터 n` (a space, which made the line an
item line and left the monster without rolls) becomes `*아이템카운터 n`; a line `*아이템 w min max` gets the `돈` it lacked;
codes run together (`OR123WR109`) are split; codes that name no item at all (neither in the catalogue nor in
`GameServer/OpenItem`) are removed, and a line left without codes goes with them. An item that has its
`OpenItem` definition but no catalogue entry yet keeps its place: the server leaves it out until it is catalogued.

**Gold.** A normal kill pays `gold_share` (50%) of its level's income (`income_per_kill`, below) in gold on average
and the rest in what its items sell for; a spawn boss pays `boss_gold_kills` (50) kills' gold. A table with `돈` lines
keeps its weights and has their ranges scaled to the target; its `*골드` is set to `0 0 0`. A table without one gets
`*골드 min max 100` around the target (±`gold_spread`, 25%), written before its `*아이템카운터`. Gold within 5% of the
target is left alone.

**Equipment** (weapons, armour and robes, boots, gloves, shields, amulets, armlets, rings `or1`, orbs) moves along its
chain (the family by code: `wa1`, `ds1`, ...; armour continues from `da1` into `da3`, robes from `da2` into `da4`) to
the chain's highest level at or below its target (or the chain's lowest); where that level has several items (the
five level-80 axes), a moving item takes the first of them (by code) the line does not hold yet. Potions, forces,
sheltoms, crystals, boss rings (`or2`), items without a required level and the design's special items (premium and
time-limited copies such as `wa151` eXtreme Axe (5H), boss and event equipment such as `db130` Mokova Boots) keep
their codes, and no item moves onto a special one.

- A normal monster's last equipment line of some weight (the tables list their rarest last) is its **find**: every
  item at the monster's level, and the least weight that drops the median class of `design/players.json` a piece of
  its chains (required level within the ten levels up to the monster's) every `gear_hours` (2) at the design's kills
  an hour, its codes sharing the weight as the server shares it (a line lighter than its codes drops only its first
  ones). The other equipment lines are for **sale**: their items `sale_levels_below` (30) levels under the monster's,
  so no class of the field can wear them, and their weight gives or takes what the find needs. Then the sale lines and
  the nothing line (`없음`) share their weight so that what a kill's items sell for (every line, the extra drops
  included) is the rest of the income, as near as their weights allow (a line keeps at least 1); at a chain's lowest
  levels, where a sale line's items can still be worn, only the lines no class can wear take more. From level 84 a
  find alone sells for more than that (a fifth of prices of 2-3.5 M), so the sale lines keep a weight of 1 and the
  sales pass the design's. A line of weight 0 is never rolled and keeps it; the table's total weight stays, and one
  `--apply` leaves nothing for the next plan.
- A spawn boss's equipment moves together by one shift until the table's median required level is the boss's (within
  5), the rarer lines staying above the common ones.

An override's `level` also sets the level of the monster's gold, equipment and combat stats.

## Combat

Each stat follows a curve of `design/combat.json`: `level_1 x growth^(level-1)`, or a table `by_level` read
geometrically between its levels and along its end segments past them.

| Stat | Key | Curve | Level 30 | Level 80 | Level 130 | Level 180 |
|---|---|---|---|---|---|---|
| Life | `*생명력` | `calibrate` (below) | 254 | 1,940 | 7,670 | 14,000 |
| Attack (mean of min and max) | `*공격력` | `calibrate` | 21 | 46 | 71 | 112 |
| Defence | `*방어력` | 38.9 x 1.0345^(level-1), the fit of the original monsters | 104 | 567 | 3,090 | 16,900 |
| Absorption | `*흡수율` | a table from 5 at level 10 to 40 at level 180 (14 at 70, 22 at 90) | 8 | 18 | 30 | 40 |
| Accuracy | `*명중력` | 256.8 x 1.0187^(level-1), the fit of the original monsters | 439 | 1,110 | 2,800 | 7,080 |
| Skill attack | `*기술공격력` | the attack's times `skill.ratio` (2) | 42 | 92 | 142 | 224 |

Absorption is a percent of each hit (`Priston::Combat::AbsorbPercent`), so it does not grow with the level's power:
the original monsters' 60 at level 100 and 97 at level 130 left a typical character's hits at a tenth of their power.

- A normal monster from `from_level` (10) on keeps each stat within its band of its level's curve either way
  (`bands`, else `band`: x1.25 for attack, x2 for the rest); one outside returns to the band's nearest edge, and one
  within the band keeps its value. Attack's band is narrow because a player's absorption is taken from each hit
  (`AbsorbFlat`): twice the attack can be many times the damage. Below level 10 the starting fields' monsters keep
  their stats.
- A spawn boss has `boss_life` (8) times the curve's life, and an attack from `boss_attack_least` (1.3) times the
  curve's to that times the attack band.
- A monster with a skill rate (`*기술공격률`, the percent of its attacks the server turns into its skill motion,
  `rand()%100 < rate`) holds its skill attack (`*기술공격력`, two numbers) to its curve with the attack's band and boss
  range. The skill attack is sent as `AttackState` 0x80, which always hits (block and absorption still apply), so
  twice the attack was the original monsters' ratio below level 100; the later monsters' skills had grown to six to
  ten times their recalibrated attack. A monster without a rate never casts, and its line is left as it is.
- A stat's two numbers (attack's min and max) scale together, so the spread stays. Values of 100 or more keep three
  significant digits, smaller ones whole units. Every check allows the rounding (1%, or one unit of the stat's smallest
  number when that is more), so one `--apply` leaves nothing for the next plan.
- The tool reads a line as the server does (`fileread.cpp`): the last `*생명력` or `*라이프` line, one number for every
  stat but attack's two. A stat that is missing, zero or not a whole number (`99.999`) keeps its value.

Life is a 32-bit int (`smCHAR_INFO::Life`), so a boss's life is not held to the old 16-bit 32,767 (a boss of level
180 has 112,000).

### Calibration

`calibrate` sets the life and attack curves from what the classes can do (`calibration` in `design/combat.json`). At
each of its levels a reference normal monster (the curves' defence, absorption and accuracy, an attack `attack_spread`
either side of its mean, the skill rate of the level's monsters in the data (`skill.rate`: none to 50, 18 at 90, 30 at
110, 40 at 120) and twice the attack as its skill) meets every class of `design/players.json` with the gear monsters drop (`roll`, or
`--variant`) and its quickest attack (see Players), each class built before it fights. Its life is scaled until the
median of the classes' attacks a kill is `attacks_per_kill` (4), then its attack is found by bisection (within 64
times the curve's either way; a level outside fails) so that the median of their kills a life is `kills_per_life`
(10). A level's life and attack are never below a lower level's: they start the search from there, and the printed
medians are those of the written values. `--apply` writes
them as the `by_level` life and attack curves, which `combat --apply` then holds the monsters to.

## Players

`players` measures each class against the monsters it hunts, with the game's own rules: `PristonBalanceModel`
(`tools/BalanceModel.cpp`, built with the server) loads `GameServer/OpenItem` with the server's parser and answers one
request a line on standard input.

- `allow <code>...` limits the gear to the obtainable items: what the NPC shops sell and what the monsters that spawn
  (bosses aside) drop, the design's special items aside.
- `skills <job>` lists the class's skill slots: the skill's name, the level that opens it, and whether it plays
  (attacks or buffs) or is passive.
- `player <job> <level> <tier> <shop|roll|perfect> <reserve> <5 weights> <families> [train <slot>...]` builds the class:
  its starting stats, the level's points with every level quest done (`GetStatePoint_LevelQuest`), and for each gear
  family in order the highest-level obtainable item the class may wear (`CharOnlySetItem`), made as an NPC shop sells
  it (`SetLowerItem`), as a monster drops it (`roll`: `CreateDefItem` with `rand` and `Priston::Random` seeded by the
  item's code, so the same each time) or perfect with the
  class's spec (`CreatePerfectItem`), whose stat requirements are paid from the
  points while `reserve` percent of them stays for the weights; the rest goes by the weights. The trained slots take
  their points in order, each as many as the level allows (`SkillPointRequiredLevel`, at most `SKILL_POINT_MAX`) from
  its pool with every quest done (`NormalSkillPointTotal`, `EliteSkillPointTotal`), in the slots the tier opens. A
  slot opens only once the slot before it has a point (`cSKILL::CheckingNowSkillState`), so a trained slot first gives
  one point to each earlier slot that has none, and takes nothing when it cannot be reached. The skills go into
  `sinSkill` as a loaded record puts them. The equipped character goes through
  `cINVENTORY::SetItemToChar` (the passives included), and the answer is its derived stats and skill points, and the
  life and mana it regenerates a second (`NaturalLifeRegen` and `NaturalManaRegen` through a minute of the client's
  `RegenStep` over an hour, see [players-classes-stats.md](players-classes-stats.md#regeneration)).
- `versus <level> <life> <attack min> <attack max> <defence> <absorption> <accuracy> <skill rate> <skill min>
  <skill max> [<slot> <option>...]` sets the last
  character's normal attack against a monster: the hit chance (`sinGetAccuracy`, a hit on an equal roll), the
  critical chance (`GetCritical`, none with a staff or a phantom: `WeaponCanCritical`) and the damage a landed hit
  deals on average over the power range (`Priston::Combat`: 170% on a critical, the monster's absorption a percent,
  the cut of a hit on a stronger monster); and the monster's attack on the character: its hit chance
  (`sinGetMonsterAccuracy`), the block chance (`sinGetBlockRating`, at most 50 with a shield) and the damage after the
  character's absorption, which is taken from the hit, and the same damage of its skill attack. With a trained slot it also casts that skill 400 times through
  the server (`rand` and `Priston::Random` seeded, so the answer repeats), sending what the options say the client
  sends (the client's skill events hold no table of it): `power2=weapon|weapon_min|damage|points` (the packet's `Power2`), `main=1` (an area skill names the clicked
  monster as main target), `param=<column>` (the packet's parameter rolled from a skill column, Multi Spark's sparks)
  and `hits=<column>|<count>` (packets a cast sends, Raving's `Speed`, Triple Impact's `Hit`). An area skill goes
  through `rsSetSkillRangeAttack`: a main target takes the main power (with the cut) and the area power while it stays
  on the target list, any other monster the area power (the damaging `AttackState` values of `RecvRangeAttack`); else
  `rsSetSkillAttack` and the critical roll. The answer has the average damage on the clicked monster and on the
  others, the packets a cast sends, the skill's mana (`SkillColumn::UseMana`) and the life a landed packet costs the
  character (Raving's, `RavingLifeCost`).

For each field the character is at the weighted median level of the spawns, and every monster counts by its spawn
weight. Each class (`design/players.json`) trains its `train` skills in order and hunts with its quickest attack: the
normal attack or one of its trained `attack` skills, cast as the design's `casts` say the client sends it. A cast
deals all its packets; an area skill strikes `area_targets` monsters (the clicked one and the others). A single
target skill misses with the hit chance and an area skill never misses, unless the cast says otherwise (`rolled`:
whether the client rolls the accuracy, false for Fire Bolt, true for Great Smash's targets). The attacks a kill
takes are the monster's life over the damage an attack
deals to it on average (misses included), divided among the monsters an area skill strikes; the kills one life lasts
are the character's life over the damage the monsters deal meanwhile, one attack of each monster fighting the
character for each of the character's (its skill rate of them its skill attack, which always hits; block applies to
both; and the life the attack itself costs); the kills one mana pool pays for are the character's mana over the skill's mana
a kill. These counts leave out potions and regeneration (`economy` counts them); the model has no aging or attack
rates, no per-skill accuracy bonus, no per-target
critical of Cyclone Strike and Perforation, no forced critical of Triple Impact's last hit, no Line Break (single and
area packets in one cast), and does not cut the
power of a hit on a monster more than 20 levels above the character (the server's level-gap guard).

## Economy

`economy` sets, for each field with spawns at its median spawn level, what a kill pays against what it costs
(`tools/balance/economy.py`), the field's monsters weighed by their spawn weights:

- **Income**: the kill's gold (`*골드` on death at its percent, the table's `돈` lines) and the NPC sale of the items it
  drops. The table's `*아이템카운터` rolls each take a line by weight, a line's weight shared by the codes the catalogue
  knows (the odd remainder to the first ones, as the server's loader shares it), and each `*추가아이템 percent code`
  drops at percent in 10,000 (the first three lines, a line's first 32 known codes, as the server keeps them). An
  item is its first definition in the server's load order that is not unique (`*유니크`: the server never drops one),
  and sells for a fifth of its `*가격` (`cINVENTORY::GetInvenItemPrice` at full durability).
- **Potions**: each class's kill with its quickest attack (Players) costs the life and mana the fight takes, less what
  it regenerates over the kill's time (3600 / `kills_per_hour` seconds). It drinks once it has lost half a pool, so a
  potion restores at most half the pool, and it buys the shop potion (`*생명력상승` for a life potion `pl`, `*기력상승`
  for a mana potion `pm`, `min max`, which restores min + rand() % (max - min) as `sinUsePotion`) that costs it the
  least gold a point. The report prints the classes' median gold and potions a kill, the most a class spends, and the
  median's share of the income.
- **Gear**: the median shop price of the gear the classes wear, the hours it takes to buy with what the kills leave
  past the potions, beside the hours the ten levels below the field take; and the pieces of gear a class finds an
  hour: items of the chains it wears (Drops), not special, required level within the ten levels up to its own (the
  median class and the fewest).

Repairs, item durability, party kills, the 20% higher price of an item a drop specialises to a class
(`JobCodeMask`), the low-level gifts (`rsLowLevelItem`), aging and mixing costs and the potions monsters drop (counted
as sales) are left out. The fields a spawn file fills with actors that have no combat stats (crystals, siege objects)
count only the monsters that have them.

### Potions

`design/potions.json` gives every potion its restore and price; `potions --apply` writes them into
`GameServer/OpenItem` (the client gets an item's values from the server). Each life tier restores about half the
median class's life at the level it serves (L20, L50, L90, L140: 60-70, 130-150, 240-280, 450-550 for 25, 75, 150 and
300 gold), the special life potion `pl105` 800-1100 for 2000. A mana potion costs twice the life potion of its tier
a point (50, 150, 300 for the 60-70, 130-150, 240-280 tiers; `pm104` 900-1100 for 1200, about half a caster's mana
from level 100 to 140), `pm105` 800-1100 for 3000. Potions a character already holds keep the values they were made
with.

### Income

`income` sets the income a normal kill pays (`income_per_kill`, by level) at levels 1, 5 and every calibration level,
against the curves' normal monster: the classes' median potion gold a kill (as above) over `potion_share` (30%), at
least what lets the median class's gear (its shop price) cost `gear_share` (50%) of the income of the ten levels before
(or of `gear_least_hours`, one hour, when they are shorter), and never below a lower level's. `drops` pays it half in
gold and half in sales.

The median class's potions cost 130-255 gold a kill from level 35 to 180: the skills' mana does not grow with the
levels and the potions do not either. The income rises with them to 845 at level 60, the gear (3.1 M at level 80, the
first of the higher chains) lifts it to 1,070, and it stays there to the cap (the gear's chains end at 130-140): the
potions are 14-22% of it from level 65 on. On the fields (`economy`) they are 20-54% of the income from level 13 to
107; above 112 the finds' sales (Drops) bring the share down to 3-15%. A class finds a piece every 1.3-7.7 hours
from level 23 on (more below 20, where the chains' lowest items are within every band), and the gear of levels 84 to
126 takes 8-19 hours of income past the potions to buy.

## Fields

`design/fields.json` gives every field that is not open its entry level (`entry_levels`, by field number; a field it
does not name is open). Up to 110 the values are the original client's, which the official Korean table
(<https://pt.masanggames.co.kr/PT_BOARD2/11708641>) also gives for every field from level 70 on: Cursed Temple 1F and
Greedy Lake 70, 2F 75, 3F and the Rail of Chaos 80, Heart of Perum 85, Gallubia Valley, Frozen Sanctuary and
Kelvezu's Lair 90, Lost Island 95, Lost Temple and Endless Tower 1F/2F 100, 3F 102, Ice Mine 105, Secret Laboratory
108, Ancient Weapon 110. Above 110 they are the Korean table's stretched as the monsters are (Levels): Sea of Abyss
112 -> 115, Deep Sea Temple 116 -> 124, Heart of Fire 118 -> 129, Crystal Nest 120 -> 133, Land of Nurwn 124 -> 143.
Office's 1000 closes it.

`fields` writes the table and prints each field's entry level beside the weighted median level of the monsters its
spawn file (`GameServer/Field/<stage>.spm`, the `*출연자` lines counted by their weight, a name resolving to the first
loaded file) brings, so a field whose monsters leave its band shows. The client and the server read the one table: a
field, its warp gates and the server's checks ([maps-fields.md](maps-fields.md#field-level-restriction-table)).

## Shops

Every shop that sells a life potion `pl1NN` sells the mana potion of the same tier, `pm1NN`, beside it (no placed
shop sold mana potions). Codes that name no item at all leave the lists; a defined item the catalogue lacks stays.
A category's list never passes the 32 codes the server reads (`SellAttackItem` and its siblings).

### How the server resolves a spawn name

Spawn files name monsters by their Korean `*이름`, and several definitions share a name. The server loads
`GameServer/Monster/*.inf` in the order NTFS lists the folder (upper-cased names, so `_` sorts after the letters; the
portable `FindFirstFile` in `src/platform/win32_compat/FileApi.cpp` lists the same order on Linux).
`*출연자`/`*ACTOR` takes the **first** loaded file with the name and `*출연자두목` the **last**; `gamedata.py`
(`server_order`, `spawn_bosses`) follows the same rules, so the boss role lands on the file the server spawns.

### Unique boss names

A boss resolves to the last file with its name, and the crystal tables (`srCristalMonster` and the others in
`OnSever.cpp`) resolve the same way, so a variant sharing a boss's name took its place. Every spawn boss now has a name
of its own, and the variants that took a boss's place carry theirs:

| Spawn | Boss file | Variant renamed |
|---|---|---|
| Dun-6a | `Fury_BOSS.inf` (`퓨리 두목`) | — |
| Ice 1 | `110_death_knight.inf` (Valento, `발렌토`) | `BOSS_DVM_deathknight.inf` → `발렌토DVM` |
| Lost Temple | `120_mokova.inf` (Mokova, `모코바`) | `38_TP_Mokova.inf` → `모코바TP` |
| De-2 | `B_59_HeadCutter 3.inf` (`베가 드미르 두목`) | `S15_HeadCutter.inf`, `Sb6_HeadCutter.inf` → ` 베가 드미르S15 `, ` 베가 드미르Sb6 ` (the Vega Demir crystal summons `Cristal_HeadCutter2.inf` again) |
| Dun-5 | `B_107_RatooLord.inf` (RaSha's, `라샤'스`; the spawn line had spaces around the name) | — |
