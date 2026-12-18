# Monster .inf Format

## Purpose

Monster `.inf` files are the primary data source for every monster and NPC in Priston Tale Classic. Each file defines one creature: its stat block (level, HP, attack, defence, resistances), AI parameters (IQ, nature, sight radius, group size), loot table, sound set, and model path. The server loads all `*.inf` files from `bin/Server/GameServer/Monster/` at startup into two parallel arrays (`chrMonsterList[]` of type `smCHAR_INFO` and `chrMonInfoList[]` of type `smCHAR_MONSTER_INFO`) that remain alive for the entire server session. The client load path is similar but omits the loot and AI sections.

---

## Key Files

| Path | Role |
|------|------|
| `bin/Server/GameServer/Monster/*.inf` | One file per monster/NPC. Filename prefix is the level (e.g. `100_Hest.inf`). Authoritative server data. |
| `bin/Server/GameServer/Monster/name/*.zhoon` | Chained via `*연결파일` from the main `.inf`; supplies the English name (`*E_NAME`). Other regional keys that remain in a file are ignored. |
| `src/app/config/fileread.cpp` | Parser. The function `smCharDecode()` (line 4279) reads every key-value pair from an `.inf`. Also contains `DecodeOpenMonster()` (line 5382) which parses `.spm`/`.spp`/`.spc` spawn lists. |
| `src/app/config/fileread.h` | Declares `smCharDecode()` (line 19), `DecodeOpenMonster()` (line 117), and the structs `rsSTG_MONSTER`, `rsSTG_MONSTER_LIST`, `sBOSS_MONSTER`. |
| `src/network/protocol/smPacket.h` | Defines `smCHAR_INFO` (line 644) and `smCHAR_MONSTER_INFO` (line 547), the C++ structures that `.inf` keys fill. |
| `src/game/items/sinItem.h` | Defines element-resistance index constants (`sITEMINFO_BIONIC=0` … `sITEMINFO_WIND=7`) used when parsing `*생체`, `*불`, etc. (lines 344–351). |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Defines `fONE = 256` (line 21), the fixed-point scale factor used throughout. |
| `src/server/OnSever.cpp` | Calls `InitMonster()` (definition at line 1585, called at line 11114) which glob-walks `GameServer\monster\*.inf` and calls `smCharDecode()` for each file. Max 400 monsters (`CHR_MONSTER_MAX`, line 712). Monster path constant `MonsterPath = "GameServer\\monster\\"` (line 771). |
| `src/app/playmain.cpp` | Calls `smCharDecode()` (line 1452) to load NPC `.inf` files on the client side (no `lpMonInfo` argument, so monster-only fields are skipped). |
| `bin/Server/GameServer/Field/*.spm` | Spawn-point mapping files: list which monsters appear at each field node and in what ratios. Parsed by `DecodeOpenMonster()`. |

---

## File Format Overview

`.inf` files are **plain text, EUC-KR encoded** (Korean code page 949). Every data line begins with a `*`-prefixed Korean keyword. Lines starting with `//` are comments and are ignored. Values follow the keyword separated by whitespace (spaces or tabs). Quoted strings use double-quotes (`"..."`). The parser reads lines one at a time with `fgets()`, extracts the keyword with `GetWord()`, then falls through a series of `lstrcmp()` checks.

A minimal monster `.inf` looks like this (shown decoded to UTF-8):

```
*모델크기    1.5          // model scale factor
*속성        적           // faction ("적"=enemy, anything else=neutral/NPC)
*모양파일    "char\monster\Hest\Hest.INI"   // client model INI path

*이름        "헤스트"     // Korean name

*레벨        100          // level
*생명력      16000        // max HP
...
*연결파일    "name\Hest.zhoon"   // chain to locale-name file
```

**Important:** The `*Name "Hest"` line that appears in many `.inf` files (e.g. `100_Hest.inf` line 8) is **not parsed** by `smCharDecode()`. There is no `lstrcmp("*Name")` branch anywhere in the function. The field is silently ignored. Only `*이름` sets `lpCharInfo->szName`.

---

## Field-by-Field Reference

All fields below are parsed inside `smCharDecode()` in `src/app/config/fileread.cpp`. The C++ destination variable is listed in the "Variable" column; all fields feed into an `smCHAR_INFO *lpCharInfo` and (for monsters) an `smCHAR_MONSTER_INFO *lpMonInfo`.

### Identity / Display

| Korean Key | Transliteration | Meaning | Value Format | C++ Variable | Parser Line |
|-----------|-----------------|---------|--------------|--------------|-------------|
| `*이름` | ireum | Korean display name. Sets the name used by all server lookups. | quoted string | `lpCharInfo->szName[32]` | fileread.cpp:4330 |
| `*E_NAME` | E_NAME | English name; outranks `*Name` whatever the order, empty values are skipped | quoted string | `lpMonInfo->szName[32]` (if monster) else `lpCharInfo->szName` | `smCharDecode` |
| `*Name` | Name | English name of the international monster files (case-insensitive key); used when no `*E_NAME` is present | quoted string | as above | `smCharDecode` |
| `*모양파일` | moyangpail | Client model INI path (relative to game root). Loaded by client via `smModelDecode()`. Stored but **not used on the server** (except for pre-cache in `InitMonster()`). | quoted string path | `lpCharInfo->szModelName[64]` | fileread.cpp:4440–4446 |
| `*예비모델` | yebimodel | Alternate event model path (monster-only). Sets `UseEventModel = TRUE`. | quoted string path | `lpCharInfo->szModelName2[]+1`, `lpMonInfo->UseEventModel` | fileread.cpp:4819–4823 |
| `*모델크기` | modelkeugi | Model scale factor. Stored as fixed-point (`value * fONE`). If the result equals `fONE` (i.e., 1.0), stored as 0 (no scaling). | float (e.g. `1.5`) | `lpCharInfo->wPlayClass[1]` | fileread.cpp:4655–4659 |
| `*크기` | keugi | Shadow / hitbox size category. Used client-side. | one of: `소형` (small=0), `중형` (medium=1), `중대형` (medium-large=2), `대형` (large=3), `없음` (-1, no shadow) | `lpCharInfo->SizeLevel` | fileread.cpp:4602–4615 |
| `*효과음` / `*소리` | hyogwaeum / sori | Sound set name. Looked up in `dwCharSoundCode[]` table (`CharSoundCodeOfName`, case ignored, the last match). Used to select which audio clips play for this monster; every folder of `wav\Effects\monster` is a name. | string token (e.g. `HEST`, `CYCLOPS`) | `lpCharInfo->dwCharSoundCode` | fileread.cpp:4619–4631 |
| `*화면보정` | hwamyonbojeong | Mini-map arrow position offset (x, y). Client display only. | two ints | `lpCharInfo->ArrowPosi[0]`, `[1]` | fileread.cpp:4804–4813 |

