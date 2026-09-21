# Items & Inventory System

## Purpose

The item system manages every in-game object a player can possess: weapons, armour, accessories, potions, event items, and currency. Items are defined by `sITEMINFO` structs whose fields are sourced at server startup from text files under `bin/Server/GameServer/OpenItem/`. Each live `sITEMINFO` carries a dual-layer cryptographic integrity code (`ItemHeader.dwChkSum` and `ItemHeader.dwTime`) computed by `ReformItem()` on the server and verified by `CheckItemForm()` / `CheckMixItem()`. The client inventory is managed by `cINVENTORY` (src/game/items/sinInvenTory.h/.cpp) and the shared item catalogue is assembled into `sItem[MAX_ITEM]` by `src/game/items/ItemCatalog.cpp` from type-specific definitions. Enchanting (called "aging") and crafting ("mix item") each modify `sITEMINFO` in-place and then re-authenticate the item.

---

## Key Files

| Path | Role |
|------|------|
| `src/client/sinbaram/sinItem.h` | `sITEMINFO`, `sITEM`, `sITEM_CREATE`, `sITEM_SPECIAL`, `cITEM` class, all `sinWA1`/`sinDA1`/… category constants, `INVENTORY_POS_*` equip-slot masks, `ITEM_KIND_*` and `ITEM_CLASS_*` defines |
| `src/game/items/sinItem.cpp` | `cITEM` methods (render, tooltip, equip validation), `sinShowItemInfoFlag`, not-sell/not-drop/not-equip lists |
| `src/game/items/ItemCatalog.cpp/.h` | Shared catalogue assembly, `sItem[MAX_ITEM]` storage, generated indices, numeric/string lookup and the `GetSinItemNumFromCode` compatibility entry point |
| `src/game/items/ItemDefinition.h`, `ItemRegistry.h` | Compact immutable metadata and the bounded, allocation-free identity index; neither is a disk or wire format |
| `src/game/items/<type>/<type>.cpp/.h` | Type-specific definitions and read-only views: armors, robes, axes, claws, hammers, staffs, spears, bows, swords, javelins, boots, gloves, shields, amulets, bracelets, orbs, rings, sheltoms, forces, potions, cores, quests, events, materials, crystals, premium, runes, recipes and currency |
| `src/client/sinbaram/sinInvenTory.h` | `cINVENTORY` class declaration, `sINVENTORY` slot struct, inventory limits and UI constants |
| `src/client/sinbaram/sinInvenTory.cpp` | Client inventory logic: auto-place, equip, pick-up, sell, repair, potion use, ForceOrb use, weight check |
| `src/shared/fileread.h` | `sDEF_ITEMINFO` (min/max ranges for randomised stats), `DecodeItemInfo()`, `CreateDefItem()`, `SetLowerItem()`, `GetRandomPos()`, job code defines |
| `src/shared/fileread.cpp` | `DecodeItemInfo()` — full OpenItem `.txt` parser (lines 3327–3999); `CreateDefItem()` — rolls random stats from ranges and applies job specialisation; `SetLowerItem()` — sets stats to minimum values |
| `src/shared/playsub.cpp` | `ReformItem()` (line 4126), `CheckItemForm()` (lines 4211 server / 4260 client), `GetRefromItemCode()` (line 3768), `rsGetItemForm_Server()` (line 3908), `rsReformItem_Server()` (line 3943), `ReformMixItem()` / `CheckMixItem()` (lines 4445–4466), `GetMixItemForm()` (line 4414), `CompareItems()` (line 3973) |
| `src/shared/ItemForm.h` | Language-keyed constants (`ITEM_FORM_ADD1/ADD2/MULT/START_MASK/CODE_MASK/CODE_SHIFT`) for `_NEW_ITEM_FORMCODE2` variant — used by `rsGetRefromItemCode2()`. The active code is included by `#ifdef _NEW_ITEM_FORMCODE3 #include "ItemForm2.h" #else #include "ItemForm.h" #endif` at `src/shared/playsub.cpp:3901` |
| `src/shared/ItemForm2.h` | Updated revision of the same constants — included when `_NEW_ITEM_FORMCODE3` is defined (replaces ItemForm.h). Contains `rsGetRefromItemCode2()` and `rsGetItem_ServerForm()` |
| `src/shared/NetType.h` | Enables `_NEW_ITEM_FORMCODE_`, `_NEW_ITEM_FORMCODE2`, `_NEW_ITEM_FORMCODE3` (all three currently active) |
| `src/client/sinbaram/sinSubMain.cpp` | `sinSetAgingItemIncreState()` (line 2805) — applies one aging tier's stat increments; helpers `sinSetDamageAging` (2736), `sinSetDefenseAging`, `sinSetAttackRateAging`, `sinSetAbsorbAging`, `sinSetCriticalAging`, `sinSetBlockRateAging`, `sinSetDurabilityAging` (2724) |
| `src/client/sinbaram/sinTrade.h` | `sCRAFTITEM_SERVER`, `sAGINGITEM`, `sAGINGITEM_INFO`, `sMIXTURE_RESET_ITEM_SERVER`, `cAGING` class, `MAX_AGING` (20) |
| `src/client/sinbaram/sinCraftItem_Server.h` | Static table of all sheltom-craft recipes — each entry encodes which item categories accept the sheltom, which stat is boosted, and by how much |
| `src/client/sinbaram/sinMakeItem.h` | "Make Item" recipe table: maps `sinMA1/sinMA2` ingredient combos to quest-item output codes |
| `src/client/sinbaram/sinWingItem.h` | Wing-quest recipe table: pairs of Wing-parts and gold costs that produce the next wing tier |
| `src/server/OnSever.cpp` | `rsRecvAgingItem()` (line 13178), `SetAgingItem()` (line 36245), `SendOpenMixItem()` (line 12685), `SendOpenAgingItem()` (line 12947); server-side item delivery (`rsAddInvenItem`), deletion (`rsDeleteInvenItem`), verification calls |
| `src/shared/record.cpp` | Save/load of player item data to/from the database; `ReformItem()` called on every loaded item to refresh authentication codes |
| `src/shared/netplay.cpp` | Client-side packet dispatcher handling `smTRANSCODE_PLAYITEM`, `smTRANSCODE_PUTITEM`, `smTRANSCODE_GETITEM`, `smTRANSCODE_DELITEM`, `smTRANSCODE_CRAFTITEM`, `smTRANSCODE_AGINGITEM`, etc. |
| `src/shared/smPacket.h` | `TRANS_ITEMINFO` (line 2033), `TRANS_ITEM_CODE`, `TRANS_ITEMINFO_GROUP`, packet structs; all `smTRANSCODE_*ITEM*` opcode constants |
| `src/shared/playmain.h` | `sinITEM_MASK1 = 0xFF000000`, `sinITEM_MASK2 = 0xFFFF0000`, `sinITEM_MASK3 = 0x0000FFFF` (these are defined here, NOT in sinItem.h) |
| `bin/Server/GameServer/OpenItem/*.txt` | One text file per item (EUC-KR encoded); ground-truth stat definitions. ~984 files. |

---

## Shared catalogue ownership, indices and lookup

The catalogue has three distinct identifiers:

| Identifier | Meaning | Stability |
| --- | --- | --- |
| `ItemDefinition::code` / `sITEMINFO::CODE` | Numeric identity, normally a category mask OR a `sinNN` constant | Preserve for existing saved items, gameplay comparisons and data references |
| `ItemDefinition::category` / `sITEM::LastCategory` | ASCII content code, for example `DA125`; resolved from OpenItem `*코드` | Preserve the association with the numeric identity; lookup folds ASCII A–Z only |
| Index into `sItem[]` | Dense zero-based position assigned by catalogue assembly | Derived, not an authored identifier; may change when definitions/categories are inserted or reordered |

Each type owns a `constexpr ItemDefinition[]` in its implementation file. Its
header exposes a `Get<Type>() noexcept` function returning a non-owning
`CatalogView` (pointer and count). There are no explicit sequence numbers in
definitions and no per-item registration macros, static registrar objects or
filesystem-discovery ordering. The provider list in `ItemCatalog.cpp` specifies
category order; entries within each provider retain declaration order.
`PRISTON_ITEM_CATALOG_SOURCES` in `cmake/GameSources.cmake` assigns the same
implementation units to both executable roles.

`ItemDefinition` contains only the initialized catalogue prefix: 32-bit CODE;
32-byte name; 16-byte content code; integer width/height in pixels (usually
`ITEMSIZE=22` times grid dimensions); 64-byte image directory; 32-bit item class;
64-byte drop-model stem; 32-bit equip-position mask; integer sound index; and
integer weapon class, defaulting to zero when omitted. Arrays must contain a
NUL terminator. These are native C++ metadata fields, not packed records.
Do not serialize their native layout or pointers.

`ItemRegistry<Capacity>` builds a contiguous pointer index over immutable
definitions. Two independent open-addressed tables resolve CODE and content
code. Each table has the next power-of-two bucket count at least
`2 * Capacity`, uses linear probing, and stores a 16-bit index plus one
(zero means empty). Numeric codes use an integer mixing hash; content codes
use FNV-1a over ASCII-case-folded bytes. Full identities are compared after
hashing, so collisions do not alias items. There is no allocation, rehash,
deletion or tombstone during lookup. Expected lookup cost is O(1), with a
bounded linear-probe worst case; this is not a worst-case constant-time claim.
At `MAX_ITEM=1300`, the two tables contain 4,096 buckets each and occupy
16 KiB together, plus the definition-pointer array.

Registry construction rejects zero CODE, empty or unterminated content codes,
unterminated metadata strings, duplicate numeric IDs, duplicate content codes
(including case-only differences), missing view storage and capacity overflow.
A failed build clears the registry. Empty views are valid. Capacity must fit
the signed 16-bit actor-equipment protocol. Definition arrays must outlive the
registry. The shared registry is constructed once as a function-local static;
subsequent access is const. Invalid production definitions print a diagnostic
and abort initialization instead of exposing a partially valid catalogue.

`BuildItemCatalog(destination, capacity)` copies metadata into fresh
zero-initialized `sITEM` storage. It first checks capacity and rejects any
occupied CODE slot before writing. The unused tail remains untouched.
It does not initialize inventory flags, surfaces, coordinates, item instances
or random stats. Production `sItem[MAX_ITEM]` is zero-initialized and populated
before the executable entry point. `cITEM::Init` subsequently prepares the
client-side resources and embedded instance CODE fields; it does not register
new definitions. Never rebuild over live catalogue entries holding surfaces.

`FindItemIndex(uint32_t)` and `FindItemIndex(string_view)` return a generated
index or `-1`. Zero, unknown numeric IDs, empty strings and strings too long
for the 16-byte content-code field are rejected. `GetSinItemNumFromCode`
delegates to the numeric lookup; zero no longer resolves to an unused tail
slot. `DecodeItemInfo` uses the shared string lookup and then obtains the CODE
from `sItem[index]`. The registry contains definitions only, not the mutable
server `DefaultItems` stat records.

### Deployment and persistence boundary

