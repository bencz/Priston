# Data Format: OpenItem Item-Generation (.txt)

## Purpose

The `bin/Server/GameServer/OpenItem/` directory contains one plain-text definition file per item.
These files define generated item stats, requirements and instance effect fields.
Inventory icon paths, ground model names and equipped body selection are separate
catalogue/appearance metadata, not properties inferred from the OpenItem filename.
At server startup `InitItems()` reads `*.txt` files in the
directory into a fixed-size array `DefaultItems[DEF_ITEM_MAX]` (`src/server/OnSever.cpp:1813`).
Each entry is parsed into a `sDEF_ITEMINFO` struct (defined in `src/app/config/fileread.h:65`) which stores
min/max pairs for randomisable stats.  When the server must produce a live item — on monster drop,
NPC sale, or admin command — it calls `CreateDefItem()` (`src/app/config/fileread.cpp:5615`) to roll random
values within those ranges, producing a fully populated `sITEMINFO` struct.

The files are EUC-KR encoded.  Each non-blank, non-comment line starts with a `*` or `**` keyword
(Korean or English) followed by whitespace-separated values.  Lines starting with `//` are comments
and are ignored.  There is no schema version or magic number header; the parser is purely keyword-driven.

---

## Key Files

| Path | Role |
|------|------|
| `bin/Server/GameServer/OpenItem/*.txt` | One file per item; 981 files at time of audit. Text, EUC-KR. |
| `bin/Server/GameServer/OpenItem/name/*.zhoon` | Per-item localisation override files (English `*E_NAME`, Japanese `*J_NAME`). The `.zhoon` extension has no technical significance. |
| `src/app/config/fileread.cpp` | `DecodeItemInfo()` (line 3328) — authoritative parser. `CreateDefItem()` (line 5615) — stat roller. `SetLowerItem()` (line 5968) — sets stats to minimum (used to build the NPC shop compressed baseline). |
| `src/app/config/fileread.h` | `sDEF_ITEMINFO` struct (line 65). `DecodeItemInfo`, `CreateDefItem`, `SetLowerItem` declarations. Job-code bit-mask defines (`JOB_CODE_*`). `JobDataBase[]` extern (line 234). |
| `src/game/items/ItemTypes.h`, `ItemConstants.h`, `sinItem.h` | Item records and symbolic constants, exposed together through the `sinItem.h` facade. |
| `src/game/items/ItemTable.cpp/.h`, `catalog/*.cpp/.h` | Shared catalogue `sItem[MAX_ITEM]` — maps string codes ("WA108") to `DWORD CODE` values used by `*코드` lookup; entries are grouped by family, not assigned persistent array indices. |
| `src/Server/OnSever.cpp` | `InitItems()` — startup loader. `srSetItemFromCode()`, `srSetItemFromName()`, `srGetMonsterItem()`, `srGetRandomItem()`. `DEF_ITEM_MAX=2000` bounds parsed definition variants independently of the shared catalogue capacity. |
| `src/game/world/playsub.cpp` | `ReformItem()` (line 4126) — stamps `ItemHeader` checksum on newly created items (server-only). |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Color channel index constants: `SMC_B=0`, `SMC_G=1`, `SMC_R=2` (lines 60-62). Critical for understanding `EffectColor[]` field order. |

---

The common application entry point calls `Priston::Items::InitializeItemTable()`
before server configuration and OpenItem parsing. A tool or test host bypassing
that entry point must initialize the catalogue before calling `DecodeItemInfo`:
the parser looks up `LastCategory` in this table and does not build it itself.
The initializer copies the category modules' immutable `sITEM` aggregates once;
repeat calls preserve mutable state. See [catalogue initialization and indices](../gameplay/items.md#catalogue-indices-and-equipped-appearance)
for capacity failure and ordering contracts.

## File Naming Conventions

File names are informational only; the parser does not extract any metadata from them.
They follow these conventions:

| Prefix pattern | Example | Meaning |
|---|---|---|
| `CCNNN.txt` | `WA108.txt`, `DA112.txt` | Regular item: two-letter category code + three-digit level number |
| `2_CCNNN.txt` | `2_WA108.txt` | Second (Named/Unique) variant of the same base item slot |
| `AACCNNN_name.txt` | `AAWC120_Extreme Talon.txt` | Only one file in the repository has this prefix. The `AA` prefix has no meaning in source code — the item code inside is `WC120` (same code as the regular `WC120.txt`). The `AA` is a content-author naming convention to distinguish the unique (`*유니크`) "Extreme Talon" from the regular "Dragon Talon" in directory listings. The server's wildcard scan (`*.txt`) loads both files; `rsPutItemUnique()` selects the unique variant by code + `*유니크` flag. |
| `_Uo_name.txt` | `_Uo_Octopus.txt` | Unique weapon (no base code prefix, name-only unique) |
| `_Uwa NNN_name.txt` | `_Uwa109_Destroyer.txt` | Unique weapon: Axe tier |
| `_Uwc NNN_name.txt` | `_Uwc109_Brutal Hand.txt` | Unique weapon: Claw tier |
| `_Uds NNN_name.txt` | `_Uds109_Defender of Royal.txt` | Unique defense: Shield tier |
| `_Uor NNN_name.txt` | `_Uor104_Ring of Purity.txt` | Unique accessory: Ring |
| `_Uoa NNN_name.txt` | `_Uoa106_Amulet of Love.txt` | Unique accessory: Amulet |
| `_U_da NNN_A.txt` | `_U_da112_A.txt` | Unique armour with class specialization suffix. `_A` = Archer, `_F` = Fighter (both have item code `DA112`; they differ only in `**특화랜덤` class field). The suffix is the job-class initial, not gender. Both files are loaded by the wildcard scan; `CreateDefItem()` selects which specialization applies based on `SpJobCode`. Confirmed from file content inspection. |
| `B1NNN.txt` | `B1160.txt` | Only one such file exists. The internal `*코드` is `BI160` — `B1` in the filename is an alternate spelling of the `BI` code prefix. This appears to be a content-author typo or renaming artifact. |
| `BC NNN.txt` | `BC101.txt` | Battle Crystal / Sheltom item |
| `BI NNN.txt` | `BI160.txt` | Battle Item (crafting material such as ores) |
| Lowercase `da/db/oa/or…` | `da240.txt`, `oa201.txt` | Additional armour / accessory tier items |

The number embedded in the filename (e.g., `108`, `120`, `240`) is NOT parsed. The actual item
identity comes from the `*코드` keyword inside the file.

---

## File Format — Field-by-Field Reference

### Parsing machinery

`DecodeItemInfo()` (`src/app/config/fileread.cpp:3328`) opens the file in binary mode, reads it line by line
with `fgets`, and calls `GetWord()` (`src/app/config/fileread.cpp:81`) to extract the first token as the
keyword.  It then matches the keyword using `lstrcmp` (case-sensitive unless noted otherwise) and
reads subsequent tokens as argument values.  Lines that do not match any keyword are silently
skipped.  A non-matched `*` line is never treated as an error.

`GetString()` is called when the first character of the value is `"` (ASCII 34); it reads until the
closing quote, allowing spaces inside item names.

A `NextFlag` local is used to short-circuit further `if` checks after a keyword is matched.
Most keywords check `!NextFlag` before matching, so only one keyword can fire per line.
Exception: `*이름` has no `!NextFlag` guard (line 3354) and always runs, then sets `NextFlag=TRUE`.

### Section: Identity

| Korean Key | Transliteration | English meaning | Arguments | C++ target | Parser line |
|---|---|---|---|---|---|
| `*이름` | `*ireum` | Item name (primary / Korean locale) | `"<string>"` | `lpItem->ItemName[32]` | `src/app/config/fileread.cpp:3354` |
| `*Name` | — | English display name of the international item files | `"<string>"` | `lpItem->ItemName` in the English build, ranked below `*E_NAME` | `DecodeItemInfo` (guarded `#ifdef _LANGUAGE_ENGLISH`) |
| `*코드` | `*kodeu` | Item type code — maps to an entry in `sItem[]` | `"<code>"` e.g., `"WA108"` | `lpItem->CODE` (resolved by scanning `sItem[cnt].LastCategory`) | `src/app/config/fileread.cpp:3428` |
| `*C_NAME` | — | Chinese locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3362` (guarded `#ifdef _LANGUAGE_CHINESE`) |
| `*J_NAME` | — | Japanese locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3370` (guarded `#ifdef _LANGUAGE_JAPANESE`) |
| `*T_NAME` | — | Taiwan locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3378` (guarded `#ifdef _LANGUAGE_TAIWAN`) |
| `*E_NAME` | — | English locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3386` (guarded `#ifdef _LANGUAGE_ENGLISH`) |
| `*TH_NAME` | — | Thai locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3394` (guarded `#ifdef _LANGUAGE_THAI`) |
| `*V_NAME` | — | Vietnamese locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3402` (guarded `#ifdef _LANGUAGE_VEITNAM`) |
| `*B_NAME` | — | Brazilian-Portuguese locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3410` (guarded `#ifdef _LANGUAGE_BRAZIL`) |
| `*A_NAME` | — | Argentine-Spanish locale name override | `"<string>"` | `lpItem->ItemName` | `src/app/config/fileread.cpp:3419` (guarded `#ifdef _LANGUAGE_ARGENTINA`) |

**Important:** `*이름` always runs first (no `NextFlag` guard) and overwrites `ItemName`. Any
locale-specific `*X_NAME` also overwrites `ItemName`; for other locales the last matching keyword
in the file wins. The English build ranks `*E_NAME` above `*Name` whatever their order (the linked
`.zhoon` is read after the item file), skips empty values and cuts names to the 31 characters
`ItemName` holds (`lstrcpyn`). `*B_NAME` is Brazilian only.

English data: 110 items had only Portuguese/Korean names or English names over 31 characters;
they were given (shortened) English names, written as `*E_NAME` in the linked `.zhoon` (else
`*Name` in the item file). The item name is part of the item checksum (`GetRefromItemCode` hashes
`ItemName`), so items created earlier keep their signed Korean name; the client shows the
catalogue's English name for their code instead (`Priston::Items::ItemDisplayName`, used by the
tooltip, ground labels and item messages).
The locale-specific name keywords use `lstrcmpi` (case-insensitive), unlike most other keywords
which use `lstrcmp` (case-sensitive).
The chain-file mechanism (see `*연결파일` below) is used to supply locale names from `name/*.zhoon`
files after the main body is parsed.