Other regional name keys (`*C_NAME`, `*J_NAME`, `*T_NAME`, `*TH_NAME`, `*V_NAME`, `*B_NAME`, `*A_NAME`) are not recognised; lines using them are ignored like any unknown key.

### Combat Stats

| Korean Key | Transliteration | Meaning | Value Format | C++ Variable | Parser Line |
|-----------|-----------------|---------|--------------|--------------|-------------|
| `*레벨` | rebel | Monster level | int | `lpCharInfo->Level` | fileread.cpp:4635 |
| `*생명력` / `*라이프` | saengmyongnyeok / raipeu | Max HP. Both current and max are set to the same value at load time. | int | `lpCharInfo->Life[0]` and `Life[1]` (both `int`) | fileread.cpp:4730–4735 |
| `*공격력` | gonggyeognyeog | Physical attack damage range (min, max). | two ints | `lpCharInfo->Attack_Damage[0]`, `[1]` | fileread.cpp:4671–4676 |
| `*기술공격력` | gisulgonggyeognyeog | Skill/ranged attack damage range (min, max). Monster-only. | two ints | `lpMonInfo->SkillDamage[0]`, `[1]` | fileread.cpp:4827–4832 |
| `*기술공격거리` | gisulgonggyeoggeorib | Skill attack range distance (raw units). Monster-only. | int | `lpMonInfo->SkillDistance` | fileread.cpp:4837–4840 |
| `*기술공격범위` | gisulgonggyeogbeomwi | Skill attack area-of-effect radius. Monster-only. | int | `lpMonInfo->SkillRange` | fileread.cpp:4845–4849 |
| `*기술공격률` | gisulgonggyeognyul | Probability (0–100) that the monster uses its skill attack instead of normal. Monster-only. | int (percentage) | `lpMonInfo->SkillRating` | fileread.cpp:4853–4857 |
| `*저주기술` | jeojan gisul | Curse skill code applied on skill hit. Monster-only. | int | `lpMonInfo->SkillCurse` | fileread.cpp:4862–4865 |
| `*공격속도` | gonggyeogsodo | Attack speed. Stored as fixed-point (`value * fONE`). The value is **read twice** — the second read overwrites the first. See gotcha below. | float (e.g. `9`) | `lpCharInfo->Attack_Speed` (fixed-point) | fileread.cpp:4681–4687 |
| `*공격범위` | gonggyeogbeomwi | Melee attack reach (raw units multiplied by `fONE`). | int | `lpCharInfo->Shooting_Range` (= `value * fONE`) | fileread.cpp:4691–4694 |
| `*명중력` | myeongjungnyeog | Accuracy / attack rating. | int | `lpCharInfo->Attack_Rating` | fileread.cpp:4699–4703 |
| `*방어력` | bangeolyeog | Defence value. | int | `lpCharInfo->Defence` | fileread.cpp:4708–4712 |
| `*흡수율` | heubsuyul | Damage absorption percentage. | int | `lpCharInfo->Absorption` | fileread.cpp:4714–4718 |
| `*블럭율` | beulleognyul | Block chance percentage. | int | `lpCharInfo->Chance_Block` | fileread.cpp:4721–4726 |
| `*특수공격률` | teugsu gonggyeognyul | Percentage chance to use a special attack pattern (converted from 0–100 to 0–256 by `ConvPercent8()`). Monster-only. | int (percent) | `lpMonInfo->SpAttackPercetage` (= `value * 256 / 100`) | fileread.cpp:4968–4972 |
| `*스턴율` / `*스턴률` | seuteonyul | Percentage chance the monster is stunnable (default = 100). Monster-only. | int | `lpMonInfo->DamageStunPers` | fileread.cpp:4917–4922 |

### Elemental Resistances

All resistance values are stored as `short` in `lpCharInfo->Resistance[8]`. Indices are defined in `src/game/items/sinItem.h` (lines 344–351):

| Korean Key | Index Constant | Element (in-game label) | C++ Field | Parser Line |
|-----------|----------------|------------------------|-----------|-------------|
| `*생체` (saengche) | `sITEMINFO_BIONIC = 0` | Bionic / Holy (생체) | `Resistance[0]` | fileread.cpp:4739–4742 |
| `*지동력` (jidongyeog) | `sITEMINFO_EARTH = 1` | Great Nature (대자연) | `Resistance[1]` | fileread.cpp:4769–4773 |
| `*불` (bul) | `sITEMINFO_FIRE = 2` | Fire (불) | `Resistance[2]` | fileread.cpp:4775–4779 |
| `*얼음` (eoleum) | `sITEMINFO_ICE = 3` | Ice / Cold (냉기) | `Resistance[3]` | fileread.cpp:4757–4761 |
| `*번개` (beongae) | `sITEMINFO_LIGHTING = 4` | Lightning (번개) | `Resistance[4]` | fileread.cpp:4750–4755 |
| `*독` (dog) | `sITEMINFO_POISON = 5` | Poison (독) | `Resistance[5]` | fileread.cpp:4781–4785 |
| `*물` (mul) | `sITEMINFO_WATER = 6` | Water (물) | `Resistance[6]` | fileread.cpp:4744–4748 |
| `*바람` (balam) | `sITEMINFO_WIND = 7` | Wind (바람) | `Resistance[7]` | fileread.cpp:4763–4767 |

**Note:** `*독` (poison) uses `atof()` while all other resistances use `atoi()` — they all end up cast to `short`.

