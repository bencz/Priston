# Localization & Language System

## Purpose

Priston Tale Classic is built in a single language: **English**. Every
player-visible string that the code supplies is a C `char *` global (or an
initializer list) compiled into the binary from the headers in
`src/Language/English/`. There is no runtime language selection, no
locale-dependent preprocessor branch and no Unicode handling in this subsystem:
strings are narrow byte strings in the Windows ANSI code page.

Some text is not compiled in. The clan help text, NPC dialogue, quest `.Msg`
scripts and other content files are read at run time from `bin/Client` and
`bin/Server` (see [Runtime text files](#runtime-text-files)).

`src/Language/language.h` is a small header of build-wide switches (defence
event rate, packet XOR byte, 64-bit experience, party trade, windowed GM mode,
login security key). Despite its name it no longer selects a language.

---

## Key Files

| Path | Role |
|---|---|
| `src/Language/language.h` | Build-wide switches; see [`language.h` switches](#languageh-switches). `#pragma once`. Included by most gameplay, network and UI translation units. |
| `src/Language/English/` | All compiled-in game text (12 headers, listed in [String tables](#string-tables-and-the-translation-units-that-include-them)). Every header *defines* globals, so each must be included by exactly one translation unit per executable. |
| `src/presentation/ui/text/TextMessage.h` / `TextMessage.cpp` | `TextMessage.h` declares the `mg*` client message globals as `extern char *` (no include guard; it includes `language.h`). `TextMessage.cpp` is the defining translation unit for `e_TextMessage.h` and `e_QuestMsg.h`. |
| `src/presentation/ui/text/HoTextFile.h` / `HoTextFile.cpp` | `HoTextFile.h` (guard `_HO_TEXT_FILE_H_`) declares the login, character-select and friend-list strings. `HoTextFile.cpp` is the defining translation unit for `e_HoTextFile.h`. |
| `src/presentation/ui/sinMsg.h` / `sinMsg.cpp` | `sinMsg.h` declares the sinbaram UI strings (`sMessageBox[100]`, `sMessageBox2[20]`, `sMessageBox3[MESSAGE3_MAX]`, `sinAbilityName[50]`, `sinSpecialName[50]`, `Attack_RateName`, `DamageName`, ...). `sinMsg.cpp` includes `app/sinLinkHeader.h` and then `e_sinMsg.h`. |
| `src/game/skills/sinSkill_Info.h` | Defines the `SIN_SKILL_USE_*` masks and includes `e_sinSkill_Info.h`, the skill-info initializer list. Included only by `src/game/skills/sinSkill.cpp`. |
| `src/game/items/sinCraftItem_Client.h` / `sinCraftItem_Server.h` | Define the `SIN_ADD_*` craft-attribute masks and include `e_sinCraftItem.h`. They are included *inside* the `sCraftItem_Info[MAX_CRAFTITEM_INFO]` initializer in `src/game/social/trade/sinTrade.cpp`: the server role takes `sinCraftItem_Server.h`, the client role `sinCraftItem_Client.h`. Both currently include the same English table. |
| `src/core/text/NameCharacters.h` | `FirstInvalidNameCharacter()`, the character- and clan-name character check (see [Name validation](#character-and-clan-name-validation)). |

---

## `language.h` switches

`src/Language/language.h` contains only these definitions:

| Macro | Value | Consumers and effect |
|---|---|---|
| `DEFENSE_RATE` | `80` | Server only. While the defence-reduction event (`rsDefenseOffEvent`) is active, a newly opened monster keeps `Defence*DEFENSE_RATE/100` of its Defence (`src/Server/OnSever.cpp`, three monster-open paths). |
| `_NEW_PARTRADE` | defined | Enables the party-trade buttons and their images in `src/app/playmain.cpp`, `src/app/WinMain.cpp` and `src/presentation/ui/GameHud.cpp`. |
| `_WINMODE_DEBUG` | defined | Also defined in `src/app/config/NetType.h` (where it enables `_DEBUG_SOCKET`). Gates the GM/debug windowed-mode and debug-command paths in `fileread.cpp`, `playmain.cpp`, `WinMain.cpp`, `character.cpp`, `netplay.cpp`, `GameHud.cpp`, `sinInterFace.cpp` and `sinSOD2.cpp`. |
| `_PACKET_PASS_XOR` | `0xED` | Packet stream obfuscation byte. `src/network/transport/smwsock.cpp` assigns it to `bEncXor` and `bDecXor` at both socket initialisation sites, and `EncodePacket`/`DecodePacket` XOR it into their chaining byte, so it applies identically to client and server. Only the older encoder variants further down `smwsock.cpp` (inside `/* ... */` comments) use other values. See [wire-format-and-encryption.md](../networking/wire-format-and-encryption.md). |
| `_MODE_EXP64` | defined | Experience is a 64-bit value split across `smCHAR_INFO::Exp` and `Exp_High` (`GetExp64`/`SetExp64` in `src/game/actors/progression/Experience.cpp`, `src/game/world/playsub.cpp`, `src/persistence/characters/record.cpp`). |
| `_SECURITY_UPDATE` | defined | Server only: `src/Server/OnSever.cpp` verifies the login-server safe key (`rsCheck_LoginServerSafeKey`) when a character enters the game server and disconnects on mismatch. |

No macro in the tree names a language. Behaviour that used to depend on the
region build (windowed-mode window handling, the minimap, pets, private shops,
the Chaos Wing quest, the English field-level table in `src/game/world/field.cpp`,
the `sinDB1` absorption bonus block in `src/game/world/playsub.cpp`) is compiled
unconditionally.

---

## String tables and the translation units that include them

Each English header defines storage. The table lists the single translation unit
that includes it and the role(s) that compile it.

| Header | Content | Included by | Role |
|---|---|---|---|
| `e_TextMessage.h` | Main client UI strings: `szAppName`, trade prompts, disconnect notices (`mgDiconnect*`), close prompts, NPC chat arrays (e.g. `szMorifChatMsg`), Bellatra team names (`g_lpBellatraTeamNameText[]`), shutdown countdown text. Starts with `#include "presentation/ui/text/TextMessage.h"`. | `src/presentation/ui/text/TextMessage.cpp` | both (shared source membership) |
| `e_QuestMsg.h` | `mgQuestName[][4]` and `mgHaQuestName[][4]`: quest name, completion name and two `.Msg` script paths per quest. | `src/presentation/ui/text/TextMessage.cpp` | both |
| `e_HoTextFile.h` | `HoTextLoginMessage[20]` (connection errors), `HoTextSelectMessage[12]` (creation/deletion prompts), tribe descriptions (`HoTextTempscronInfo[5]`, `HoTextMoryonInfo[5]`), party request text, friend-list labels (`HoTextFriendNear`, `HoTextFriendList`, `HoTextFriendRefuse`). Starts with `#include "presentation/ui/text/HoTextFile.h"`. | `src/presentation/ui/text/HoTextFile.cpp` | both |
| `e_sinMsg.h` | Every global declared in `sinMsg.h`: message boxes, ability/special names, item and skill labels, aging/quest/siege/premium text, town and monster names. Includes `app/sinLinkHeader.h`. | `src/presentation/ui/sinMsg.cpp` | both |
| `e_sinSkill_Info.h` | Skill-info initializer list (name, description, level, mana, ...) for all classes. | `src/game/skills/sinSkill_Info.h` → `src/game/skills/sinSkill.cpp` | both |
| `e_sinCraftItem.h` | Craft (mixing) recipe initializer list for `sCraftItem_Info[]`; repeats the `SIN_ADD_*` masks. | `sinCraftItem_Client.h` / `sinCraftItem_Server.h` → `src/game/social/trade/sinTrade.cpp` | both (one wrapper per role) |
| `e_JobCode.h` | `JOB_DATA_CODE JobDataBase[]` (see [below](#job_data_code-and-jobdatabase)). | `src/app/config/fileread.cpp` | both |
| `e_ServerMsg.h` | Server broadcast and notice strings: anger-monster chat, monster-flag notice, `szServerDownMsg[5]` and countdown, Bless Castle league and billing messages (`srMsg_Bl_*`), party/GM/event responses, Papa Chichen chat and drop lines (`szPaPaChichenChatMsg[]`, `szPaPaChichenChatDropMsg[]`). | `src/Server/OnSever.cpp`, under `#ifdef _W_SERVER` | server (`OnSever.cpp` is in `PRISTON_SERVER_SOURCES`, and `PristonServer` defines `_W_SERVER=1`). The `#else` branch, which defines empty placeholders, is not compiled by the current targets. |
| `e_TimeLimit.h` | Play-time-limit notices `MSG_TL_1_00`, `MSG_TL_2_00`, `MSG_TL_3_00`, `MSG_TL_3_30`, `MSG_TL_X_00`; `MSG_TL_4_00` and `MSG_TL_4_30` alias `MSG_TL_3_30`. | `src/Server/OnSever.cpp`, after the `_W_SERVER` block | server |
| `e_PartyMsg.h` | `srPartyMsg1`..`srPartyMsg5`: leader changed, party disbanded, member joined, could not join, member left. | `src/Server/PartySever.cpp` (after `language.h`) | server |
| `E_VolText.h` | Voice-chat option labels `parkTextVO`, `parkTextMIC`, `parkTextMicON`/`OFF`, `parkTextVol`, `parkTextVolLow`/`High`, `parkTextVolErr1`/`2`. | `src/game/social/clan/cE_chatlist.cpp` inside `#ifdef PARKMENU` | client; `PARKMENU` is defined in `tjclanDEF.h` only when `PRISTON_ENABLE_LEGACY_VOICE_CHAT` is set (CMake option, default `OFF`, Windows only). |

### Play-time-limit messages

`rsDispay_GameTime(lpPlayInfo, dwTimeOld)` in `src/Server/OnSever.cpp` is
called from the server's per-player time check only when
`rsServerConfig.ExpGameTimeMode == 3` (the `*EXP_GAMETIME` key in
`hotuk_server.ini`). It converts `dwExpGameTime` and the previous value to
minutes and sends a `TRANS_CHATMESSAGE` when a threshold is crossed: 1 h →
`MSG_TL_1_00`, 2 h → `MSG_TL_2_00`, 3 h → `MSG_TL_3_00`, 3 h 30 →
`MSG_TL_3_30`, 4 h → `MSG_TL_4_00`, 4 h 30 → `MSG_TL_4_30`, and from 5 h on
`MSG_TL_X_00` at each quarter hour. The reward reduction itself is applied by
the experience/drop code under `ExpGameTimeMode`, not by this function.

### `JOB_DATA_CODE` and `JobDataBase`

`JOB_DATA_CODE` is declared in `src/app/config/fileread.h`:

| Field | Type | Meaning |
|---|---|---|
| `szName` | `char *` | Job name used for display and for matching `*JOB`-style keys in item data files |
| `szName2` | `char *` | Alternate name; also accepted by the name lookup (differs only for female rank-2 names such as `"Huntress Master"`) |
| `JobBitCode` | `DWORD` | `JOB_CODE_*` bit matched against item job masks |
| `JobCode` | `DWORD` | Base job number (1 Fighter, 2 Mechanician, 3 Archer, 4 Pikeman, ...) |
| `Brood` | `DWORD` | `BROOD_CODE_TEMPSKRON` or `BROOD_CODE_MORAYION` |
| `Sight` | `int` | Base sight (set only on the rank-1 entries) |
| `LifeFunction`, `ManaFunction`, `StaminaFunction` | `int` | Stat growth selectors (rank-1 entries) |
| `DamageFunction[3]` | `short` | Melee, ranged and magic damage selectors (rank-1 entries) |

```cpp
// src/Language/English/e_JobCode.h
JOB_DATA_CODE JobDataBase[] = {
    { "Mechanician", "Mechanician", JOB_CODE_MECHANICIAN, 2, BROOD_CODE_TEMPSKRON, 65,2,2,2,2,2,0 },
    // ...
    { "Hunter Master", "Huntress Master", JOB_CODE_HUNTERMASTER, 3, BROOD_CODE_TEMPSKRON },
    // ...
};
```

The array ends with an entry whose `szName` is empty. Consumers walk it until
`szName[0] == 0`: item job parsing in `src/app/config/fileread.cpp` (item and
random-job keys), `GetSpecJobCode()` in the same file (after its numeric and
`MS`/`FS`/`PS`/... aliases),
`src/game/items/sinInvenTory.cpp`, and `cITEM::SearchSpecialItemJob` in
`src/game/items/tooltip/ItemTooltip.cpp` (job-restriction tooltip text).

---

## Text encoding

- Every string literal in the English headers is ASCII. Many of them keep the
  original Korean comments in CP949 bytes (`e_sinMsg.h` most of all); edit them
  as byte-preserving text, never re-encode the file.
- Text written into a fixed array is bounded by the array (`core/text/BoundedText.h`): `Priston::Text::Copy` and
  `Append` cut what does not fit and always end the text, and formatting is
  `std::snprintf(text, Priston::Text::Capacity(text), ...)`, which keeps the compiler's format checks (now errors).
  `Capacity`, `Copy` and `Append` refuse a pointer, so the bound is never a pointer's size; a copy into an array at
  an offset uses `CopyBounded` with the room left, and the server's path builders (`GetUserDataFile` and the rest in
  `record.cpp`) take the destination's size, a template passing an array's. `bounded-text` checks the cuts and
  terminators. Of 2,833 unbounded calls (`lstrcpy`, `lstrcat`, `strcpy`, `strcat`, `wsprintf`, `sprintf`) 158
  remain: 110 in `DllServer.cpp`, which is being removed, and 48 that write through a pointer parameter;
  `bounded-text-calls` (`tools/tests/test_bounded_text_calls.py`) fails when a file gains one. Converting showed
  format bugs the old calls hid: a name printed with `%d`, `%d` without arguments in two logs, a damage ranking whose
  count printed the damage, a struct printed as `%s` in a clan error, clan mark files named with `%c` from a pointer
  (now the server code with `%s`, as the other clan files are named), a literal `10%` and unused arguments.
- Every C/C++ source is ASCII or CP949, without a byte order mark; `source-encoding`
  (`tools/tests/test_source_encoding.py`) fails on a BOM, on bytes that are not
  CP949 and on a UTF-8 file. MSVC reads and emits them as CP949
  (`/source-charset:.949 /execution-charset:.949`), whatever the machine's code
  page, so the Korean literals compared with the CP949 data keep their bytes.
  `/utf-8` would re-encode those literals and break the comparisons.
- Monster names the server compares in code are not localized text: they are
  catalogue names written in the source that uses them. Tables compared at
  runtime use the English `*Name` that `ConvertMonsterNames()` leaves in
  `szName` (for example the summon tables `srOpenKidMonster` and
  `srOpenSODCrystalGuardMonster` in `OnSever.cpp`; see
  [monsters-ai.md](../gameplay/monsters-ai.md#kill-triggered-summons)).
- `IsDBCSLeadByte` decides where some clan UI code (`cE_Notice.cpp`,
  `clan_Enti.cpp`) splits a string. On Windows it is the Win32 API and follows
  the system ANSI code page. On Linux the shim in
  `src/platform/win32_compat/windows.h` always returns `FALSE`, i.e. every byte
  is a single-byte character, which matches the English text.
- Data files under `bin/Server/GameServer/` and `bin/Client/` keep their Korean
  CP949 keywords (`*`-prefixed). Some parsers also accept English aliases (most
  `hotuk_server.ini` keys), and model/item files carry English name and dialogue
  keys (`*E_NAME`, `*Name`, `*E_CHAT`; see
  [npc-script-format.md](../data/npc-script-format.md)). The compiled-in string
  tables do not affect those keywords.

---

## Fonts

The GDI fonts used for UI text are English-only:

| Handle | Created in | Parameters |
|---|---|---|
| `hFont` (global, `src/app/WinMain.cpp`) | `SetCreateFont()`, once at start-up | height 16, `FW_NORMAL`, `DEFAULT_CHARSET`, `DEFAULT_QUALITY`, `VARIABLE_PITCH`, `"Comic Sans MS"`; deleted in `WinMain.cpp` at shutdown |
| `sinFont`, `sinMessageFont`, `sinBoldFont` | `sinCreatFont()` in `src/app/sinSubMain.cpp` | `"Comic Sans MS"`, `DEFAULT_CHARSET`; 14×6 normal, 16×7 normal, 16×7 `FW_ULTRABOLD` |
| `s_EventScore_Font` | `src/presentation/ui/events/BellatraFontEffect.cpp` | 16, `FW_NORMAL`, `DEFAULT_CHARSET`, `"Comic Sans MS"` |

The character select screen (`HoLogin`) selects `hFont` into the UI text DC.
See [fonts-and-text.md](../engine/fonts-and-text.md) for how these GDI calls map
onto the portable font renderer.

Item tooltips measure text with `GetTextExtentPoint32` (proportional width) in
`src/game/items/tooltip/ItemTooltipRender.cpp`: the title is centred by
`LayoutItemTitle` with `sinBoldFont`, and each attribute line is centred from
the measured width of its left and right parts.

---

## Character and clan name validation

`src/core/text/NameCharacters.h`:

```cpp
inline int FirstInvalidNameCharacter(const char *name);
```

Returns the index of the first byte that is not an ASCII letter, digit, `(`,
`)`, `[`, `]`, `_` or `-`, or `-1` when every byte is allowed. Bytes ≥ 0x80 are
rejected.

Callers truncate the edit-box text at the returned index and write it back:

- `HoLogin::KeyFilter()` (`src/presentation/ui/login/HoLogin.cpp`), new
  character name: limit 15 characters (`EM_SETLIMITTEXT`). A preceding loop
  first truncates at `0x1F`–`0x2F` (space and punctuation, including `(`, `)` and `-`), `0x3A`–`0x40`,
  `\`, `^`, `_`, `` ` ``, tab, `0x0E`/`0x0F`, `0x16` and `0x7B`–`0x7F`, so in
  practice a character name keeps letters, digits, `[` and `]`.
- `KeyFilter(char *szBuffer)` (`src/game/social/clan/cE_Cmake.cpp`, under
  `USE_PROSTONTALE`, which `tjclanDEF.h` defines), clan name: a preceding loop
  truncates at bytes 1–47, 58–64, 91–96 and 123–127, so a clan name keeps
  letters and digits.

Both are client input filters. They are not server-side authorization; the
server must validate names it receives independently.

---

## Runtime text files

| File | Reader | Content |
|---|---|---|
| `image/clanImage/Help/clanText.msg` | `src/game/social/clan/tjclan.cpp` (`CLANMESSAGE_DIR`, read with `CreateFile`/`ReadMessage`) | Clan help and dialogue text. There is no compiled-in clan text table. |
| Quest `.Msg` scripts named in `mgQuestName` / `mgHaQuestName` | quest UI | Quest dialogue |
| `bin/Server/GameServer/NPC/*.npc` and related | `src/app/config/fileread.cpp` (`SetNPCMsg`) | NPC dialogue; see [npc-script-format.md](../data/npc-script-format.md) |

---

## Non-Obvious Conventions and Gotchas

1. **Each English header defines storage.** Including one from a second
   translation unit in the same executable produces duplicate definitions. Add
   new strings to the header that already owns the category and declare them in
   the matching `extern` header (`TextMessage.h`, `HoTextFile.h`, `sinMsg.h`,
   `fileread.h`, or the declarations at the top of `OnSever.cpp`).
2. **Server text lives in server-only sources.** `OnSever.cpp` and
   `PartySever.cpp` are compiled only into `PristonServer`, so
   `e_ServerMsg.h`, `e_TimeLimit.h` and `e_PartyMsg.h` never reach the client. A string the client must show
   belongs in a client-side table such as `e_TextMessage.h` or `e_sinMsg.h`.
3. **`TextMessage.h` has no include guard.** `e_TextMessage.h` includes it again
   in `TextMessage.cpp`; that is harmless because it only contains `extern`
   declarations.
4. **`sinCraftItem_Client.h` and `sinCraftItem_Server.h` are fragments**, not
   headers: they are included inside an array initializer and must not be
   included anywhere else.

---

## Connection to Other Subsystems

- **Fonts and text rendering** ([fonts-and-text.md](../engine/fonts-and-text.md)):
  the GDI `CreateFont` calls above and the portable font renderer behind them.
- **Network** ([wire-format-and-encryption.md](../networking/wire-format-and-encryption.md)):
  `_PACKET_PASS_XOR` (`0xED`) seeds `bEncXor`/`bDecXor` for every socket.
- **Items** ([items.md](../gameplay/items.md)): `JobDataBase[]` drives item job
  restrictions; `e_sinCraftItem.h` is the craft recipe table.
- **Skills** ([skills.md](../gameplay/skills.md)): `e_sinSkill_Info.h` holds the
  skill names and descriptions.
- **Quests** ([quests-and-npc.md](../gameplay/quests-and-npc.md)):
  `mgQuestName[][4]` maps quest indices to names and `.Msg` paths.
- **Server loop** ([server-game-loop.md](../gameplay/server-game-loop.md)):
  `rsDispay_GameTime` and the `ExpGameTimeMode` play-time limit.