### Section: Unique / Visual Effect

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*유니크` | `*yuniikeu` | optional integer (default: 1 = TRUE) | `lpItem->UniqueItem` | Non-zero marks item as unique. Unique items are excluded from NPC-sell and random drop pools (`DefaultItems[cnt].Item.UniqueItem` check in `srSetItemFromCode`). | `src/app/config/fileread.cpp:3441` |
| `*유니크색상` | `*yuniikeu saeksang` | `B G R Alpha Blink [Scale]` (5 or 6 values) | `lpItem->EffectColor[0..3]`, `lpItem->EffectBlink[0]`, `lpItem->ScaleBlink[0]` | See gotcha below for critical BGR vs RGB note. Scale is multiplied by `fONE` before storing. `EffectBlink[1]` is auto-computed at end of `DecodeItemInfo()`: `EffectColor[0]+[1]+[2]+[3]+DispEffect`. | `src/app/config/fileread.cpp:3451` |
| `*이펙트설정` | `*ipekeuteu seoljeong` | integer | `lpItem->DispEffect` | Display-effect ID (DWORD). Controls which engine visual effect plays when the item is equipped. | `src/app/config/fileread.cpp:3469` |

### Section: Base Properties (단순속성)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*내구력` | `*naeguryeok` | `min max` | `lpDefItem->sDurability[0]`, `[1]` | Min/max durability.  If only one value, that is the fixed value. `CreateDefItem()` rolls `Durability[1]` as a random in `[min,max]` then sets `Durability[0]` randomly in `[max/2, max]`. | `src/app/config/fileread.cpp:3479` |
| `*무게` | `*muge` | integer | `lpItem->Weight` | Item weight (affects carry limit). Fixed value, no range. | `src/app/config/fileread.cpp:3488` |
| `*가격` | `*gagyeok` | integer | `lpItem->Price` | Base sell/buy price in gold. Fixed value. When a job-specialisation triggers during `CreateDefItem()`, price is increased by 20%: `lpItem->Price += (lpItem->Price*2)/10` (`src/app/config/fileread.cpp:5819`). | `src/app/config/fileread.cpp:3495` |

### Section: Elemental Resistances (속성)

Each resistance key takes two arguments: `min max`.  If `max==0` the value is used as-is without
randomisation.  Randomised by `GetRandomPos_Normal()` in `CreateDefItem()` (`src/app/config/fileread.cpp:5642`).

| Korean Key | Transliteration | `sITEMINFO_*` constant | `lpDefItem->sResistance[n]` index | Parser line |
|---|---|---|---|---|
| `*생체` | `*saengche` | `sITEMINFO_BIONIC` (0) | `[0]` | `src/app/config/fileread.cpp:3502` |
| `*대자연` | `*daejayeon` | `sITEMINFO_EARTH` (1) | `[1]` | `src/app/config/fileread.cpp:3509` |
| `*불` | `*bul` | `sITEMINFO_FIRE` (2) | `[2]` | `src/app/config/fileread.cpp:3516` |
| `*냉기` | `*naenggi` | `sITEMINFO_ICE` (3) | `[3]` | `src/app/config/fileread.cpp:3523` |
| `*번개` | `*beongae` | `sITEMINFO_LIGHTING` (4) | `[4]` | `src/app/config/fileread.cpp:3530` |
| `*독` | `*dok` | `sITEMINFO_POISON` (5) | `[5]` | `src/app/config/fileread.cpp:3537` |
| `*물` | `*mul` | `sITEMINFO_WATER` (6) | `[6]` | `src/app/config/fileread.cpp:3544` |
| `*바람` | `*baram` | `sITEMINFO_WIND` (7) | `[7]` | `src/app/config/fileread.cpp:3551` |

