# Items & Inventory System

## Purpose

The item system manages every in-game object a player can possess: weapons, armour, accessories, potions, event items, and currency. Items are defined by `sITEMINFO` structs whose fields are sourced at server startup from text files under `bin/Server/GameServer/OpenItem/`. Each live `sITEMINFO` carries a dual-layer cryptographic integrity code (`ItemHeader.dwChkSum` and `ItemHeader.dwTime`) computed by `ReformItem()` on the server and verified by `CheckItemForm()` / `CheckMixItem()`. The client inventory is managed by `cINVENTORY` (`src/game/items/sinInvenTory.h/.cpp`) and the shared item catalogue lives in `sItem[MAX_ITEM]` (`src/game/items/ItemTable.cpp`). Enchanting (called "aging") and crafting ("mix item") each modify `sITEMINFO` in-place and then re-authenticate the item.

---

## Key Files

| Path | Role |
|------|------|
| `src/game/items/sinItem.h` | Public facade exposing item constants, data types, controller and shared inventory/catalogue declarations |
| `src/game/items/ItemConstants.h` | Category/ordinal macros, `MAX_ITEM`, equip masks, item kinds and sound constants; `sinITEM_MASK1/2/3` remain in `app/playmain.h` |
| `src/game/items/ItemTypes.h` | `sITEM_CREATE`, `sITEM_SPECIAL`, `sITEMINFO`, `sITEM`, prices and requirements; member order and native layout are part of the existing consumers' contract |
| `src/game/items/ItemController.h` | `cITEM` API and privately owned tooltip state |
| `src/game/items/ItemTable.cpp/.h`, `catalog/*.cpp/.h` | Shared mutable `sItem[MAX_ITEM]` storage, once-only startup assembly and private category data tables |
| `src/game/items/sinItem.cpp` | Controller lifecycle/input, temporary/mouse items, restriction lists and catalogue checksum calculation |
| `src/game/items/tooltip/ItemTooltip.cpp` | Main item tooltip formatting and class-specialisation text |
| `src/game/items/tooltip/ItemTooltipSpecial.cpp` | Supplemental item tooltip formatting (`ShowItemInfo2`) |
| `src/game/items/tooltip/ItemTooltipRender.cpp` | Tooltip layout, frame/icon drawing and text drawing |
| `src/game/items/sinInvenTory.h` | `cINVENTORY` class declaration, `sINVENTORY` slot struct, inventory limits and UI constants |
| `src/game/items/sinInvenTory.cpp` | Client inventory logic: auto-place, equip, pick-up, sell, repair, potion use, ForceOrb use, weight check |
| `src/app/config/fileread.h` | `sDEF_ITEMINFO` (min/max ranges for randomised stats), `DecodeItemInfo()`, `CreateDefItem()`, `SetLowerItem()`, `GetRandomPos()`, job code defines |
| `src/app/config/fileread.cpp` | `DecodeItemInfo()` — full OpenItem `.txt` parser (lines 3327–3999); `CreateDefItem()` — rolls random stats from ranges and applies job specialisation; `SetLowerItem()` — sets stats to minimum values |
| `src/game/world/playsub.cpp` | `ReformItem()` (line 4126), `CheckItemForm()` (lines 4211 server / 4260 client), `GetRefromItemCode()` (line 3768), `rsGetItemForm_Server()` (line 3908), `rsReformItem_Server()` (line 3943), `ReformMixItem()` / `CheckMixItem()` (lines 4445–4466), `GetMixItemForm()` (line 4414), `CompareItems()` (line 3973) |
| `src/game/items/ItemForm.h` | Language-keyed constants (`ITEM_FORM_ADD1/ADD2/MULT/START_MASK/CODE_MASK/CODE_SHIFT`) for `_NEW_ITEM_FORMCODE2` variant — used by `rsGetRefromItemCode2()`. The active code is included by `#ifdef _NEW_ITEM_FORMCODE3 #include "ItemForm2.h" #else #include "ItemForm.h" #endif` at `src/game/world/playsub.cpp:3901` |
| `src/game/items/ItemForm2.h` | Updated revision of the same constants — included when `_NEW_ITEM_FORMCODE3` is defined (replaces ItemForm.h). Contains `rsGetRefromItemCode2()` and `rsGetItem_ServerForm()` |
| `src/app/config/NetType.h` | Enables `_NEW_ITEM_FORMCODE_`, `_NEW_ITEM_FORMCODE2`, `_NEW_ITEM_FORMCODE3` (all three currently active) |
| `src/app/sinSubMain.cpp` | `sinSetAgingItemIncreState()` (line 2805) — applies one aging tier's stat increments; helpers `sinSetDamageAging` (2736), `sinSetDefenseAging`, `sinSetAttackRateAging`, `sinSetAbsorbAging`, `sinSetCriticalAging`, `sinSetBlockRateAging`, `sinSetDurabilityAging` (2724) |
| `src/game/social/trade/sinTrade.h` | `sCRAFTITEM_SERVER`, `sAGINGITEM`, `sAGINGITEM_INFO`, `sMIXTURE_RESET_ITEM_SERVER`, `cAGING` class, `MAX_AGING` (20) |
| `src/game/items/sinCraftItem_Server.h` | Static table of all sheltom-craft recipes — each entry encodes which item categories accept the sheltom, which stat is boosted, and by how much |
| `src/game/items/sinMakeItem.h` | "Make Item" recipe table: maps `sinMA1/sinMA2` ingredient combos to quest-item output codes |
| `src/presentation/effects/sinWingItem.h` | Wing-quest recipe table: pairs of Wing-parts and gold costs that produce the next wing tier |
| `src/server/OnSever.cpp` | `rsRecvAgingItem()` (line 13178), `SetAgingItem()` (line 36245), `SendOpenMixItem()` (line 12685), `SendOpenAgingItem()` (line 12947); server-side item delivery (`rsAddInvenItem`), deletion (`rsDeleteInvenItem`), verification calls |
| `src/persistence/characters/record.cpp` | Save/load of player item data to/from the database; `ReformItem()` called on every loaded item to refresh authentication codes |
| `src/network/dispatch/netplay.cpp` | Client-side packet dispatcher handling `smTRANSCODE_PLAYITEM`, `smTRANSCODE_PUTITEM`, `smTRANSCODE_GETITEM`, `smTRANSCODE_DELITEM`, `smTRANSCODE_CRAFTITEM`, `smTRANSCODE_AGINGITEM`, etc. |
| `src/network/protocol/smPacket.h` | `TRANS_ITEMINFO` (line 2033), `TRANS_ITEM_CODE`, `TRANS_ITEMINFO_GROUP`, packet structs; all `smTRANSCODE_*ITEM*` opcode constants |
| `src/app/playmain.h` | `sinITEM_MASK1 = 0xFF000000`, `sinITEM_MASK2 = 0xFFFF0000`, `sinITEM_MASK3 = 0x0000FFFF` (these are defined here, NOT in sinItem.h) |
| `bin/Server/GameServer/OpenItem/*.txt` | One text file per item (EUC-KR encoded); ground-truth stat definitions. ~984 files. |