**Note:** The field `*매직` (maegig, "magic") appears in several `.inf` files (e.g. `100_Hest.inf` line 69) with a numeric value, but there is **no corresponding `lstrcmp("*매직")` branch in `smCharDecode()`**. This field is **silently ignored** by the parser. It appears to be a legacy or unused field. No `Resistance` slot maps to "magic" as a separate element.

### AI / Behaviour Parameters (Monster-only)

| Korean Key | Transliteration | Meaning | Value Format | C++ Variable | Parser Line |
|-----------|-----------------|---------|--------------|--------------|-------------|
| `*활동시간` | hwaldongshigan | Active time of day. `제한없음` (no limit, = 0), `낮` (day, = 1), `밤` (night, = -1). Any other value → 0. | string token | `lpMonInfo->ActiveHour` | fileread.cpp:4884–4892 |
| `*조직` | jojig | Pack size: min and max monsters that spawn together. | two ints | `lpMonInfo->GenerateGroup[0]`, `[1]` | fileread.cpp:4895–4900 |
| `*지능` | jineung | IQ / aggression level (1–10). Higher = more aggressive AI. | int (1–10) | `lpMonInfo->IQ` | fileread.cpp:4903–4907 |
| `*품성` | pumseong | Nature / alignment. Affects aggro behaviour. | `Good` (=0x81), `Evil` (=0x82), any other → `Neutral` (=0x80) | `lpMonInfo->Nature` | fileread.cpp:4924–4938 |
| `*시야` | siya | Sight radius in raw units (1 M ≈ 27 units per comment in files). The raw value is saved to `lpMonInfo->Real_Sight`, then `lpCharInfo->Sight` is set to `value * value` (squared). All runtime distance comparisons use the squared value. | int | `lpMonInfo->Real_Sight = value`; `lpCharInfo->Sight = value * value` | fileread.cpp:4795–4801 |
| `*이동력` | idongnyeog | Move speed. Converted by `ConvMoveSpeed(v) = ((v-9)*16) + fONE`. So a raw value of 9 → `fONE` (256) = normal speed. **Note:** many `.inf` files use `*이동속도` instead which is silently ignored — see gotcha below. | float | `lpCharInfo->Move_Speed` | fileread.cpp:4664–4667 |
| `*이동타입` | idongtaib | Movement type code. Read but stored nowhere (the `GetWord()` call consumes the token but no variable is set). Effectively **dead code / placeholder**. The value in all known files is `0`. | int | (discarded) | fileread.cpp:4868–4873 |
| `*이동범위` | idongbeomwi | Patrol / wander range in world units (stored as `value * fONE`). Default is `64 * fONE`. | float | `lpMonInfo->MoveRange` | fileread.cpp:4876–4879 |
| `*구별코드` | gubyeolkodo | Monster classification code (integer). Used by some event systems. Monster-only. | int | `lpMonInfo->ClassCode` | fileread.cpp:4910–4914 |

### Monster Faction / Race

| Korean Key | Meaning | Values | C++ Variable | Parser Line |
|-----------|---------|--------|--------------|-------------|
| `*속성` (sogseong) | Faction: "enemy" or NPC | `적` (enemy → `State = smCHAR_STATE_ENEMY = 1`), anything else → `State = smCHAR_STATE_NPC = 0` | `lpCharInfo->State` | fileread.cpp:4590–4598 |
| `*언데드` (endeadeu) | Legacy undead flag | `유` or `있음` → undead; else → normal | `lpMonInfo->Undead`, `lpCharInfo->Brood` | fileread.cpp:4975–4986 |
| `*몬스터종족` (monseuteojongjog) | Monster race/brood (supersedes `*언데드`) | `언데드` (=0x90), `뮤턴트` (=0x91), `디먼` (=0x92), `메카닉` (=0x93), anything else → 0x00 | `lpCharInfo->Brood` | fileread.cpp:4989–5008 |

Race constants (`smPacket.h` lines 504–512):
- `smCHAR_MONSTER_NATURAL = 0x80` (Neutral nature)
- `smCHAR_MONSTER_GOOD    = 0x81`
- `smCHAR_MONSTER_EVIL    = 0x82`
- `smCHAR_MONSTER_UNDEAD  = 0x90`
- `smCHAR_MONSTER_MUTANT  = 0x91`
- `smCHAR_MONSTER_DEMON   = 0x92`
- `smCHAR_MONSTER_MECHANIC = 0x93`
- `smCHAR_MONSTER_NORMAL  = 0x00` (the `Brood` default for non-undead monsters)

State constants (`smPacket.h` lines 500–502):
- `smCHAR_STATE_NPC   = 0`
- `smCHAR_STATE_ENEMY = 1`
- `smCHAR_STATE_USER  = 0x80`

### Rewards

| Korean Key | Transliteration | Meaning | Value Format | C++ Variable | Parser Line |
|-----------|-----------------|---------|--------------|--------------|-------------|
| `*경험치` | gyeongheomchi | Experience points awarded on kill (base value before level-difference scaling, party split and bonuses). Parsed with `std::strtoll(token, nullptr, 10)` into the signed 64-bit `GetExp`, then stored into the character block as the 64-bit pair `Exp` (low word) / `Exp_High` (high word) with `SetExp64()`. Values above `INT_MAX` are valid and used by boss data (for example `IceMine1_BOSS_Tulla` = 3,050,000,000, `43_ET3_BOSS_DevilShire` = 2,550,000,000). There is no range check: a malformed token yields 0, and out-of-range digits saturate at `LLONG_MIN`/`LLONG_MAX` per `strtoll`. On test servers `GetExp` is multiplied by 4 and `Exp`/`Exp_High` are re-derived from it (`OnSever.cpp:1635–1639`). | signed 64-bit decimal | `lpMonInfo->GetExp`; `lpCharInfo->Exp`, `lpCharInfo->Exp_High` | `src/app/config/fileread.cpp:5059–5065` |

### Loot Table (`*아이템` blocks)

Loot is defined as a weighted list of item groups. The weights (`FallItemPerMax`) accumulate and selection is random within that total. Monster-only fields.