Deploy client and server built from the same catalogue together. Actor state
currently transmits `short wStickItems[4]` in `smPLAYBUFF`
(`src/network/protocol/smPacket.h`); body/right-hand/left-hand values include
catalogue indices, with negative sentinel values for absent equipment.
`SetChrItem` and `smCHAR::SetTool` derive these indices from CODE, and remote
appearance code resolves them through the local catalogue. Reordering is
therefore incompatible with an older connected client even if its item CODE
constants match. There is no catalogue negotiation or automatic mixed-version
translation in this API.

Player INX weapon filters are a separate source of catalogue references.
`BindAnimationItems` resolves the supplied asset's weapon ordering into current
`sItem` indices when reading the model, before the animation selector uses it.
Neither sharing the catalogue between roles nor preserving numeric item CODEs
alone is enough to interpret an imported asset's positions. See the
[player weapon-reference binding](../data/inx-and-model-index-format.md#player-weapon-reference-binding)
for layout identification, unavailable-item behavior and the unchanged writer.

Saved item identity remains `sITEMINFO::CODE`, with instance authentication,
stats, inventory slot and equip position retained separately. Do not confuse
`sITEMINFO::Index` (also used for shop/inventory slot bookkeeping) with the
generated catalogue index. This organization does not renumber existing CODEs
or change the save serializer. The numeric checksum comparison inside
`cITEM::CheckItemTable` is commented out; its old literal is not an active
catalogue-order compatibility guarantee.

### Extending a category

Add metadata to the appropriate type implementation without an index field.
The next assembly derives the count and all indices automatically. Keep CODE
and content-code uniqueness, update OpenItem definitions independently, verify
image/drop/equipped-model resources, and deploy both roles together. A new type
also needs a provider in the assembly list and CMake source membership.
The `item-catalog-Client` and `item-catalog-Server` tests exercise the actual
providers, metadata preservation independent of order, identity lookups,
20-entry growth, reordered views, collisions through populated tables,
duplicates, string bounds and capacity/failure behavior.

## Armor identities, appearance and content requirements

`src/game/items/armors/armors.cpp` registers ordinary body armor and existing
costumes. Robes remain in `robes/robes.cpp`. A content label beginning with
`DA3` is **not** a new numeric equipment family: these armor items use `sinDA1`
and `INVENTORY_POS_ARMOR`, with the existing class restrictions, inventory
footprint (3 by 4 cells), armor sound and generation/persistence mechanisms.

| Content code | Numeric CODE expression | Numeric CODE | English name | Equipped body asset number |
| --- | --- | --- | --- | --- |
| DA126 | `sinDA1 \| sin26` | `0x02012A00` | Magic Armor | 025 |
| DA127 | `sinDA1 \| sin27` | `0x02012B00` | Cronus Armor | 026 |
| DA128 | `sinDA1 \| sin28` | `0x02012C00` | Mythology Armor | 027 |
| DA129 | `sinDA1 \| sin29` | `0x02012D00` | Deadly Armor | 028 |
| DA301 | `sinDA1 \| sin30` | `0x02012E00` | Flame Armor | 029 |
| DA302 | `sinDA1 \| sin56` | `0x02014800` | Verus Armor | 030 |
| DA303 | `sinDA1 \| sin57` | `0x02014900` | Abyssal Armor | 031 |
| DA304 | `sinDA1 \| sin58` | `0x02014A00` | Verthex Armor | 032 |

These are stable identities, not manually assigned catalogue indices. Slots
`sin31` through `sin55` retain their existing costume identities. Adding an
ordinary item must not reuse one of those slots or inherit its gender, expiry,
trade or costume behavior. The class-specific equipped model number is an
explicit asset mapping; it is neither the catalogue index nor the numeric
item ordinal. Existing armor/robe/costume appearance mappings remain unchanged.

`ArmorAppearance` in `armors/ArmorAppearance.h` carries `legacySlot` and
`assetNumber`. A zero `assetNumber` selects the existing class/costume tables;
a nonzero value selects the explicitly mapped body tier. The structure is
runtime-only and is not serialized. `ResolveArmorAppearance(CODE)` checks the
eight explicit mappings first, then applies the original ordinal mapping to
existing armor/robes (`ordinal > 25 ? ordinal - 17 : ordinal`); other families
resolve to the default appearance. `FormatArmorAsset` writes a bounded bare
filename, rejects jobs outside 1–8 and asset numbers outside 25–32, and clears
the output on a too-small buffer. Neither function allocates memory.

Both local `SetChrItem` and remote `SetChrArmor` use this resolver. The shared
path builder in `ActorAppearance.cpp` prepends `char\\tmABCD\\` and validates the
actor job. Remote catalogue indices must be in bounds, occupied and refer to
body equipment before dereferencing their metadata. Negative body sentinels
select the default appearance. `SetPlayerArmor(appearance, force)` suppresses
duplicate requests unless forced; loading/headless actors still reject changes.
`PlayerArmor` stores the typed last-requested appearance, not an item index.
The big-head expiration path forces a refresh without corrupting that cache.
The zero-CODE path of `sinSetCharItem` also forces a default-body refresh, even
if the cached appearance is already default. It is distinct from an ordinary
duplicate request and writes the unequipped body sentinel `-2`.
The model-loader queue and `PatLoading` lifetime remain unchanged.
`CreateLoaderThread()` currently completes the queued request synchronously;
`AddLoaderPattern()` reports its result. The appearance setters still report
request acceptance rather than forwarding a failed model-load result.

DA122 (`sinDA1 | sin22`, Dragon Armor) currently selects table slot 22, which
names the basic body (`mA001.ini` for Knight, corresponding class prefix for
the other rows), in both ordinary and comic tables. It has no distinct equipped
body mapping in this catalogue. Its item identity, server attributes and drop
model are separate from that unresolved equipped appearance. Do not infer a
replacement body from the item number: for example, slot 23/DA123 already uses
body asset 022.

For body tiers 025–032, the numeric actor jobs 1–8 use prefixes
`B`, `A`, `D`, `C`, `mB`, `mA`, `mD`, `mC`, respectively. This order is different
from the specialization **bit masks** in OpenItem. The ordinary body assets
also serve the existing comic/big-head mode, as they do for preceding ordinary
armor tiers. Magician/Priestess remain unable to equip `sinDA1` in normal
gameplay; having their model files does not relax equipment restrictions.

### Server balance and set-bonus boundary

Base armor balance follows the standard-server entries in the
[Priston armor reference](https://wiki.priston.com.br/index.php/ARMADURAS), not
the separately labelled Cronus-server variants. Names are English in the
catalogue and through parsed `*E_NAME` overrides. Existing regional aliases
remain independent. The OpenItem `*Name` token is informational and does not
set the runtime name.

| Content code | Level | Strength | Talent | Defense | Base absorption | Specialization defense | Specialization absorption shown at one decimal |
| --- | --- | --- | --- | --- | --- | --- | --- |
| DA126 | 103 | 224 | 90 | 470–490 | 29.1–29.4 | 54–66 | 1.5–1.8 |
| DA127 | 108 | 232 | 90 | 500–520 | 31.8–32.1 | 56–68 | 1.5–1.9 |
| DA128 | 118 | 240 | 90 | 530–550 | 34.5–34.8 | 58–70 | 1.6–2.0 |
| DA129 | 123 | 248 | 95 | 660–680 | 37.2–37.5 | 60–72 | 1.7–2.1 |
| DA301 | 130 | 256 | 95 | 1050–1070 | 39.9–40.2 | 62–74 | 1.8–2.2 |
| DA302 | 140 | 264 | 95 | 1440–1460 | 42.6–42.9 | 64–76 | 1.9–2.3 |
| DA303 | 165 | 364 | 100 | 1830–1850 | 45.3–45.6 | 66–78 | 2.0–2.4 |
| DA304 | 172 | 414 | 105 | 2230–2250 | 55.3–55.6 | 68–80 | 2.1–2.5 |

DA126–DA303 have organic/fire/ice/lightning/poison resistance ranges 11–17.
DA304 uses 10–16 except fire, which is 13–19. Its operational defaults are
price 2,800,000, weight 192 and durability 180–210, explicitly provisional
values taken from the Abissal definition rather than published Verthex stats.
The source of generated attributes is the installed OpenItem definition;
changing it affects newly generated items, not already saved item instances.

Raw absorption bounds deliberately include fractional headroom: for example,
DA302 uses `42.6 42.999` and specialization `1.9 2.399`. The base generator
works in tenths, while the specialization generator works in hundredths and
the UI displays one decimal. Do not blindly substitute the printed maximum
for the parser's upper bound. DA110 has raw base range `2.5 3.299` because
`GetItemAbsorb` adds 3.0 for that identity, producing visible 5.5–6.2. The new
armor identities do not receive an additional historical CODE-specific offset.

The published HP bonuses named Ancient Power, Soul Power and Astral Power are
**set bonuses**, not unconditional `fIncrease_Life` on the armor. In particular,
the official description of Soul Power requires an Abissal weapon together
with Abissal armor/robe. The current engine does not implement these equipment
set bonuses, and `*세트아이템` is not an active OpenItem parser keyword. Their
presence in data comments must not be described as implemented functionality.
The armor definitions therefore do not grant the advertised set HP on their
own. See the [official set activation clarification](https://forum.priston.com.br/forum/equipe-priston-tale/manuten%C3%A7%C3%B5es/48703-atualiza%C3%A7%C3%B5es-da-zforce-otimiza%C3%A7%C3%B5es-e-corre%C3%A7%C3%B5es-da-manuten%C3%A7%C3%A3o-do-dia-02-12).

### Runtime asset and deployment contract

Every registered armor requires the inventory icon
`image/Sinimage/Items/Defense/it<content-code>.bmp`, the ground model
`image/Sinimage/Items/DropItem/it<content-code>.smd` and the material textures
referenced inside that model. A lone TGA is not a replacement for either
the BMP icon or the SMD geometry. Equipped appearance additionally requires
the per-class INX, its actual SMD mesh, linked animation INX/SMB and referenced
textures. Missing text `.ini`/`.ASE` files are acceptable when valid binary
caches supply the same loader paths. Follow embedded references rather than
copying a same-tier filename without its dependencies.

Client assets include textures; server model resources need the matching
INX/SMD/SMB dependencies, not rendering textures. Keep existing shared resources
unless a content update explicitly requires replacing them. `bin/` is ignored
by Git: a source-only commit does not package the installed armor definitions,
localization overrides or binary assets. Deployment must supply those runtime
files along with both rebuilt executables. Registration makes existing monster
references to these codes resolvable; it does not insert new monster drop-table
entries, bypass drop restrictions or rewrite saved items.

`armor-content` exercises the installed OpenItem parser, English overrides,
generation ranges, DA110 absorption offset, all eight new drop models and all
64 per-class equipped meshes and their referenced textures. The catalogue
tests preserve the original metadata fingerprint separately from the additions
and verify both numeric identities and class-specific appearance resolution.

## Item CODE Layout

Every item has a 32-bit `CODE` field (DWORD). The three masks in
`src/game/items/ItemCode.h` partition it. `app/playmain.h` includes that small
shared header for existing callers; catalogue implementations and tests can
include it directly without a dependency on the gameplay declarations:

```
Bits 31-24  (sinITEM_MASK1 = 0xFF000000)  -- top-level type (weapons, armour, etc.)
Bits 23-16  (sinITEM_MASK2 = 0xFFFF0000)  -- sub-category (weapon type, armour slot)
Bits 15-0   (sinITEM_MASK3 = 0x0000FFFF)  -- item index within sub-category
```

The `sinITEM_MASK2` value of a category constant equals that constant directly (e.g., `sinWA1 = 0x01010000`, masked with `0xFFFF0000 = 0x01010000`). Type comparisons are always done as `(item.CODE & sinITEM_MASK2) == sinDA1`, never with `sinITEM_MASK1` alone.

### Item Index Encoding (sinNN macros)

Individual item indices within a sub-category are encoded as `sin00` through `sin98` in `src/client/sinbaram/sinItem.h:211`. **Important: they are NOT simply `N * 0x100`.** The encoding has a gap:

- `sin01` through `sin25`: sequential, `sin_N = N * 0x100`. So `sin01 = 0x00000100`, `sin25 = 0x00001900`.
- `sin26` through `sin47`: jump to `0x00002A00` through `0x00003F00`. The range `0x1A00`–`0x2900` (16 values) is entirely unused.
- `sin48` through `sin98`: continue from `0x00004000` through `0x00007200`, each step `+0x100`.

The bottom byte of `sinITEM_MASK3` (bits 7-0) is always `0x00` for all `sinNN` macros (confirmed: grepping `src/` for `& 0xFF` on item `CODE` fields finds no hits that extract this byte independently). No source code reads the bottom byte of a sinNN index independently; it is effectively reserved (`src/client/sinbaram/sinSubMain.h:284` declares the array `extern`, `src/client/sinbaram/sinItem.h:211` defines `sinNN` macros with bottom byte always `0x00`).

Full item CODE example: Stone Axe = `sinWA1 | sin01 = 0x01010000 | 0x00000100 = 0x01010100`.

Gold currency: `CODE = sinGG1 | sin01 = 0x05010100`. The server identifies the "collect gold" action by checking `CODE == (sinGG1|sin01)` AND `ItemKindCode == smTRANSCODE_COLLECTMONEY` (`src/server/OnSever.cpp:22961`).

### Category Constants (src/client/sinbaram/sinItem.h)

**Weapons:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinWA1` | `0x01010000` | Axes |
| `sinWC1` | `0x01020000` | Claws |
| `sinWH1` | `0x01030000` | Hammers |
| `sinWM1` | `0x01040000` | Magical Staffs |
| `sinWP1` | `0x01050000` | Poles & Spears |
| `sinWS1` | `0x01060000` | Shooters (bows) |
| `sinWS2` | `0x01070000` | Swords |
| `sinWT1` | `0x01080000` | Throwing Arms |

**Armour:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinDA1` | `0x02010000` | Armour |
| `sinDB1` | `0x02020000` | Boots |
| `sinDG1` | `0x02030000` | Gloves |
| `sinDS1` | `0x02040000` | Shields |
| `sinDA2` | `0x02050000` | Armour (alt/robe) |

**Accessories:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinOA1` | `0x03010000` | Amulet |
| `sinOA2` | `0x03020000` | Armlet |
| `sinOM1` | `0x03030000` | Magical Off-hand |
| `sinOR1` | `0x03040000` | Ring (left) |
| `sinOR2` | `0x03050000` | Ring (right) |
| `sinOS1` | `0x02350000` | Sheltom (NOTE: uses 0x02xx top byte, not 0x03xx) |
| `sinFO1` | `0x03060000` | Force Orb |
| `sinSE1` | `0x03070000` | Seel |
| `sinPR1` | `0x03080000` | Premium item (pluto) |
| `sinPR2` | `0x03090000` | Premium item (pluto) |
| `sinPR3` | `0x03100000` | Ring-A (pluto) |
| `sinPR4` | `0x03110000` | Ring-B (pluto) |

**Consumables:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinPM1` | `0x04010000` | Mana Potion |
| `sinPL1` | `0x04020000` | Life Potion |
| `sinPS1` | `0x04030000` | Stamina Potion |

**Currency & exchange:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinGG1` | `0x05010000` | Gold |
| `sinBS1` | `0x05020000` | Blessing Stone |
| `sinEC1` | `0x06010000` | E-Core (Ecore) |

**Quest items:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinQT1` | `0x07010000` | Quest Item |

**Event / billing items (0x08xx range):**

| Constant | Value | Category |
|----------|-------|----------|
| `sinSP1` | `0x08010000` | Special/event item |
| `sinGP1` | `0x08020000` | GP (game point) item |
| `sinQW1` | `0x08030000` | Wing Quest item |
| `sinGF1` | `0x08040000` | Gift item |
| `sinPZ1` | `0x08060000` | Puzzle item (type 1) |
| `sinPZ2` | `0x08070000` | Puzzle item (King of the Rings) |
| `sinCH1` | `0x08080000` | Chariot item |
| `sinSD2` | `0x08090000` | Sod2 spawn item |
| `sinBC1` | `0x080A0000` | BC (billing coupon) spawn item |
| `sinBI1` | `0x080B0000` | Billing shop item |
| `sinBI2` | `0x080C0000` | Billing shop item (Suckie cash type) |
| `sinGP2` | `0x080D0000` | GP item type 2 (Shockie/Sookiyh) |

**Make-item / crafting ingredients:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinMA1` | `0x09010000` | Make-Item main material |
| `sinMA2` | `0x09020000` | Make-Item sub material |

**Recipes:**

| Constant | Value | Category |
|----------|-------|----------|
| `sinWR1` | `0x0A010000` | Weapon Recipe |
| `sinDR1` | `0x0A020000` | Armour Recipe |

---

## Core Structs

### `sITEM_CREATE` (src/client/sinbaram/sinItem.h:391)

Authentication header embedded in every live `sITEMINFO`.

| Field | Type | Meaning |
|-------|------|---------|
| `Head` | `DWORD` | Primary auth key. Set by server to `ItemFormKey + GetCurrentTime()` during `ReformItem()`. Used as the checksum seed. |
| `dwVersion` | `DWORD` | Item auth format version. Currently 12 (`src/shared/playsub.cpp:4122`). |
| `dwTime` | `DWORD` | Server-side validation code. Set by `rsReformItem_Server()` to `rsGetItem_ServerForm(lpItemInfo)`. |
| `dwChkSum` | `DWORD` | Client-side checksum — output of `GetRefromItemCode(lpItemInfo, Head)`. |

### `sITEM_SPECIAL` (src/client/sinbaram/sinItem.h:398)

Class-specialisation bonus block inside `sITEMINFO`. Present only when `JobCodeMask != 0`.

| Field | Type | Meaning |
|-------|------|---------|
| `Add_fAbsorb` | `float` | Extra absorption added for specialised class |
| `Add_Defence` | `int` | Extra defence |
| `Add_fSpeed` | `float` | Extra movement speed |
| `Add_fBlock_Rating` | `float` | Extra block rate |
| `Add_Attack_Speed` | `int` | Extra attack speed |
| `Add_Critical_Hit` | `int` | Extra critical hit |
| `Add_Shooting_Range` | `int` | Extra shooting range |
| `Add_fMagic_Mastery` | `float` | Extra magic mastery |
| `Add_Resistance[8]` | `short[8]` | Extra elemental resistance per element |
| `Lev_Attack_Resistance[8]` | `short[8]` | Per-level attack resistance bonus |
| `Lev_Mana` | `int` | Per-level mana bonus |
| `Lev_Life` | `int` | Per-level life bonus |
| `Lev_Attack_Rating` | `int` | Per-level accuracy bonus |
| `Lev_Damage[2]` | `short[2]` | Per-level min/max damage bonus |
| `Per_Mana_Regen` | `float` | % mana regen bonus |
| `Per_Life_Regen` | `float` | % life regen bonus |
| `Per_Stamina_Regen` | `float` | % stamina regen bonus |
| `dwTemp[32]` | `DWORD[32]` | Reserved / unused |

### `sITEMINFO` (src/client/sinbaram/sinItem.h:427)

The canonical in-memory representation of one item instance. Both client and server use the same struct. Saved to and loaded from the database verbatim.

| Field | Type | Meaning |
|-------|------|---------|
| `dwSize` | `DWORD` | Struct size sentinel |
| `ItemHeader` | `sITEM_CREATE` | Authentication header (Head, dwChkSum, dwTime, dwVersion) |
| `Durability[2]` | `short[2]` | `[0]` = current, `[1]` = max |
| `CODE` | `DWORD` | Item identity code (see CODE Layout above) |
| `ItemName[32]` | `char[32]` | Localized display name (overwritten from `*이름` or locale-key depending on build language) |
| `Weight` | `int` | Weight units; player has a weight capacity |
| `Price` | `int` | Base vendor price in gold |
| `Index` | `int` | Index into `sItem[]` catalogue array |
| `PotionCount` | `int` | Stack count for potions; 0 for non-stackable items |
| `Resistance[8]` | `short[8]` | Elemental resistances: indexes 0-7 = Bionic, Earth, Fire, Ice, Lightning, Poison, Water, Wind |
| `Sight` | `int` | Vision range modifier — accumulated from all equipped items in `SetItemToChar()` (`src/client/sinbaram/sinInvenTory.cpp:5324`) and added to `sinChar->Sight` (base 180) at line 6132. Affects the player's aggro/sight radius. |
| `Temp0` | `DWORD` | Integrity sentinel = `ItemHeader.dwChkSum + CODE` (set in `ReformItem()`, checked in `record.cpp`) |
| `Damage[2]` | `short[2]` | Min and max attack damage |
| `Shooting_Range` | `int` | Effective range for ranged weapons |
| `Attack_Speed` | `int` | Attack speed value |
| `Attack_Rating` | `int` | Hit-rate (accuracy) |
| `Critical_Hit` | `int` | Critical hit chance (%) |
| `fAbsorb` | `float` | Damage absorption (%) |
| `Defence` | `int` | Defence value |
| `fBlock_Rating` | `float` | Block chance (%) |
| `fSpeed` | `float` | Movement speed modifier |
| `Potion_Space` | `int` | Number of extra potion slots this item provides |
| `fMagic_Mastery` | `float` | Magic skill mastery bonus |
| `fMana_Regen` | `float` | Mana regeneration rate |
| `fLife_Regen` | `float` | Life regeneration rate |
| `fStamina_Regen` | `float` | Stamina regeneration rate |
| `fIncrease_Life` | `float` | Max life increase |
| `fIncrease_Mana` | `float` | Max mana increase |
| `fIncrease_Stamina` | `float` | Max stamina increase |
| `Level` | `int` | Minimum character level requirement |
| `Strength` | `int` | Minimum Strength requirement |
| `Spirit` | `int` | Minimum Spirit requirement |
| `Talent` | `int` | Minimum Talent requirement |
| `Dexterity` | `int` | Minimum Dexterity requirement |
| `Health` | `int` | Minimum Health requirement |
| `Mana[2]` | `short[2]` | Mana recovery `[0]` = min, `[1]` = max (potions/per-tick) |
| `Life[2]` | `short[2]` | Life recovery min/max |
| `Stamina[2]` | `short[2]` | Stamina recovery min/max |
| `Money` | `int` | Gold value embedded in item (used for gold-drop packets) |
| `NotUseFlag` | `int` | Non-zero when player does not meet requirements; set client-side by `CheckRequireItem()` |
| `BackUpKey` | `DWORD` | Backup of first `ItemHeader.Head` set when item was created |
| `BackUpChkSum` | `DWORD` | Backup of first `ItemHeader.dwChkSum` |
| `ScaleBlink[2]` | `short[2]` | Display scale oscillation for unique items |
| `UniqueItem` | `DWORD` | Non-zero = unique item flag |
| `EffectBlink[2]` | `short[2]` | `[0]` = glow period (in ticks), `[1]` = effect integrity checksum: computed as `EffectColor[0]+EffectColor[1]+EffectColor[2]+EffectColor[3]+(short)DispEffect` when `EffectBlink[0] != 0` (`src/shared/fileread.cpp:3993–3995`). The client does not validate this field directly; it is included in the item authentication hash via `ReformStateCode(EffectBlink, 4)` (`src/shared/playsub.cpp:3819`) and `CompareStateCode` (`src/shared/playsub.cpp:4026`). A server-side explicit rejection (`if (cnt) result=FALSE`) for `EffectBlink[1]` was implemented but is fully commented out inside `#ifdef _LANGUAGE_CHINESE` (`src/server/OnSever.cpp:15586–15602`), so it has no effect in the shipping build. |
| `EffectColor[4]` | `short[4]` | R, G, B, A glow colour for unique items |
| `DispEffect` | `DWORD` | Display-effect index |
| `JobCodeMask` | `DWORD` | Which class (job) this specialisation applies to. Uses the `JOB_CODE_*` bitmask from `src/shared/fileread.h`. 0 = no specialisation. |
| `JobItem` | `sITEM_SPECIAL` | Specialisation bonus block (only meaningful when `JobCodeMask != 0`) |
| `ItemKindCode` | `DWORD` | Item kind flags (see `ITEM_KIND_*`). 0 = normal, 1 = crafted, 2 = aged, 3 = quest, etc. |
| `ItemKindMask` | `DWORD` | Tooltip display bitmask — each bit controls whether a particular stat line appears in the item tooltip (`src/client/sinbaram/sinItem.cpp:2152–2634`). Constants defined in `src/client/sinbaram/sinItem.h:366–384`: `SIN_ADD_FIRE=0x01`, `SIN_ADD_ICE=0x02`, `SIN_ADD_LIGHTNING=0x04`, `SIN_ADD_POISON=0x08`, `SIN_ADD_BIO=0x10`, `SIN_ADD_CRITICAL=0x20`, `SIN_ADD_ATTACK_RATE=0x40`, `SIN_ADD_DAMAGE_MIN=0x80`, `SIN_ADD_DAMAGE_MAX=0x100`, `SIN_ADD_ATTACK_SPEED=0x200`, `SIN_ADD_ABSORB=0x400`, `SIN_ADD_DEFENCE=0x800`, `SIN_ADD_BLOCK_RATE=0x1000`, `SIN_ADD_MOVE_SPEED=0x2000`, `SIN_ADD_LIFE=0x4000`, `SIN_ADD_MANA=0x8000`, `SIN_ADD_STAMINA=0x10000`, `SIN_ADD_LIFEREGEN=0x20000`, `SIN_ADD_MANAREGEN=0x40000`, `SIN_ADD_STAMINAREGEN=0x80000` |
| `ItemAgingNum[2]` | `short[2]` | `[0]` = current aging tier (0–20), `[1]` = 1 while an aging attempt is in progress |
| `ItemAgingCount[2]` | `short[2]` | `[0]` = client-side proficiency counter, `[1]` = server security counter (used in `GetMixItemForm()`) |
| `ItemAgingProtect[2]` | `short[2]` | `[0]` = aging checksum (output of `GetMixItemForm()`), `[1]` = unused |
| `SpecialItemFlag[2]` | `short[2]` | `[0]` = worn/active flag, `[1]` = event/special category flags |
| `dwCreateTime` | `DWORD` | UNIX timestamp when the item was created (set from `tServerTime` in `ReformItem()`) |
| `dwTemp[9]` | `DWORD[9]` | Reserved / scratch space |

**Elemental resistance indices** (constants from `src/client/sinbaram/sinItem.h:344`):

| Index | Constant | Element |
|-------|----------|---------|
| 0 | `sITEMINFO_BIONIC` | Bionic / Physical |
| 1 | `sITEMINFO_EARTH` | Earth |
| 2 | `sITEMINFO_FIRE` | Fire |
| 3 | `sITEMINFO_ICE` | Ice |
| 4 | `sITEMINFO_LIGHTING` | Lightning |
| 5 | `sITEMINFO_POISON` | Poison |
| 6 | `sITEMINFO_WATER` | Water |
| 7 | `sITEMINFO_WIND` | Wind |
| 15 | `sITEMINFO_NONE` | No element |

### `sITEM` (src/client/sinbaram/sinItem.h:559)

The client-side item slot — wraps `sITEMINFO` and adds display/UI metadata. **Not sent over the network.** Each element in `sItem[MAX_ITEM]` and `cINVENTORY::InvenItem[INVENTORY_MAXITEM]` is this type.

| Field | Type | Meaning |
|-------|------|---------|
| `CODE` | `DWORD` | Copy of `sItemInfo.CODE` |
| `ItemNameIndex[32]` | `char[32]` | Canonical English name for lookup |
| `LastCategory[16]` | `char[16]` | Short code used to match `.txt` filenames (e.g., `"WA101"`) |
| `w`, `h` | `int` | Inventory grid size in cells |
| `ItemFilePath[64]` | `char[64]` | Relative path to 3D model file |
| `Class` | `DWORD` | Equip-slot mask (`ITEM_CLASS_*`) |
| `DorpItem[64]` | `char[64]` | Drop-model path override |
| `SetModelPosi` | `DWORD` | Equipment attachment point on character |
| `SoundIndex` | `int` | `SIN_SOUND_*` constant for equip/drop sound |
| `WeaponClass` | `int` | `1`=melee, `2`=ranged, `3`=casting |
| `Flag` | `int` | UI state flag |
| `x`, `y` | `int` | Current draw position |
| `SetX`, `SetY` | `int` | Equip destination position |
| `lpItem` | `DIRECTDRAWSURFACE` | Icon texture pointer |
| `ItemPosition` | `int` | Which equip slot this item currently occupies |
| `PotionCount` | `int` | Display stack count |
| `NotUseFlag` | `int` | Copy of `sItemInfo.NotUseFlag` for draw colouring |
| `SellPrice` | `int` | Computed sell price |
| `sItemInfo` | `sITEMINFO` | The actual item data |

### `sDEF_ITEMINFO` (src/shared/fileread.h:65)

Loaded once at server start from each `.txt` file. Stores min/max ranges for random stat generation. Never sent over the network.

| Field | Type | Meaning |
|-------|------|---------|
| `Item` | `sITEMINFO` | Template with fixed/scalar fields pre-filled from the .txt |
| `sDurability[2]` | `short[2]` | Min / max durability |
| `sResistance[8][2]` | `short[8][2]` | Per-element min / max resistance |
| `sDamage[4]` | `short[4]` | min-damage lo, min-damage hi, max-damage lo, max-damage hi |
| `sAttack_Rating[2]` | `short[2]` | Min / max accuracy |
| `sDefence[2]` | `short[2]` | Min / max defence |
| `fBlock_Rating[2]` | `float[2]` | Min / max block rate |
| `fAbsorb[2]` | `float[2]` | Min / max absorption |
| `fSpeed[2]` | `float[2]` | Min / max move speed |
| `Increase_Life[2]` | `int[2]` | Min / max max-life increase |
| `Increase_Mana[2]` | `int[2]` | Min / max max-mana increase |
| `Increase_Stamina[2]` | `int[2]` | Min / max max-stamina increase |
| `fMana_Regen[2]` | `float[2]` | Min / max mana regen |
| `fLife_Regen[2]` | `float[2]` | Min / max life regen |
| `fStamina_Regen[2]` | `float[2]` | Min / max stamina regen |
| `sSpecial_Defence[2]` | `short[2]` | Min / max class-specialisation defence |
| `fSpecial_Absorb[2]` | `float[2]` | Min / max class-specialisation absorption |
| `fSpecial_fSpeed[2]` | `float[2]` | Min / max class-specialisation speed |
| `fSpecial_Magic_Mastery[2]` | `float[2]` | Min / max class-specialisation magic mastery |
| `fSpecial_Mana_Regen[2]` | `float[2]` | Min / max class-specialisation mana regen |
| `Lev_Attack_Rating[2]` | `int[2]` | Min / max per-level accuracy bonus |
| `dwJobBitCode_Random[12]` | `DWORD[12]` | Pool of eligible class codes for random specialisation |
| `JobBitCodeRandomCount` | `int` | Number of valid entries in the pool |
| `sGenDay[2]` | `short[2]` | Daily spawn quota (min / current; only for world-spawn items) |
| `DefCompressData[sizeof(sITEMINFO)]` | `BYTE*[]` | Pointer array declared as compressed-data storage. **Confirmed unused** — no source code ever reads or writes these pointers. The adjacent `DefCompressDataLen` (int) is similarly never used. The array size equals `sizeof(sITEMINFO)` pointer-slots, not bytes. |

### `cINVENTORY` (src/client/sinbaram/sinInvenTory.h:103)

Singleton `cInvenTory` (client-only). Holds the player's full item layout.

```
INVENTORY_MAXITEM  = 100   // total slots
INVENTORY_BOX_COL  = 6    // grid columns
INVENTORY_BOX_ROW  = 12   // grid rows  (6*12 = 72 bag slots)
```

Key members:

| Member | Meaning |
|--------|---------|
| `InvenItem[100]` | Live item array. Indices 0–83 hold bag-grid and equipment items (an item's `ItemPosition` field, 1-indexed into `sInven[]`, tracks which equip slot it occupies; `ItemPosition == 0` means bag). Indices 84–99 are exclusively for special/quest items (`SpecialItemFlag[1] == ITEM_KIND_SPECIAL = 8`), displayed in a separate quest-inventory window (`src/client/sinbaram/sinInvenTory.cpp:3274, 3297`). See § Inventory Layout below. |
| `InvenItemTemp[100]` | Scratch copy used during item-move UI transactions (same 0-79 box / 80-83 posi layout per code comment) |
| `BackUpInvenItemTemp[100]` | Rollback copy |
| `InvenDataCheckSum` | Integrity value for `InvenItem[]` block |
| `ViewDamagePercent`, `ViewDamageNum` | Damage-preview overlay display values |

### `sINVENTORY` Equip Slots (src/client/sinbaram/sinInvenTory.h:29)

```cpp
struct sINVENTORY {
    DWORD  Position;    // INVENTORY_POS_* bitmask for this slot
    RECT   Rect;        // Screen rectangle
    int    ItemIndex;   // 1-based index into cINVENTORY::InvenItem (0 = empty)
    int    WeaponClass; // stored weapon class for two-hand tracking
};
extern sINVENTORY sInven[INVENTORY_MAX_POS];  // INVENTORY_MAX_POS = 13
```

Slot positions and their `INVENTORY_POS_*` constants (src/client/sinbaram/sinItem.h:58):

| Constant | Value | Slot |
|----------|-------|------|
| `INVENTORY_POS_BOX` | `0x001` | Bag/box area |
| `INVENTORY_POS_LHAND` | `0x002` | Left hand (shield / off-hand) |
| `INVENTORY_POS_RHAND` | `0x004` | Right hand (main weapon) |
| `INVENTORY_POS_ARMOR` | `0x008` | Armour |
| `INVENTORY_POS_BOOTS` | `0x010` | Boots |
| `INVENTORY_POS_GLOVES` | `0x020` | Gloves |
| `INVENTORY_POS_LRING` | `0x040` | Left ring |
| `INVENTORY_POS_RRING` | `0x080` | Right ring |
| `INVENTORY_POS_SHELTOM` | `0x100` | Sheltom socket |
| `INVENTORY_POS_AMULET` | `0x200` | Amulet |
| `INVENTORY_POS_ARMLET` | `0x800` | Armlet |
| `INVENTORY_POS_TWO_HAND` | `0x1000` | Two-handed weapon (occupies both hand slots) |
| `INVENTORY_POS_POTION` | `0x2000` | Potion quickslot |

---

## Item Kind Codes (`ITEM_KIND_*`)

Defined in `src/client/sinbaram/sinItem.h:355`. Stored in `sITEMINFO::ItemKindCode`.

| Constant | Value | Meaning |
|----------|-------|---------|
| `ITEM_KIND_NORMAL` | 0 | Standard drop |
| `ITEM_KIND_CRAFT` | 1 | Has been mix-crafted (sheltom insert) |
| `ITEM_KIND_AGING` | 2 | Has been aged (one or more aging tiers applied) |
| `ITEM_KIND_QUEST` | 3 | Quest item |
| `ITEM_KIND_EVENT` | 4 | Event item |
| `ITEM_KIND_MAKE_MAIN` | 5 | Make-item main component |
| `ITEM_KIND_MAKE_ELEMENT` | 6 | Make-item element component |
| `ITEM_KIND_QUEST_WEAPON` | 7 | Quest weapon (cannot be sold, special handling) |
| `ITEM_KIND_SPECIAL` | 8 | Special — when `SpecialItemFlag[1]` is set, enables premium/castle bonuses |

---

## OpenItem Text File Format

Every item is defined by exactly one `.txt` file in `bin/Server/GameServer/OpenItem/`. File names match `sItem[].LastCategory` (e.g., `WA101.txt` for the Stone Axe). Files are **EUC-KR** encoded. The parser is `DecodeItemInfo()` in `src/shared/fileread.cpp:3328`. It opens the file in binary mode and uses a simple `GetWord()` tokeniser.

**Conventions:**
- Lines beginning with `//` are comments.
- A keyword begins with `*` (basic field) or `**` (class-specialisation field).
- If no argument follows, the field is left at its default (0/0.0).
- Two-argument fields use min-max ranges; the server rolls a random value in `CreateDefItem()`.
- Field `*드롭파일` followed by a quoted filename redirects parsing to another file (`src/shared/fileread.cpp:3978`). This is used for recipe-style base items that share stats.

### Field-by-Field Table

Korean key (raw) → transliteration → meaning → `sDEF_ITEMINFO` or `sITEMINFO` field → parser location.

**Identity**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*이름` | ireum | Korean display name (base locale) | `lpItem->ItemName` | 3354 |
| `*C_NAME` | C_NAME | Chinese name (only with `_LANGUAGE_CHINESE`) | `lpItem->ItemName` | 3362 |
| `*J_NAME` | J_NAME | Japanese name (only with `_LANGUAGE_JAPANESE`) | `lpItem->ItemName` | 3370 |
| `*T_NAME` | T_NAME | Taiwan name (only with `_LANGUAGE_TAIWAN`) | `lpItem->ItemName` | 3378 |
| `*E_NAME` | E_NAME | English name (only with `_LANGUAGE_ENGLISH`) | `lpItem->ItemName` | 3386 |
| `*TH_NAME` | TH_NAME | Thai name (only with `_LANGUAGE_THAI`) | `lpItem->ItemName` | 3394 |
| `*V_NAME` | V_NAME | Vietnamese name | `lpItem->ItemName` | 3402 |
| `*B_NAME` | B_NAME | Brazilian Portuguese name | `lpItem->ItemName` | 3410 |
| `*A_NAME` | A_NAME | Argentina Spanish name | `lpItem->ItemName` | 3419 |
| `*코드` | kodeu | Item code string — looked up in `sItem[]` by `LastCategory` | `lpItem->CODE` | 3428 |
| `*유니크` | yunikeu | Unique flag (1 arg or none=TRUE) | `lpItem->UniqueItem` | 3441 |
| `*유니크색상` | yunikeu saeksang | RGBA + blink period for unique glow | `lpItem->EffectColor`, `EffectBlink`, `ScaleBlink` | 3451 |
| `*이펙트번호` | ipekteu beonho | Display effect index | `lpItem->DispEffect` | 3469 |

**Common Stats**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*내구력` | naeguryeok | Durability (min max) | `lpDefItem->sDurability[0/1]` | 3479 |
| `*무게` | muge | Weight | `lpItem->Weight` | 3488 |
| `*가격` | gagyeok | Price | `lpItem->Price` | 3495 |

**Elemental Resistance** (each takes 2 args: min max)

| Korean Key | Transliteration | Element | Index | Parser Line |
|------------|-----------------|---------|-------|-------------|
| `*생체` | saengche | Bionic | 0 | 3502 |
| `*대자연` | daejayeon | Earth | 1 | 3509 |
| `*불` | bul | Fire | 2 | 3516 |
| `*냉기` | naenggi | Ice | 3 | 3523 |
| `*번개` | beongae | Lightning | 4 | 3530 |
| `*독` | dok | Poison | 5 | 3537 |
| `*물` | mul | Water | 6 | 3544 |
| `*바람` | baram | Wind | 7 | 3551 |

**Attack Stats**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*공격력` | gonggyeongnyeok | Damage (4 args: min-lo min-hi max-lo max-hi) | `lpDefItem->sDamage[0..3]` | 3564 |
| `*사정거리` | sajeonggeori | Shooting range | `lpItem->Shooting_Range` | 3577 |
| `*공격속도` | gonggyeoksokdo | Attack speed | `lpItem->Attack_Speed` | 3583 |
| `*명중력` | myeongjungnyeok | Accuracy / attack rating (min max) | `lpDefItem->sAttack_Rating[0/1]` | 3590 |
| `*크리티컬` | keulitikul | Critical hit chance | `lpItem->Critical_Hit` | 3599 |

**Defence Stats**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*흡수력` | heupsullyeok | Absorption (min max) | `lpDefItem->fAbsorb[0/1]` | 3609 |
| `*방어력` | bangeolyeok | Defence (min max) | `lpDefItem->sDefence[0/1]` | 3618 |
| `*블럭율` | beulleognyul | Block rate (min max) | `lpDefItem->fBlock_Rating[0/1]` | 3627 |

**Movement**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*이동속도` | idongsokdo | Move speed (min max) | `lpDefItem->fSpeed[0/1]` | 3637 |

**Storage**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*보유공간` | boyugonggan | Potion slot count | `lpItem->Potion_Space` | 3647 |

**Special Abilities**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*마법기술숙련도` | mabeopsullyeondo | Magic mastery | `lpItem->fMagic_Mastery` | 3655 |
| `*마나재생` / `*기력재생` | mana jaesaeng | Mana regeneration (min max) | `lpDefItem->fMana_Regen[0/1]` | 3661 |
| `*라이프재생` / `*생명력재생` | raipeu jaesaeng | Life regeneration (min max) | `lpDefItem->fLife_Regen[0/1]` | 3669 |
| `*스테미나재생` / `*근력재생` | seutemina jaesaeng | Stamina regeneration (min max) | `lpDefItem->fStamina_Regen[0/1]` | 3677 |
| `*마나추가` / `*기력추가` | mana chuga | Max mana increase (min max) | `lpDefItem->Increase_Mana[0/1]` | 3686 |
| `*라이프추가` / `*생명력추가` | raipeu chuga | Max life increase (min max) | `lpDefItem->Increase_Life[0/1]` | 3694 |
| `*스테미나추가` / `*근력추가` | seutemina chuga | Max stamina increase (min max) | `lpDefItem->Increase_Stamina[0/1]` | 3702 |

**Requirements**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*레벨` | rebel | Minimum level | `lpItem->Level` | 3714 |
| `*힘` | him | Minimum Strength | `lpItem->Strength` | 3721 |
| `*정신력` | jeongshinlyeok | Minimum Spirit | `lpItem->Spirit` | 3728 |
| `*재능` | jaeneung | Minimum Talent | `lpItem->Talent` | 3734 |
| `*민첩성` | mincheobseong | Minimum Dexterity | `lpItem->Dexterity` | 3740 |
| `*건강` | geongang | Minimum Health | `lpItem->Health` | 3746 |

**Potion Recovery** (also applies to potions; min max per tick)

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*스테미나상승` / `*근력상승` | seutemina sangseung | Stamina recovery (min max) | `lpItem->Stamina[0/1]` | 3756 |
| `*마나상승` / `*기력상승` | mana sangseung | Mana recovery (min max) | `lpItem->Mana[0/1]` | 3765 |
| `*라이프상승` / `*생명력상승` | raipeu sangseung | Life recovery (min max) | `lpItem->Life[0/1]` | 3774 |

**Class Specialisation (prefix `**`)**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `**특화` | teukwa | Primary specialised class name (from `JobDataBase`) | `lpItem->JobCodeMask` | 3787 |
| `**특화랜덤` | teukwa raedeom | Random pool of eligible class names | `lpDefItem->dwJobBitCode_Random[]` | 3807 |
| `**흡수력` | heupsulyeok | Specialisation absorption (min max) | `lpDefItem->fSpecial_Absorb[0/1]` | 3833 |
| `**방어력` | bangeolyeok | Specialisation defence (min max) | `lpDefItem->sSpecial_Defence[0/1]` | 3842 |
| `**이동속도` | idongsokdo | Specialisation move speed (min max) | `lpDefItem->fSpecial_fSpeed[0/1]` | 3861 |
| `**블럭율` | beulleognyul | Specialisation block rate | `lpItem->JobItem.Add_fBlock_Rating` | 3870 |
| `**공격속도` | gonggyeoksokdo | Specialisation attack speed | `lpItem->JobItem.Add_Attack_Speed` | 3876 |
| `**크리티컬` | keulitikul | Specialisation critical | `lpItem->JobItem.Add_Critical_Hit` | 3882 |
| `**사정거리` | sajeonggeori | Specialisation shooting range | `lpItem->JobItem.Add_Shooting_Range` | 3888 |
| `**마법기술숙련도` | mabeopsullyeondo | Specialisation magic mastery (min max) | `lpDefItem->fSpecial_Magic_Mastery[0/1]` | 3894 |
| `**마나추가` / `**기력추가` | mana chuga | Level-based mana bonus | `lpItem->JobItem.Lev_Mana` | 3911 |
| `**라이프추가` / `**생명력추가` | raipeu chuga | Level-based life bonus | `lpItem->JobItem.Lev_Life` | 3917 |
| `**명중력` | myeongjungnyeok | Level-based accuracy (min max) | `lpDefItem->Lev_Attack_Rating[0/1]` | 3923 |
| `**공격력` | gonggyeongnyeok | Level-based damage | `lpItem->JobItem.Lev_Damage[0/1]` | 3932 |
| `**마나재생` / `**기력재생` | mana jaesaeng | Specialisation mana regen % (min max) | `lpDefItem->fSpecial_Mana_Regen[0/1]` | 3949 |
| `**라이프재생` / `**생명력재생` | raipeu jaesaeng | Specialisation life regen % | `lpItem->JobItem.Per_Life_Regen` | 3959 |
| `**스테미나재생` / `**근력재생` | seutemina jaesaeng | Specialisation stamina regen % | `lpItem->JobItem.Per_Stamina_Regen` | 3965 |

**File Include**

| Korean Key | Transliteration | Meaning | Parser Line |
|------------|-----------------|---------|-------------|
| `*드롭파일` | deureobpaeil | Redirect: close current file, open named file, continue parsing | 3978 |

---

## Item Life Cycle

### 1. Server Startup — Catalogue Loading

At startup the server calls `DecodeItemInfo()` for each `.txt` file in `OpenItem/`. Successful nonzero-CODE definitions fill a `sDEF_ITEMINFO` array kept in RAM for the session; unknown content codes leave a fresh definition's CODE zero and `InitItems()` skips it. `sItem[MAX_ITEM]`, assembled by `ItemCatalog.cpp` from the type providers, supplies model paths, grid sizes and equip positions. A file's existence alone does not register an item.

### 2. Item Generation

When a monster drops an item or a GM spawns one, the server calls:

```cpp
// src/shared/fileread.cpp (two overloads)
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode=0 );
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode, int ItemNormam );
```

This function:
1. `memcpy`s the template from `lpDefItem->Item` into `lpItem`.
2. Rolls each stat independently between its min and max using `GetRandomPos_Normal()` or `GetRandomFloatPos2()`.
3. With 40% probability, applies a random class-specialisation (or the explicitly requested `SpJobCode`). Raises the price by 20% if specialised.
4. Applies `sSpecialRevision[]` — per-class requirement tweaks (raise Level/Strength etc. by a small % if specialised).
5. Randomises the specialisation bonus stats from their own min/max ranges.
6. Calls `ReformItem(lpItem)` to stamp the authentication codes.

### 3. Authentication (`ReformItem`)

`ReformItem()` at `src/shared/playsub.cpp:4126`:

**Server path** (`#ifdef _W_SERVER`):
```cpp
lpItemInfo->ItemHeader.Head = ItemFormKey + GetCurrentTime();
dwCode = GetRefromItemCode(lpItemInfo, lpItemInfo->ItemHeader.Head);  // client-side hash
lpItemInfo->ItemHeader.dwChkSum = dwCode;
lpItemInfo->ItemHeader.dwVersion = ItemFormVersion;  // = 12 (src/shared/playsub.cpp:4122)
lpItemInfo->dwCreateTime = (DWORD)tServerTime;
// Back up keys on first reform:
if (!lpItemInfo->BackUpKey || !lpItemInfo->BackUpChkSum) {
    lpItemInfo->BackUpKey = lpItemInfo->ItemHeader.Head;
    lpItemInfo->BackUpChkSum = lpItemInfo->ItemHeader.dwChkSum;
}
ReformMixItem(lpItemInfo);          // aging checksum -> ItemAgingProtect[0]
rsReformItem_Server(lpItemInfo);    // server-side hash -> ItemHeader.dwTime
lpItemInfo->Temp0 = lpItemInfo->ItemHeader.dwChkSum + lpItemInfo->CODE;
ItemFormKey++;
```

**Client path** (no `_W_SERVER`): Only updates `Head`/`dwChkSum`/`dwVersion` for gold items (`CODE == sinGG1|sin01`) and potions (`(CODE & sinITEM_MASK1) == (sinPM1 & sinITEM_MASK1)`). All other items are not re-authed by the client.

### 4. Authentication Verification

Two independent checksums protect each item:

**Client checksum** (`ItemHeader.dwChkSum`):
- Computed by `GetRefromItemCode(lpItemInfo, lpItemInfo->ItemHeader.Head)` (`src/shared/playsub.cpp:3768`).
- Iterates all stat fields: CODE, ItemName, Weight, Price, Resistance[8], Damage[2], fAbsorb, Defence, fBlock_Rating, Shooting_Range, Attack_Speed, Attack_Rating, Critical_Hit, fSpeed, Potion_Space, all floats, all requirements, Life/Mana/Stamina recovery, Money, JobCodeMask, JobItem (full `sizeof(sITEM_SPECIAL)` bytes), UniqueItem, EffectBlink, EffectColor, ScaleBlink, DispEffect.
- Hash formula per byte: `iFormCode += ((DWORD)lpState[cnt]) * ((iFromCnt & 0x7FF) + 1); iFromCnt++`.
- `CheckItemForm()` client-side: calls `GetRefromItemCode()` and compares to `ItemHeader.dwChkSum`.

**Server checksum** (`ItemHeader.dwTime`):
- Computed by `rsGetItem_ServerForm(lpItemInfo)` which calls `rsGetItem_ServerForm()` (defined inline in `ItemForm2.h:269`).
- When `_NEW_ITEM_FORMCODE2` is defined: calls `rsGetRefromItemCode2()` which uses language-keyed constants (`ITEM_FORM_ADD1/ADD2/MULT/START_MASK/CODE_MASK/CODE_SHIFT`) in a different hash order (floats first, then integers, then CODE last). Then XOR with aging fields: `dwCode ^= ((ItemAgingProtect[0]*7) ^ (ItemAgingProtect[1]*9))`, adds `(dwCreateTime & 0xFFFF) << 2`, and XORs with `(ItemHeader.Head ^ ((ItemHeader.dwChkSum + dwCode) << ITEM_FORM_CODE_SHIFT))`.
- When `_NEW_ITEM_FORMCODE2` is not defined: uses `rsGetRefromItemCode()` (same fields as client hash), then XOR with `ItemHeader.Head`.
- `CheckItemForm()` server-side (`src/shared/playsub.cpp:4211`) compares the result to `ItemHeader.dwTime`.

**Aging integrity** (`ItemAgingProtect[0]`):
- `GetMixItemForm(lpItemInfo)` (`src/shared/playsub.cpp:4414`) computes:
  ```
  dwItemKey = lpItemInfo->ItemHeader.dwChkSum
  dwCode = ItemKindCode * (AgingNum[0]*3 + AgingNum[1]*7 + AgingCount[1]*17 + 17)
  dwCode = dwCode ^ dwItemKey
  return (short)((dwCode >> 16) ^ (dwCode & 0xFFFF))
  ```
  Only runs server-side; client always returns 0.
- `CheckMixItem()` validates `ItemAgingProtect[0]` matches the formula.

### 5. Network Transfer

Items are transferred in `TRANS_ITEMINFO` (`src/shared/smPacket.h:2033`):

```cpp
struct TRANS_ITEMINFO {
    int size, code;       // packet header
    sITEMINFO Item;       // the item data
    int x, y, z;          // world position (for dropped items)
    DWORD dwSeCode[4];    // security codes
};
```

Key opcodes (verified from `src/shared/smPacket.h`):

| Opcode Constant | Value | Direction | Purpose |
|-----------------|-------|-----------|---------|
| `smTRANSCODE_PLAYITEM` | `0x48470050` | S→C | Send item to client inventory |
| `smTRANSCODE_DELITEM` | `0x48470051` | S→C | Remove item from client inventory |
| `smTRANSCODE_PUTITEM` | `0x48470052` | C→S | Client drops item on ground |
| `smTRANSCODE_THROWITEM` | `0x48470053` | C→S | Client throws/tosses item |
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | S→C | Shop item listing |
| `smTRANSCODE_GETITEM` | `0x4847005A` | S→C | Confirm item pickup |
| `smTRANSCODE_USEITEM_CODE` | `0x4847005B` | C→S | Use item by code |
| `smTRANSCODE_WING_NPC` | `0x4847005D` | C↔S | Wing NPC interaction |
| `smTRANSCODE_COLLECTMONEY` | `0x4847004B` | C→S | Pick up gold |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | C→S | Open the mix/craft interface |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | C→S | Open the aging interface |
| `smTRANSCODE_TRADEITEMS` | `0x48470041` | C↔S | Player-to-player trade items |
| `smTRANSCODE_OPEN_MIXTURE_RESET` | `0x484700A6` | C→S | Open mixture reset interface |
| `smTRANSCODE_CRAFTITEM` | `0x50320200` | C↔S | Sheltom craft request/response |
| `smTRANSCODE_AGINGITEM` | `0x50320202` | C↔S | Aging request/response |
| `smTRANSCODE_AGING_UPGRADE` | `0x50320204` | C↔S | Aging upgrade variant |
| `smTRANSCODE_WINGITEM` | `0x50320208` | C↔S | Wing quest item exchange |
| `smTRANSCODE_SHOPTITEM` | `0x50320210` | C→S | Buy from shop |
| `smTRANSCODE_SHOP_SELLITEM` | `0x50320212` | C→S | Sell to shop |
| `smTRANSCODE_ITEM_FORCEORB` | `0x50320214` | C↔S | Use a ForceOrb |
| `smTRANSCODE_CHECKITEM` | `0x50320300` | S→C | Server sends corrected item data (re-auth after tampering detected) |
| `smTRANSCODE_ERRORITEM` | `0x50320310` | S→C | Server reports item validation failure |
| `smTRANSCODE_SMELTINGITEM` | `0x50325001` | C↔S | Smelting (refine) |
| `smTRANSCODE_MIXTURE_RESET_ITEM` | `0x50326006` | C↔S | Reset a crafted item's sheltom |
| `smTRANSCODE_ITEM_EXPRESS` | `0x48478A80` | S→C | Express item delivery (billing) |
| `smTRANSCODE_MYSHOP_ITEM` | `0x48478AB0` | C↔S | Player-run shop item |
| `smTRANSCODE_INVEN_ERR_ITEM` | `0x48478910` | S→C | Inventory error item |

The client dispatch is in `src/shared/netplay.cpp` (large switch). The server dispatch is in `src/server/OnSever.cpp`.

### 6. Save/Load

Items are stored in the SQL database per-player via `gamesql`. The load path in `src/shared/record.cpp` calls `ReformItem()` on every loaded item to refresh the `ItemHeader.Head`/`dwChkSum` pair (since `GetCurrentTime()` differs). Items failing `CheckItemForm()` during load are repaired or discarded depending on the number of reformations already done (`ReformItemCount` threshold).

---

## Crafting (Mix Item / Sheltom Crafting)

The "craft" system inserts a **sheltom** (a special mineral `sinOS1`) into a weapon or armour to add a stat bonus. Defined in `src/client/sinbaram/sinCraftItem_Server.h`.

Each craft recipe is a `sCRAFTITEM_INFO` entry:

```cpp
struct sCRAFTITEM_INFO {
    DWORD MainItemCode[8];    // item categories that accept this recipe
    int   AddItem[9];         // sheltom count requirements per element slot
    int   PlusElementCode[8]; // SIN_ADD_* bitmasks -- which stat is boosted
    float AddElement[8];      // amount of stat to add
    int   ElementKind[8];     // SIN_ADD_NUM (flat) or SIN_ADD_PERCENT
    char  Doc[256];           // display description
};
```

The `SIN_ADD_*` constants (src/client/sinbaram/sinItem.h:366):

| Constant | Value | Stat |
|----------|-------|------|
| `SIN_ADD_FIRE` | `0x000001` | Fire resistance |
| `SIN_ADD_ICE` | `0x000002` | Ice resistance |
| `SIN_ADD_LIGHTNING` | `0x000004` | Lightning resistance |
| `SIN_ADD_POISON` | `0x000008` | Poison resistance |
| `SIN_ADD_BIO` | `0x000010` | Bionic resistance |
| `SIN_ADD_CRITICAL` | `0x000020` | Critical hit |
| `SIN_ADD_ATTACK_RATE` | `0x000040` | Accuracy |
| `SIN_ADD_DAMAGE_MIN` | `0x000080` | Min damage |
| `SIN_ADD_DAMAGE_MAX` | `0x000100` | Max damage |
| `SIN_ADD_ATTACK_SPEED` | `0x000200` | Attack speed |
| `SIN_ADD_ABSORB` | `0x000400` | Absorption |
| `SIN_ADD_DEFENCE` | `0x000800` | Defence |
| `SIN_ADD_BLOCK_RATE` | `0x001000` | Block rate |
| `SIN_ADD_MOVE_SPEED` | `0x002000` | Move speed |
| `SIN_ADD_LIFE` | `0x004000` | Max life |
| `SIN_ADD_MANA` | `0x008000` | Max mana |
| `SIN_ADD_STAMINA` | `0x010000` | Max stamina |
| `SIN_ADD_LIFEREGEN` | `0x020000` | Life regen |
| `SIN_ADD_MANAREGEN` | `0x040000` | Mana regen |
| `SIN_ADD_STAMINAREGEN` | `0x080000` | Stamina regen |

After a successful craft, `ItemKindCode` is set to `ITEM_KIND_CRAFT` and `ReformItem()` is called. The server function is `SendOpenMixItem()` in `OnSever.cpp`. The Mixture-Reset system (`smTRANSCODE_MIXTURE_RESET_ITEM`) undoes the sheltom insertion.

---

## Aging (Enchanting)

Aging increases an item's power tier. Maximum tier is `MAX_AGING = 20` (`src/client/sinbaram/sinTrade.h`).

### Data Structures

```cpp
struct sAGINGITEM {
    sITEM AgingItem[15];    // items in the aging window
    int   SheltomIndex[12]; // indices of consumed sheltoms
    int   AgingOkFlag;      // whether current config is valid
};
struct sAGINGITEM_INFO {
    DWORD MainItemCode;      // item category being aged
    int   PlusElementCode[8];// SIN_ADD_* boosted stats
    float AddElement[8];     // amounts
    int   ElementKind[8];    // flat or percent
    char  Doc[128];          // description
};
```

### Aging Stat Increments per Item Type

`sinSetAgingItemIncreState()` (`src/client/sinbaram/sinSubMain.cpp:2805`) applies one tier by dispatching on `item->CODE & sinITEM_MASK2`. The increments per weapon/armour type:

| Category | Stat Increment per Tier |
|----------|------------------------|
| `sinWA1` (Axe) | `sinSetDamageAging` (+1 Damage[0], +1 Damage[1]); `sinSetAttackRateAging(10)` (+10 Attack_Rating); `sinSetDurabilityAging` |
| `sinWC1` (Claw) | `sinSetDamageAging`; `sinSetAttackRateAging(5)`; `sinSetCriticalAging` (+1 crit on odd tiers) |
| `sinWH1` (Hammer) | `sinSetDamageAging`; `sinSetAttackRateAging(10)`; `sinSetDurabilityAging` |
| `sinWM1` (Staff) | `sinSetDamageAging`; `sinSetAttackRateAging(10)`; `fIncrease_Mana += 10` |
| `sinWP1` (Spear) | `sinSetDamageAging`; `sinSetAttackRateAging(5)`; `sinSetCriticalAging` |
| `sinWS1` (Bow) | `sinSetDamageAging`; `sinSetCriticalAging`; `sinSetDurabilityAging` |
| `sinWS2` (Sword) | `sinSetDamageAging`; `sinSetAttackRateAging(5)`; `sinSetCriticalAging` |
| `sinWT1` (Throwing) | `sinSetDamageAging`; `sinSetCriticalAging` |
| `sinDS1` (Shield) | `sinSetBlockRateAging` (+1 block on odd tiers); `sinSetAbsorbAging`; `sinSetDurabilityAging` |
| `sinOM1` (Off-hand) | `sinSetDefenseAging(10)` (+10% defence); `sinSetAbsorbAging`; `sinSetDurabilityAging` |
| `sinDA1/sinDA2` (Armour) | `sinSetDefenseAging(5)` (+5% defence); `sinSetAbsorbAging`; `sinSetDurabilityAging` |
| `sinDB1` (Boots) | `sinSetDefenseAging(10)`; `sinSetAbsorbAging`; `sinSetDurabilityAging` |
| `sinDG1` (Gloves) | `sinSetDefenseAging(10)`; `sinSetAbsorbAging`; `sinSetDurabilityAging` |
| `sinOA2` (Armlet) | `sinSetDefenseAging(10)`; `sinSetAttackRateAging(5)`; `sinSetDurabilityAging` |

After each tier, `Level` is incremented every 2 tiers (`if (AgingNum[0] % 2 == 0) Level++`), except at levels 100, 102, 105 and when using certain stone types that bypass level gain.

The aging result flow:
1. Client sends `smTRANSCODE_AGINGITEM` packet with `sCRAFTITEM_SERVER` (target item + sheltom codes).
2. Server `rsRecvAgingItem()` (`src/server/OnSever.cpp:13178`) validates all sheltoms via `rsCheckCopiedItem()`, deletes them from inventory.
3. If success: calls `sinSetAgingItemIncreState()` which modifies the item in-place, then `ReformItem()` re-authenticates.
4. Server saves item to disk `rsSaveAgingItemToHDD()`, logs `RecordAgingItem()`.
5. Sends updated `TRANS_ITEMINFO` back to client.

---

## Class Specialisation

When an item has `JobCodeMask != 0`, it carries class-specific bonus stats in `JobItem` (`sITEM_SPECIAL`). Only the class whose bitmask matches `JobCodeMask` gets the bonuses when the item is equipped.

`CreateDefItem()` applies specialisation with 40% base probability (raised if `SpJobCode` is specified). The specialisation also modifies requirement stats (Strength, Level, etc.) upward by a percentage defined in `sSpecialRevision[]`.

Job bit codes (`src/shared/fileread.h:136`): Each class has tiers T1–T4 at increasing bit positions, plus a T5 form.

**CRITICAL BUG — T5 Code Collision:** All T5 job codes share the **same value `0x00008000`**, which is ALSO the value of Archer T4 (`JOB_CODE_SAGITTARION`). There is no way to distinguish T5 classes from each other, or T5 of any class from Archer T4, using the bitmask alone. This is confirmed from `src/shared/fileread.h:183-205`:

```cpp
#define JOB_CODE_SAGITTARION    0x00008000  // Archer T4
#define JOB_CODE_WARLORD        0x00008000  // Fighter T5
#define JOB_CODE_METALRAGE      0x00008000  // Mechanician T5
#define JOB_CODE_BAYLOLUNT      0x00008000  // Pikeman T5
#define JOB_CODE_ISKAR          0x00008000  // Archer T5
#define JOB_CODE_VALIANT        0x00008000  // Knight T5
#define JOB_CODE_QUEENOFVALHALA 0x00008000  // Atalanta T5
#define JOB_CODE_ARCANGLE       0x00008000  // Priestess T5
#define JOB_CODE_ELEMENTALMASTER 0x00008000 // Magician T5
```

This means a T5-specialised item is indistinguishable from an Archer-T4-specialised item in the `JobCodeMask` field. Any item with `JobCodeMask = 0x8000` will grant its bonus to ALL of these classes simultaneously, not just one.

Full class bit layout (non-T5 only, each row is one class):

| Class | T1 | T2 | T3 | T4 |
|-------|----|----|----|----|
| Mechanician | `0x00000001` | `0x00000010` | `0x00000100` | `0x00001000` |
| Fighter | `0x00000002` | `0x00000020` | `0x00000200` | `0x00002000` |
| Pikeman | `0x00000004` | `0x00000040` | `0x00000400` | `0x00004000` |
| Archer | `0x00000008` | `0x00000080` | `0x00000800` | `0x00008000` (shared with all T5) |
| Knight | `0x00010000` | `0x00100000` | `0x01000000` | `0x10000000` |
| Atalanta | `0x00020000` | `0x00200000` | `0x02000000` | `0x20000000` |
| Priest | `0x00040000` | `0x00400000` | `0x04000000` | `0x40000000` |
| Magician | `0x00080000` | `0x00800000` | `0x08000000` | `0x80000000` |

---

## Inventory Layout and Weight

The inventory has 100 slots total (`INVENTORY_MAXITEM = 100`). The comment in `sinInvenTory.h:111` "(0-79 Box 80-83 Posi)" describes `InvenItemTemp`, not `InvenItem`. In `InvenItem[]` the slot-type mapping confirmed from `sinInvenTory.cpp` is:

| Range | Type | Evidence |
|-------|------|----------|
| 0–79 | Bag grid cells (6×12 = 72 visible + 8 extras) | Standard iteration bound in loops |
| 80–99 | Not assigned a special range in `InvenItem`; items at these indices can hold any type | No code treats 80–83 as a distinct block in `InvenItem` |
| 84–99 | Reserved for **special/quest items** (`SpecialItemFlag[1] == ITEM_KIND_SPECIAL = 8`); they are displayed in a separate quest-inventory window controlled by `SpecialItemShowFlag` | `sinInvenTory.cpp:3274`, `sinInvenTory.cpp:3297`, `sinInvenTory.cpp:9021–9044` |

The `sInven[INVENTORY_MAX_POS]` array (13 entries) maps equipment and potion quick-slot visual positions to `InvenItem` indices via `sInven[n].ItemIndex` (1-based). `ItemPosition` stored in each `sITEM` is the 1-based `sInven` index for that equipment slot (1=right-hand, 2=left-hand, 3=armour, 4=amulet, 5=right-ring, 6=left-ring, 7=sheltom, 8=armlet, 9=gloves, 10=boots, 11–13=potion quick slots — `sinInvenTory.cpp:164–178`). Items with `ItemPosition == 0` are in the bag (not equipped).

Weight is tracked via `smCHAR_INFO::Weight[2]` (`[0]` = current, `[1]` = max). `CheckWeight()` in `cINVENTORY` is called whenever inventory changes.

---

## Non-obvious Conventions and Gotchas

1. **`Durability[0]` vs `[1]`**: `[1]` is max durability, `[0]` is current. Repair brings `[0]` back up toward `[1]`. Aging slightly reduces `[1]` each tier via `sinSetDurabilityAging` (reduces by `Durability[1]/100 + 1`).

2. **`Damage[0/1]` and `sDamage[4]`**: The four-argument format in the `.txt` (`*공격력` key at `src/shared/fileread.cpp:3564–3572`) is `min_lo min_hi max_lo max_hi`. `CreateDefItem()` at `src/shared/fileread.cpp:5652–5654` rolls `Damage[0]` from `GetRandomPos_Normal(sDamage[0], sDamage[1])` and `Damage[1]` from `GetRandomPos_Normal(sDamage[2], sDamage[3])`, but only when `sDamage[1] || sDamage[3]` is non-zero. If both upper bounds are 0 (fixed stats), `SetLowerItem()` at `src/shared/fileread.cpp:5989–5990` assigns `Damage[0] = sDamage[0]` and `Damage[1] = sDamage[2]` directly.

3. **`fIncrease_Life/Mana/Stamina` are `float` but come from `int` range in `sDEF_ITEMINFO`**: Cast with `(float)GetRandomPos_Normal(...)`.

4. **`Resistance[]` in `sDEF_ITEMINFO` is `short sResistance[8][2]`** but in `sITEMINFO` it is `short Resistance[8]` — each element has a min/max range in the def and a single rolled value in the live instance.

5. **`ItemHeader.dwTime` is the server auth code**, not a creation timestamp. `dwCreateTime` is the actual UNIX creation time used for expiry checks and incorporated into the server hash.

6. **Dual `CheckItemForm()` implementations**: The `#ifdef _W_SERVER` block (`src/shared/playsub.cpp:4211`) validates `ItemHeader.dwTime`; the `#else` (client) block (`src/shared/playsub.cpp:4260`) validates `ItemHeader.dwChkSum`. Both functions have the same name. Exception: for gold and potions, the server also uses `GetRefromItemCode()` (client hash) instead of `rsGetItemForm_Server()`.

7. **`BackUpKey/BackUpChkSum`**: Set once when item is first created. Used to detect duplication attacks — if an item appears with the same BackUp pair but different Head/ChkSum, it is suspected copied.

8. **`Temp0 = ItemHeader.dwChkSum + CODE`**: A lightweight sanity check. Checked in `record.cpp:1053` to short-circuit obviously corrupted items.

9. **`NotUseFlag`**: Set client-side when requirements are not met. NOT authoritative — the server does its own requirement checking. An item with `NotUseFlag != 0` displays with a red tint.

10. **`ItemAgingCount[1]` vs `[0]`**: Comment in `src/shared/playsub.cpp:4431` explicitly states: "aging counter [1] is server security, [0] is client security." The server's `GetMixItemForm()` uses only `[1]` in the formula.

11. **`AginStoneKind`**: The type of aging stone used (1=basic, 2=copper ore, 3 and 4=special stones that do not increment `Level`). Controls which branch of level-increment logic runs in `sinSetAgingItemIncreState()`.

12. **`sinITEM_MASK2` for type comparison**: To check if an item is, say, armour: `(item.CODE & sinITEM_MASK2) == sinDA1`. The mask constants `sinWA1`, `sinDA1`, etc. are designed so that `sinWA1 & sinITEM_MASK2 == sinWA1`.

13. **Two hash functions with the same field set**: `GetRefromItemCode()` (client, `src/shared/playsub.cpp:3768`) and `rsGetRefromItemCode()` (server v1, `src/shared/playsub.cpp:3842`) hash exactly the same fields in the same order, but the `rsReformStateCode` vs `ReformStateCode` functions are separate. The v2 algorithm in `ItemForm2.h` hashes the same fields in a different order (floats first).

14. **`*드롭파일` redirection**: Closes the current file and opens a new one, continuing to parse into the same `sDEF_ITEMINFO`. Commonly used so multiple items share the same stat block.

15. **`NotSell_Item_CODE[]` / `NotDrow_Item_CODE[]` / `NotSet_Item_CODE[]`**: Hard-coded blacklists in `sinItem.cpp:51–61`. Quest weapons (`sinQT1|sin07` and `sinQT1|sin08`) cannot be sold, dropped, or equipped through normal UI paths. Additionally the KIND blacklists block `ITEM_KIND_QUEST_WEAPON` items universally.

16. **sinNN index gap**: The `sin26` macro value (`0x00002A00`) is NOT `26 * 0x100 = 0x1A00`. The range 0x1A00–0x2900 is skipped. Only sin01–sin25 are sequential (0x0100–0x1900). From sin26 onward, the mapping jumps to start at 0x2A00. Any code that assumes the sinNN value equals `N * 0x100` will be wrong for indices 26 and above.

17. **`sinOS1` is in the armour category**: `sinOS1 = 0x02350000` uses the `0x02` top byte (same as armour), not `0x03` (accessories). This is likely historical — sheltoms are inserted into equipment, not worn directly.

---

## Client-vs-Server Differences

| Concern | Client (`#ifdef _W_SERVER` absent) | Server (`#ifdef _W_SERVER`) |
|---------|-----------------------------------|-----------------------------|
| `ReformItem()` | Only updates auth for gold/potion items | Always updates all auth fields and calls `rsReformItem_Server()` |
| `CheckItemForm()` | Compares `ItemHeader.dwChkSum` vs `GetRefromItemCode()` | Compares `ItemHeader.dwTime` vs `rsGetItemForm_Server()` (except gold/potions check client hash) |
| `rsGetItemForm_Server()` | Returns `TRUE` (no-op stub) | Computes via `rsGetItem_ServerForm()` in `ItemForm2.h` |
| `GetMixItemForm()` | Returns 0 | Computes the 16-bit aging protect code |
| `ReformMixItem()` | No-op | Sets `ItemAgingProtect[0]` |
| Item catalogue `sItem[]` | Assembled before entry from shared type providers in `ItemCatalog.cpp`; resources initialized by `cITEM` | Identical definitions and generated indices; OpenItem loads separate randomized-stat templates |
| Inventory | `cINVENTORY` with DirectDraw surfaces and UI | Server has no UI; item tracking via SQL records |

---

## Connection to Other Systems

- **Character stats** (`src/client/sinbaram/sinCharStatus.cpp`): When items are equipped, `SetItemToChar()` applies `sITEMINFO` fields to `smCHAR_INFO` stat totals. Specialisation bonus from `JobItem` is added only if `JobCodeMask` matches the character's job bitmask.
- **Drop system** (`bin/Server/GameServer/*.zhoon`): Drop tables reference items by their `sItem[].LastCategory` code. The `*드롭파일` field in OpenItem files often points to `.zhoon` drop-table files.
- **Network protocol** (see `docs/networking/protocol-packets.md`): `TRANS_ITEMINFO` is the primary item packet. Authentication codes must be verified server-side before any item action is applied.
- **OpenItem format** (see `docs/data/openitem-format.md`): Companion document with additional examples of OpenItem file layouts.
- **Crafting UI** (`src/client/sinbaram/sinTrade.cpp`, `sinTrade.h`): `cAGING` and the craft-item UI send `sCRAFTITEM_SERVER` packets. The server validates and processes them in `rsRecvAgingItem()` / `SendOpenMixItem()`.
- **Premium/billing items** (`src/client/sinbaram/HaPremiumItem.cpp`): ForceOrbs, billing potions, and shop items use `sinFO1`, `sinGP1`, `sinGP2`, `sinBC1`, `sinBI1`, `sinBI2` category codes. Their activation paths go through `UseForceOrb()` and related `cINVENTORY` methods.
- **Quest system** (`src/client/sinbaram/sinQuest.cpp`): Quest items use `sinQT1` category. `FiltQuestItem()` in `netplay.cpp` prevents quest items from being dropped or traded through normal channels.
- **Wing quest** (`src/client/sinbaram/sinInvenTory.cpp:sinWingQuestNpc()`): Uses the `sinWingItem.h` recipe table and `sinQW1` item codes.

---

## Item Code Filename Naming Convention

OpenItem filenames follow a structured naming pattern matching `sItem[].LastCategory`:

- Weapons: `WA` (Axe), `WC` (Claw), `WH` (Hammer), `WM` (Magical), `WP` (Pole), `WS` (Shooter/Bow), `WS2` (Sword), `WT` (Throwing)
- Armour: `DA` (Armour), `DB` (Boots), `DG` (Gloves), `DS` (Shield)
- Accessories: `OA1` (Amulet), `OA2` (Armlet), `OR` (Ring), `OS` (Sheltom)
- Potions: `PM` (Mana), `PL` (Life), `PS` (Stamina)
- Event/Special: `BC` (bonus coupon), `BI` (billing), `GP` (game point), `QW` (wing quest), `SP` (special)
- Make items: `MA1`/`MA2`
- Recipes: `WR` (weapon recipe), `DR` (armour recipe)

Three-digit suffix is the individual item number within that category (matches the `sinNN` index value / 0x100, but see the sinNN gap note above for index numbers 26+).

---

## Key Function Signatures

```cpp
// src/shared/fileread.cpp:3328
int DecodeItemInfo( char *szItemFile, sDEF_ITEMINFO *lpDefItem );

// src/shared/fileread.h:121-123
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode=0 );
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode, int ItemNormam );

// src/shared/fileread.h:126
int SetLowerItem( sDEF_ITEMINFO *lpDefItem );  // fills item with minimum possible stats

// src/shared/playsub.cpp:4126
int ReformItem( sITEMINFO *lpItemInfo );        // full auth refresh (server meaningful)

// src/shared/playsub.cpp:4172
int ReformItem_AdjustTime( sITEMINFO *lpItemInfo, int TimeAdjust ); // for time-limited items

// src/shared/playsub.cpp:4211 (server) / 4260 (client)
int CheckItemForm( sITEMINFO *lpItemInfo );     // TRUE = auth valid

// src/shared/playsub.cpp:4445
int ReformMixItem( sITEMINFO *lpItemInfo );     // update aging checksum

// src/shared/playsub.cpp:4454
int CheckMixItem( sITEMINFO *lpItemInfo );      // TRUE = aging checksum valid

// src/shared/playsub.cpp:3768
static DWORD GetRefromItemCode( sITEMINFO *lpItemInfo, int Key );  // client hash

// src/shared/playsub.cpp:3842 (server only)
static DWORD rsGetRefromItemCode( sITEMINFO *lpItemInfo, int Key ); // server hash v1

// src/shared/ItemForm2.h:205 (server only, when _NEW_ITEM_FORMCODE2)
static DWORD rsGetRefromItemCode2( sITEMINFO *lpItemInfo, int Key ); // server hash v2

// src/shared/ItemForm2.h:269 (server only)
DWORD rsGetItem_ServerForm( sITEMINFO *lpItemInfo ); // dispatches to appropriate hash

// src/shared/playsub.cpp:4414 (server only)
short GetMixItemForm( sITEMINFO *lpItemInfo );  // compute aging protect code

// src/client/sinbaram/sinSubMain.cpp:2805
int sinSetAgingItemIncreState( sITEMINFO *pItem );  // apply one aging tier

// src/server/OnSever.cpp:13178
int rsRecvAgingItem( rsPLAYINFO *lpPlayInfo, sCRAFTITEM_SERVER *pCraftItem_Server );

// src/server/OnSever.cpp:36245
int SetAgingItem( sITEMINFO *pItem, int AgingNum ); // set item to given aging tier directly
```