---

## Catalogue indices and equipped appearance

`src/game/items/ItemTable.cpp` defines zero-initialized `sItem[MAX_ITEM]` storage.
`Priston::Items::InitializeItemTable()` populates it from the category modules.
Their assembly order supplies runtime item indices; client and server must use
the same order for equipment fields that transmit those indices. The unused
array tail remains zero-filled. `GetSinItemNumFromCode` in
`game/actors/character.cpp` returns the first index whose CODE matches, or `-1`
if none matches, through `Priston::Items::ItemIndexFromCode`: installing the
catalogue also builds a CODE-to-index and an ASCII case-folded
LastCategory-to-index map over the whole array, keeping the lowest index of
each key (`ItemIndexFromCategory` serves `FindItemByCategory`, used by animation
weapon identity). The identity fields never change after installation; a table
filled without `InitializeItemTable` (tests) is scanned instead. Consequently a
search for CODE zero can match an unused slot; this is not a registered item
identity. `DecodeItemInfo` resolves an OpenItem content name by
a case-insensitive scan of `sItem[].LastCategory`.

Each category `.cpp` owns a private `const sITEM entries[]` aggregate table. Its
header exposes a function returning `ItemCategory`, a borrowed pointer/count
view valid for the process lifetime. Counts are deduced from the arrays; there
is no manually numbered registration sequence or second item-definition schema.
The assembler copies complete records into the native mutable array:
inventory/warehouse/trade paths cache surfaces in `sItem[].lpTempItem` and copy
whole `sITEM` records. The category tables remain immutable and are not resource
caches. Neither the views nor assembly allocate heap storage.

The common `WinMain` calls `InitializeItemTable()` before configuration loading,
model decoding, networking and dispatch to `ServerWinMain`. Non-Windows hosts
also enter this common function. Console gameplay test hosts call initialization
at the start of their own `main`, because they bypass `WinMain`. Any new host
that consumes items must follow the same contract; global constructors must
not consume the table before this explicit initialization.

Initialization sums category counts against `MAX_ITEM` before copying anything.
On overflow it writes a diagnostic to stderr and returns false, leaving storage
untouched; production startup exits with status 1. A function-local static caches
the result. Subsequent calls neither rebuild the table nor clear mutable item
data or surfaces. Initialization runs on the startup thread before consumers;
its once-only guard does not synchronize later gameplay writes to `sItem`.

Families are identified by `CODE & sinITEM_MASK2`, not inferred from filenames,
English names or equip slots. Each family occupies one contiguous block:

| Module (`.cpp` and `.h`) | Families |
| --- | --- |
| `Weapons` | `sinWA1`, `sinWC1`, `sinWH1`, `sinWM1`, `sinWP1`, `sinWS1`, `sinWS2`, `sinWT1` |
| `Armors` / `Robes` | `sinDA1` / `sinDA2` |
| `Equipment` | `sinDB1`, `sinDG1`, `sinDS1` |
| `Accessories` | `sinOA1`, `sinOA2`, `sinOM1`, `sinOR1`, `sinOR2`, `sinOS1` |
| `Consumables` | `sinPM1`, `sinPL1`, `sinPS1`, `sinEC1`, `sinFO1`, `sinSE1`, `sinGP1`, `sinGP2` |
| `Crafting` | `sinMA1`, `sinMA2`, `sinWR1`, `sinDR1` |
| `SpecialItems` | `sinBS1`, `sinPR1`–`sinPR4`, `sinQT1`, `sinSP1`, `sinQW1`, `sinGF1`, `sinPZ1/2`, `sinCH1`, `sinSD2`, `sinBC1`, `sinBI1/2` |
| `Currency` | `sinGG1`; this module is assembled last |

Runtime positions are not permanent identities. Reordering requires rebuilding
and restarting both roles together and verifying animation bindings and all
position-based consumers. In particular, server `CheckInvenItemPosition`'s
equipment validation scans until Gold (`sinGG1 | sin01`); every equipment entry
must precede Gold. Gold and Exp close the active entries before the zero tail.
`CheckItemTable` also computes an index-dependent checksum, but its comparison
and reporting block is commented out; it is not an active reorder rejection.
Duplicate registrations are retained; first-match lookup behavior must not be
changed inadvertently by deduplication or a different lookup implementation.

Saved item identity remains `sITEMINFO::CODE`, with instance authentication,
stats, inventory location and equip position retained separately. Do not confuse
`sITEMINFO::Index`, which callers also use for shop/inventory slot bookkeeping,
with the position of a definition in `sItem`. Category assembly changes neither
the CODE constants nor the item-record layouts or their serializers.

Adding an entry does not assign a separate numeric sequence: place the original
`sITEM` aggregate fields in the appropriate family block, retain the symbolic
CODE constants, and supply the matching server OpenItem/assets. The name
(`ItemNameIndex`) is the item's English `*Name`, ASCII: `ItemDisplayName` shows
it in place of a definition name that is not ASCII. The catalogue files were
UTF-8 with a byte order mark and 477 names Korean (466 as text, 11 as CP949
escapes); MSVC compiled the text ones to `?` (C4566, 2,199 of the build's 2,396
distinct warnings), which the fallback then showed. 390 names now come from the
items' OpenItem `*Name`, 87 (items the server data does not define, or whose
`*Name` is not ASCII or is `?`) were translated. `item-organization` requires
every catalogue name to be non-empty ASCII without `?`. The files are CP949 without a byte order
mark like every source (`source-encoding`), compiled with
`/source-charset:.949 /execution-charset:.949`.