### Section: Attack Properties (공격속성)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*공격력` | `*gonggyeongnyeok` | `minDmg1 maxDmg1 minDmg2 maxDmg2` | `lpDefItem->sDamage[0..3]` | Four values: `sDamage[0/1]` are the min-damage range, `sDamage[2/3]` are the max-damage range. `CreateDefItem()` rolls `Damage[0]` from `sDamage[0..1]` and `Damage[1]` from `sDamage[2..3]`. Empty means no damage stat. | `src/app/config/fileread.cpp:3564` |
| `*사정거리` | `*sajeonggeobi` | integer | `lpItem->Shooting_Range` | Attack range (for bows/throwing). Fixed value. | `src/app/config/fileread.cpp:3577` |
| `*공격속도` | `*gonggyeoksokdo` | integer | `lpItem->Attack_Speed` | Attack speed. Fixed value (not randomised). | `src/app/config/fileread.cpp:3583` |
| `*명중력` | `*myeongjungnyeok` | `min max` | `lpDefItem->sAttack_Rating[0]`, `[1]` | Attack (hit) rating range. Randomised in `CreateDefItem()` (`src/app/config/fileread.cpp:5658`). Single-value form (`**명중력 1`) works correctly: `[1]` gets `atoi("")=0`, triggering the fixed-value branch. | `src/app/config/fileread.cpp:3590` |
| `*크리티컬` | `*keullitikkeol` | integer | `lpItem->Critical_Hit` | Critical hit chance percent. Fixed value. | `src/app/config/fileread.cpp:3599` |

### Section: Defense Properties (방어)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*흡수력` | `*heupsuryeok` | `min max` | `lpDefItem->fAbsorb[0]`, `[1]` | Damage absorption rate (float). If `max==0`, value is fixed. | `src/app/config/fileread.cpp:3609` |
| `*방어력` | `*bang-eoryeok` | `min max` | `lpDefItem->sDefence[0]`, `[1]` | Defense value (integer). Randomised. | `src/app/config/fileread.cpp:3618` |
| `*블럭율` | `*beullleok-yul` | `min max` | `lpDefItem->fBlock_Rating[0]`, `[1]` | Block rating (float). Randomised. | `src/app/config/fileread.cpp:3627` |

### Section: Movement (이동속성)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*이동속도` | `*idong sokdo` | `min max` | `lpDefItem->fSpeed[0]`, `[1]` | Movement speed modifier (float). Randomised. Empty means no modifier. | `src/app/config/fileread.cpp:3637` |

### Section: Potion / Container (약병)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*보유공간` | `*boyugonggan` | integer | `lpItem->Potion_Space` | Container / stack capacity for potions. Fixed. Distinct from `sITEMINFO.PotionCount` (a separate field used by client rendering for puzzle/lotto box items and not set by this parser). | `src/app/config/fileread.cpp:3647` |

### Section: Special Abilities (특수능력)

These fields relate to regeneration bonuses and maximum-stat bonuses granted by the item.

| Korean Key | Alternate Key | Transliteration | Arguments | C++ target | Parser line |
|---|---|---|---|---|---|
| `*마법숙련도` | — | `*mabeop sukryeondo` | float | `lpItem->fMagic_Mastery` | Magic mastery bonus. Fixed single value. | `src/app/config/fileread.cpp:3655` |
| `*마나재생` | `*기력재생` | `*mana jaesaeng` / `*giryeok jaesaeng` | `min max` | `lpDefItem->fMana_Regen[0]`, `[1]` | Mana regeneration rate. Randomised. | `src/app/config/fileread.cpp:3661` |
| `*라이프재생` | `*생명력재생` | `*laipeu jaesaeng` | `min max` | `lpDefItem->fLife_Regen[0]`, `[1]` | HP regeneration rate. Randomised. | `src/app/config/fileread.cpp:3669` |
| `*스테미나재생` | `*근력재생` | `*seutemina jaesaeng` | `min max` | `lpDefItem->fStamina_Regen[0]`, `[1]` | Stamina regeneration rate. Randomised. | `src/app/config/fileread.cpp:3677` |
| `*마나추가` | `*기력추가` | `*mana chuga` | `min max` | `lpDefItem->Increase_Mana[0]`, `[1]` | Maximum Mana increase. Integer, randomised. | `src/app/config/fileread.cpp:3686` |
| `*라이프추가` | `*생명력추가` | `*laipeu chuga` | `min max` | `lpDefItem->Increase_Life[0]`, `[1]` | Maximum HP increase. Integer, randomised. | `src/app/config/fileread.cpp:3694` |
| `*스테미나추가` | `*근력추가` | `*seutemina chuga` | `min max` | `lpDefItem->Increase_Stamina[0]`, `[1]` | Maximum Stamina increase. Integer, randomised. | `src/app/config/fileread.cpp:3702` |

### Section: Requirement Stats (요구특성)

Minimum character stats required to equip the item. These are fixed values (no range). If zero or
absent the requirement does not apply.

| Korean Key | Transliteration | C++ target | Parser line |
|---|---|---|---|
| `*레벨` | `*rebel` | `lpItem->Level` | `src/app/config/fileread.cpp:3714` |
| `*힘` | `*him` | `lpItem->Strength` | `src/app/config/fileread.cpp:3721` |
| `*정신력` | `*jeongshinnyeok` | `lpItem->Spirit` | `src/app/config/fileread.cpp:3728` |
| `*재능` | `*jaeneung` | `lpItem->Talent` | `src/app/config/fileread.cpp:3734` |
| `*민첩성` | `*mincheopseong` | `lpItem->Dexterity` | `src/app/config/fileread.cpp:3740` |
| `*건강` | `*geongang` | `lpItem->Health` | `src/app/config/fileread.cpp:3746` |

### Section: Potion Recovery (회복약)

These fields are for consumable items (potions). Each takes `min max` arguments stored directly
in fixed fields of `sITEMINFO` (not in `sDEF_ITEMINFO` ranges — no randomisation in `CreateDefItem`):

| Korean Key | Alternate | Transliteration | Arguments | C++ target | Parser line |
|---|---|---|---|---|---|
| `*스테미너상승` | `*근력상승` | `*seutemineosang-seung` | `min max` | `lpItem->Stamina[0]`, `[1]` | Stamina restoration range. | `src/app/config/fileread.cpp:3756` |
| `*마나상승` | `*기력상승` | `*mana sang-seung` | `min max` | `lpItem->Mana[0]`, `[1]` | Mana restoration range. | `src/app/config/fileread.cpp:3765` |
| `*라이프상승` | `*생명력상승` | `*laipeu sang-seung` | `min max` | `lpItem->Life[0]`, `[1]` | HP restoration range. | `src/app/config/fileread.cpp:3774` |

### Section: Job Specialisation (캐릭터 특화) — `**` prefix

