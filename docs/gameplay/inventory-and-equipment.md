# Inventory & Equipment System

## Purpose

This document provides exhaustive reference for the client-side inventory container (`cINVENTORY`), the equip-slot layout, the `SetItemToChar()` stat-derivation pipeline, item-placement mechanics, packet flows between client and server, weight tracking, stacking, and all anti-cheat checks that gate item interactions.

The inventory system is **client-predicted, server-authoritative**. The client manages the visual grid and immediately calls `SetItemToChar()` to recalculate display stats, but items are only confirmed valid when the server sends `smTRANSCODE_PUTITEM` / `smTRANSCODE_GETITEM` acknowledgements. The server independently verifies item integrity via `CheckItemForm()` and `rsCheck_ItemSecCode()` before permitting any pick-up.

Cross-links:
- [items.md](items.md) — `sITEMINFO` struct, `sITEM_SPECIAL`, item CODE layout, aging/crafting
- [character-system.md](character-system.md) — `smCHAR_INFO`, `smCHAR` class, stat fields
- [combat-damage.md](combat-damage.md) — how `Attack_Damage`, `Absorption`, `Defence` feed into damage rolls
- [skills.md](skills.md) — `ContinueSkill[]` / `UseSkill[]` blocks that also write into `sinChar` during `SetItemToChar()`

---

## Key Files

| File | Role |
|------|------|
| `src/game/items/sinItem.h`, `ItemTypes.h`, `ItemConstants.h` | Public facade, `sITEM`, `sITEMINFO`, `sITEM_CREATE`, `sITEM_SPECIAL`, `INVENTORY_POS_*` slot masks, `ITEM_CLASS_*`, item category macros (`sinWA1` … `sinGP2`) |
| `src/game/items/ItemTable.cpp/.h`, `catalog/*.cpp/.h` | Shared mutable `sItem[MAX_ITEM]` catalogue, assembled once before configuration loading; category modules own immutable source records |
| `src/game/items/sinItem.cpp`, `ItemController.h`, `tooltip/` | Item controller, privately owned tooltip state and `ShowItemInfo()` implementation; not-sell / not-drop / not-equip lists |
| `src/game/items/sinInvenTory.h` | `cINVENTORY` class declaration, `sINVENTORY` slot struct, all constants |
| `src/game/items/sinInvenTory.cpp` | 10 901-line implementation: `Init()`, `SetItemToChar()`, `CheckRequireItem()`, `CheckWeight()`, `AutoSetInvenItem()`, `LastSetInvenItem()`, `PickUpInvenItem()`, `ChangeInvenItem()`, `DeleteInvenItemToServer()`, `HackCharStateCheck()`, `CheckInvenItemForm()` / `ReFormInvenItem()`, potion helpers |
| `src/network/protocol/smPacket.h` | `smCHAR_INFO` struct (stat fields written by `SetItemToChar()`); all `smTRANSCODE_*` item packet codes; `TRANS_ITEMINFO`, `smTRANS_COMMAND_EX` |
| `src/network/dispatch/netplay.cpp` | Client packet dispatcher: `smTRANSCODE_PUTITEM` (~line 2272), `smTRANSCODE_GETITEM` (~line 2379), `smTRANSCODE_CHECKITEM` / `smTRANSCODE_ERRORITEM` (~line 4126), `smTRANSCODE_THROWITEM` send path (~line 7288) |
| `src/server/OnSever.cpp` | Server dispatcher: `smTRANSCODE_PUTITEM` handler (~line 24253), `smTRANSCODE_THROWITEM` handler (~line 26207), `rsCheckItemCode()` (~line 17923), `rsCheckItemTempCode()` (~line 17886), `rsRegist_ItemSecCode()` (~line 18109), `rsCheck_ItemSecCode()` (~line 18174) |
| `src/persistence/characters/record.cpp` | `rsRECORD_DBASE::MakeRecordData()` — item serialisation to DB; `rsRECORD_DBASE::ResotrRecordData()` — item deserialisation from DB; `sRECORD_ITEM` struct |
| `src/app/playmain.h` | `sinITEM_MASK1 = 0xFF000000`, `sinITEM_MASK2 = 0xFFFF0000`, `sinITEM_MASK3 = 0x0000FFFF` |

---

## Structs & Fields

### Inventory icon loading and transparency