| Korean Key | Meaning | Value Format | C++ Fields | Parser Line |
|-----------|---------|--------------|------------|-------------|
| `*아이템모두` (aiitemmodeu) | Flag: drops visible to all players (not just the killer's party). | (no value) | `lpMonInfo->AllSeeItem = TRUE` | fileread.cpp:5036–5038 |
| `*아이템카운터` (aiitemkaunteo) | Max number of items that can drop simultaneously. | int | `lpMonInfo->FallItemMax` | fileread.cpp:5041–5044 |
| `*추가아이템` (chugaaiitem) | Secondary/bonus loot entries (separate table `FallItems_Plus[]`, max 3 entries = `FALLITEM2_MAX`). Same weight+code format as `*아이템`. | `int string` | `lpMonInfo->FallItems_Plus[N]` | fileread.cpp:5047–5061 |
| `*아이템` (aiitem) | One loot entry. Format: `*아이템 <weight> <token> [<token2> ...]`. Special tokens: `없음` (nothing), `돈 <min> <max>` (money/gold). Multiple item codes share the weight equally (weight is divided by item count). In TestServerMode, `없음` entries get their weight halved. | `int string [strings...]` | `lpMonInfo->FallItems[N]` (`_FALLITEM` struct: `dwItemCode`, `Percentage`, `sPrice[2]`) | fileread.cpp:5064–5129 |

Item codes are string tokens (e.g. `da113`, `pm104`, `gp109`) looked up by linear search through `sItem[]` array matching `sItem[cnt].LastCategory`. The `Percentage` field is **not** a true percentage — it is an unnormalized weight; the server picks based on `rand() % FallItemPerMax`.

`smPacket.h` limits: `FALLITEM_MAX = 200`, `FALLITEM2_MAX = 3`. A table longer than `FALLITEM_MAX` lines keeps its first 200 (`DropLineFits` logs the file); a single `*아이템` line names at most 32 item codes. A `*추가아이템` line past the third is left out and logged. The installed files hold at most 191 lines.

### Boss / Class

| Korean Key | Meaning | Value | C++ Variable | Parser Line |
|-----------|---------|-------|--------------|-------------|
| `*두목` (dumog) | Mark as boss-class monster (no value needed) | — | `lpCharInfo->wPlayClass[0] = MONSTER_CLASS_BOSS (=1)` | fileread.cpp:4641–4645 |
| `*계급` (gyegub) | Explicit class code | int | `lpCharInfo->wPlayClass[0]` | fileread.cpp:4648–4651 |

Class constants (`smPacket.h` lines 2758–2761):
- `MONSTER_CLASS_NORMAL  = 0`
- `MONSTER_CLASS_BOSS    = 1`
- `MONSTER_CLASS_HAMMER  = 200`
- `MONSTER_CLASS_GHOST   = 300`

### Special NPC Fields (Monster-only, used on NPCs too)

These fields are only processed when `lpMonInfo` is non-null (i.e., the file is loaded as a monster/NPC, not as a player character). All are parsed inside the `if ( lpMonInfo && !NextFlag )` block at `src/app/config/fileread.cpp:4816`.

| Korean Key | Actual Key in Code | Meaning | C++ Field |
|-----------|-------------------|---------|-----------|
| `*무기판매` | `*무기판매` | Weapons sold by this NPC (list of item codes follows) | `SellAttackItemCode[]`, `SellAttackItemCount` |
| `*방어구판매` | `*방어구판매` | Armour sold | `SellDefenceItem[]`, `SellDefenceItemCount` |
| `*잡화판매` | `*잡화판매` | Misc items sold | `SellEtcItemCode[]`, `SellEtcItemCount` |
| `*스킬수련` | `*스킬수련` | Skill trainer NPC | `SkillMaster = TRUE` |
| `*직업전환` | `*직업전환` | Job-change NPC (optional value = job code) | `SkillChangeJob` |
| `*아이템보관` | `*아이템보관` | Warehouse NPC | `WareHouseMaster = TRUE` |
| `*아이템조합` | `*아이템조합` | Item combining NPC | `ItemMix = TRUE` |
| `*아이템연금` | `*아이템연금` | Alchemy NPC | `ItemMix = 200` |
| `*아이템에이징` | `*아이템에이징` | Aging NPC | `ItemAging = TRUE` |
| `*아이템제련` | `*아이템제련` | Smelting NPC (pluto addition) | `Smelting = TRUE` |
| `*아이템제작` | `*아이템제작` | Manufacturing NPC (pluto addition) | `Manufacture = TRUE` |
| `*믹스처리셋` | `*믹스처리셋` | Mixture reset NPC | `MixtureReset = TRUE` |
| `*모금함` | `*모금함` | Donation collection NPC | `CollectMoney = TRUE` |
| `*기부함` | `*기부함` | Give-money NPC | `GiveMoneyNpc = TRUE` |
| `*경품추첨` | `*경품추첨` | Event lottery NPC | `EventGift = TRUE` |
| `*경품배달` | `*경품배달` | Gift delivery NPC | `GiftExpress = TRUE` |
| `*클랜기능` | `*클랜기능` | Clan NPC | `ClanNPC = TRUE` |
| `*텔레포트` | `*텔레포트` | Teleport NPC (optional int value) | `TelePortNpc` |
| `*블레스캐슬` | `*블레스캐슬` | Bless Castle NPC (optional int value) | `BlessCastleNPC` |
| `*이벤트매표소` | `*이벤트매표소` | Event ticket booth NPC (optional int value) | `EventNPC` |
| `*윙퀘스트` | `*윙퀘스트` | Wing quest NPC (value, default=1) | `WingQuestNpc` |
| `*퀘스트이벤트` | `*퀘스트이벤트` | Quest event NPC (value, default=2) | `WingQuestNpc` |
| `*별포인트적립` | `*별포인트적립` | Star point NPC (value, default=20) | `StarPointNpc` |
| `*설문조사` | `*설문조사` | Survey/polling NPC (optional int value) | `PollingNpc` |
| `*동영상제목` | `*동영상제목` | Media-play NPC title (quoted string) | `szMediaPlayNPC_Title` |
| `*동영상경로` | `*동영상경로` | Media-play NPC file path (quoted string) | `szMediaPlayNPC_Path` |
| `*출현간격` | `*출현간격` | Respawn interval: `<index> <random_count>` | `lpMonInfo->OpenCount[0]`, `[1]` |
| `*퀘스트코드` | `*퀘스트코드` | Quest processing code + parameter | `lpMonInfo->QuestCode`, `QuestParam` |
| `*이벤트코드` | `*이벤트코드` | Event code | `lpMonInfo->EventCode` |
| `*이벤트정보` | `*이벤트정보` | Event info parameter | `lpMonInfo->EventInfo` |
| `*이벤트아이템` | `*이벤트아이템` | Event item code (looked up in `sItem[]`) | `lpMonInfo->dwEvnetItem` (typo in original struct) |
| `*물약보유수` | `*물약보유수` | Potion count the monster carries | `lpMonInfo->PotionCount` |
| `*물약보유률` | `*물약보유률` | Probability (%) of spawning with potions | `lpMonInfo->PotionPercent` |

**Note on `*모금함`:** The document may cite this as `*아이템모금함` in older versions — the actual key in `smCharDecode()` is `*모금함` (line 5237), not `*아이템모금함`.

### Dialogue (NPC only)

| Korean Key | Meaning | C++ Variable |
|-----------|---------|--------------|
| `*대화` (daehwa) | Default dialogue string | `lpDialogMessage` buffer + `lpMonInfo->lpNpcMessage[]` |
| `*E_CHAT` | English dialogue; the first one removes the `*대화` lines stored before it and later `*대화` lines are skipped (`*C_CHAT`, `*J_CHAT`, ... are ignored) | same, via `SetNPCMsg()` |

NPC messages are interned via `SetNPCMsg()` into a shared pool (`szSvr_NpcMsgs[]`). Max `NPC_MESSAGE_MAX = 20` messages per NPC.

### File Continuation (Chain)

| Korean Key | Meaning | Behaviour | Parser Line |
|-----------|---------|-----------|-------------|
| `*연결파일` (yeongyeolpail) | Chain-read another file | Closes current `FILE*`, opens `<directory_of_current_file>/<value>` and continues parsing as if it were the same file. Used to attach `.zhoon` name files. | fileread.cpp:5354–5365 |

---

## The `.zhoon` Linked File

A `.zhoon` file is simply a tiny `.inf`-format text file whose sole purpose is to carry locale-specific name keys that were added after the original files were written. Example (`name/Hest.zhoon`):

```
//100_Hest.inf
*E_NAME    "Hest"
```

The parser handles `*E_NAME` and `*Name` identically whether in the main `.inf` or in a chained `.zhoon`. The `.zhoon` file is reached via `*연결파일` at the end of the main `.inf`. The English name goes to `lpMonInfo->szName`; see [English names](#english-names).

Monster `.zhoon` files live in `bin/Server/GameServer/Monster/name/`.

---

## The Client Model `.INI` File (`*모양파일`)

The `*모양파일` key stores a Windows-style relative path such as `char\monster\Hest\Hest.INI`. This is a **client-only** path loaded by `smModelDecode()` (`src/app/config/fileread.cpp:967`). The function uses `szFileExt = "inx"` (line 268) to look for a compiled binary cache: it calls `smFindFile(szFile, "inx", &dwFileLen)` which converts the extension. If the `.inx` exists and its file size matches `sizeof(smMODELINFO)`, it reads that; otherwise it falls back to parsing the `.INI` text file.

The `.inx` binary is XOR-encoded with a key derived from `GetSpeedSum()` of the filename (`src/app/config/fileread.cpp:939`), then decoded with `ModelKeyWordDecode()` on read (line 1025).

The server-side loading code (`OnSever.cpp:1639–1640`) calls `LoadOftenMeshPattern(chrMonsterList[cnt].szModelName)` after parsing all `.inf` files, so the model path is used even on the server but only for pre-caching geometry patterns.

---

## The Spawn List Files (`.spm` / `.spp` / `.spc`)

These files are separate from the `.inf` files and are parsed by `DecodeOpenMonster()` (`src/app/config/fileread.cpp:5382`). They reference monsters by their **Korean name** (`szName` from `*이름`), matched with `lstrcmp()` against `lpCharInfoList[cnt].szName`.

Default values at parse start (`src/app/config/fileread.cpp:5396–5397`): `OpenInterval = 0x7F`, `OpenLimit = 3`.

| Key (Korean) | English alias | Meaning | C++ Field | Parser Line |
|-------------|--------------|---------|-----------|-------------|
| `*출연자` | `*ACTOR` | Monster name + spawn weight | `rsSTG_MONSTER.szMonsterName`, `.OpenPercentage` | fileread.cpp:5414–5432 |
| `*출연자두목` | `*BOSS_ACTOR` | Boss monster + escort monster name + escort count + up to 32 spawn-hour values | `sBOSS_MONSTER` struct fields | fileread.cpp:5434–5466 |
| `*최대동시출현수` | `*MAX_ACTOR_POS` | Max simultaneous monsters in this node | `rsSTG_MONSTER_LIST.LimitMax` | fileread.cpp:5469–5473 |
| `*출현간격` | `*DELAY` | Respawn timing: first token is shift count → `OpenInterval = (1 << value)`, then decremented by 1 if > 1; second token is interval in seconds (`dwIntervalTime = value * 1000`) | `OpenInterval`, `dwIntervalTime` | fileread.cpp:5475–5485 |
| `*출현수` | `*MAX_ACTOR` | Max monsters per-area limit | `OpenLimit` | fileread.cpp:5487–5490 |

---

## Data Flow / Loading Lifecycle

```
Server startup
  └─ InitMonster()  [OnSever.cpp:1585, called at 11114]
       └─ ZeroMemory(chrMonsterList[], chrMonInfoList[])
       └─ FindFirstFile("GameServer\monster\*.inf")
            └─ for each *.inf file (up to CHR_MONSTER_MAX=400):
                 smCharDecode(path, &chrMonsterList[n], &chrMonInfoList[n], 0)
                   ├─ opens file
                   ├─ ZeroMemory(lpMonInfo), sets defaults:
                   │     MoveRange = 64*fONE
                   │     DamageStunPers = 100
                   ├─ fgets() loop over all lines
                   ├─ keyword dispatch (lstrcmp chain)
                   ├─ if *연결파일 found → close and reopen chained file, continue loop
                 GetSpeedSum(szName) → dwAutoCharCode  [for fast name lookup]
                 if TestSeverMode: chrMonInfoList[n].GetExp *= 4          (int64)
                                   SetExp64(&chrMonsterList[n], GetExp)  (Exp / Exp_High)
                 ReformCharForm(&chrMonsterList[n])    [stat normalization]
       └─ for each loaded monster: LoadOftenMeshPattern(szModelName)  [model pre-cache]
```

At runtime, spawning looks up the right `smCHAR_INFO *` by matching `szName` (via `lstrcmpi()` linear scan or `dwAutoCharCode` SpeedSum hash) and copies it into a new `smCHAR` object.

---

## Non-Obvious Conventions, Gotchas, and Bugs

### English names
The shipped files are the international English set: monsters carry their English name as `*Name "Hest"` after the Korean `*이름`, and NPC name files (`.zhoon`) as `*E_NAME` with `*E_CHAT` dialog. (The set originally used the Brazilian keys `*B_NAME`/`*B_CHAT` for its English NPC text; the server data was migrated to `*E_NAME`/`*E_CHAT` and its few Portuguese names and lines translated, and `*B_*` keys are no longer read.) `smCharDecode()` takes the English name from `*E_NAME`, else `*Name` (the higher-ranked key present wins, whatever its order; empty values are skipped) into `lpMonInfo->szName`, or into `lpCharInfo->szName` when no monster structure is passed. The ranking matters for NPCs: their `.npc` files often hold a placeholder or empty `*Name` (`ricarden-equip2.NPC` has `*Name ""`, which used to blank the blacksmith's name and leave the Korean one). `*이름` still sets `lpCharInfo->szName`, the Korean key under which `InitMonster` and `srReadStage` link spawn lists, crystals and Bellatra defaults. Afterwards `ConvertMonsterNames()` replaces each monster's name with its English one and recomputes `dwAutoCharCode` (`GetSpeedSum` of the final name): clients key their character-info cache by the name they receive, so a code taken from the Korean name would never hit it. Names configured in English (`Bellatra/bellatra.ini`, GM summons through `OpenMonsterFromName`) therefore match the converted list. Before this, `*Name` was ignored and every monster and most NPCs showed their Korean name (as mojibake in English clients). `actor-names-server` checks the keys, their ranking and the NPC dialog replacement.

### `*이동속도` vs `*이동력` — Critical Bug in Most Monster .inf Files
The parser at `fileread.cpp:4664` checks for `*이동력` (idongnyeog = "movement power") to set `lpCharInfo->Move_Speed`. However, virtually all monster `.inf` files (e.g. `100_Hest.inf` line 75) use the key `*이동속도` (idong-sodo = "movement speed").

The key `*이동속도` **is** parsed in `smCharDecode()` — but it is in the **item attribute parser** sub-block (line 3637), where it sets shoe speed bonuses (`lpDefItem->fSpeed[]`). In the monster context, `*이동속도` falls through every check and is silently ignored. As a result, **every monster that only has `*이동속도` ends up with `lpCharInfo->Move_Speed = 0`** (uninitialized/default).

**What `Move_Speed = 0` means at runtime (confirmed):** In the client motion loop at `src/game/actors/character.cpp:4104–4121`, the code does:
```cpp
cnt = smCharInfo.Move_Speed - 1;   // 0 - 1 = -1
if (cnt < 0) cnt = 0;              // clamped to 0
if (cnt > 8) cnt = 8;
MoveSpeed = 250 + 10 * cnt;        // 250 + 0 = 250
```
So `Move_Speed = 0` does **not** make the monster stationary — it falls back to the minimum movement speed of **250** engine units (the lowest tick-step value in the formula). The monster still moves; it just moves at the base minimum walk speed. This is confirmed at `src/game/actors/character.cpp:4104` and `4121`.

Monsters that actually move at runtime (boss monsters that use `*이동력`) get the correctly converted speed via `ConvMoveSpeed(v) = ((v-9)*16) + fONE` (`src/app/config/fileread.cpp:4269`). The vast majority of standard monsters never have their `Move_Speed` set from the `.inf` file at all — they default to speed 250.

### Attack Speed Double-Read Bug
The `*공격속도` block (`fileread.cpp:4681–4687`) calls `GetWord()` and assigns `Attack_Speed` **twice**:

```cpp
p=GetWord(strBuff,p);
lpCharInfo->Attack_Speed = (int)( atof(strBuff)*fONE );  // first read — immediately overwritten
p=GetWord(strBuff,p);
lpCharInfo->Attack_Speed = (int)( atof(strBuff)*fONE );  // second read — this value is kept
```

This means:
- If the line has two tokens (e.g. `*공격속도  8  9`), the second token (`9`) is used.
- If the line has one token (e.g. `*공격속도  9`), the second `GetWord()` returns an empty string, `atof("") = 0`, so `Attack_Speed = 0`.

Observed in data files: nearly all monster `.inf` files supply a single numeric value. This means the effective attack speed for almost every monster is `0 * fONE = 0`. This is almost certainly a bug — the intent was likely a min/max pair like `Attack_Damage`, but the overwrite makes the first read meaningless and causes the second (empty) read to zero out the value.

**What `Attack_Speed = 0` means at runtime (confirmed):** The client passes this value directly to `GetAttackSpeedMainFrame(smCharInfo.Attack_Speed)` at `src/game/actors/character.cpp:4930`. `GetAttackSpeedMainFrame` is **declared** at `src/game/world/playsub.h:325` but its implementation does not appear anywhere in the project source — it is linked from a pre-compiled library. Therefore the return value for input `0` **cannot be confirmed from source alone**. Based on the function's name and the formula used for player attack speed, input `0` likely maps to a hardcoded minimum frame count (maximum attack rate), but this is unresolvable from the available code. Evidence: `src/game/actors/character.cpp:4930`, `src/game/world/playsub.h:325`, `src/app/config/fileread.cpp:4681–4687`.

### Sight Value is Stored Squared
After parsing `*시야`, the raw value is saved to `lpMonInfo->Real_Sight` but `lpCharInfo->Sight` is set to `value * value` (`fileread.cpp:4800`). All runtime distance checks compare squared distances (avoiding a `sqrt` call), so this is intentional. When reading `lpCharInfo->Sight` directly, remember it is the square of the listed vision distance in raw units.

### `*매직` Is Dead
The `*매직` key (meaning "magic") appears in at least some `.inf` files (e.g. Hest line 69 in `100_Hest.inf`) with a numeric value but there is no `lstrcmp("*매직")` branch anywhere in `smCharDecode()` in `src/app/config/fileread.cpp`. The value is **silently discarded** by the parser (confirmed: searched all 4,739–4,801 lines of resistance key handling — only the 8 keys `*생체`, `*물`, `*번개`, `*얼음`, `*바람`, `*지동력`, `*불`, `*독` are parsed; `*매직` is absent).

There are exactly **8 resistance slots** in the struct: `short Resistance[8]` at `src/network/protocol/smPacket.h:690`. Indices 0–7 correspond to the 8 parsed keys above. There is no 9th slot and no planned "magic" resistance at the binary level. Any `.inf` value under `*매직` has always been a no-op. This was likely a field planned during early development but never implemented before the resistance array was finalised at 8 elements. Evidence: `src/network/protocol/smPacket.h:690` (array declaration), `src/app/config/fileread.cpp:4739–4784` (all 8 resistance parsers, no `*매직` branch).

### `*이동타입` Reads a Token But Stores Nothing
The `*이동타입` block (`fileread.cpp:4868–4873`) calls `GetWord()` to consume the token but does not assign it to any variable. This is either a stub for a never-implemented movement type system or the data was moved elsewhere. The value is `0` in all known files.

### Misleading Comment at Line 4875
In the source code, the comment block above the `*이동범위` parser (line 4876) incorrectly reads `///////////////// *공격속도 ///////////////////////`. This is a copy-paste error in the original source — the code correctly checks for `*이동범위` and writes to `MoveRange`. The comment should read `*이동범위`.

### Model Name vs. NPC Name: `lpMonInfo->szName` vs. `lpCharInfo->szName`
For monsters (`lpMonInfo != NULL`), the English name keys (`*E_NAME` and `*Name`) write into `lpMonInfo->szName`, while `*이름` writes into `lpCharInfo->szName`. Lookups made while the server loads (spawn lists, crystal and hard-core event tables) use the Korean `lpCharInfo->szName`; `ConvertMonsterNames()` then makes the English name the monster's name, which later runtime lookups (`OpenMonsterFromName`, `rsOpen_SODConfig`) compare against. The kill-triggered summon tables `srOpenKidMonster` and `srOpenSODCrystalGuardMonster` (`OnSever.cpp`, declared in `onserver.h`) are compared only at runtime, so they hold the converted English names (`Wanted Morif`, `fire crystal`, …; see [monsters-ai.md](../gameplay/monsters-ai.md#kill-triggered-summons)).

### Client-Only Fields
`*모양파일` and `*화면보정` are read by both client and server but only used by the client renderer. The server stores them in the struct without error or warning.

### `Life[2]` is `int`
The `smCHAR_INFO::Life[2]` fields (current HP, max HP), like `Mana[2]` and `Stamina[2]`, are 32-bit ints (they were
`short` and held every monster to 32767 until record version 170). Values from `.inf` are read with `atoi()` and held
to at least 1. Runtime changes go through `AddSaturated`/`SaturateInt` (`core/GameMath.h`): damage, heals and Holy
Incantation's life bonus saturate instead of wrapping. The original `.spc` NPC files keep the six values as shorts;
`src/Server/data/FixedNpcFile.cpp` widens them when it reads a file and saturates them when it writes one.

### CHR_MONSTER_MAX = 400
The server can load at most 400 distinct monster types (`OnSever.cpp:712`). Exceeding this silently truncates — the `FindNextFile` loop breaks without warning when `chrMonsterCnt >= CHR_MONSTER_MAX`.

### EUC-KR Encoding
All `.inf` files are in EUC-KR (Windows code page 949). String comparisons in the parser use `lstrcmp()` (Windows API), which performs byte-for-byte comparison of EUC-KR bytes. Any attempt to compare decoded UTF-8 strings against the raw bytes in the `decode[]` buffer will fail.

### TestServerMode Adjustments
When `rsServerConfig.TestSeverMode` is set, two changes apply to each loaded monster:
1. `chrMonInfoList[n].GetExp` (`std::int64_t`) is multiplied by 4, and `chrMonsterList[n].Exp` / `Exp_High` are rewritten from the multiplied value with `SetExp64()` (`OnSever.cpp:1635–1639`), before `ReformCharForm()` hashes the character block.
2. In loot parsing, `없음` (nothing) entries have their weight halved (`fileread.cpp:5073–5077`).

---

## Complete `smCHAR_MONSTER_INFO` Field Summary

Defined at `src/network/protocol/smPacket.h:535` (in-memory only; never sent or written to disk). Fields populated from `.inf`:

```cpp
struct smCHAR_MONSTER_INFO {
    char    szName[32];          // English name (from *E_NAME / *Name); NOT set by *이름
    short   SkillDamage[2];      // *기술공격력 min/max
    int     SkillRange;          // *기술공격범위
    int     SkillRating;         // *기술공격률
    int     SkillDistance;       // *기술공격거리
    RECT    SkillRangeRect;      // (set at runtime, not from .inf)
    int     SkillCurse;          // *저주기술
    int     AttackPattern;       // (not parsed from .inf; runtime only)
    int     ActiveHour;          // *활동시간  (-1=night, 0=any, 1=day)
    int     IQ;                  // *지능
    int     Nature;              // *품성  (0x80=neutral, 0x81=good, 0x82=evil)
    int     Undead;              // *언데드 (legacy; use Brood on smCHAR_INFO instead)
    int     GenerateGroup[2];    // *조직 min/max
    std::int64_t GetExp;         // *경험치 (signed 64-bit; in-memory only, never serialized)
    int     SpAttackPercetage;   // *특수공격률 (0–256 scale, typo in field name)
    int     MoveRange;           // *이동범위 (fixed-point, default 64*fONE)
    int     DamageStunPers;      // *스턴율 (default 100)
    int     PotionCount;         // *물약보유수
    int     PotionPercent;       // *물약보유률
    int     AllSeeItem;          // *아이템모두
    int     FallItemCount;       // count of *아이템 entries
    int     FallItemPerMax;      // sum of all item weights (for rand() selection)
    int     FallItemMax;         // *아이템카운터
    int     FallItemPlusCount;   // count of *추가아이템 entries
    int     ClassCode;           // *구별코드
    int     UseEventModel;       // *예비모델 set flag
    int     Real_Sight;          // *시야 raw value (before squaring)
    _FALLITEM FallItems[200];    // main loot table (FALLITEM_MAX=200)
    _FALLITEM FallItems_Plus[3]; // secondary loot (FALLITEM2_MAX=3)

    // NPC shop / service fields (set from .inf if lpMonInfo != NULL):
    int     SellAttackItemCount;
    DWORD   SellAttackItemCode[32];         // *무기판매 item codes
    sDEF_ITEMINFO *SellAttackItem[32];      // their definitions (srLinkNpcItem)
    int     SellDefenceItemCount;
    DWORD   SellDefenceItemCode[32];        // *방어구판매 item codes
    sDEF_ITEMINFO *SellDefenceItem[32];
    int     SellEtcItemCount;
    DWORD   SellEtcItemCode[32];            // *잡화판매 item codes
    sDEF_ITEMINFO *SellEtcItem[32];
    int     SkillMaster;         // *스킬수련
    int     SkillChangeJob;      // *직업전환
    int     WareHouseMaster;     // *아이템보관
    int     ItemMix;             // *아이템조합 (=TRUE) or *아이템연금 (=200)
    int     ItemAging;           // *아이템에이징
    int     CollectMoney;        // *모금함 (NOT *아이템모금함)
    int     EventGift;           // *경품추첨
    int     Smelting;            // *아이템제련 (pluto)
    int     Manufacture;         // *아이템제작 (pluto)
    int     MixtureReset;        // *믹스처리셋

    int     EventCode;           // *이벤트코드
    int     EventInfo;           // *이벤트정보
    DWORD   dwEvnetItem;         // *이벤트아이템 (typo "Event" in original)
    int     EventNPC;            // *이벤트매표소
    int     ClanNPC;             // *클랜기능
    int     GiftExpress;         // *경품배달
    int     WingQuestNpc;        // *윙퀘스트 (=1) or *퀘스트이벤트 (=2)
    int     StarPointNpc;        // *별포인트적립
    int     GiveMoneyNpc;        // *기부함
    int     TelePortNpc;         // *텔레포트
    int     BlessCastleNPC;      // *블레스캐슬
    int     PollingNpc;          // *설문조사
    char   *szMediaPlayNPC_Title;// *동영상제목
    char   *szMediaPlayNPC_Path; // *동영상경로
    int     QuestCode;           // *퀘스트코드
    int     QuestParam;          // *퀘스트코드 second token
    short   OpenCount[2];        // *출현간격 index and count
    DWORD   dwAutoCharCode;      // GetSpeedSum(szName) — set post-load in InitMonster()
    char   *lpNpcMessage[20];    // NPC dialogue (NPC_MESSAGE_MAX=20)
    int     NpcMsgCount;         // count of dialogue entries
};
```

Key fields in `smCHAR_INFO` (`smPacket.h:644`) populated from `.inf`:

```cpp
struct smCHAR_INFO {
    char    szName[32];          // *이름  (primary name, used for all lookups)
    char    szModelName[64];     // *모양파일
    char    szModelName2[60];    // *예비모델 (+1 byte offset)
    int     State;               // *속성  (0=NPC, 1=ENEMY)
    int     SizeLevel;           // *크기  (-1=no shadow, 0=small, 1=med, 2=med-large, 3=large)
    DWORD   dwCharSoundCode;     // *효과음 / *사운드
    int     Level;               // *레벨
    int     Attack_Rating;       // *명중력
    int     Attack_Damage[2];    // *공격력 min/max
    int     Attack_Speed;        // *공격속도 (fixed-point; effectively 0 for most monsters — bug)
    int     Shooting_Range;      // *공격범위 (fixed-point)
    int     Defence;             // *방어력
    int     Chance_Block;        // *블럭율
    int     Absorption;          // *흡수율
    int     Move_Speed;          // *이동력 (fixed-point; 0 for most monsters — see gotcha)
    int     Sight;               // *시야 squared (use lpMonInfo->Real_Sight for raw value)
    short   Resistance[8];       // *생체 *지동력 *불 *얼음 *번개 *독 *물 *바람
    int     Life[2];             // *생명력 / *라이프  [0]=current, [1]=max
    int     Exp;                 // *경험치 low 32 bits (SetExp64 from lpMonInfo->GetExp)
    int     Exp_High;            // *경험치 high 32 bits (not adjacent to Exp in smCHAR_INFO)
    DWORD   Brood;               // *몬스터종족 / *언데드
    short   ArrowPosi[2];        // *화면보정
    WORD    wPlayClass[2];       // [0]=*두목 / *계급  [1]=*모델크기 (fixed-point scale)
    int     MonsterDefinition;   // 1 + chrMonInfoList index, set by InitMonster; 0 otherwise
};
```

---

## Cross-References

- `docs/gameplay/monsters-ai.md` — How AI uses `IQ`, `Nature`, `MoveRange`, `ActiveHour`, `SkillRating` at runtime.
- `docs/data/npc-script-format.md` — NPC dialogue and shop fields share the same `.inf` parser but use the NPC-side fields of `smCHAR_MONSTER_INFO`.
- `docs/gameplay/items.md` — Item code tokens (e.g. `da113`) used in `*아이템` lines; item code lookup via `sItem[].LastCategory`.
- `docs/gameplay/combat-damage.md` — How `Attack_Damage`, `Defence`, `Absorption`, `Chance_Block`, `Resistance[]` are applied in damage formulas.
- `docs/engine/smd-smb-format.md` — The binary model format referenced by the client `.INI` pointed to by `*모양파일`.