Lines starting with `**` define job-specialisation bonuses that are _conditionally applied_ based
on a probability roll inside `CreateDefItem()`. If a specialisation fires, `JobCodeMask` is set in
`sITEMINFO` to identify the target job class, and `sITEM_SPECIAL JobItem` fields are populated.
The 40% roll at `src/app/config/fileread.cpp:5761` (`rand()%10 <= 3`) decides whether any specialisation
applies at all.

#### `**특화` — Primary job lock

```
**특화  <JobName>
```

Sets `lpItem->JobCodeMask` to the bit-mask for a single job class. The item becomes exclusively
usable / stat-modified for that class.  Only one job name is accepted per line (parser loops but
overwrites each time using `=` not `|=`, keeping only the last match).

Parser line: `src/app/config/fileread.cpp:3787`. Lookup is against `JobDataBase[]` array (declared in
`src/app/config/fileread.h:234`). The `lstrcmpi` call is case-insensitive.

Job name strings and their `JOB_CODE_*` bit-mask values (from `src/app/config/fileread.h`):

| Name in file | `JOB_CODE_*` constant | Hex mask | Tier |
|---|---|---|---|
| `Mechanician` | `JOB_CODE_MECHANICIAN` | `0x00000001` | T1 |
| `Fighter` | `JOB_CODE_FIGHTER` | `0x00000002` | T1 |
| `Pikeman` | `JOB_CODE_PIKEMAN` | `0x00000004` | T1 |
| `Archer` | `JOB_CODE_ARCHER` | `0x00000008` | T1 |
| `Knight` | `JOB_CODE_KNIGHT` | `0x00010000` | T1 |
| `Atalanta` | `JOB_CODE_ATALANTA` | `0x00020000` | T1 |
| `Priestess` / `Priest` | `JOB_CODE_PRIEST` | `0x00040000` | T1 |
| `Magician` | `JOB_CODE_MAGICIAN` | `0x00080000` | T1 |

Higher-tier job names (e.g., `Warrior`, `Wizard`, `Paladin`, etc.) are also in `JobDataBase[]` and
are valid `**특화` values, though rare in shipped `.txt` files.

#### `**특화랜덤` — Random job pool

```
**특화랜덤  <JobName> [<JobName> ...]
```

Adds one or more job names to `lpDefItem->dwJobBitCode_Random[]` (max 12 entries, `SPECIAL_JOB_RANDOM_MAX`).
When `CreateDefItem()` fires the 30% random-job branch (`rand()%10 < 3`), it picks one entry at
random from this pool for the live item.

Parser line: `src/app/config/fileread.cpp:3807`.

#### Job-specialisation stat bonuses (`**` lines)

These lines set bonus stats that apply on top of the base values when a job specialisation is
active on a live item.  Each takes `min max` arguments (or just `min` for fixed values via the
standard zero-second-arg convention).

`**LifeRegenRange <min> <max>` is an explicit ASCII, case-sensitive opt-in for a
random job-specialization HP regeneration bonus. `DecodeItemInfo` stores its
two floats in native `sDEF_ITEMINFO::fSpecial_Life_Regen[2]` and places the
minimum in `Item.JobItem.Per_Life_Regen`. When specialization is selected,
`CreateDefItem` samples this range through `GetRandomFloatPos` if the maximum is
nonzero; a missing/zero maximum leaves the fixed minimum. `SetLowerItem` uses
the minimum for a specialized shop baseline. Without specialization the existing
`JobItem` clearing path removes the bonus. It is not base HP regeneration.

The existing Korean HP-regeneration specialization keywords retain their
single-value semantics, including ignoring a second token. They clear the opt-in
range, so the last HP-regeneration keyword wins if both forms occur. Files that
do not use `**LifeRegenRange` acquire no additional random draw or changed bonus.
Authors must supply nonnegative ordered ranges. OA129 and OA144 use this form
for the ranges 3.6–3.8 and 2.6–2.8 respectively.

This range belongs only to the native parsed definition. It does not add fields
to `sITEMINFO`, `sITEM_SPECIAL`, packets or saved items: those retain the single
rolled `JobItem.Per_Life_Regen` value. The dormant `Def_Item.dat` raw-definition
write block in `InitItems` is commented out; active startup parses text files.
Do not interpret native definition layout as a disk or network format.

Base float ranges use the existing tenths sampler `GetRandomFloatPos2`;
specialization float ranges use the hundredths sampler `GetRandomFloatPos`.
Both truncate `(max - min) * scale` to an integer before sampling, so floating
representation can make an exact upper endpoint unreachable. Existing base
definitions sometimes use a `.099` ceiling to retain the displayed upper tenth;
that padding is not appropriate for a specialization maximum published as an
exact value. Neither sampler is changed by registering additional items.

| Key | Alternate | C++ target | Description | Parser line |
|---|---|---|---|---|
| `**흡수력` | — | `lpDefItem->fSpecial_Absorb[0/1]` → `JobItem.Add_fAbsorb` | Bonus absorb rate | `src/app/config/fileread.cpp:3833` |
| `**방어력` | — | `lpDefItem->sSpecial_Defence[0/1]` → `JobItem.Add_Defence` | Bonus defense | `src/app/config/fileread.cpp:3842` |
| `**이동속도` | — | `lpDefItem->fSpecial_fSpeed[0/1]` → `JobItem.Add_fSpeed` | Bonus movement speed | `src/app/config/fileread.cpp:3861` |
| `**블럭율` | — | `lpItem->JobItem.Add_fBlock_Rating` | Bonus block rating (single value, stored directly) | `src/app/config/fileread.cpp:3870` |
| `**공격속도` | — | `lpItem->JobItem.Add_Attack_Speed` | Bonus attack speed (single value) | `src/app/config/fileread.cpp:3876` |
| `**크리티컬` | — | `lpItem->JobItem.Add_Critical_Hit` | Bonus critical hit (single value) | `src/app/config/fileread.cpp:3882` |
| `**사정거리` | — | `lpItem->JobItem.Add_Shooting_Range` | Bonus shooting range (single value) | `src/app/config/fileread.cpp:3888` |
| `**마법숙련도` | — | `lpDefItem->fSpecial_Magic_Mastery[0/1]` → `JobItem.Add_fMagic_Mastery` | Bonus magic mastery | `src/app/config/fileread.cpp:3894` |
| `**기력재생` / `**마나재생` | — | `lpDefItem->fSpecial_Mana_Regen[0/1]` → `JobItem.Per_Mana_Regen` | Bonus mana regen | `src/app/config/fileread.cpp:3949` |
| `**라이프재생` / `**생명력재생` | — | `lpItem->JobItem.Per_Life_Regen` (single value) | Bonus HP regen | `src/app/config/fileread.cpp:3959` |
| `**스테미나재생` / `**근력재생` | — | `lpItem->JobItem.Per_Stamina_Regen` (single value) | Bonus stamina regen | `src/app/config/fileread.cpp:3965` |
| `**기력추가` / `**마나추가` | — | `lpItem->JobItem.Lev_Mana` (single value) | Per-level mana bonus | `src/app/config/fileread.cpp:3911` |
| `**생명력추가` / `**라이프추가` | — | `lpItem->JobItem.Lev_Life` (single value) | Per-level HP bonus | `src/app/config/fileread.cpp:3917` |
| `**명중력` | — | `lpDefItem->Lev_Attack_Rating[0/1]` → `JobItem.Lev_Attack_Rating` | Per-level attack rating bonus. Single value → fixed. `CreateDefItem()` rolls range only if `[1]!=0`. | `src/app/config/fileread.cpp:3923` |
| `**공격력` | — | `lpItem->JobItem.Lev_Damage[0/1]` (two values: min/max per-level bonus) | Per-level damage bonus | `src/app/config/fileread.cpp:3932` |