`cINVENTORY::LoadItemInfo()` matches the runtime catalogue by item CODE, builds
`Image/sinImage/Items/{ItemFilePath}/it{LastCategory}.bmp`, and caches the
decoded `UiImageHandle` in `sItem[j].lpTempItem`; inventory entries reference
the same image through `lpItem` (this assignment does not add a reference count).
Drawing calls `DrawSprite`, which delegates to
`RenderDevice::DrawImageAt` with optional color-keying. Embedded coverage takes
precedence over the default black key; absent coverage retains black-key
behavior. Pixel format and alpha interpretation belong to the shared image
decoder/UI-image boundary, not item-specific code. The item catalogue, grid
dimensions and serialized item data do not depend on the BMP bit depth. See
[UI image ownership](../engine/render-device-and-states.md#cpu-images-text-workspace-and-ui-submission)
and [decode policy](../engine/textures-and-image-loading.md#decode-ownership-and-upload).

### `sITEM` — Live Inventory Entry (`src/game/items/sinItem.h:559`)

The live representation of one item slot in the client inventory array. This is a superset of `sITEMINFO`; static catalogue fields are populated by matching on `CODE` against `sItem[MAX_ITEM]`.

```cpp
struct sITEM {
    DWORD   CODE;                // full 32-bit item code
    char    ItemNameIndex[32];   // display name (indexed into static catalogue)
    char    LastCategory[16];    // filename suffix for the BMP image
    int     w, h;                // pixel size on inventory grid
    char    ItemFilePath[64];    // image subfolder path
    DWORD   Class;               // ITEM_CLASS_* equip-slot mask (see below)
    char    DorpItem[64];        // drop sprite filename
    DWORD   SetModelPosi;        // INVENTORY_POS_* flag for 3-D model placement
    int     SoundIndex;          // equip sound (SIN_SOUND_* constants)
    int     WeaponClass;         // 1=melee, 2=ranged, 3=casting
    int     Flag;                // 0=empty, 1=active
    int     x, y;                // pixel position in the inventory window
    int     SetX, SetY;          // target pixel position when being set
    UiImageHandle lpItem;       // alias of decoded inventory image
    int     ItemPosition;        // 0=bag slot, 1-13=equip-slot index (see table)
    int     PotionCount;         // only valid for ITEM_CLASS_POTION items
    int     NotUseFlag;          // 1 if stat requirements not met / time-expired
    int     SellPrice;           // sell price shown in UI
    int     OldX, OldY;         // saved position before drag
    UiImageHandle lpTempItem;   // decoded image cached in the catalogue entry
    sITEMINFO sItemInfo;        // full item data (auth codes, stats, options, …)
};
```

### `sITEMINFO` — Item Data (`src/game/items/sinItem.h:427`)

See [items.md](items.md) for the full field table. Fields most relevant to inventory/equip:

| Field | Type | Meaning |
|-------|------|---------|
| `ItemHeader` | `sITEM_CREATE` | `{Head, dwVersion, dwTime, dwChkSum}` — authentication data |
| `CODE` | `DWORD` | 32-bit type/category/index composite |
| `ItemName[32]` | `char[]` | Display name, also feeds auth checksum |
| `Weight` | `int` | Weight units contributed when in bag; potions use `PotionCount` instead |
| `Price` | `int` | NPC buy price |
| `Durability[2]` | `short[2]` | `[0]` = current durability, `[1]` = max durability |
| `Damage[2]` | `short[2]` | `[0]` = min damage, `[1]` = max damage |
| `Attack_Speed` | `int` | Weapon speed (added to `sinChar->Attack_Speed`) |
| `Attack_Rating` | `int` | Hit rating contribution |
| `Critical_Hit` | `int` | Critical-hit chance percentage (capped at 50 total) |
| `Defence` | `int` | Defence contribution |
| `fAbsorb` | `float` | Absorption fraction per item |
| `fBlock_Rating` | `float` | Block chance fraction |
| `fSpeed` | `float` | Move speed modifier |
| `Potion_Space` | `int` | Overrides default potion slot size (default = 2) |
| `Resistance[8]` | `short[8]` | Elemental resistances (indices: 0=Bio, 1=Earth, 2=Fire, 3=Ice, 4=Lightning, 5=Poison, 6=Water, 7=Wind) |
| `Shooting_Range` | `int` | Range contribution for ranged weapons |
| `fMagic_Mastery` | `float` | Magic mastery (only one item applies; last equipped wins) |
| `fLife_Regen` | `float` | Life regen rate added to `sinChar->Life_Regen` |
| `fMana_Regen` | `float` | Mana regen added to `sinChar->Mana_Regen` |
| `fStamina_Regen` | `float` | Stamina regen added to `sinChar->Stamina_Regen` |
| `fIncrease_Life` | `float` | Added to max Life flat bonus |
| `fIncrease_Mana` | `float` | Added to max Mana flat bonus |
| `fIncrease_Stamina` | `float` | Added to max Stamina flat bonus |
| `Level` | `int` | Minimum character level to equip |
| `Strength/Spirit/Talent/Dexterity/Health` | `int` | Minimum stat requirements |
| `Mana[2]`, `Life[2]`, `Stamina[2]` | `short[2]` | Min/max regen values (deprecated path) |
| `JobCodeMask` | `DWORD` | Bit mask; matched against `sinChar->JobBitMask`; if `JobCodeMask & JobBitMask` the `JobItem` bonus applies |
| `JobItem` | `sITEM_SPECIAL` | Class-specialisation bonus stats (see below) |
| `ItemKindCode` | `DWORD` | 0=normal, 1=craft, 2=aging, 3=quest, 4=event, 5=make-main, 6=make-element, 7=quest-weapon, 8=special |
| `ItemAgingNum[2]` | `short[2]` | `[0]` = aging tier applied, `[1]` = max aging tier |
| `ItemAgingProtect[2]` | `short[2]` | Aging-protection counts (feed into auth checksum) |
| `SpecialItemFlag[2]` | `short[2]` | `[0]` = in-use flag, `[1]` = `ITEM_KIND_SPECIAL` if special item |
| `dwCreateTime` | `DWORD` | Server timestamp at creation (feeds auth checksum) |
| `NotUseFlag` | `int` | 1 if the item cannot be used (requirements not met; set by `CheckRequireItem()`) |
| `UniqueItem` | `DWORD` | 1=unique; 2=mechanician unique weapon (special mechanic in `SetItemToChar`) |
| `BackUpKey/BackUpChkSum` | `DWORD` | Backup copies of `ItemHeader` fields for restore validation |

### `sITEM_SPECIAL` — Class Bonus (`src/game/items/sinItem.h:398`)

Applied only when `sinChar->JobBitMask & sITEMINFO.JobCodeMask` is non-zero:

| Field | Type | Meaning |
|-------|------|---------|
| `Add_fAbsorb` | `float` | Extra absorption fraction |
| `Add_Defence` | `int` | Extra defence flat |
| `Add_fSpeed` | `float` | Extra move speed |
| `Add_fBlock_Rating` | `float` | Extra block chance |
| `Add_Attack_Speed` | `int` | Extra weapon speed |
| `Add_Critical_Hit` | `int` | Extra critical % |
| `Add_Shooting_Range` | `int` | Extra range |
| `Add_fMagic_Mastery` | `float` | Extra magic mastery (added, not replacing) |
| `Add_Resistance[8]` | `short[8]` | Per-element extra resistance |
| `Lev_Attack_Resistance[8]` | `short[8]` | Per-element flat bonus + `Level / Lev_Attack_Resistance[i]` |
| `Lev_Mana` | `int` | If non-zero: adds `Level / Lev_Mana` to max mana |
| `Lev_Life` | `int` | If non-zero: adds `Level / Lev_Life` to max life |
| `Lev_Attack_Rating` | `int` | If non-zero: adds `Level / Lev_Attack_Rating` to hit rating |
| `Lev_Damage[2]` | `short[2]` | `[1]`: if non-zero adds `Level / Lev_Damage[1]` to damage |
| `Per_Mana_Regen` | `float` | Adds `Per_Mana_Regen / 2` to mana regen |
| `Per_Life_Regen` | `float` | Adds `Per_Life_Regen / 2` to life regen |
| `Per_Stamina_Regen` | `float` | Adds `Per_Stamina_Regen / 2` to stamina regen |
| `dwTemp[32]` | `DWORD[32]` | Reserved |

### `sINVENTORY` — Equip Slot Descriptor (`src/game/items/sinInvenTory.h:29`)

```cpp
struct sINVENTORY {
    DWORD  Position;    // INVENTORY_POS_* flag this slot accepts
    RECT   Rect;        // pixel bounding box on screen
    int    ItemIndex;   // 1-based index into InvenItem[]; 0 = empty
    int    WeaponClass; // set when a two-hand item references LH as phantom
};
```

### `cINVENTORY` — Inventory Controller (`src/game/items/sinInvenTory.h:103`)

The singleton `cInvenTory` (declared `extern cINVENTORY cInvenTory` in `sinInvenTory.h:484`) owns:

```cpp
sITEM InvenItem[INVENTORY_MAXITEM];      // primary inventory (100 slots)
sITEM InvenItemTemp[INVENTORY_MAXITEM];  // secondary inventory / potion bar (100 slots)
sITEM BackUpInvenItemTemp[INVENTORY_MAXITEM]; // backup of secondary (unused in active code)
DWORD InvenDataCheckSum;                 // rolling checksum for tamper detection
int   ViewDamagePercent;                 // display bonus % (costume/event)
int   ViewDamageNum;                     // display bonus flat
```

- `INVENTORY_MAXITEM = 100` (`sinInvenTory.h:7`)
- `INVENTORY_BOX_SIZE = 22` — size in pixels of one inventory grid cell (`sinInvenTory.h:8`)
- `INVENTORY_BOX_COL = 6`, `INVENTORY_BOX_ROW = 12` — grid dimensions; bag area is 12×6 = 72 cells of 22×22 pixels each (`sinInvenTory.h:9-10`)
- `INVENTORY_MAX_POS = 13` — total equip + potion slots in `sInven[]` (`sinInvenTory.h:12`)

---

## Inventory Layout & Slot Indices

### `sInven[INVENTORY_MAX_POS]` — Equip-Slot Array

Defined and initialised at `src/game/items/sinInvenTory.cpp:239`:

| Index | `Position` flag | Screen `Rect` (pixels) | Meaning |
|-------|----------------|------------------------|---------|
| 0 | `INVENTORY_POS_RHAND` (0x04) | `{575,434,640,544}` | Right hand (main weapon) |
| 1 | `INVENTORY_POS_LHAND` (0x02) | `{723,434,788,544}` | Left hand (shield, off-hand, or phantom for 2H) |
| 2 | `INVENTORY_POS_ARMOR` (0x08) | `{649,434,714,544}` | Body armour |
| 3 | `INVENTORY_POS_AMULET` (0x200) | `{305,439,326,460}` | Amulet |
| 4 | `INVENTORY_POS_RRING` (0x80) | `{357,439,378,460}` | Right ring |
| 5 | `INVENTORY_POS_LRING` (0x40) | `{331,439,352,460}` | Left ring |
| 6 | `INVENTORY_POS_SHELTOM` (0x100) | `{383,439,404,460}` | Sheltom |
| 7 | `INVENTORY_POS_ARMLET` (0x800) | `{412,439,455,482}` | Armlet |
| 8 | `INVENTORY_POS_GLOVES` (0x20) | `{463,439,506,482}` | Gloves |
| 9 | `INVENTORY_POS_BOOTS` (0x10) | `{514,439,557,482}` | Boots |
| 10 | `INVENTORY_POS_POTION` (0x2000) | `{495,565,521,591}` | Potion slot 1 |
| 11 | `INVENTORY_POS_POTION` (0x2000) | `{521,565,547,591}` | Potion slot 2 |
| 12 | `INVENTORY_POS_POTION` (0x2000) | `{547,565,573,591}` | Potion slot 3 |

**`ItemPosition` field on `sITEM`:** 0 = bag slot (not equipped); 1–13 = `sInven[ItemPosition-1]` index. The `sInven[i].ItemIndex` is a 1-based index into `InvenItem[]`, i.e. `InvenItem[sInven[i].ItemIndex - 1]` is the equipped item.

### Two-Hand Weapon Phantom Slot

When a two-hand weapon (`ITEM_CLASS_WEAPON_TWO = INVENTORY_POS_RHAND | INVENTORY_POS_LHAND`) is equipped:
- The real `sITEM` occupies `InvenItem[j]` with `ItemPosition = 1` (right hand, `sInven[0].ItemIndex = j+1`).
- A **phantom clone** is created in another free `InvenItem[]` slot with `ItemPosition = 2` (left hand, `sInven[1].ItemIndex = clone_idx+1`), carrying the same `CODE`, same `lpItem` surface pointer, and `sItemInfo.ItemHeader.dwChkSum = 0` to mark it as phantom.
- `SetItemToChar()` skips phantom slots: `if(InvenItem[i].Class == ITEM_CLASS_WEAPON_TWO) if(InvenItem[i].ItemPosition == 2) continue;` (sinInvenTory.cpp strings output ~line 7205).
- `PickUpTwoHandItem()` removes both the real and phantom slots when the player picks up the weapon.

**Source:** `src/game/items/sinInvenTory.cpp`, `SetTwoHandItem()` at strings-line 5360, `PickUpTwoHandItem()` at strings-line 5418, `ClearTwoHandPosiAndItem()` at strings-line 5329.

### Equipped models and town carry positions

`sITEM.SetModelPosi` routes visible equipment through `sinSetCharItem()`:
`INVENTORY_POS_ARMOR` selects a body descriptor, and the two hand flags call
`smCHAR::SetTool()` in `game/actors/ActorEquipment.cpp`. Remote equipment
updates call the same `SetTool()` using the shared catalogue index's CODE.
Boots, gloves, bracelets, amulets, rings and sheltoms have `SetModelPosi == 0`
and do not instantiate separately attached equipment models. Their inventory
slot/stat effects are independent of that presentation routing.

`SetPattern()` binds the skeleton's attachment nodes. `SetTool()` resolves the
item's `DorpItem` model, sets the active hand/action CODE, and determines
`dwItemSetting` for presentation in towns:

| Value | Attachment used by the town render branch |
| ---: | --- |
| 0 | Keep the active hand attachment (`Bip weapon01` on the right; `Bip01 L Hand` on the left) |
| 1 | `BackObjBip[0]`, named `Bip in01`, the generic stowed weapon attachment |
| 2 | `BackObjBip[1]`, named `Bip in-cro`, for crossbows |
| 3 | `BackObjBip[2]`, named `Bip in-bow`, for bows |

The fallback is 1. All `sinWC1` claws and the Martial Artist's vambraces select 0,
independently of ordinal or catalogue position. For `sinWS1`, the catalogue's left-hand model attachment
selects 3 and the right-hand attachment selects 2. The existing explicit lists
in `character.cpp` are then applied in their original order, preserving the
authored hand-held short-weapon exceptions and bow/crossbow overrides. The
historical `*_Bow`/`*_Cross` variable names are opposite the actual skeleton
node suffixes; the node names and `BackObjBip` indices above define the contract.
Other weapon families retain their existing fallback and explicit exceptions;
one-handedness alone does not imply that an item remains in the hand in town.

`presentation/actors/ActorRender.cpp` uses the hand branch when
`dwItemSetting == 0`, or when the actor has a valid non-village field and its
motion is not `CHRMOTION_STATE_YAHOO`. Otherwise the active weapon is linked to
`BackObjBip[dwItemSetting - 1]`; the Assassin's daggers hang twice instead, as the
right-hand model on `Bip in07` and `Bip in08` of the M6 motion skeleton
(`DualBackSockets`). The Shaman's phantom never goes to the hand: in town and in
combat it hovers behind the back on `Bip in01`, offset by `ShamanPhantomOffset`
(the ePT and ChinaPT clients' source RotateY by angle 2250, then a move of 10
along source Z) and drawn 1000 fixed units higher; its effect matrix is the
offset bone. This affects attachment only, not CODE, stats,
inventory slot occupancy or normal-attack animation eligibility. Shields use
`Bip01 L Forearm` and do not replace the main action weapon. Orbitals retain the
existing behavior of having no visible equipped tool (`PatTool` and its tool
CODE are cleared); their stats remain governed by the inventory system. Neither
an OpenItem stat nor an INX conversion supplies town carry placement.

### Bag Grid

The bag occupies `InvenItem[]` entries with `ItemPosition = 0`. Grid starts at:
- `StartX = 23` pixels, `StartY = 436` pixels (set in `Init()` at strings-line 289).
- Each slot is 22×22 pixels. Items occupy `w × h` pixels where `w` and `h` are multiples of 22.

`InvenEmptyAearCheck()` (strings-line 4499) scans columns-first from `(StartX, StartY)` in 22-pixel increments to find the first non-overlapping position for a new item.

### Secondary Inventory (`InvenItemTemp[]`)

`InvenItemTemp[]` is a parallel 100-slot array used for:
- The potion-bar slots (indices 0–3 within `InvenItemTemp`) mapped to `sInven[10-12]`
- Special / quest items displayed in a separate panel

`CheckWeight()` (strings-line 9279) iterates **both** `InvenItem[]` and `InvenItemTemp[]`.

---

## `INVENTORY_POS_*` Constants and `ITEM_CLASS_*` Aliases

Defined in `src/game/items/sinItem.h:58`:

```cpp
#define INVENTORY_POS_BOX      0x00000001  // bag slot (not an equip slot)
#define INVENTORY_POS_LHAND    0x00000002  // left hand
#define INVENTORY_POS_RHAND    0x00000004  // right hand
#define INVENTORY_POS_ARMOR    0x00000008  // body armour
#define INVENTORY_POS_BOOTS    0x00000010  // boots
#define INVENTORY_POS_GLOVES   0x00000020  // gloves
#define INVENTORY_POS_LRING    0x00000040  // left ring
#define INVENTORY_POS_RRING    0x00000080  // right ring
#define INVENTORY_POS_SHELTOM  0x00000100  // sheltom
#define INVENTORY_POS_AMULET   0x00000200  // amulet
#define INVENTORY_POS_ARMLET   0x00000800  // armlet
#define INVENTORY_POS_TWO_HAND 0x00001000  // unused by equip logic; see ITEM_CLASS_WEAPON_TWO
#define INVENTORY_POS_POTION   0x00002000  // potion slot
```

`ITEM_CLASS_*` aliases on `sITEM.Class` (which slot or set of slots an item can occupy):

```cpp
ITEM_CLASS_WEAPON_ONE   = INVENTORY_POS_RHAND                      // one-hand
ITEM_CLASS_WEAPON_TWO   = INVENTORY_POS_RHAND | INVENTORY_POS_LHAND // two-hand
ITEM_CLASS_ARMOR        = INVENTORY_POS_ARMOR
ITEM_CLASS_BOOTS        = INVENTORY_POS_BOOTS
ITEM_CLASS_GLOVES       = INVENTORY_POS_GLOVES
ITEM_CLASS_SHIELDS      = INVENTORY_POS_LHAND
ITEM_CLASS_RING         = INVENTORY_POS_LRING | INVENTORY_POS_RRING
ITEM_CLASS_SHELTOM      = INVENTORY_POS_SHELTOM
ITEM_CLASS_AMULET       = INVENTORY_POS_AMULET
ITEM_CLASS_ARMLET       = INVENTORY_POS_ARMLET
ITEM_CLASS_MAGICIAL_STUFFS = INVENTORY_POS_LHAND                  // off-hand staff (Magician/Priestess)
ITEM_CLASS_POTION       = INVENTORY_POS_POTION
ITEM_CLASS_ECORE        = INVENTORY_POS_BOX
ITEM_CLASS_QUEST        = INVENTORY_POS_BOX
ITEM_CLASS_FORCEORB     = INVENTORY_POS_BOX
ITEM_CLASS_SEEL         = INVENTORY_POS_BOX
```

`AutoSetInvenItem()` iterates `sInven[]` to find the first slot where `pItem->Class & sInven[i].Position` is non-zero.

---

## `SetItemToChar()` — Stat Derivation Pipeline

**Signature:** `int cINVENTORY::SetItemToChar(int CheckHackFlag = 0)` (`src/game/items/sinInvenTory.cpp`, strings-line 7143)

This is the central function that translates all equipped items into derived `smCHAR_INFO` stat fields. It is **client-only**; the server maintains its own authoritative stat block (in `rsPLAYINFO` / `smCHAR_INFO` within `smCHAR`). The client's result is **display-only** except for the anti-cheat delta-check.

### Phase 1 — Initialise Accumulators

```cpp
memset(&sElement_Attack, 0, sizeof(sELEMENT_ATTACK));
CheckCharForm();   // validate job code, base stat lookup
sinTempDamage2[0] = sinTempDamage2[1] = 0;
// All accumulator locals zeroed:
sinAttack_Rating = 0;
sinAttack_Damage[2] = {0,0};
sinCritical = 0;
sinDefense = 0;
sinAbsorption = 0.0f;
sinBlock_Rate = 0.0f;
sinMoveSpeed = 0.0f;
sinWeaponSpeed = 0;
sinShooting_Range = 0;
sinSight = 0;
sinResistance[8] = {0};
sinPotion_Space = 2;   // default potion capacity
sinAdd_fMagic_Mastery = 0;
// JobItem (class-specialisation) accumulators also zeroed
// sinfIncreLife/Mana/Stamina, sinfRegenLife/Mana/Stamina
sinUndeadAbsorb = 0;
int InvenCheckItem[15] = {0};  // one slot per sInven[] position, ensures only first equipped item per slot is counted
```

### Phase 2 — Scan Equipped Items

Loops `i = 0 … INVENTORY_MAXITEM-1` over `InvenItem[]`. An item contributes stats only if ALL of:

1. `InvenItem[i].Flag` is non-zero (slot is occupied)
2. `InvenItem[i].ItemPosition` is non-zero (it is in an equip slot, not the bag)
3. `InvenItem[i].sItemInfo.CODE <= sinPM1` — excludes potions from stat loop
4. `InvenItem[i].sItemInfo.NotUseFlag == 0` — requirements met
5. `CheckRequireItemToSet2(&InvenItem[i])` returns `TRUE` — secondary requirement check
6. If two-hand phantom: `ItemPosition == 2` → `continue` (phantom never contributes stats)
7. `InvenCheckItem[ItemPosition] == 0` — only first item per slot position counted; duplicate equip positions are skipped

**Anti-cheat gate:** `CheckItemForm(&InvenItem[i].sItemInfo)` is called for each qualifying equipped item. On failure: `SendSetHackUser(1)` fires, `InvenItem[i].Flag = 0` (slot cleared), `sInven[ItemPosition-1].ItemIndex = 0` (slot unregistered), two-hand phantom also cleared.

**Stat accumulation per qualifying item:**

```cpp
sinAttack_Rating     += sItemInfo.Attack_Rating;
sinAttack_Damage[0]  += sItemInfo.Damage[0];
sinAttack_Damage[1]  += sItemInfo.Damage[1];
sinCritical          += sItemInfo.Critical_Hit;
sinDefense           += sItemInfo.Defence;
// Absorption uses integer rounding: sinTempAbsorption = (int)(GetItemAbsorb() * 10.000001f)
// then sinAbsorption += (float)sinTempAbsorption / 10.0f + 0.000001f
sinBlock_Rate        += sItemInfo.fBlock_Rating;
sinMoveSpeed         += sItemInfo.fSpeed;
sinWeaponSpeed       += sItemInfo.Attack_Speed;   // (or Attack_Speed-2 for quest weapons)
sinShooting_Range    += sItemInfo.Shooting_Range;
sinSight             += sItemInfo.Sight;
sinfRegenLife        += sItemInfo.fLife_Regen;
sinfRegenMana        += sItemInfo.fMana_Regen;
sinfRegenStamina     += sItemInfo.fStamina_Regen;
sinAdd_fMagic_Mastery = sItemInfo.fMagic_Mastery;  // NOTE: assignment, not +=; last item wins
sinfIncreLife        += sItemInfo.fIncrease_Life;
sinfIncreMana        += sItemInfo.fIncrease_Mana;
sinfIncreStamina     += sItemInfo.fIncrease_Stamina;
if (sItemInfo.Potion_Space) sinPotion_Space = sItemInfo.Potion_Space;
for (j=0…7) sinResistance[j] += (int)sItemInfo.Resistance[j];

if (sinChar->JobBitMask & sItemInfo.JobCodeMask) {
    // Apply sITEM_SPECIAL:
    sinAdd_fAbsorb      += JobItem.Add_fAbsorb;
    sinAdd_Defence      += JobItem.Add_Defence;
    sinAdd_fSpeed       += JobItem.Add_fSpeed;
    sinAdd_fBlock_Rating+= JobItem.Add_fBlock_Rating;
    sinAdd_Attack_Speed += JobItem.Add_Attack_Speed;
    sinAdd_Critical_Hit += JobItem.Add_Critical_Hit;
    sinAdd_Shooting_Range += JobItem.Add_Shooting_Range;
    sinAdd_fMagic_Mastery += JobItem.Add_fMagic_Mastery;
    if (JobItem.Lev_Mana) sinLev_Mana += Level / JobItem.Lev_Mana;
    if (JobItem.Lev_Life) sinLev_Life += Level / JobItem.Lev_Life;
    if (JobItem.Lev_Attack_Rating) sinLev_Attack_Rating += Level / JobItem.Lev_Attack_Rating;
    if (JobItem.Lev_Damage[1]) sinLev_Damage[1] += Level / JobItem.Lev_Damage[1];
    if (JobItem.Per_Mana_Regen) sinPer_Mana_Regen += JobItem.Per_Mana_Regen / 2.0f;
    if (JobItem.Per_Life_Regen) sinPer_Life_Regen += JobItem.Per_Life_Regen / 2.0f;
    if (JobItem.Per_Stamina_Regen) sinPer_Stamina_Regen += JobItem.Per_Stamina_Regen / 2.0f;
    for (t=0…7) {
        sinAdd_Resistance[t] += (int)JobItem.Add_Resistance[t];
        if (JobItem.Lev_Attack_Resistance[t])
            sinLev_Attack_Resistance[t] += (int)JobItem.Lev_Attack_Resistance[t]
                                           + (Level / JobItem.Lev_Attack_Resistance[t]);
    }
}
```

### Phase 3 — Skill Buffs (`ContinueSkill[]` / `UseSkill[]`)

After the item scan, active-skill buffs in `ContinueSkill[0..MAX_CONTINUE_SKILL-1]` and passive skills in `UseSkill[1..MAX_USESKILL-1]` are processed, modifying the same accumulators. Key examples:

| Skill | Effect on accumulator |
|-------|----------------------|
| `SKILL_EXTREME_SHIELD` | `sinTempBlock += PlusState[0]` |
| `SKILL_PHYSICAL_ABSORB` | `sinTempAbsorb += PlusState[0]` |
| `SKILL_AUTOMATION` | `sinTempDamage2[0/1] += SKILL_AUTOMATION.Damage%` of `TempDamage`; requires shooter/thrower in `sInven[0]` |
| `SKILL_MAXIMIZE` | `sinTempDamage2[1] += PlusState[0]%` of `TempDamage[1]` |
| `SKILL_BERSERKER` | `sinTempDamage2 += SKILL_BERSERKER.AddAttack[]`; `sinTempAbsorb += SKILL_BERSERKER.SubAbsorb[]` |
| `SKILL_METAL_ARMOR` | `sinDefense += (SKILL_METAL_ARMOR.Defense%)*TempDefense` if metal armour equipped |
| `SKILL_POISON_ATTRIBUTE` | `sinSkillResistance[POISON] = SKILL_POISON_ATTRIBUTE.Percent[]` |
| `CLANSKILL_ABSORB` | `sinTempAbsorb += 20` |
| `CLANSKILL_ATTACK` | `sinTempDamage2 += 15%` of `sinChar->Attack_Damage` |
| `SKILL_FORCE_ORB` | Complex orb-tier damage added to `sinTempDamage2` |

**See [skills.md](skills.md) for the full skill constant table.**

### Phase 4 — Job-Specific Item-Damage Bonus

Each job gets a bonus to weapon damage when using its "signature" weapon type:

```cpp
// Pattern: sinCharItemDamage = sinChar->Level / 6
Fighter   + Axe     → Level/6
Mechanician + class-specific weapon (or UniqueItem==2) → Level/6
Archer    + Shooter → Level/6
Pikeman   + Pole    → Level/6
Knight    + Sword   → Level/6
Atalanta  + Thrower → Level/6
Priestess + Staff   → Level/6
Magician  + Staff   → Level/6
```

### Phase 5 — Derived Stat Assignment to `sinChar` (= `&lpCurPlayer->smCharInfo`)

```
sinChar->Attack_Rating = (int)(sinAttack_Rating + (Dexterity*3.1) + (Level*1.9) + (Talent*1.5)) + sinLev_Attack_Rating

sinChar->Attack_Damage[min/max]:
  Case sinDamageFunction[0]=1, melee (WeaponClass 1 or 3):
    [0] = 1 + (sinAttack_Damage[0] * (Strength+130)/130)
              + (Talent+Dexterity)/40 + sinLev_Damage[0] + sinSkillDamage[0] + sinCharItemDamage
              + (sinAttack_Damage[0]+sinAttack_Damage[1])/16
    [1] = 3 + (sinAttack_Damage[1] * (Strength+130)/130)
              + (Talent+Dexterity)/40 + sinLev_Damage[1] + sinSkillDamage[1] + sinCharItemDamage

  Case sinDamageFunction[0]=2 (tier 2 melee):
    Strength divisor increases to 150.

  Case sinDamageFunction[0]=3 (tier 3 melee):
    Strength divisor increases to 190.

  Case sinDamageFunction[1]=1, ranged (WeaponClass 2):
    [0] = 1 + (sinAttack_Damage[0] * (Dexterity+130)/130)
              + (Talent+Strength)/40 + sinLev_Damage[0] + sinSkillDamage[0] + sinCharItemDamage
              + (sinAttack_Damage[0]+sinAttack_Damage[1])/16

  Case sinDamageFunction[2]=1, casting (WeaponClass 3):
    [0] = 1 + (sinAttack_Damage[0] * (Spirit+150)/150)
              + Talent/30 + …

  (No weapon equipped): based on Strength+130 or Strength+200 depending on DamageFunction tier.

sinChar->Attack_Damage[0] += 1;
sinChar->Attack_Damage[1] += 1;  // always +1 to both min/max

sinChar->Critical_Hit = sinCritical + sinAdd_Critical_Hit;
if (sinChar->Critical_Hit > 50) sinChar->Critical_Hit = 50;   // capped at 50%

sinChar->Defence = (int)(Dexterity/2 + Talent/4 + Level*1.4 + sinDefense) + sinAdd_Defence;

// Absorption — CountAbsorbItem is # items contributing fAbsorb, divided by 2, capped at 2
CountAbsorbItem /= 2;
if (CountAbsorbItem > 2) CountAbsorbItem = 2;
sinChar->Absorption = (int)(Defence/100 + Level/10 + sinAbsorption + sinAdd_fAbsorb
                             + (Strength+Talent)/40) + 1 + CountAbsorbItem;

sinChar->Shooting_Range = sinShooting_Range + sinAdd_Shooting_Range;
sinChar->Sight = sinSight + 180;
sinChar->Chance_Block = (int)(sinBlock_Rate + sinAdd_fBlock_Rating);
sinChar->Potion_Space = sinPotion_Space;

// Weight capacity
sinChar->Weight[1] = (short)((Strength*2) + (Health*1.5) + Level*3 + 60);
// Premium item "Might of Awell" may add extra weight capacity.

// Move speed
sinChar->Move_Speed = (int)(((( Talent+Health+Level+60)/150) - (Weight[0]/Weight[1]))
                              + sinMoveSpeed + sinAdd_fSpeed) + 1;

// Life (LifeFunction 1..5 — set by SearchJobAndSetting() from JobDataBase[]):
case 1: Life[1] = Level*2.1 + (Health*2.4 + Strength*0.8) - 10 + sinLev_Life + sinfIncreLife
case 2: Life[1] = Level*2.1 + (Health*2.2 + Strength*0.6) - 5  + …
case 3: Life[1] = Level*1.8 + (Health*2.1 + Strength*0.3)      + …
case 4: Life[1] = Level*1.5 + Health*2.1                        + …
case 5: Life[1] = Level*1.5 + Health*1.9                        + …

// Life quest bonuses:
// If 3rd-job-change quest done AND no quest weapon AND level>=40: Life[1] += 15
// If level-90 quest (QUESTBIT_LEVEL_90) done AND level>=90:       Life[1] += 40

// Mana (ManaFunction 1..3):
case 1: Mana[1] = Level*1.5 + Spirit*3.8  (no sinLev_Mana)
case 2: Mana[1] = Level*0.9 + Spirit*2.7 + sinLev_Mana + sinfIncreMana
case 3: Mana[1] = Level*0.6 + Spirit*2.2 + sinLev_Mana + sinfIncreMana

// Stamina (one formula):
Stamina[1] = (Health*1.4) + (Strength+Talent)/2 + Level*2.3 + 80 + Spirit + sinfIncreStamina

// Regen:
Life_Regen    = sinfRegenLife    + sinPer_Life_Regen
Mana_Regen    = sinfRegenMana    + sinPer_Mana_Regen
Stamina_Regen = sinfRegenStamina + sinPer_Stamina_Regen

// Elemental resistance (final assignment):
sinChar->Resistance[i] = sinResistance[i] + sinAdd_Resistance[i] + sinSkillResistance[i]  (for i=0..7)

// Attack speed:
sinChar->Attack_Speed = sinWeaponSpeed + sinAdd_Attack_Speed + sinSkillWeaponSpeed
```

After skill-phase adjustments (Boost-Health, Physical-Training stamina bonus, skill damage modifiers, Drastic-Spirit defence bonus, etc.) the function calls:
1. `CheckRequireItem()` — resets `NotUseFlag` on all items
2. `ReformCharForm()` — updates derived display strings
3. `ReSettingPotion()` — refreshes potion bar
4. If `CheckHackFlag == 0`: `memcpy(&sinCharDisplay, sinChar, sizeof(smCHAR_INFO))` — latches display copy
5. If `CheckHackFlag != 0`: `HackCharStateCheck(sinChar, &sinCharDisplay)` — see Anti-Cheat section

**Source:** `src/game/items/sinInvenTory.cpp` strings-lines 7143–8913.

---

## Weight & Carry Capacity

### `CheckWeight()` (`src/game/items/sinInvenTory.cpp` strings-line 9279)

```cpp
sinChar->Weight[0] = 0;
for i in InvenItem[0..INVENTORY_MAXITEM-1]:
    if item.Class == ITEM_CLASS_POTION:
        Weight[0] += item.sItemInfo.PotionCount   // potions counted by stack size, not Weight field
    else:
        Weight[0] += item.sItemInfo.Weight
for j in InvenItemTemp[0..INVENTORY_MAXITEM-1]:   // secondary array also counted
    same logic
ReformCharForm();
```

Maximum weight formula (from `SetItemToChar()`, Phase 5):
```
Weight[1] = (Strength*2) + (Health*1.5) + Level*3 + 60
```
Premium item "Might of Awell" (`chaPremiumitem.m_MightofAwellTime > 0`) adds an extra increment to `Weight[1]`.

### `CheckSetOk()` (`src/game/items/sinInvenTory.cpp` strings-line 9317)

Called before placing any item to confirm weight is not exceeded:

```cpp
if item.Class == ITEM_CLASS_POTION:
    if Weight[0] + item.sItemInfo.PotionCount > Weight[1] → reject with MESSAGE_OVER_WEIGHT
else:
    if Weight[0] + item.sItemInfo.Weight > Weight[1] → reject (unless ITEM_KIND_QUEST_WEAPON)
if (!AutoFlag && item.ItemPosition && item.sItemInfo.NotUseFlag) → reject with MESSAGE_NO_USE_ITEM
```

---

## Item Stacking

Only `ITEM_CLASS_POTION` items (whose `sITEM.Class` has `INVENTORY_POS_POTION` set) can stack. The stack count is in `sITEMINFO.PotionCount`. Weight contribution is `PotionCount` units (not the `Weight` field). `CheckOverlapItem()` (strings-line 9481) finds an existing potion stack with the same `CODE` and same `ItemPosition`; if found, `PotionCount` values are merged up to the slot's capacity.

Non-potion items never stack: two items of the same `CODE` always occupy separate `InvenItem[]` entries.

---

## Item Requirement Checks

### `CheckRequireItem()` (`src/game/items/sinInvenTory.cpp` strings-line 6844)

Runs after `SetItemToChar()` on every item in `InvenItem[]`. Sets `sItemInfo.NotUseFlag = 1` if **any** of:
- `sItemInfo.Level > sinChar->Level`
- `sItemInfo.Dexterity > sinChar->Dexterity`
- `sItemInfo.Strength > sinChar->Strength`
- `sItemInfo.Talent > sinChar->Talent`
- `sItemInfo.Spirit > sinChar->Spirit`
- `sItemInfo.Health > sinChar->Health`
- `DeleteEventItem_TimeOut(&sItemInfo) == TRUE` (time-limited item expired)
- ForceOrb level range check (level < `ForceOrbUseLevel[tier][0]` or level > `[tier][1]`)

Also calls `CharOnlySetItem()` per item.

### `CharOnlySetItem()` (`src/game/items/sinInvenTory.cpp` strings-line 6787)

Applies **class-exclusive** armour restrictions by setting `NotUseFlag = 1`:
- Women (`IsFemaleJob`: Archer, Atalanta, Priestess, Assassin, Martial Artist): cannot equip `sinDA1` entries with indices sin31, sin32, sin35, sin36, sin39, sin40, sin43, sin44, sin51, sin54.
- Other classes: cannot equip `sinDA1` entries with indices sin33, sin34, sin37, sin38, sin41, sin42, sin45, sin46, sin52, sin55.
- Robe classes (`IsRobeJob`: Magician, Priestess, Shaman): cannot equip any `sinDA1` (heavy armour).
- All others: cannot equip `sinDA2` (robe) or `sinOM1` (magical staff off-hand).
- Daggers, phantoms and vambraces: only their class (`ExclusiveWeaponJob`: Assassin, Shaman, Martial Artist).
- Martial Artist: no weapon but a vambrace.


### Dual weapons

`smCHAR::SetTool` gives the Assassin's dagger and the Martial Artist's vambrace a second
model: equipping the right hand also fills the left tool with the same code, and clearing the
right hand clears that copy. The dagger's copy is the same model on `Bip weapon05` (M6 rig);
the vambraces use `it<code>` on `Bip01 R Forearm` and the left model `Lit<code>` on
`Bip01 L Forearm` (M8 rig), each falling back to the hand bones. `BindModelSockets` applies the
same choice when the body model changes.

The attack bone (`AttackSocket`, used by `GetAttackPoint` for a tool without length outside
shooting) is `Bip01 L Foot` for the Archer, Atalanta, Assassin and Martial Artist and
`Bip01 Head` for the Magician and Shaman, as in the ePT and ChinaPT clients.

---

## Equip / Unequip Flow (Client)

### Equip (drop item onto equip slot):

1. User releases mouse button over an equip-slot `sInven[i].Rect`.
2. `LButtonUp()` detects cursor position, calls `ChangeInvenItem(&MouseItem)` if `MouseItem.Flag` is set and an overlap exists.
3. `ChangeInvenItem()` (strings-line 6068):
   - Validates `InvenNotOpenCheck()` (cannot equip while trade/warehouse windows open if restricted).
   - Checks for attack-state lock (cannot re-equip during attack/skill animation).
   - Moves existing occupant to `TempItem`, clears its `InvenItem[]` slot, removes its 3-D model attachment (`sinSetCharItem(... FALSE)`).
   - Calls `LastSetInvenItem(&MouseItem)` to place `MouseItem` into inventory.
   - Re-assigns `TempItem` back to `MouseItem` (swap).
4. `LastSetInvenItem()` (strings-line 4559):
   - Finds first empty `InvenItem[j]` where `Flag == 0`.
   - `memcpy(&InvenItem[j], pItem, sizeof(sITEM))`.
   - Sets `InvenItem[j].x/y = pItem->SetX/SetY`.
   - If `ItemPosition` is non-zero: calls `SetTwoHandItem()`, then `sInven[ItemPosition-1].ItemIndex = j+1`, then `sinSetCharItem(CODE, SetModelPosi, TRUE)` to attach 3-D model.
   - Sets `pItem->Flag = 0` (MouseItem cleared).
   - Calls: `ReFormInvenItem()`, `SetItemToChar()`, plays equip sound, `CheckWeight()`, `SendCheckItemToServer()`, `CheckDamage()`, `ReFormPotionNum()`, `CheckPuzzle()`.

### Unequip (drag item from equip slot to bag):

1. User left-clicks equipped item → `PickUpInvenItem(x, y)` (strings-line 5537) finds `InvenItem[i]` under cursor.
2. `PickUpInvenItem()` sets `pMessageItem = &InvenItem[i]`, stores position/backup.
3. If `ItemPosition` is set and overweight: reject with MESSAGE_OVER_WEIGHT.
4. When released on bag area: `ChangeInvenItem()` swaps (effectively "equip" the bag item into the equip slot and send old item to bag).
5. If released on an empty bag cell: `LastSetInvenItem()` places item with `ItemPosition = 0`.
6. `sinSetCharItem(CODE, SetModelPosi, FALSE)` removes 3-D attachment from character.

---

## Item Placement Helper: `AutoSetInvenItem()`

`int cINVENTORY::AutoSetInvenItem(sITEM *pItem, int PostBox = 0)` (strings-line 4425)

Called when the server delivers a new item (`sinSetInvenItem()` in netplay.cpp). Priority order:

1. If `SetSpecialItem(pItem)` returns `TRUE` (quest panel item) → done.
2. If `CheckSetOk(pItem, AutoFlag=1)` fails (over-weight) → return FALSE.
3. If PostBox==2 (puzzle): fixed position at `(StartX + 22*8, StartY)`.
4. Try `AutoSetPotion()` — places potions into potion bar automatically.
5. Try equip slots: iterate `sInven[0..INVENTORY_MAX_POS-1]`; if `pItem->Class & sInven[i].Position` and `sInven[i].ItemIndex == 0` and `!pItem->sItemInfo.NotUseFlag`, place in that slot via `LastSetInvenItem()`.
6. Try bag: `InvenEmptyAearCheck()` scans grid 22-pixel columns for free area, calls `LastSetInvenItem()` with `ItemPosition = 0`.
7. If no space: `MESSAGE_OVER_SPACE`.

---

## Packet Flow: Item Pick-Up

```
CLIENT                                  SERVER
   │                                        │
   │  (player walks over ground item)       │
   │◄── smTRANSCODE_PLAYITEM ───────────────┤
   │    (item list in view; code+position) │
   │                                        │
   │  (player clicks item on ground)        │
   │───► smTRANSCODE_PUTITEM ──────────────►│
   │     (x,y,z position of item;          │
   │      lpStgArea pointer echoed back)   │
   │                                        │
   │    [Server: finds STG_ITEMS; verifies │
   │     item is in area; calls            │
   │     rsRegist_ItemSecCode() to sign it;│
   │     removes from ground storage]      │
   │                                        │
   │◄── smTRANSCODE_PUTITEM (confirmed) ───┤
   │    (full TRANS_ITEMINFO with dwSeCode │
   │     security codes attached)          │
   │                                        │
   │  CheckItemForm() on received sITEMINFO │
   │  If gold: add to sinChar->Money        │
   │  Otherwise: sinSetInvenItem()          │
   │    → AutoSetInvenItem()               │
   │    → LastSetInvenItem()               │
   │    → SetItemToChar()                  │
   │                                        │
   │──► smTRANSCODE_GETITEM ───────────────►│
   │    (confirms receipt; echoes           │
   │     CODE/Head/ChkSum/Money             │
   │     + dwSeCode fields back)           │
   │                                        │
   │    [Server: rsCheck_ItemSecCode()     │
   │     validates the dwSeCode envelope;  │
   │     if mismatch → blacklist player]   │
```

**Source:** `src/network/dispatch/netplay.cpp:2272–2415` (PUTITEM/GETITEM handlers), `src/server/OnSever.cpp:24253–24390` (server PUTITEM handler).

### Two-Phase Pick-Up with Queue

If a PUTITEM arrives before the client has "clicked" in the expected sequence, `PushRecvTransItemQue()` buffers the `TRANS_ITEMINFO`. The client immediately sends `smTRANSCODE_GETITEM` to drain the queue (`src/network/dispatch/netplay.cpp:2283–2302`). The server's `rsCheck_ItemSecCode()` validates the `dwSeCode[0..3]` four-field security envelope.

---

## Packet Flow: Item Drop (Throw)

```
CLIENT                               SERVER
   │                                     │
   │──► smTRANSCODE_THROWITEM ──────────►│
   │    (TRANS_ITEMINFO: full sITEMINFO  │
   │     + dwSeCode[4] security codes)  │
   │                                     │
   │    [Server: rsCheck_ItemSecCode();  │
   │     PotionCount anti-dupe check;   │
   │     special items (crystal balls,  │
   │      soccer balls, …) spawn;       │
   │     else rsPutItem2() drops on map]│
   │                                     │
   │◄── smTRANSCODE_SAVETHROWITEM ──────┤
   │    (server logs the throw)         │
```

**Source:** `src/network/dispatch/netplay.cpp:7288` (client throw send), `src/server/OnSever.cpp:26207` (server handler).

---

## Server-Side Item Validation

### `CheckItemForm()` (`src/game/world/playsub.cpp`)

Cryptographic integrity check for a `sITEMINFO`. Calls `GetRefromItemCode()` / `rsGetRefromItemCode2()` (from `ItemForm.h` / `ItemForm2.h`) over a large subset of `sITEMINFO` fields, then XORs with `ItemHeader.Head` and `ItemHeader.dwChkSum`. Returns `FALSE` if mismatch. Called on both client and server.

See [items.md](items.md) for the full formula detail.

### `rsCheckItemCode()` (`src/server/OnSever.cpp:17923`)

Server function that wraps `CheckItemForm()` and `CheckMixItem()`. On failure: sends `smTRANSCODE_ERRORITEM` to client with the offending `Head`/`ChkSum`/`CODE`/`Time`. On quest items or zero-Head items: silently passes.

### `rsCheckItemTempCode()` (`src/server/OnSever.cpp:17886`)

Secondary check: verifies `ItemHeader.dwChkSum == (Temp0 - CODE)`. On failure: fires `smTRANSCODE_SET_BLACKLIST` (code 6810) to the data server with the item's CODE, Head, and ChkSum.

### `rsRegist_ItemSecCode()` (`src/server/OnSever.cpp:18109`)

Called every time the server sends an item to a client. Computes a 4-DWORD security envelope (`dwSeCode[0..3]`) that includes:
- `dwObjectSerial` (player object serial)
- `dwCode_Name` (name-derived hash)
- `rsServerConfig.ServerCode` (server-global key)
- `SndItemSecCodeCount` (monotonically incrementing per-player counter)
- `ItemHeader.dwChkSum ^ ItemHeader.Head`
- Time-based `Key`

Stores it in `TRANS_ITEMINFO.dwSeCode[0..3]`.

### `rsCheck_ItemSecCode()` (`src/server/OnSever.cpp:18174`)

Validates the `dwSeCode[]` envelope received in `smTRANSCODE_GETITEM` or `smTRANSCODE_THROWITEM`. On mismatch: logs hack record with code 8020, disconnects / blacklists player. Returns `NULL` (fail) or a potion-count pointer (success, used to correct forged potion stacks).

---

## Anti-Cheat Checks

### `CheckInvenItemForm()` / `ReFormInvenItem()` (`src/game/items/sinInvenTory.cpp:9820`)

Rolling checksum over the client inventory to detect memory tampering:

```cpp
// ReFormInvenItem(): compute and store
InvenDataCheckSum = SUM over all i in InvenItem[] and InvenItemTemp[]:
    if (Flag && Class != ITEM_CLASS_POTION):
        (i+1) * InvenItem[i].y
        + (i+1) * InvenItem[i].Class
        + InvenItem[i].sItemInfo.ItemHeader.dwChkSum
        + InvenItem[i].sItemInfo.ItemHeader.Head

// CheckInvenItemForm(): recompute and compare
TempCheckDataSum = (same formula)
if (TempCheckDataSum != InvenDataCheckSum):
    SendSetHackUser(2)   // flag player for hack
```

`ReFormInvenItem()` is called after every placement/removal. `CheckInvenItemForm()` is called at the start of drag operations.

### `HackCharStateCheck()` (`src/game/items/sinInvenTory.cpp:10701`)

When `SetItemToChar(CheckHackFlag = TRUE)` is called (from `Main()` on a timer: `dwCheckHackCharStateTime`, line ~997), after computing `sinChar` stats it compares against the previously latched `sinCharDisplay`. If any of these are _lower_ in the fresh `sinChar` than in `sinCharDisplay` (impossible if no tampering), it fires `smTRANSCODE_FIX_ATTACK`:

- `Attack_Damage[0] < sinCharDisplay.Attack_Damage[0]`
- `Attack_Damage[1] < sinCharDisplay.Attack_Damage[1]`
- `Defence < sinCharDisplay.Defence`
- `Absorption < sinCharDisplay.Absorption`
- `Accuracy < sinCharDisplay.Accuracy`
- `Attack_Speed < sinCharDisplay.Attack_Speed`
- `Chance_Block < sinCharDisplay.Chance_Block`
- `Critical_Hit < sinCharDisplay.Critical_Hit`
- `Shooting_Range < sinCharDisplay.Shooting_Range`

On trigger: sends `smTRANSCODE_FIX_ATTACK` packet with `WParam = Attack_Damage[1]`, `LParam = Defence`, `SParam = (int)(Absorption * 256)`.

### `CheckItemForm()` in `SetItemToChar()`

Called per-equipped-item (strings-line ~7230). Failure: clears the item slot and fires `SendSetHackUser(1)`. This is the client-side integrity check that mirrors the server's.

---

## Item Save / Load (`src/persistence/characters/record.cpp`)

### Serialisation — `MakeRecordData()` (strings-line 1121)

Iterates `InvenItem[0..INVENTORY_MAXITEM-1]` then `InvenItemTemp[0..INVENTORY_MAXITEM-1]` then `MouseItem` (if held). For each occupied slot:

```cpp
sRECORD_ITEM sRecordItem;
sRecordItem.ItemCount   = cnt;     // slot index
sRecordItem.x           = InvenItem[cnt].x;
sRecordItem.y           = InvenItem[cnt].y;
sRecordItem.ItemPosition= InvenItem[cnt].ItemPosition;
memcpy(&sRecordItem.sItemInfo, &InvenItem[cnt].sItemInfo, sizeof(sITEMINFO));
CompSize = EecodeCompress((BYTE*)&sRecordItem, lpRecItem, sizeof(sRECORD_ITEM));
```

Each item is individually compressed with `EecodeCompress` (ZLib-like). The total record is prefixed with `TRANS_RECORD_DATA` header.

### Deserialisation — `ResotrRecordData()` (strings-line 1301)

Iterates `TransRecordData.ItemCount`. For each item:
1. `DecodeCompress()` decompresses into `sRECORD_ITEM`.
2. Checks `ThrowItemInfo[]` blacklist (items previously force-dropped); if matched, skips.
3. `PostionError` counter: if `ItemPosition > 3` for a weapon (`CODE>>24 == 1`) or shield/boots (`CODE>>16 == 0x0201 or 0x0204`), increments error counter.
4. Items below `ItemSubStart` go to `InvenItem[sRecordItem.ItemCount]`; items at or above go to `InvenItemTemp[]`.
5. `MouseItem` entry (saved with `ItemPosition = -1`) is restored separately.

Weight sanity check at load:
```cpp
if (Weight[0] < 0 || Weight[0] > Weight[1]):
    SendSetHackUser2(1900, Weight[0])  // unless premium Might-of-Awell is active
```

---

## Edge Cases and Gotchas

1. **`sinAdd_fMagic_Mastery` is assignment, not accumulation.** `src/game/items/sinInvenTory.cpp` (strings ~7329): `sinAdd_fMagic_Mastery = InvenItem[i].sItemInfo.fMagic_Mastery`. Multiple items with `fMagic_Mastery` set will override each other; the last one processed in slot-order wins.

2. **Absorption rounding.** Raw `fAbsorb` is multiplied by 10, truncated to integer, then divided back by 10.0 plus 0.000001f before accumulation. This means items with `fAbsorb` values that lose precision at ×10 truncation will not accumulate correctly. The +0.000001f avoids floating-point equal-comparison issues.

3. **Damage formula `+1` at the end.** Both `Attack_Damage[0]` and `[1]` receive an unconditional `+= 1` after all formula branches (`src/game/items/sinInvenTory.cpp` strings ~8383). This is separate from the base formula; every character always has at least min=2, max=3 without any equipment.

4. **Two-hand phantom consumes an `InvenItem[]` slot.** The phantom at `ItemPosition = 2` with `dwChkSum = 0` occupies a real slot index in `InvenItem[]`, reducing effective bag capacity by 1 while a two-hand weapon is equipped.

5. **`NotUseFlag` is re-evaluated on every `SetItemToChar()` call.** Equipping an item when requirements are not met does NOT immediately fail at `SetItemToChar()`; instead, `NotUseFlag` is set on it, and Phase 2 of the next `SetItemToChar()` call will skip it with `if(InvenItem[i].sItemInfo.NotUseFlag) continue`. The item remains visually in the equip slot but contributes no stats. `CheckRequireItem()` is called at the end of `SetItemToChar()` to re-set all flags.

6. **Quest-weapon attack-speed penalty.** When `CheckQuestItemDownFlag` is set and `sItemInfo.ItemKindCode == ITEM_KIND_QUEST_WEAPON`: `sinWeaponSpeed += Attack_Speed - 2` instead of just `Attack_Speed` (strings-line ~7344).

7. **`InvenCheckItem[15]` prevents dual-equip.** The array ensures only the _first_ encountered item in a given `ItemPosition` contributes stats. If two items somehow share the same `ItemPosition` in `InvenItem[]`, only one will count.

8. **Server `PUTITEM` anti-dupe:** if `PotionCount` in the received PUTITEM does not match `rsCheck_ItemSecCode()`'s decoded count (stored in `Key & 0xFFFF`), the server silently reduces the count to the validated value before sending.

9. **`armorFlag` trap in the larger initialisation block of `SetItemToChar()`.** At strings-lines ~4280–4290, if no armour is found equipped (`!ArmorFlag`), `sinSetCharItem(NULL, INVENTORY_POS_ARMOR, FALSE)` is called to detach any armour 3-D model. This ensures the character model always reflects the correct equip state.

10. **`sinChar->Weight[1]` gravity-scroll override.** If `sinChar->GravityScroolCheck[0] > 0`, `Weight[1]` is overridden to: `(Strength*2 + Health*1.5 + Level*3 + 60) + GravityScroolCheck[0] * 50`, giving each gravity-scroll stack +50 carry capacity.

---

## Class-Specific Restrictions Summary

| Job | Cannot Use | Restricted Armour Indices |
|-----|-----------|--------------------------|
| Magician | `sinDA1` (any) | All heavy armour; `sinDA2` and `sinOM1` allowed |
| Priestess | `sinDA1` (any) | All heavy armour; but can use `sinDA1` robe indices |
| Priestess/Atalanta/Archer | `sinDA1` with sin31/32/35/36/39/40/43/44/51/54 | Specific male armour sets |
| Fighter/Knight/Pikeman/Mechanician | `sinDA2`, `sinOM1` | Robe and off-hand staff |
| Fighter/Knight/Pikeman | `sinDA1` with sin33/34/37/38/41/42/45/46/52/55 | Specific female armour sets |

Source: `cINVENTORY::CharOnlySetItem()`, strings-line 6787.

---

## Callers of `SetItemToChar()`

| Location | Context |
|----------|---------|
| `cINVENTORY::Init()` (strings-line 305) | Game start / inventory initialisation |
| `cINVENTORY::Main()` (strings-line 997) | Periodic hack-check call: `SetItemToChar(TRUE)` |
| `cINVENTORY::Main()` (strings-lines 1116–1117) | After A/B set switch |
| `cINVENTORY::LastSetInvenItem()` (strings-line 2326) | After any item is placed |
| `cINVENTORY::DeleteInvenItemToServer()` (strings-line 7001) | After server-confirmed item removal |
| `cINVENTORY::ChangeABItem()` (strings-line 7483) | After A/B loadout toggle |
| Many netplay.cpp callbacks | After server sends item updates |
| `cInvenTory.SetItemToChar()` in sinInvenTory.cpp (strings-lines 7558, 7609, 7662, 8111) | After ForceOrb, premium-item, or special events |

Note: The recursive call at the **end of the function itself** (strings-line ~4230 in the initialisation path, labeled "SetItemToChar()") is within the `LoadItemInfo()` / first-time-load path, not a recursive call during normal gameplay. It is a single-pass reinvocation.