Player INX weapon filters are a separate source of catalogue references.
`BindAnimationItems` resolves the supplied asset's weapon ordering into current
`sItem` indices when reading the model, before the animation selector uses it.
Neither sharing the catalogue between roles nor preserving numeric item CODEs
alone is enough to interpret an imported asset's positions. See the
[player weapon-reference binding](../data/inx-and-model-index-format.md#player-weapon-reference-binding)
for layout identification, unavailable-item behavior and the unchanged writer.

`sinSetCharItem` converts an equipped armor CODE to a body-table slot using
`(CODE & sinITEM_MASK3) >> 8` directly, retaining the encoded ordinal's gap.
No subtraction or catalogue-position lookup is applied to this slot. In
particular, `sin25` selects slot 25 and `sin26` selects slot 42; compacting the
latter by subtracting 17 would alias the two independently registered items.
`SetPlayerArmor(int armor)` in `game/actors/ActorAppearance.cpp` accepts this
slot, not an item catalogue index. `PlayerArmor` caches the last requested slot.
It suppresses an equal request before converting the special input `-1` to
slot zero, so `-1` forces the default-body request even when slot zero is cached.
The zero-CODE equipment path uses this forced request; ordinary unequip uses
zero. Big-head expiration invalidates the cache with `PlayerArmor = -1` and
requests the saved slot again. Loading or headless players reject changes.

`SetChrArmor(smCHAR*, int ItemNum)` receives a catalogue index instead and
performs the same CODE-to-slot calculation; a negative index selects slot zero.
It rejects hidden, loading or headless actors and an index already recorded in
`wStickItems[smPLAYBUFF_ITEM_BODY]`. Its caller supplies a valid actor and array
index. Both setters cap the body slot at `ARMOR_FILE_MAX - 1`, map a job greater
than `MAX_JOBNUM` to job zero, and use `ArmorJobNum` to select the class row.
They select `szArmorNumFile_Comic` for `0x1000 < SizeLevel <= 0x1002`, otherwise
`szArmorNumFile`, and prepend `szArmorDirectory` to the selected filename.
These tables are defined in `game/actors/ActorModelCatalog.cpp`.
The setters mark `PatLoading`, call `AddLoaderPattern` with the existing head,
and return request acceptance without forwarding the loader's success value.

Dragon Armor (`sinDA1 | sin22`, DA122) uses body slot 22. In both tables, armor
class rows 0–5 select `A022.ini`, `B022.ini`, `C022.ini`, `D022.ini`, `mA022.ini`
and `mB022.ini` respectively. This is independent of DA122's position in `sItem`.
Robe rows and costume slots are separate mappings. Asset numbering is not a
universal formula: adjacent item codes must not be shifted automatically.
The current physical-class tables also map Phoenix (DA123) to descriptor 022;
the distinct intended Dragon/Phoenix appearance is unresolved. Descriptor 023
belongs to the existing Frenzy mapping; moving Phoenix there is not a validated
resolution of that ambiguity.

`ARMOR_FILE_MAX` is `(sin58 >> 8) + 1` (75 slots). Slots 26 through 41 are an
unused encoded interval populated with the class's default descriptor. Existing
costume identifiers retain their previous normal/comic filenames at the direct
encoded slots 47 through 71; `sin55` retains the final costume selected by the
former table's upper clamp. New body entries occupy these explicit mappings:

| Item identifiers (armor / robe) | Symbolic ordinal | Body slot | Descriptor number |
| --- | --- | --- | --- |
| DA126 / DA226 | `sin26` | 42 | 025 |
| DA127 / DA227 | `sin27` | 43 | 026 |
| DA128 / DA228 | `sin28` | 44 | 027 |
| DA129 / DA229 | `sin29` | 45 | 028 |
| DA301 / DA401 | `sin30` | 46 | 029 |
| DA302 / DA402 | `sin56` | 72 | 030 |
| DA303 / DA403 | `sin57` | 73 | 031 |
| DA304 / DA404 | `sin58` | 74 | 032 |

Physical-class rows use prefixes `A`, `B`, `C`, `D`, `mA`, `mB`; the Priestess
and Magician robe rows use `mC` and `mD`. Both normal and comic tables contain
these mappings. CODEs, item serialization and INX files do not change with the
table indexing. The native `PlayerArmor` cache stores the encoded body slot;
the network equipment path still carries the catalogue index and resolves CODE
before selecting a descriptor.

### Official content identifiers and server definitions

The official wiki's image basename identifies the inventory/drop content
(`ItDA404.png` means `DA404`); it does not define the numeric C++ family or
ordinal. Registrations use existing symbolic families and unused `sinNN` values.
For example, DA404 is `sinDA2 | sin58`, and the Dama Flamejante bracelet OA252
is `sinOA2 | sin35`; the numeric suffix is not an expression to evaluate.
Existing timed/event identifiers remain occupied and must not be repurposed.

The following category modules contain the additional standard-server content.
Alternate Cronus-server stat tables on the same wiki pages are not separate
identities and are not mixed into the standard definition:

| Module/family | Additional content identifiers |
| --- | --- |
| Weapons / `sinWA1` | WA126–132 |
| Weapons / `sinWC1` | WC125–131 |
| Weapons / `sinWH1` | WH127–133 |
| Weapons / `sinWM1` | WM127–133 |
| Weapons / `sinWP1` | WP126–132 |
| Weapons / `sinWS1` | WS127–133 |
| Weapons / `sinWS2` | WS229–235 |
| Weapons / `sinWT1` | WT126–132 |
| Armors / `sinDA1` | DA126–129, DA301–304 |
| Robes / `sinDA2` | DA226–229, DA401–404 |
| Equipment / `sinDS1` | DS124–129, DS155 |
| Equipment / `sinDG1` | DG124–131 |
| Equipment / `sinDB1` | DB124–129, DB144, DB150 |
| Accessories / `sinOM1` | OM125 |
| Accessories / `sinOA2` | OA224–230, OA252 |
| Accessories / `sinOA1` | OA123–126, OA129, OA144 |
| Accessories / `sinOR1`, `sinOR2` | OR123–126, OR129; OR248 |
| Accessories / `sinOS1` | OS115–117 |

Every registered content identifier requires an OpenItem definition with the
matching code token. Dormant definitions may already exist even when there is
no catalogue entry. Wiki combat attributes and requirements do not establish
price, weight or durability: existing definitions retain those values. The
explicitly provisional new definitions inherit these values from the previous
listed tier of the same category:

| Definition | Source | Price | Weight | Durability range |
| --- | --- | ---: | ---: | --- |
| DA304 | DA303 | 2,800,000 | 192 | 180–210 |
| DA403, DA404 | DA402, then DA403 | 2,300,000 | 128 | 140–160 |
| DS155 | DS128 | 2,620,000 | 141 | 250–300 |
| DB144 | DB129 | 950,000 | 66 | 205–215 |
| OA252 | OA230 | 1,020,000 | 59 | 200–210 |
| WA132 | WA131 | 2,650,000 | 122 | 280–300 |
| WC131 | WC130 | 2,350,000 | 85 | 204–228 |
| WH133 | WH132 | 2,000,000 | 130 | 230–240 |
| WM133 | WM132 | 1,980,000 | 80 | 220–230 |
| WP132 | WP131 | 2,550,000 | 115 | 240–258 |
| WT132 | WT131 | 2,080,000 | 58 | Unspecified in source; zero-initialized |

Weapon handedness belongs to the shared native `sITEM.Class`, not an OpenItem
stat or the model attachment hand. `ITEM_CLASS_WEAPON_ONE` uses the right-hand
slot mask; `ITEM_CLASS_WEAPON_TWO` combines both hand masks. `SetModelPosi`
selects the visual attachment and `WeaponClass` selects melee, ranged or casting
behavior. These fields are independent. For the identifiers listed above:

| Families | Class | Attachment | WeaponClass | Inventory grid |
| --- | --- | --- | --- | --- |
| `sinWA1`, `sinWH1`, `sinWP1`, `sinWS2` | `ITEM_CLASS_WEAPON_TWO` | `INVENTORY_POS_RHAND` | `ITEM_WEAPONCLASS_NOT_SHOOTING` | 2 × 4 |
| `sinWM1` | `ITEM_CLASS_WEAPON_TWO` | `INVENTORY_POS_RHAND` | `ITEM_WEAPONCLASS_CASTING` | 2 × 4 |
| `sinWS1` | `ITEM_CLASS_WEAPON_TWO` | `INVENTORY_POS_LHAND` | `ITEM_WEAPONCLASS_SHOOTING` | 2 × 4 |
| `sinWC1` | `ITEM_CLASS_WEAPON_ONE` | `INVENTORY_POS_RHAND` | `ITEM_WEAPONCLASS_NOT_SHOOTING` | 2 × 3 |
| `sinWT1` | `ITEM_CLASS_WEAPON_ONE` | `INVENTORY_POS_RHAND` | `ITEM_WEAPONCLASS_SHOOTING` | 1 × 4 |

Do not generalize this table to an entire family: existing swords, axes, hammers
and magic weapons include one-hand entries; WM126 (Freyja Wand), for example,
remains one-handed. Bows attach on the left while occupying both equipment
slots. `cINVENTORY::SetTwoHandItem` creates the left-hand inventory placeholder
and normalizes an item dropped into equipment position 2 to position 1 without
changing its model attachment. See
[inventory equipment](inventory-and-equipment.md) for slot/placeholder behavior.
The animation binding resolves only verified imported weapon references to
current catalogue indices. Unidentified references are not assigned newly
registered items by extending content ordinals. A new tier outside the verified
ranges uses the preceding bound CODE with the same family, handedness, attack
mode and attachment for animation only; exact authored subtypes and temporary
model aliases remain distinct. Subsequent fallback selection is restricted to
the same family, handedness and attack mode. New registrations do not require
asset conversion or a different equipped model. See the
[weapon binding contract](../data/inx-and-model-index-format.md#player-weapon-reference-binding).

English display names are provided through the existing `*E_NAME` keyword,
normally in the chained `name/*.zhoon` file; there is no name override table in
the parser. Other locale names remain independent. Installed OpenItem content
is under the ignored `bin/` tree and must be included explicitly when packaging
or versioning a content update; rebuilding executables does not recreate it.

Conditional named-set bonuses in the wiki are not unconditional item stats.
The current registrations supply the supported base and job-specialization
attributes but do not implement these set bonuses or new set activation logic.
They also do not add drop-table entries, shop stock, crafting recipes or aging
rules. Adding a sheltom registration does not implicitly define its use in a
recipe. See [OpenItem parsing and generation](../data/openitem-format.md) for
stat ranges and the opt-in specialization HP regeneration range.

## Tooltip state and lifetime

`cITEM` owns a zero-initialized private `TooltipState` by value. The main and
supplemental builders and the renderer operate on the same instance; no tooltip
scratch buffers, line arrays, requirement flags or price scratch values are
exported as globals. The builders retain their existing per-call resets. State
is not recreated between the main/supplemental/render calls, and no heap
allocation is introduced for the state. These routines run on the gameplay/UI
thread; private ownership does not make concurrent calls on one controller safe.

Inventory, shop and trade code request display using
`cItem.SetTooltipDisplay(int mode)`: 0 hides, 1 selects `dsARRAY_TOP`, and the
existing mode 2 selects `dsARRAY_BOTTOM`. This method only stores the mode;
it does not regenerate text or draw. `cITEM::Main` clears the mode each frame;
the existing UI callers/builders then decide whether to show a tooltip.
`DrawItemText` returns false while hidden. The item data structures used by
inventory, saves and packets do not contain tooltip state; `cITEM` is a runtime
controller, not one of those serialized records.

## Item CODE Layout

Every item has a 32-bit `CODE` field (DWORD). The three masks from `src/app/playmain.h` partition it:

```
Bits 31-24  (sinITEM_MASK1 = 0xFF000000)  -- top-level type (weapons, armour, etc.)
Bits 23-16  (sinITEM_MASK2 = 0xFFFF0000)  -- sub-category (weapon type, armour slot)
Bits 15-0   (sinITEM_MASK3 = 0x0000FFFF)  -- item index within sub-category
```

The `sinITEM_MASK2` value of a category constant equals that constant directly (e.g., `sinWA1 = 0x01010000`, masked with `0xFFFF0000 = 0x01010000`). Type comparisons are always done as `(item.CODE & sinITEM_MASK2) == sinDA1`, never with `sinITEM_MASK1` alone.

### Item Index Encoding (sinNN macros)

Individual item indices within a sub-category are encoded as `sin00` through `sin98` in `src/game/items/sinItem.h:211`. **Important: they are NOT simply `N * 0x100`.** The encoding has a gap:

- `sin01` through `sin25`: sequential, `sin_N = N * 0x100`. So `sin01 = 0x00000100`, `sin25 = 0x00001900`.
- `sin26` through `sin47`: jump to `0x00002A00` through `0x00003F00`. The range `0x1A00`–`0x2900` (16 values) is entirely unused.
- `sin48` through `sin98`: continue from `0x00004000` through `0x00007200`, each step `+0x100`.

The bottom byte of `sinITEM_MASK3` (bits 7-0) is always `0x00` for all `sinNN` macros (confirmed: grepping `src/` for `& 0xFF` on item `CODE` fields finds no hits that extract this byte independently). No source code reads the bottom byte of a sinNN index independently; it is effectively reserved (`src/app/sinSubMain.h:284` declares the array `extern`, `src/game/items/sinItem.h:211` defines `sinNN` macros with bottom byte always `0x00`).

Full item CODE example: Stone Axe = `sinWA1 | sin01 = 0x01010000 | 0x00000100 = 0x01010100`.

Gold currency: `CODE = sinGG1 | sin01 = 0x05010100`. The server identifies the "collect gold" action by checking `CODE == (sinGG1|sin01)` AND `ItemKindCode == smTRANSCODE_COLLECTMONEY` (`src/server/OnSever.cpp:22961`).

### Category Constants (src/game/items/sinItem.h)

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
| `sinWN1` | `0x01090000` | Phantoms (Shaman only) |
| `sinWD1` | `0x010A0000` | Daggers (Assassin only) |
| `sinWV1` | `0x010B0000` | Vambraces (Martial Artist only) |

The three newer families come from the ePT client: their item table rows (size,
two-handed class, sound, attack kind) are those of `game.exe`, and their GameServer
definitions are those of pristonworld.com/EPT (tiers 01–37: Normal Dagger … Anima
Dagger, Shield Phantom … Anima Phantom, Vambrace … Anima Vambrace; timed 51–53;
Dark 57, vambraces also 54–56). Tiers 36–37 have no model in any client and reuse
tier 35's model through `DorpItem`; their icons come from the same site.
`ExclusiveWeaponJob(code)` (`sinInvenTory.cpp`) names the only class that may use a
family; `CharOnlySetItem` marks the item unusable for any other class, and the
Martial Artist cannot use any weapon but a vambrace.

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

### `sITEM_CREATE` (src/game/items/sinItem.h:391)

Authentication header embedded in every live `sITEMINFO`.

| Field | Type | Meaning |
|-------|------|---------|
| `Head` | `DWORD` | Primary auth key. Set by server to `ItemFormKey + GetCurrentTime()` during `ReformItem()`. Used as the checksum seed. |
| `dwVersion` | `DWORD` | Item auth format version. Currently 12 (`src/game/world/playsub.cpp:4122`). |
| `dwTime` | `DWORD` | Server-side validation code. Set by `rsReformItem_Server()` to `rsGetItem_ServerForm(lpItemInfo)`. |
| `dwChkSum` | `DWORD` | Client-side checksum — output of `GetRefromItemCode(lpItemInfo, Head)`. |

### `sITEM_SPECIAL` (src/game/items/sinItem.h:398)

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

### `sITEMINFO` (src/game/items/sinItem.h:427)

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
| `Index` | `int` | Caller-specific item index, including shop/inventory slot bookkeeping; not a persistent definition identity |
| `PotionCount` | `int` | Stack count for potions; 0 for non-stackable items |
| `Resistance[8]` | `short[8]` | Elemental resistances: indexes 0-7 = Bionic, Earth, Fire, Ice, Lightning, Poison, Water, Wind |
| `Sight` | `int` | Vision range modifier — accumulated from all equipped items in `SetItemToChar()` (`src/game/items/sinInvenTory.cpp:5324`) and added to `sinChar->Sight` (base 180) at line 6132. Affects the player's aggro/sight radius. |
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
| `EffectBlink[2]` | `short[2]` | `[0]` = glow period (in ticks), `[1]` = effect integrity checksum: computed as `EffectColor[0]+EffectColor[1]+EffectColor[2]+EffectColor[3]+(short)DispEffect` when `EffectBlink[0] != 0` (`src/app/config/fileread.cpp:3993–3995`). The client does not validate this field directly; it is included in the item authentication hash via `ReformStateCode(EffectBlink, 4)` (`src/game/world/playsub.cpp:3819`) and `CompareStateCode` (`src/game/world/playsub.cpp:4026`). A server-side explicit rejection (`if (cnt) result=FALSE`) for `EffectBlink[1]` was implemented but is fully commented out inside `#ifdef _LANGUAGE_CHINESE` (`src/server/OnSever.cpp:15586–15602`), so it has no effect in the shipping build. |
| `EffectColor[4]` | `short[4]` | R, G, B, A glow colour for unique items |
| `DispEffect` | `DWORD` | Display-effect index |
| `JobCodeMask` | `DWORD` | Which class (job) this specialisation applies to. Uses the `JOB_CODE_*` bitmask from `src/app/config/fileread.h`. 0 = no specialisation. |
| `JobItem` | `sITEM_SPECIAL` | Specialisation bonus block (only meaningful when `JobCodeMask != 0`) |
| `ItemKindCode` | `DWORD` | Item kind flags (see `ITEM_KIND_*`). 0 = normal, 1 = crafted, 2 = aged, 3 = quest, etc. |
| `ItemKindMask` | `DWORD` | Tooltip display bitmask — each bit controls whether a particular stat line appears in the item tooltip (`src/game/items/sinItem.cpp:2152–2634`). Constants defined in `src/game/items/sinItem.h:366–384`: `SIN_ADD_FIRE=0x01`, `SIN_ADD_ICE=0x02`, `SIN_ADD_LIGHTNING=0x04`, `SIN_ADD_POISON=0x08`, `SIN_ADD_BIO=0x10`, `SIN_ADD_CRITICAL=0x20`, `SIN_ADD_ATTACK_RATE=0x40`, `SIN_ADD_DAMAGE_MIN=0x80`, `SIN_ADD_DAMAGE_MAX=0x100`, `SIN_ADD_ATTACK_SPEED=0x200`, `SIN_ADD_ABSORB=0x400`, `SIN_ADD_DEFENCE=0x800`, `SIN_ADD_BLOCK_RATE=0x1000`, `SIN_ADD_MOVE_SPEED=0x2000`, `SIN_ADD_LIFE=0x4000`, `SIN_ADD_MANA=0x8000`, `SIN_ADD_STAMINA=0x10000`, `SIN_ADD_LIFEREGEN=0x20000`, `SIN_ADD_MANAREGEN=0x40000`, `SIN_ADD_STAMINAREGEN=0x80000` |
| `ItemAgingNum[2]` | `short[2]` | `[0]` = current aging tier (0–20), `[1]` = 1 while an aging attempt is in progress |
| `ItemAgingCount[2]` | `short[2]` | `[0]` = client-side proficiency counter, `[1]` = server security counter (used in `GetMixItemForm()`) |
| `ItemAgingProtect[2]` | `short[2]` | `[0]` = aging checksum (output of `GetMixItemForm()`), `[1]` = unused |
| `SpecialItemFlag[2]` | `short[2]` | `[0]` = worn/active flag, `[1]` = event/special category flags |
| `dwCreateTime` | `DWORD` | UNIX timestamp when the item was created (set from `tServerTime` in `ReformItem()`) |
| `dwTemp[9]` | `DWORD[9]` | Reserved / scratch space |

**Elemental resistance indices** (constants from `src/game/items/sinItem.h:344`):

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

### `sITEM` (src/game/items/sinItem.h:559)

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

### `sDEF_ITEMINFO` (src/app/config/fileread.h:65)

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

### `cINVENTORY` (src/game/items/sinInvenTory.h:103)

Singleton `cInvenTory` (client-only). Holds the player's full item layout.

```
INVENTORY_MAXITEM  = 100   // total slots
INVENTORY_BOX_COL  = 6    // grid columns
INVENTORY_BOX_ROW  = 12   // grid rows  (6*12 = 72 bag slots)
```

Key members:

| Member | Meaning |
|--------|---------|
| `InvenItem[100]` | Live item array. Indices 0–83 hold bag-grid and equipment items (an item's `ItemPosition` field, 1-indexed into `sInven[]`, tracks which equip slot it occupies; `ItemPosition == 0` means bag). Indices 84–99 are exclusively for special/quest items (`SpecialItemFlag[1] == ITEM_KIND_SPECIAL = 8`), displayed in a separate quest-inventory window (`src/game/items/sinInvenTory.cpp:3274, 3297`). See § Inventory Layout below. |
| `InvenItemTemp[100]` | Scratch copy used during item-move UI transactions (same 0-79 box / 80-83 posi layout per code comment) |
| `BackUpInvenItemTemp[100]` | Rollback copy |
| `InvenDataCheckSum` | Integrity value for `InvenItem[]` block |
| `ViewDamagePercent`, `ViewDamageNum` | Damage-preview overlay display values |

### `sINVENTORY` Equip Slots (src/game/items/sinInvenTory.h:29)

```cpp
struct sINVENTORY {
    DWORD  Position;    // INVENTORY_POS_* bitmask for this slot
    RECT   Rect;        // Screen rectangle
    int    ItemIndex;   // 1-based index into cINVENTORY::InvenItem (0 = empty)
    int    WeaponClass; // stored weapon class for two-hand tracking
};
extern sINVENTORY sInven[INVENTORY_MAX_POS];  // INVENTORY_MAX_POS = 13
```

Slot positions and their `INVENTORY_POS_*` constants (src/game/items/sinItem.h:58):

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
| `INVENTORY_POS_TWO_HAND` | `0x1000` | Defined but unused by equipment logic; two-handed weapons use `ITEM_CLASS_WEAPON_TWO` instead |
| `INVENTORY_POS_POTION` | `0x2000` | Potion quickslot |

---

## Item Kind Codes (`ITEM_KIND_*`)

Defined in `src/game/items/sinItem.h:355`. Stored in `sITEMINFO::ItemKindCode`.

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

Every item is defined by exactly one `.txt` file in `bin/Server/GameServer/OpenItem/`. File names match `sItem[].LastCategory` (e.g., `WA101.txt` for the Stone Axe). Files are **EUC-KR** encoded. The parser is `DecodeItemInfo()` in `src/app/config/fileread.cpp:3328`. It opens the file in binary mode and uses a simple `GetWord()` tokeniser.

**Conventions:**
- Lines beginning with `//` are comments.
- A keyword begins with `*` (basic field) or `**` (class-specialisation field).
- If no argument follows, the field is left at its default (0/0.0).
- Two-argument fields use min-max ranges; the server rolls a random value in `CreateDefItem()`.
- Field `*드롭파일` followed by a quoted filename redirects parsing to another file (`src/app/config/fileread.cpp:3978`). This is used for recipe-style base items that share stats.

### Field-by-Field Table

Korean key (raw) → transliteration → meaning → `sDEF_ITEMINFO` or `sITEMINFO` field → parser location.

**Identity**

| Korean Key | Transliteration | Meaning | C++ Field | Parser Line |
|------------|-----------------|---------|-----------|-------------|
| `*이름` | ireum | Korean display name (base locale) | `lpItem->ItemName` | 3354 |
| `*Name` | Name | English name of the international item files; replaces `*이름` | `lpItem->ItemName` | `DecodeItemInfo` |
| `*E_NAME` | E_NAME | English name (usually in the linked `.zhoon`); outranks `*Name` whatever the order, empty values skipped, cut to 31 characters | `lpItem->ItemName` | `DecodeItemInfo` |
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

At startup the server calls `DecodeItemInfo()` for each `.txt` file in `OpenItem/`. Successful nonzero-CODE definitions fill a `sDEF_ITEMINFO` array kept in RAM for the session; `InitItems()` skips failed parses and zero-CODE results. `sItem[MAX_ITEM]`, already populated by `InitializeItemTable()` in the common entry point, provides the parallel catalogue of model paths, grid sizes, and equip positions. A file's existence alone does not register an item.

### 2. Item Generation

When a monster drops an item or a GM spawns one, the server calls:

```cpp
// src/app/config/fileread.cpp (two overloads)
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

`ReformItem()` at `src/game/world/playsub.cpp:4126`:

**Server path** (`#ifdef _W_SERVER`):
```cpp
lpItemInfo->ItemHeader.Head = ItemFormKey + GetCurrentTime();
dwCode = GetRefromItemCode(lpItemInfo, lpItemInfo->ItemHeader.Head);  // client-side hash
lpItemInfo->ItemHeader.dwChkSum = dwCode;
lpItemInfo->ItemHeader.dwVersion = ItemFormVersion;  // = 12 (src/game/world/playsub.cpp:4122)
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
- Computed by `GetRefromItemCode(lpItemInfo, lpItemInfo->ItemHeader.Head)` (`src/game/world/playsub.cpp:3768`).
- Iterates all stat fields: CODE, ItemName, Weight, Price, Resistance[8], Damage[2], fAbsorb, Defence, fBlock_Rating, Shooting_Range, Attack_Speed, Attack_Rating, Critical_Hit, fSpeed, Potion_Space, all floats, all requirements, Life/Mana/Stamina recovery, Money, JobCodeMask, JobItem (full `sizeof(sITEM_SPECIAL)` bytes), UniqueItem, EffectBlink, EffectColor, ScaleBlink, DispEffect.
- Hash formula per byte: `iFormCode += ((DWORD)lpState[cnt]) * ((iFromCnt & 0x7FF) + 1); iFromCnt++`.
- `CheckItemForm()` client-side: calls `GetRefromItemCode()` and compares to `ItemHeader.dwChkSum`.

**Server checksum** (`ItemHeader.dwTime`):
- Computed by `rsGetItem_ServerForm(lpItemInfo)` which calls `rsGetItem_ServerForm()` (defined inline in `ItemForm2.h:269`).
- When `_NEW_ITEM_FORMCODE2` is defined: calls `rsGetRefromItemCode2()` which uses language-keyed constants (`ITEM_FORM_ADD1/ADD2/MULT/START_MASK/CODE_MASK/CODE_SHIFT`) in a different hash order (floats first, then integers, then CODE last). Then XOR with aging fields: `dwCode ^= ((ItemAgingProtect[0]*7) ^ (ItemAgingProtect[1]*9))`, adds `(dwCreateTime & 0xFFFF) << 2`, and XORs with `(ItemHeader.Head ^ ((ItemHeader.dwChkSum + dwCode) << ITEM_FORM_CODE_SHIFT))`.
- When `_NEW_ITEM_FORMCODE2` is not defined: uses `rsGetRefromItemCode()` (same fields as client hash), then XOR with `ItemHeader.Head`.
- `CheckItemForm()` server-side (`src/game/world/playsub.cpp:4211`) compares the result to `ItemHeader.dwTime`.

**Aging integrity** (`ItemAgingProtect[0]`):
- `GetMixItemForm(lpItemInfo)` (`src/game/world/playsub.cpp:4414`) computes:
  ```
  dwItemKey = lpItemInfo->ItemHeader.dwChkSum
  dwCode = ItemKindCode * (AgingNum[0]*3 + AgingNum[1]*7 + AgingCount[1]*17 + 17)
  dwCode = dwCode ^ dwItemKey
  return (short)((dwCode >> 16) ^ (dwCode & 0xFFFF))
  ```
  Only runs server-side; client always returns 0.
- `CheckMixItem()` validates `ItemAgingProtect[0]` matches the formula.

### 5. Network Transfer

Items are transferred in `TRANS_ITEMINFO` (`src/network/protocol/smPacket.h:2033`):

```cpp
struct TRANS_ITEMINFO {
    int size, code;       // packet header
    sITEMINFO Item;       // the item data
    int x, y, z;          // world position (for dropped items)
    DWORD dwSeCode[4];    // security codes
};
```

Key opcodes (verified from `src/network/protocol/smPacket.h`):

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

The client dispatch is in `src/network/dispatch/netplay.cpp` (large switch). The server dispatch is in `src/server/OnSever.cpp`.

### 6. Save/Load

Items are stored in the SQL database per-player via `gamesql`. The load path in `src/persistence/characters/record.cpp` calls `ReformItem()` on every loaded item to refresh the `ItemHeader.Head`/`dwChkSum` pair (since `GetCurrentTime()` differs). Items failing `CheckItemForm()` during load are repaired or discarded depending on the number of reformations already done (`ReformItemCount` threshold).

---

## Crafting (Mix Item / Sheltom Crafting)

The "craft" system inserts a **sheltom** (a special mineral `sinOS1`) into a weapon or armour to add a stat bonus. Defined in `src/game/items/sinCraftItem_Server.h`.

Each craft recipe is a `sCRAFTITEM_INFO` entry:

```cpp
struct sCRAFTITEM_INFO {
    DWORD MainItemCode[CRAFT_ITEM_FAMILY_MAX]; // item categories that accept this recipe
    int   AddItem[9];         // sheltom count requirements per element slot
    int   PlusElementCode[8]; // SIN_ADD_* bitmasks -- which stat is boosted
    float AddElement[8];      // amount of stat to add
    int   ElementKind[8];     // SIN_ADD_NUM (flat) or SIN_ADD_PERCENT
    char  Doc[256];           // display description
};
```

The `SIN_ADD_*` constants (src/game/items/sinItem.h:366):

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

Aging increases an item's power tier. Maximum tier is `MAX_AGING = 20` (`src/game/social/trade/sinTrade.h`).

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

`sinSetAgingItemIncreState()` (`src/app/sinSubMain.cpp:2805`) applies one tier by dispatching on `item->CODE & sinITEM_MASK2`. The increments per weapon/armour type:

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
| `sinWD1` (Dagger) | as `sinWC1` |
| `sinWN1` (Phantom) | as `sinWM1` |
| `sinWV1` (Vambrace) | as `sinWA1` |

`AgingFamily(code)` (`sinTrade.cpp`) maps the three newer families to the family they age as;
every aging rule (increments, removal, hit targets, hit counting, tooltip highlights) uses it.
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

Each class has one specialisation bit (`JOB_CODE_*`, `src/app/config/fileread.h`), shared by all of its tiers; `JobDataBase[].JobBitCode` holds it:

| Class | Bit | Class | Bit |
|-------|-----|-------|-----|
| Mechanician | `0x00000001` | Knight | `0x00010000` |
| Fighter | `0x00000002` | Atalanta | `0x00020000` |
| Pikeman | `0x00000004` | Priestess | `0x00040000` |
| Archer | `0x00000008` | Magician | `0x00080000` |
| Assassin | `0x00000010` | Shaman | `0x00100000` |
| Martial Artist | `0x00000020` | | |

`**특화` and `**특화랜덤` lines name classes by `JobDataBase[].szName`; `sSpecialRevision[]` has a row per class (the new classes' rows are those of the ePT client). When the respec stone excludes the crafter's own spec, the spec is drawn from the rest of the pool; a pool that holds only the crafter's spec gives no spec.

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

2. **`Damage[0/1]` and `sDamage[4]`**: The four-argument format in the `.txt` (`*공격력` key at `src/app/config/fileread.cpp:3564–3572`) is `min_lo min_hi max_lo max_hi`. `CreateDefItem()` at `src/app/config/fileread.cpp:5652–5654` rolls `Damage[0]` from `GetRandomPos_Normal(sDamage[0], sDamage[1])` and `Damage[1]` from `GetRandomPos_Normal(sDamage[2], sDamage[3])`, but only when `sDamage[1] || sDamage[3]` is non-zero. If both upper bounds are 0 (fixed stats), `SetLowerItem()` at `src/app/config/fileread.cpp:5989–5990` assigns `Damage[0] = sDamage[0]` and `Damage[1] = sDamage[2]` directly.

3. **`fIncrease_Life/Mana/Stamina` are `float` but come from `int` range in `sDEF_ITEMINFO`**: Cast with `(float)GetRandomPos_Normal(...)`.

4. **`Resistance[]` in `sDEF_ITEMINFO` is `short sResistance[8][2]`** but in `sITEMINFO` it is `short Resistance[8]` — each element has a min/max range in the def and a single rolled value in the live instance.

5. **`ItemHeader.dwTime` is the server auth code**, not a creation timestamp. `dwCreateTime` is the actual UNIX creation time used for expiry checks and incorporated into the server hash.

6. **Dual `CheckItemForm()` implementations**: The `#ifdef _W_SERVER` block (`src/game/world/playsub.cpp:4211`) validates `ItemHeader.dwTime`; the `#else` (client) block (`src/game/world/playsub.cpp:4260`) validates `ItemHeader.dwChkSum`. Both functions have the same name. Exception: for gold and potions, the server also uses `GetRefromItemCode()` (client hash) instead of `rsGetItemForm_Server()`.

7. **`BackUpKey/BackUpChkSum`**: Set once when item is first created. Used to detect duplication attacks — if an item appears with the same BackUp pair but different Head/ChkSum, it is suspected copied.

8. **`Temp0 = ItemHeader.dwChkSum + CODE`**: A lightweight sanity check. Checked in `record.cpp:1053` to short-circuit obviously corrupted items.

9. **`NotUseFlag`**: Set client-side when requirements are not met. NOT authoritative — the server does its own requirement checking. An item with `NotUseFlag != 0` displays with a red tint.

10. **`ItemAgingCount[1]` vs `[0]`**: Comment in `src/game/world/playsub.cpp:4431` explicitly states: "aging counter [1] is server security, [0] is client security." The server's `GetMixItemForm()` uses only `[1]` in the formula.

11. **`AginStoneKind`**: The type of aging stone used (1=basic, 2=copper ore, 3 and 4=special stones that do not increment `Level`). Controls which branch of level-increment logic runs in `sinSetAgingItemIncreState()`.

12. **`sinITEM_MASK2` for type comparison**: To check if an item is, say, armour: `(item.CODE & sinITEM_MASK2) == sinDA1`. The mask constants `sinWA1`, `sinDA1`, etc. are designed so that `sinWA1 & sinITEM_MASK2 == sinWA1`.

13. **Two hash functions with the same field set**: `GetRefromItemCode()` (client, `src/game/world/playsub.cpp:3768`) and `rsGetRefromItemCode()` (server v1, `src/game/world/playsub.cpp:3842`) hash exactly the same fields in the same order, but the `rsReformStateCode` vs `ReformStateCode` functions are separate. The v2 algorithm in `ItemForm2.h` hashes the same fields in a different order (floats first).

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
| Item catalogue `sItem[]` | Populated once by `InitializeItemTable()` from category aggregates | Same assembly order and native records; server additionally reads OpenItem .txt files at startup |
| Inventory | `cINVENTORY` with DirectDraw surfaces and UI | Server has no UI; item tracking via SQL records |

---

## Connection to Other Systems

- **Character stats** (`src/game/actors/sinCharStatus.cpp`): When items are equipped, `SetItemToChar()` applies `sITEMINFO` fields to `smCHAR_INFO` stat totals. Specialisation bonus from `JobItem` is added only if `JobCodeMask` matches the character's job bitmask.
- **Drop system** (`bin/Server/GameServer/*.zhoon`): Drop tables reference items by their `sItem[].LastCategory` code. The `*드롭파일` field in OpenItem files often points to `.zhoon` drop-table files.
- **Network protocol** (see `docs/networking/protocol-packets.md`): `TRANS_ITEMINFO` is the primary item packet. Authentication codes must be verified server-side before any item action is applied.
- **OpenItem format** (see `docs/data/openitem-format.md`): Companion document with additional examples of OpenItem file layouts.
- **Crafting UI** (`src/game/social/trade/sinTrade.cpp`, `sinTrade.h`): `cAGING` and the craft-item UI send `sCRAFTITEM_SERVER` packets. The server validates and processes them in `rsRecvAgingItem()` / `SendOpenMixItem()`.
- **Premium/billing items** (`src/game/items/HaPremiumItem.cpp`): ForceOrbs, billing potions, and shop items use `sinFO1`, `sinGP1`, `sinGP2`, `sinBC1`, `sinBI1`, `sinBI2` category codes. Their activation paths go through `UseForceOrb()` and related `cINVENTORY` methods.
- **Quest system** (`src/game/quests/sinQuest.cpp`): Quest items use `sinQT1` category. `FiltQuestItem()` in `netplay.cpp` prevents quest items from being dropped or traded through normal channels.
- **Wing quest** (`src/game/items/sinInvenTory.cpp:sinWingQuestNpc()`): Uses the `sinWingItem.h` recipe table and `sinQW1` item codes.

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
// src/app/config/fileread.cpp:3328
int DecodeItemInfo( char *szItemFile, sDEF_ITEMINFO *lpDefItem );

// src/app/config/fileread.h:121-123
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode=0 );
int CreateDefItem( sITEMINFO *lpItem, sDEF_ITEMINFO *lpDefItem, int SpJobCode, int ItemNormam );

// src/app/config/fileread.h:126
int SetLowerItem( sDEF_ITEMINFO *lpDefItem );  // fills item with minimum possible stats

// src/game/world/playsub.cpp:4126
int ReformItem( sITEMINFO *lpItemInfo );        // full auth refresh (server meaningful)

// src/game/world/playsub.cpp:4172
int ReformItem_AdjustTime( sITEMINFO *lpItemInfo, int TimeAdjust ); // for time-limited items

// src/game/world/playsub.cpp:4211 (server) / 4260 (client)
int CheckItemForm( sITEMINFO *lpItemInfo );     // TRUE = auth valid

// src/game/world/playsub.cpp:4445
int ReformMixItem( sITEMINFO *lpItemInfo );     // update aging checksum

// src/game/world/playsub.cpp:4454
int CheckMixItem( sITEMINFO *lpItemInfo );      // TRUE = aging checksum valid

// src/game/world/playsub.cpp:3768
static DWORD GetRefromItemCode( sITEMINFO *lpItemInfo, int Key );  // client hash

// src/game/world/playsub.cpp:3842 (server only)
static DWORD rsGetRefromItemCode( sITEMINFO *lpItemInfo, int Key ); // server hash v1

// src/game/items/ItemForm2.h:205 (server only, when _NEW_ITEM_FORMCODE2)
static DWORD rsGetRefromItemCode2( sITEMINFO *lpItemInfo, int Key ); // server hash v2

// src/game/items/ItemForm2.h:269 (server only)
DWORD rsGetItem_ServerForm( sITEMINFO *lpItemInfo ); // dispatches to appropriate hash

// src/game/world/playsub.cpp:4414 (server only)
short GetMixItemForm( sITEMINFO *lpItemInfo );  // compute aging protect code

// src/app/sinSubMain.cpp:2805
int sinSetAgingItemIncreState( sITEMINFO *pItem );  // apply one aging tier

// src/server/OnSever.cpp:13178
int rsRecvAgingItem( rsPLAYINFO *lpPlayInfo, sCRAFTITEM_SERVER *pCraftItem_Server );

// src/server/OnSever.cpp:36245
int SetAgingItem( sITEMINFO *pItem, int AgingNum ); // set item to given aging tier directly
```