### Section: Generation Limit (발생제한)

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*발생제한` | `*balsaeng jehhan` | integer | `lpDefItem->sGenDay[0]` | Daily generation limit. `sGenDay[1]` is a runtime counter (not in the file; initialised to 0 by `ZeroMemory` in `InitItems()`). On each monster drop, if `sGenDay[0]>0` and `sGenDay[1]>=sGenDay[0]`, the drop is refused. Otherwise `sGenDay[1]++`. The counter is reset to 0 every day at midnight (`src/server/OnSever.cpp:6301`). Also enforced in Sheltom crafting (`src/server/OnSever.cpp:14744`). This is active, non-dead functionality. | `src/app/config/fileread.cpp:3971` |

### Section: File Chaining (연결파일)

```
*연결파일  "name\2_WA108.zhoon"
```

| Korean Key | Transliteration | Arguments | C++ target | Notes | Parser line |
|---|---|---|---|---|---|
| `*연결파일` | `*yeongyeol pail` | `"<relative path>"` | (n/a — triggers file switch) | Closes the current file handle and opens the named file relative to the OpenItem directory. The parser then continues reading keywords from that new file. Used universally as the last line of every `.txt` file to chain to a `name/*.zhoon` locale file. | `src/app/config/fileread.cpp:3978` |

The chaining mechanism (`GetDirectoryFromFile` + `lstrcat`) strips the filename from the current
path and appends the argument literally, so `*연결파일 "name\BI111.zhoon"` opens
`GameServer\OpenItem\name\BI111.zhoon`.

---

## name/*.zhoon Files

These are minimal text files that supply locale-specific name overrides. They are read as a
continuation of the main `.txt` file due to the `*연결파일` chain. Their only active keywords are
locale overrides:

```
*E_NAME   "Demon Hunter"
*J_NAME   "Extreme Talon"
```

The `.zhoon` extension is arbitrary; these files are plain text in CRLF Windows encoding.
Files without the `.zhoon` extension (e.g., `name/_Uoa106_Amulet of Love`) are simply alternate
names for the same file, likely from an intermediate naming scheme. Their content is identical in
format.

---

## Data Structures

### `sDEF_ITEMINFO` (`src/app/config/fileread.h:65`)

This is the in-memory representation of one parsed `.txt` file. It stores min/max pairs for all
randomisable stats and a pre-built compressed baseline for NPC-sell packet transmission.
Note: `sGenDay[0]` is the limit from the file; `sGenDay[1]` is a runtime counter (not in file).

```cpp
struct sDEF_ITEMINFO {
    sITEMINFO Item;                 // baseline item (CODE, ItemName, fixed stats go here directly)

    short  sDurability[2];          // [0]=min [1]=max
    short  sResistance[8][2];       // [resistance_index][0/1 min/max]
    short  sDamage[4];              // [0]=minMin [1]=minMax [2]=maxMin [3]=maxMax
    short  sAttack_Rating[2];       // [0]=min [1]=max
    short  sDefence[2];             // [0]=min [1]=max
    float  fBlock_Rating[2];        // [0]=min [1]=max
    float  fAbsorb[2];              // [0]=min [1]=max
    float  fSpeed[2];               // [0]=min [1]=max
    int    Increase_Life[2];        // [0]=min [1]=max
    int    Increase_Mana[2];        // [0]=min [1]=max
    int    Increase_Stamina[2];     // [0]=min [1]=max
    float  fMana_Regen[2];          // [0]=min [1]=max
    float  fLife_Regen[2];          // [0]=min [1]=max
    float  fStamina_Regen[2];       // [0]=min [1]=max

    // Specialisation ranges
    short  sSpecial_Defence[2];
    float  fSpecial_Absorb[2];
    float  fSpecial_fSpeed[2];
    float  fSpecial_Magic_Mastery[2];
    float  fSpecial_Life_Regen[2];  // optional **LifeRegenRange, native definition only
    float  fSpecial_Mana_Regen[2];
    int    Lev_Attack_Rating[2];
    DWORD  dwJobBitCode_Random[12]; // random-specialisation job pool (max 12)
    int    JobBitCodeRandomCount;   // # valid entries in dwJobBitCode_Random

    short  sGenDay[2];              // [0]=daily limit (from file), [1]=runtime daily counter (reset daily)

    BYTE  *DefCompressData[sizeof(sITEMINFO)]; // compressed sITEMINFO for NPC-sell packets
    int    DefCompressDataLen;                  // byte length of compressed data
};
```

### `sITEMINFO` (key fields, `src/game/items/sinItem.h:427`)

The live item struct sent across the network and stored in the database. Key fields:

```cpp
struct sITEMINFO {
    DWORD  dwSize;
    sITEM_CREATE ItemHeader;   // dwVersion, dwTime, dwChkSum — integrity stamp
    short  Durability[2];      // [0]=current [1]=max
    DWORD  CODE;               // item type code (sinWA1|sin08 etc.)
    char   ItemName[32];
    int    Weight;
    int    Price;
    int    Index;              // item index (not set by parser)
    int    PotionCount;        // used by client for puzzle/lotto box rendering (NOT set by parser)
    short  Resistance[8];      // elemental resistances (indices 0-7)
    int    Sight;              // sight range (not set by parser)
    short  Damage[2];          // [0]=min [1]=max damage
    int    Shooting_Range;
    int    Attack_Speed;
    int    Attack_Rating;
    int    Critical_Hit;
    float  fAbsorb;
    int    Defence;
    float  fBlock_Rating;
    float  fSpeed;             // movement speed modifier
    int    Potion_Space;       // container capacity (from *보유공간)
    float  fMagic_Mastery;
    float  fMana_Regen;
    float  fLife_Regen;
    float  fStamina_Regen;
    float  fIncrease_Life;
    float  fIncrease_Mana;
    float  fIncrease_Stamina;
    int    Level;              // required level
    int    Strength;           // required strength
    int    Spirit;             // required spirit
    int    Talent;             // required talent
    int    Dexterity;          // required dexterity
    int    Health;             // required health
    short  Mana[2];            // mana restore min/max (potions)
    short  Life[2];            // HP restore min/max (potions)
    short  Stamina[2];         // stamina restore min/max (potions)
    int    Money;              // gold amount (for gold-drop items)
    int    NotUseFlag;         // equip-failed flag
    DWORD  BackUpKey;          // anti-cheat backup key
    DWORD  BackUpChkSum;       // anti-cheat checksum
    short  ScaleBlink[2];      // visual scale for blink effect ([0] set by *유니크색상 6th arg)
    DWORD  UniqueItem;         // non-zero = unique (excluded from random pools)
    short  EffectBlink[2];     // [0]=blink period [1]=checksum (auto-computed)
    short  EffectColor[4];     // color for glow effect: [0]=Blue [1]=Green [2]=Red [3]=Alpha
    DWORD  DispEffect;         // display effect ID
    DWORD  JobCodeMask;        // job specialisation bit-mask (0 = no spec)
    sITEM_SPECIAL JobItem;     // specialisation stat bonuses
    // ... aging, timing fields
};
```

**Critical:** `EffectColor[0]` is **Blue**, `[1]` is **Green**, `[2]` is **Red** — this is the
BGR convention of the 3D engine (`SMC_B=0`, `SMC_G=1`, `SMC_R=2` in `smType.h` (removed; now `src/core/GameUnits.h`)).
The parser source comments (`//R //G //B` at lines 3453-3457) are **mislabeled** — the in-file
comment (`// B G R 투명도 반복시간`) is the correct description.

### `sITEM_SPECIAL` (`src/game/items/sinItem.h:398`)

Bonus stats applied when `JobCodeMask != 0`:

```cpp
struct sITEM_SPECIAL {
    float  Add_fAbsorb;
    int    Add_Defence;
    float  Add_fSpeed;
    float  Add_fBlock_Rating;
    int    Add_Attack_Speed;
    int    Add_Critical_Hit;
    int    Add_Shooting_Range;
    float  Add_fMagic_Mastery;
    short  Add_Resistance[8];
    short  Lev_Attack_Resistance[8];
    int    Lev_Mana;
    int    Lev_Life;
    int    Lev_Attack_Rating;
    short  Lev_Damage[2];
    float  Per_Mana_Regen;
    float  Per_Life_Regen;
    float  Per_Stamina_Regen;
    DWORD  dwTemp[32];
};
```

---

## Control / Data Flow

### Server Startup: `InitItems()`

`src/server/OnSever.cpp:1813`

```
InitItems()
  for each *.txt in GameServer\OpenItem\:
    DecodeItemInfo( path, &DefaultItems[n] )        // parse file into sDEF_ITEMINFO
    copy to DefItem
    SetLowerItem( &DefItem )                         // set baseline to minimum values
    zero BackUpKey/BackUpChkSum/dwCreateTime
    EecodeCompress( &DefItem.Item, DefCompressData ) // build NPC-sell compressed packet
    DefaultItemCount++
    if DefaultItemCount >= DEF_ITEM_MAX: break
```

`DefaultItems` is a heap-allocated array of 2000 `sDEF_ITEMINFO` elements (declared in
`src/server/OnSever.cpp` as a global).  Files are discovered via `FindFirstFile`/`FindNextFile`
(Win32 API) in undefined directory order.  The search pattern is `GameServer\OpenItem\*.txt` —
subdirectories (including `name/`) are skipped.

Note: The `ZeroMemory` of `sDEF_ITEMINFO` in `DecodeItemInfo()` initialises `sGenDay[1]` to 0 on
first load. The runtime counter in `sGenDay[1]` lives in this in-memory struct and is never
persisted to disk.

### Item Creation: `CreateDefItem()`

`src/app/config/fileread.cpp:5615`

```
CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode, int ItemNormam )
  memcpy( lpItem, &lpDefItem->Item )        // copy baseline
  randomise Durability (max then current = rand[max/2..max])
  randomise each Resistance[0..7]
  randomise Damage[0] from sDamage[0..1], Damage[1] from sDamage[2..3]
  randomise Attack_Rating
  randomise fAbsorb
  randomise Defence
  randomise fBlock_Rating
  randomise fSpeed
  randomise fMana_Regen / fLife_Regen / fStamina_Regen
  randomise fIncrease_Life / _Mana / _Stamina
  --- job specialisation roll ---
  if SpJobCode >= 100: extract tempJobCode = SpJobCode-100, SpJobCode=0
  roll rand()%10:
    <= 3 (40%) OR SpJobCode forced: apply specialisation
      roll rand()%10 again:
        < 3 (30%) AND random-pool exists: pick random job from dwJobBitCode_Random[]
          (if tempJobCode set: exclude that specific job from random selection)
        else: keep JobCodeMask from baseline (fixed spec from **특화)
      SpJobCode > 0: forced to specific job
      apply sSpecialRevision[] stat requirement adjustments
      price += price*20% (src/app/config/fileread.cpp:5819)
      roll JobItem.Add_* fields from fSpecial_* ranges
      roll JobItem.Lev_Attack_Rating from Lev_Attack_Rating range
    > 3 (60%): clear JobCodeMask, zero JobItem
  if !JobCodeMask: ZeroMemory(JobItem)
  ReformItem( lpItem )                      // stamp anti-cheat header (SERVER only)
```

`Random_NormalMode` (static int, `src/app/config/fileread.cpp:5560`) controls distribution:
- `ItemNormam == 0` (default): uniform distribution in `[min, max]`
- `ItemNormam == 1`: "normal" distribution — inner 50% of range via `GetRandomPos_Normal()`

`NotItemSpecial` global (`src/app/config/fileread.h:240`): when non-zero, forces `cnt=100` (skips
specialisation), then clears itself. Used for admin commands to generate plain non-spec items.

### Job Specialisation Requirement Revision: `sSpecialRevision[]`

`src/app/config/fileread.cpp:5602`

When a job specialisation fires, the item's stat requirements are adjusted by a percentage.
Negative percentages make the item easier to equip for that job.

```cpp
sSPECIAL_REVISION sSpecialRevision[8] = {
 // Job             Level  Strength   Spirit  Talent  Dexterity  Health
 { JOB_CODE_MECHANICIAN, 0,0,  5,15,  -20,-10, 0,0,   -25,-15,   0,0 },
 { JOB_CODE_FIGHTER,     0,0, 10,15,  -20,-15, 0,0,   -20,-15,   0,0 },
 { JOB_CODE_PIKEMAN,     0,0, 10,15,  -20,-15, 0,0,   -25,-15,   0,0 },
 { JOB_CODE_ARCHER,      0,0,-25,-15, -20,-10, 0,0,    15,25,    0,0 },
 { JOB_CODE_KNIGHT,      0,0,  5,15,  -15,-10, 5,10,  -25,-15,   0,0 },
 { JOB_CODE_ATALANTA,    0,0,-20,-15, -20,-10, 0,0,    15,25,    0,0 },
 { JOB_CODE_PRIEST,      0,0,-25,-20,  15, 20,-15,-10, -20,-15,  0,0 },
 { JOB_CODE_MAGICIAN,    0,0,-25,-20,  15, 25,-15,-10, -20,-15,  0,0 },
};
```

Adjustment formula: `Revision = (baseValue * randomInRange%) / 100; value += Revision;`
The revision only applies to a stat if both the base stat and the revision percentage are non-zero.

### Perfect Items: `CreatePerfectItem()` and `/@get_perf`

A "perfect" item (the players' "perf") is one whose every rolled attribute holds the best
value its definition can roll. `CreatePerfectItem(lpItem, lpDefItem, SpJobCode)`
(`src/app/config/fileread.cpp`) creates the item through `CreateDefItem` with the spec forced
(job code 1–8) or suppressed (`0`, via `NotItemSpecial`), then sets:

- the top roll of every range: durability (both current and maximum), resistances, both
  damage ranges, attack rating, defence, absorption, block, speed, regenerations and
  life/mana/stamina increases; with a spec, spec absorption, defence, speed, magic mastery
  and life/mana regeneration;
- the lowest requirement revision of the spec (`sSpecialRevision[].sX[0]`) and the smallest
  spec attack rating divisor (`**명중력`, LV/x).

"Top roll" mirrors the roll helpers: float ranges stop at the last 0.01 (`GetRandomFloatPos`)
or 0.1 (`GetRandomFloatPos2`) step, and a reversed integer range (minimum above maximum)
rolls `Min + |Max + 1 - Min| - 1` because `rand() % sb` keeps the dividend's sign. Fixed
values (critical, range, attack speed, spec attack power LV/x, spec critical) are copied.
The item is then reformed (`ReformItem`), so it authenticates like any rolled item. It returns
FALSE when the spec is neither the item's fixed spec nor in its random pool.

The GM command `/@get_perf <item code> [spec]` (`RecvCommand`, AdminMode 4, checked before
`/@get` because `rsCompString` matches prefixes) drops the perfect item at the GM's feet, like
`/@get`. The spec is a class name of any tier (`Archer`, `Sagittarion`), the abbreviations
`MS FS PS AS KS ATA PRS MG`, a job code `1`–`8`, or `none`/omitted for no spec. Unique items are
excluded, as for `/@get`. Example: `/@get_perf WS133 AS` gives the Verthex Bow 203-226,
attack rating 273, durability 190/190, Archer spec LV/1, Strength 63 and Agility 272.
`perfect-items-server` checks every fixture item with each spec against random rolls and
this bow's values.

### Daily Generation Limit: `sGenDay` Enforcement

`src/server/OnSever.cpp:3039` (monster drop path) and `src/server/OnSever.cpp:14744` (crafting path)

```
if ( DefaultItems[cnt2].sGenDay[0] > 0 ) {
    if ( DefaultItems[cnt2].sGenDay[0] <= DefaultItems[cnt2].sGenDay[1] ) {
        return FALSE;  // limit reached, refuse drop
    }
    DefaultItems[cnt2].sGenDay[1]++;  // increment daily counter
}
```

Daily reset at `src/server/OnSever.cpp:6297` (called in server time loop when `wDay` changes):
```
for each DefaultItems[]: if sGenDay[0]: sGenDay[1] = 0;
```

### NPC Selling: Compressed Baseline

`src/server/OnSever.cpp:1858`

After `DecodeItemInfo()`, `InitItems()` calls `SetLowerItem()` on a copy to produce a
minimum-stat version, then compresses it with `EecodeCompress()` (a run-length / XOR codec
in `src/game/world/playsub.cpp`). The compressed bytes are stored in `DefCompressData[]` and sent to the
client to display NPC shop inventory without transmitting full `sITEMINFO` structs every time.

### Monster Drops: `srGetMonsterItem()` / `srSetItemFromCode()`

`src/server/OnSever.cpp:2272` / `2085`

Drop logic (from monster `.inf` files) resolves an item code string or `DWORD` CODE.
`srSetItemFromCode()` scans `DefaultItems[]` for a matching `CODE` with `UniqueItem == 0`, then
calls `CreateDefItem()`.  Unique items (those with `*유니크` set) are never selected by this
path; they can only be generated through explicit GM commands or special event code.

---

## Non-obvious Conventions and Gotchas

1. **`*Name` is not parsed.** The `*Name "Demon Hunter"` line seen in every file is a
   human-readable comment that the parser never reads. `*이름` is the actual name keyword.
   Locale-specific name variants come from `*X_NAME` keys (applied via chained `.zhoon` files).

2. **Empty argument = zero / no-op.** When a keyword line has no arguments (e.g., `*공격력`
   alone on a line), `GetWord()` returns an empty string, `atoi("")` returns 0, and the stat
   is simply not set. This is the standard idiom for "this item type does not have this stat."

3. **Two-value range fields.** Most stat fields take `min max`. When `max == 0` (and the field
   is interpreted as a range), `CreateDefItem()` treats the single value as fixed and skips
   randomisation. This means `*명중력 110 110` is "fixed at 110", while `*명중력 110 120` rolls
   uniformly in [110, 120]. A single-value `**명중력 1` also works correctly (second arg = 0
   triggers the fixed-value branch in `CreateDefItem()`).

4. **`*공격력` takes four values, not two.** Format is `minDmg1 maxDmg1 minDmg2 maxDmg2`.
   The first pair is the range for the minimum-damage roll, the second pair for the max-damage
   roll. All four are required; a missing pair is treated as 0.

5. **`*유니크색상` field order is Blue, Green, Red, Alpha, Blink (BGR not RGB).** The
   3D engine uses `SMC_B=0, SMC_G=1, SMC_R=2` (`smType.h` (removed; now `src/core/GameUnits.h`)), and
   `EffectColor[]` is `memcpy`'d directly to `sColors[]` at rendering. Therefore:
   - `EffectColor[0]` = **Blue** (first file value)
   - `EffectColor[1]` = **Green** (second file value)
   - `EffectColor[2]` = **Red** (third file value)
   - `EffectColor[3]` = Alpha (fourth value)
   - `EffectBlink[0]` = Blink period (fifth value)
   
   The parser source comments `//R //G //B` at `src/app/config/fileread.cpp:3453-3457` are **backwards** and
   wrong. The in-file data comment `// B G R 투명도 반복시간` is the correct description.

6. **`**특화` overwrites, does not accumulate.** The parser loops over job name tokens but
   uses `=` not `|=` when setting `JobCodeMask` (`src/app/config/fileread.cpp:3796`), so only the last
   job name on the line takes effect. Multiple classes cannot share a fixed specialisation
   through `**특화`. Use `**특화랜덤` for multi-class pools.

7. **`*연결파일` terminates the current file.** The parser closes the file handle and re-opens
   the chained file immediately (`src/app/config/fileread.cpp:3985`). Keywords in the `.zhoon` file
   continue to be parsed exactly as if they were in the main file. Any `*이름` in a `.zhoon`
   file would overwrite the primary name.

8. **`DEF_ITEM_MAX = 2000`** (`src/Server/OnSever.cpp`). The loader counts decodable
   registered definitions, including multiple variants of one CODE, not merely
   distinct catalogue entries. It stops silently when this capacity is reached
   (`if (DefaultItemCount >= DEF_ITEM_MAX) break;`). Content integration tests
   must compare the loaded count against all decodable registered files; checking
   only a set of CODEs can miss a truncated variant. This capacity does not alter
   `MAX_ITEM`, item identity, variant selection order or serialized item layout.

9. **File discovery order is undefined.** `FindFirstFile`/`FindNextFile` returns files in
   file-system order (typically alphabetical on NTFS, but not guaranteed). Code that searches
   `DefaultItems[]` by CODE accepts the first matching entry with `UniqueItem == 0`, so
   duplicate CODE files (both `WA108.txt` and `2_WA108.txt` share code `WA108` / `sinWA1|sin08`)
   are differentiated by the `UniqueItem` flag: the regular file has no `*유니크`, the named
   variant sets `*유니크`.

10. **Anti-cheat stamp `ReformItem()` is server-only.** `ReformItem()` at `src/game/world/playsub.cpp:4126`
    is guarded `#ifdef _W_SERVER`. Calling `CreateDefItem()` from the client (if ever done) would
    produce an item with no valid integrity stamp.

11. **`NotItemSpecial` global bypass.** `src/app/config/fileread.h:240`. When the extern
    `int NotItemSpecial` is non-zero, the specialisation roll is bypassed and `cnt` is forced
    to 100 (>3), so no job spec applies. The variable is cleared after use. This is an admin
    override mechanism for generating plain non-special items.

12. **Korean key aliases.** Several keys have older Korean names that co-exist as aliases
    recognised by `||` OR chains in the parser:
    - `*마나재생` == `*기력재생` (mana regen)
    - `*라이프재생` == `*생명력재생` (HP regen)
    - `*스테미나재생` == `*근력재생` (stamina regen)
    - `*마나추가` == `*기력추가` (max mana increase)
    - `*라이프추가` == `*생명력추가` (max HP increase)
    - `*스테미나추가` == `*근력추가` (max stamina increase)
    - `*마나상승` == `*기력상승` (potion mana restore)
    - `*라이프상승` == `*생명력상승` (potion HP restore)
    - `*스테미너상승` == `*근력상승` (potion stamina restore)

13. **`*최대수량` does not exist in the parser.** There is no such keyword in `DecodeItemInfo()`.
    Stack/count capacity is set via `*보유공간` → `Potion_Space`. The `PotionCount` field in
    `sITEMINFO` is populated by the client-side `sItem[]` array for puzzle/lotto box display
    logic; it is never written by the item-file parser.

14. **`B1160.txt` filename typo.** This single file has code `BI160` inside (a Battle Item).
    The `B1` prefix in the filename is a content-author error; all other BI-category files
    use the `BI` prefix correctly.

---

## Annotated Example: `AAWC120_Extreme Talon.txt`

```
*이름      "익스트림스트 탈론"     // Korean name (overwritten by E_NAME from .zhoon)
*Name      "Extreme Talon"         // NOT PARSED — human comment only
*코드      "WC120"                 // resolves to sinWC1|sin20 (Claw tier 20)
*유니크         // (value absent) → UniqueItem = TRUE (1)
//*유니크색상 B  G   R   Alpha  Blink
*유니크색상  50  100  255  0  9  // Blue=50, Green=100, Red=255, Alpha=0, Blink=9

*내구력    150 150      // fixed 150 durability (both values same → no range)
*무게      50
*가격      1800000

*생체 .. *바람   // (all blank = no elemental resistance)

*공격력    150 150  170 170   // damage: fixed min=150, fixed max=170
*공격속도  9
*명중력    200 200            // fixed attack rating 200
*크리티컬  30

*방어력    365 365            // fixed defense 365
*블럭율    20  20             // fixed block rate 20

*레벨      100               // level 100 required

**특화 Mechanician             // fixed spec: Mechanician only
**공격력   7  7               // JobItem.Lev_Damage = [7,7] (fixed at 7)
**명중력   1                  // Lev_Attack_Rating[0]=1, [1]=0 → fixed at 1 (not range)
**크리티컬 3                  // JobItem.Add_Critical_Hit = 3

*연결파일  "name\_Uo_Extreme Talon.zhoon"   // chain to locale file
```

---

## Annotated Example: `2_WA108.txt` (Named weapon)

```
*이름    "악마 사냥꾼"           // Korean: "Demon Hunter"
*Name    "Demon Hunter"          // NOT PARSED
*코드    "WA108"                 // sinWA1|sin08 (Axe tier 8)
*유니크  2                       // UniqueItem=2 (truthy; excluded from regular drop pool)
*이펙트설정  1                   // display effect ID 1

*내구력  100 100                 // fixed 100
*무게    28
*가격    30000

// (all elemental resistances blank)

*공격력  21 21  30 30            // damage: fixed min=21, fixed max=30
*공격속도  8
*명중력  110 110                 // fixed 110
*크리티컬  10

*블럭율  5 5                     // fixed block rate 5

*레벨    40

// (job spec lines commented out in this file — no spec applied)

*연결파일  "name\2_WA108.zhoon"
```

The corresponding `name\2_WA108.zhoon`:
```
*E_NAME  "Demon Hunter"
```

---

## Connections to Other Domains

- **`docs/gameplay/items.md`**: Documents `sITEMINFO`, `sITEM`, `sItem[]`, item CODEs, aging,
  crafting, and the `CheckItemForm()` anti-cheat subsystem. Start there for the full item
  lifecycle. This document focuses narrowly on the `.txt` file format and how the parser fills
  `sDEF_ITEMINFO`.

- **Drop tables (`*.zhoon` monster files)**: Monsters reference items by their `sItem.LastCategory`
  string (e.g., `"WA108"`) or by `CODE`. The drop system in `src/app/config/fileread.cpp` (function
  `smCharDecode`, around line 3000) reads monster files; the item code it stores is later
  resolved against `DefaultItems[]` via `srGetMonsterItem()`.

- **NPC shop (`*.npc` files)**: NPC definitions embed item code strings that are resolved in
  `srLinkNpcItem()` (`src/server/OnSever.cpp:2155`) to pointers into `DefaultItems[]`. The
  compressed baseline (`DefCompressData`) from `InitItems()` is then transmitted to the client.

- **`src/game/items/sinCraftItem_Server.h`**: Sheltom crafting recipes reference item `CODE` values
  that must match entries in `DefaultItems[]`. The `sGenDay` daily-limit check also applies to
  crafted items (`src/server/OnSever.cpp:14744`).

- **`src/game/items/sinMakeItem.h`**: "Make Item" recipes reference `sinMA1`/`sinMA2` codes which
  also require corresponding `OpenItem/*.txt` files to be present.

- **`smType.h` (removed; now `src/core/GameUnits.h`)**: Defines `SMC_B=0`, `SMC_G=1`, `SMC_R=2` — the color channel
  index convention that determines the real meaning of `EffectColor[0..2]` (BGR order).

- **`src/server/OnSever.cpp:5819`** (actually `src/app/config/fileread.cpp:5819`): Job-spec price bonus:
  items with active `JobCodeMask` have their `Price` field increased by 20% at creation time.
