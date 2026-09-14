# Localization & Language System

## Purpose

Priston Tale Classic supports nine regional markets — Korean, Chinese (Mainland/Simplified), Taiwan (Traditional Chinese), Japanese, English (also used for Philippines), Thai, Vietnam, Brazil, and Argentina — through a **purely compile-time localization scheme**. There is no runtime language selection, no external string resource files for UI text, and no Unicode anywhere in this subsystem. All localizable strings are encoded in the region's native multibyte codepage and compiled directly into the binary as C `char *` global variables. Switching regions means recompiling with a different `#define` in `src/shared/Language/language.h`. The same mechanism also gates per-region gameplay features (private shop, pet system, minimap, chaos-wing quest, etc.), per-region network packet XOR keys, and per-region font/charset selection.

---

## Key Files

| Path | Role |
|---|---|
| `src/shared/Language/language.h` | **Master switch file.** Defines exactly one `_LANGUAGE_*` macro, then derives all secondary feature macros (`_LANGUAGE_WINDOW`, `_IME_ACTIVE`, `_CUSTOM_FONT`, `_ON_MAP`, `_ON_PET`, `_ON_PRIVATE_SHOP`, `_QUEST_CHAOS_WING`, `_PACKET_PASS_XOR`, etc.). Also houses `ATTACK_RATE`/`DEFENSE_RATE` constants and the `_LOG_`/`MAKELOG` debug-logging facility. |
| `src/shared/Language/jts.cpp` + `src/shared/Language/jts.h` | **Multibyte string utilities**: byte-classification for Shift-JIS (JTS functions), Big5/Traditional Chinese (`_T` functions), and Thai; used for character-name validation in `HoLogin.cpp`. |
| `src/client/TextMessage.h` | Declares all client-side `mg*` message globals as `extern char *`. Includes `language.h`. |
| `src/client/TextMessage.cpp` | **Dispatch file for `*_TextMessage.h` and `*_QuestMsg.h`**. Contains the `#ifdef _LANGUAGE_* / #include` chain for all nine locales. This is the translation unit that brings `e_TextMessage.h` (and the others) into the build. |
| `src/server/ServerMsg.h` | **Server-side dispatch header.** Chains `#ifdef _LANGUAGE_*` / `#include` blocks to pull in exactly one `*_ServerMsg.h` file. Used by the server to send localised system notices. |
| `src/server/PartyMsg.h` | Same pattern as `ServerMsg.h`, but for party-related message strings. Includes `Language/language.h` directly (`src/server/PartyMsg.h:1`). |
| `src/client/sinbaram/sinMsg.cpp` | Defines the majority of client UI strings for the sinbaram layer (item tooltips, message-box prompts, skill labels, status-bar labels). Contains the Korean strings inline (lines 13–858) and `#include`s the other-language headers at the bottom (lines 861–891). |
| `src/client/sinbaram/sinMsg.h` | `extern` declarations for all sinMsg variables (e.g., `sMessageBox[100]`, `sinAbilityName[50]`, `sinSpecialName[50]`). Included via `sinLinkHeader.h`. |
| `src/client/sinbaram/sinSkill_Info.h` | Dispatch header for skill-info data tables (`{name, description, level, mana, …}` initializer lists). Inline Korean block followed by per-language `#include` chain. |
| `src/client/sinbaram/sinCraftItem_Client.h` + `sinCraftItem_Server.h` | Dispatch headers for item-crafting (Shinbaram) data tables. Same pattern. NOTE: `sinCraftItem_Client.h` contains duplicate Japanese and Taiwan blocks (lines 882–887 duplicated at 894–900) — copy-paste artifact, causes double-include warnings. |
| `src/client/HoBaram/HoLogin.cpp` | Contains `#ifdef`-guarded `CreateFont` calls (lines 565–768) for every supported region, selecting the GDI charset and typeface. Also uses `jts.h` functions for character-name validation (`IsJTS`, `IsENG`, `IsTHAI`, `IsTaiwan` at lines 2602–2658) and `CurseFilter.h` for profanity checking. |
| `src/client/HoBaram/HoTextFile.h` + `src/client/HoBaram/HoTextFile.cpp` | **Dispatch file for `*_HoTextFile.h`**. `HoTextFile.h` contains `extern` declarations; `HoTextFile.cpp` contains Korean strings inline and per-language `#include` chain (lines 75–105). |
| `src/shared/CurseFilter.h` + `src/shared/CurseFilter.cpp` | Profanity filter: loads a XOR-obfuscated word-list file, scans multibyte-aware, replaces or blocks matches. Has separate ID-list and chat-list variants. Includes `ConvertStringTHAI` and `ConvertStringTaiwanChat` for region-specific handling. |
| `src/Language/Korean/` | Korean localisation headers (`k_TextMessage.h`, `k_ServerMsg.h`, `k_PartyMsg.h`, `k_QuestMsg.h`, `K_TalkText.h`, `K_VolText.h`, `k_clanText.h`, `k_JobCode.h`). Encoded in EUC-KR (CP949). Note: no `k_HoTextFile.h` or `k_sinMsg.h` — Korean strings for those are inline in `HoTextFile.cpp` and `sinMsg.cpp`. |
| `src/Language/English/` | English localisation headers (plus Philippines variant via `_LANGUAGE_PHILIPIN`). Encoded in ASCII/Latin-1. The most complete non-Korean set. Also contains `E_Set_EventSpawn.h` (see gotchas) and `e_sinSkill_Info.h`. |
| `src/Language/Japanese/` | Japanese headers encoded in Shift-JIS. Includes `j_font.h` defining `j_font` macro. |
| `src/Language/Chinese/` | Simplified Chinese (Mainland) headers encoded in GB2312/GBK. Unique addition: `C_TimeLimit.h` for internet-café time-limit messages (included via MSVC project file — no dispatch header found). |
| `src/Language/taiwan/` | Traditional Chinese (Taiwan) headers encoded in Big5. Dispatched by `_LANGUAGE_TAIWAN`. |
| `src/Language/thai/` | Thai headers including `th_zhoon.h` (broken — see gotchas). |
| `src/Language/veitnam/` | Vietnamese headers. Includes `v_event.h` for event-girl capture messages. Encoded in Windows-1258 (VIETNAMESE_CHARSET). |
| `src/Language/Brazil/` | Brazilian Portuguese headers encoded in Latin-1 (ANSI_CHARSET). Includes `b_font.h`. |
| `src/Language/Argentina/` | Argentine Spanish headers encoded in Latin-2/Latin-1. |

---

## Language Selection: The `_LANGUAGE_*` Macro System

### Primary Defines (`src/shared/Language/language.h`)

Exactly **one** of the following is `#define`d (all others are commented out). The active one as-shipped in the repository is `_LANGUAGE_ENGLISH` (`src/shared/Language/language.h:13`):

```
_LANGUAGE_KOREAN
_LANGUAGE_CHINESE         (+ _LANGUAGE_CHINESE_FIELDLEVEL)
_LANGUAGE_JAPANESE        (+ _LANGUAGE_JAPANESE_FIELDLEVEL, _LANGUAGE_JAPANESE_RING)
_LANGUAGE_TAIWAN
_LANGUAGE_ENGLISH         (+ _LANGUAGE_ENGLISH_FIELDLEVEL)   <- active
_LANGUAGE_PHILIPIN        (+ _LANGUAGE_PHILIPIN_FIELDLEVEL)
_LANGUAGE_THAI            (+ _LANGUAGE_THAI_FIELDLEVEL, _LANGUAGE_THAI_DELETE_RING,
                             _LANGUAGE_THAILOW, _LANGUAGE_THAI_RING)
_LANGUAGE_VEITNAM         (+ _LANGUAGE_VEITNAM_FIELDLEVEL)
_LANGUAGE_BRAZIL          (+ _LANGUAGE_BRAZIL_FIELDLEVEL, _LANGUAGE_BRAZIL_FIELDLEVEL_CLOSE)
_LANGUAGE_ARGENTINA       (+ _LANGUAGE_ARGENTINA_FIELDLEVEL)
```

`FIELDLEVEL` variants control field/stage-level access rules (not string content). `RING` variants gate the PK ring event system. `_LANGUAGE_PHILIPIN` is a sub-variant of `_LANGUAGE_ENGLISH` and can be defined alongside it to get Philippines-specific string overrides.

### Secondary Feature Macros Derived Inside `language.h`

| Derived Macro | Condition | Effect |
|---|---|---|
| `_LANGUAGE_WINDOW` | Vietnam, English, Chinese | Uses Windows windowed display mode instead of exclusive full-screen (`src/shared/Language/language.h:64–77`) |
| `_DEATH_PANALTY` | Philippines only | Enables death penalty — item drop on PK death |
| `_IME_ACTIVE` | Chinese only | Activates Win32 IME composition for Hanzi text input |
| `_CUSTOM_FONT` | English, Thai | Triggers alternate `CreateFont` parameters in `HoLogin.cpp`. For English: creates `hFont` (not `Font`) — note the different handle variable. |
| `_ON_MAP` | All except Taiwan | Enables in-game minimap UI |
| `_ON_PET` | All | Enables pet system |
| `_ON_PRIVATE_SHOP` | All | Enables player private shops |
| `_QUEST_CHAOS_WING` | Korean, English, Chinese, Thai, Japanese, Vietnam | Enables the Chaos Wing quest chain. Brazil and Argentina do NOT get this. |
| `_LANGUAGE_ENGLISH_NEXTUP` | All languages | Defined for every locale (`src/shared/Language/language.h:204,214,229,237,244,252,260`). No code consuming this macro was found anywhere in the source tree — it appears to be a dead define. |
| `_PACKET_PASS_XOR` | Per-language (see below) | Per-region XOR byte for packet stream obfuscation |
| `LOG_THE_PK` | Vietnam only | Enables server-side PK logging |
| `_SECURITY_UPDATE` | All | Unconditional define (`language.h:197`). Exact consumption unknown. |
| `_NEW_PARTRADE` | All | Enables the newer party trade system (`language.h:109`). |
| `_WINMODE_DEBUG` | All | Allows GM client to run in windowed mode; comment out for release (`language.h:113`). |
| `_XIGNCODE_SERVER` | All (unconditional) | XignCode anti-cheat for server binary is always active (`language.h:119`). |

### Per-Language Packet XOR Keys (`src/shared/Language/language.h:124–146`)

| Region | `_PACKET_PASS_XOR` value |
|---|---|
| Chinese (`_LANGUAGE_CHINESE`) | `0xAE` |
| Taiwan (`_LANGUAGE_TAIWAN`) | `0xCA` |
| English (`_LANGUAGE_ENGLISH`) | `0xED` |
| Brazil (`_LANGUAGE_BRAZIL`) | `0x6E` |
| Argentina (`_LANGUAGE_ARGENTINA`) | `0x7A` |
| Thai (`_LANGUAGE_THAI`) | `0x6A` |
| Korean, Japanese, Vietnam | Not defined in this file |

**CONFIRMED**: `_PACKET_PASS_XOR` has zero consumption points in the entire source tree (confirmed by exhaustive grep). The define is declared but never `#ifdef`'d or referenced in any `.cpp` or `.h` file other than `language.h`. It may have been used by XTrap/XignCode integration blocks that are now entirely commented out (`language.h:152–195`). The XOR value is therefore currently dead code.

**CONFIRMED**: `_LANGUAGE_ENGLISH_NEXTUP` similarly has no consumption point anywhere in the source tree. Also dead code.

### Combat Rate Constants (also in `language.h`)

```cpp
#define ATTACK_RATE   70    // src/shared/Language/language.h:92
#define DEFENSE_RATE  80    // src/shared/Language/language.h:93
```

These are gameplay balance values that happen to live in `language.h`. They are **not conditional on the active language** — they apply identically in every build. The Korean comment translates as "English 25% reduction from 100" — historical documentation of a tuning decision.

---

## String Table Architecture: Four Dispatch Patterns

### Pattern A — Pure Dispatch Header

Used by `src/server/ServerMsg.h` and `src/server/PartyMsg.h`. The header contains nothing but chained `#ifdef` / `#include` pairs, one per language:

```cpp
// src/server/ServerMsg.h (full file, lines 1-44)
#ifdef _LANGUAGE_KOREAN
#include "Language\\Korean\\k_ServerMsg.h"
#endif
#ifdef _LANGUAGE_CHINESE
#include "Language\\Chinese\\C_ServerMsg.h"
#endif
// ... seven more language blocks
```

Any `.cpp` that needs server message strings simply `#include`s this dispatch header.

`src/server/PartyMsg.h` follows the identical pattern for five party-state message strings (`srPartyMsg1` through `srPartyMsg5`) and also includes `Language\\language.h` directly at line 1 (`src/server/PartyMsg.h:1–38`).

### Pattern B — Korean Inline, Others `#include`d in a Dispatch `.cpp`

Used by:
- `src/client/sinbaram/sinMsg.cpp` (Korean inline lines 13–858, dispatch lines 861–891)
- `src/client/HoBaram/HoTextFile.cpp` (Korean inline lines 5–73, dispatch lines 75–105)
- `src/client/sinbaram/sinSkill_Info.h` (Korean inline block, dispatch at bottom)
- `src/client/sinbaram/sinCraftItem_Client.h` (Korean inline block, dispatch at bottom)

The Korean strings are defined inline in the source file body under `#ifdef _LANGUAGE_KOREAN { ... } #endif`, followed by per-language `#include` blocks. Korean is therefore the "canonical" language: if a language-specific file is missing or incomplete for a given variable, only the Korean build will successfully link.

### Pattern C — `extern` Declaration Header + Dispatch `.cpp`

Used by `src/client/TextMessage.h` + `src/client/TextMessage.cpp`.

- `src/client/TextMessage.h` only contains `extern char *` declarations plus `#include "Language\\language.h"`.
- `src/client/TextMessage.cpp` is the dedicated dispatch translation unit containing chained `#ifdef _LANGUAGE_* / #include` blocks for all nine locales, plus the corresponding `*_QuestMsg.h` files (`src/client/TextMessage.cpp:1–56`). This is the file that was missing from the first-pass analysis.

Similarly `src/client/HoBaram/HoTextFile.h` (extern declarations) + `src/client/HoBaram/HoTextFile.cpp` (Korean inline + dispatch chain).

### Pattern D — Inline `#include` in a `.h` Dispatch Header

Used by `src/client/sinbaram/sinSkill_Info.h` and `src/client/sinbaram/sinCraftItem_Client.h`: the `.h` file itself is both the Korean inline block and the dispatch chain. Any `.cpp` that `#include`s these gets the Korean data or the language-specific data.

---

## String File Catalogue

For each language directory, the following files exist (not all languages have all files — Taiwan notably lacks `*_QuestMsg.h`, `*_TalkText.h`, and `*_VolText.h`):

| Filename pattern | Content | Dispatch location |
|---|---|---|
| `*_TextMessage.h` | Main client UI strings: connection/disconnection notices, trade prompts, system messages, NPC chat arrays (`szMorifChatMsg[18]`, etc.), Bellatra team names, server-shutdown countdown text. | `src/client/TextMessage.cpp` |
| `*_QuestMsg.h` | `mgQuestName[][4]` array: quest name, completion name, two `.Msg` script file paths per quest. | `src/client/TextMessage.cpp` |
| `*_ServerMsg.h` | Server-broadcast strings: party system messages, GM command responses, event results, billing time-limit notices, Bless Castle event messages. | `src/server/ServerMsg.h` |
| `*_PartyMsg.h` | Five strings: leader change (`srPartyMsg1`), party disbanded (`srPartyMsg2`), character joined (`srPartyMsg3`), could not join (`srPartyMsg4`), character left (`srPartyMsg5`). | `src/server/PartyMsg.h` |
| `*_HoTextFile.h` | Login/character-select screen strings: `HoTextLoginMessage[20]` (connection errors), `HoTextSelectMessage[12]` (creation/deletion prompts), tribe/class description text arrays for character creation, friend-list labels. | `src/client/HoBaram/HoTextFile.cpp` |
| `*_JobCode.h` | `JOB_DATA_CODE JobDataBase[]` global array — one struct per job rank, providing display names and job metadata. | Dispatch header: `src/shared/fileread.cpp:6135-6172` contains a chain of `#ifdef _LANGUAGE_* ... #include "Language\\...\\_JobCode.h" ... #endif` blocks, selecting exactly one per build. `JobDataBase[]` is then referenced by `src/client/sinbaram/sinItem.cpp:4290` and `src/client/HoBaram/HoLogin.cpp:2076`. |
| `*_sinMsg.h` | Language-specific definitions for the sinbaram UI label variables (item attribute labels, ability names, skill display strings). Non-Korean counterparts to the inline block in `sinMsg.cpp`. | `src/client/sinbaram/sinMsg.cpp` lines 861–891 |
| `*_sinSkill_Info.h` | Skill-info initializer-list fragment for all classes in a specific language. | `src/client/sinbaram/sinSkill_Info.h` bottom dispatch block |
| `*_sinCraftItem.h` | Shinbaram (item-crafting) data table fragment. | `src/client/sinbaram/sinCraftItem_Client.h` and `sinCraftItem_Server.h` dispatch blocks |
| `*_TalkText.h` | Single global: `char *parkTextTalk = "..."` (NPC speech attribution line, e.g., `"%s said."`). | Dispatch header: `src/shared/Language/Korean/K_TalkText.h` (lines 1–34) selects one locale via `#ifdef _LANGUAGE_*`. However, `K_TalkText.h` itself has **no caller** in `src/` outside of `Language/` — `parkTextTalk` is never referenced from game code in the current tree. The symbol is dead code in the active build. `E_TalkText.h` appears in `runmap3d.vcxproj:616` as `ClInclude` only (browseable file, not compiled). |
| `*_VolText.h` | Voice-chat UI labels: option window title, microphone on/off, volume level labels, error messages. | Dispatch header: `src/shared/Language/Korean/K_VolText.h` (lines 1–54) selects one locale via `#ifdef _LANGUAGE_*`. Consumed by `src/client/TJBOY/clanmenu/cE_chatlist.cpp:29` inside `#ifdef PARKMENU` — the voice-chat option panel. Globals `parkTextVO`, `parkTextMIC`, `parkTextMicON`, `parkTextMicOFF`, `parkTextVol`, `parkTextVolLow`, `parkTextVolHigh`, `parkTextVolErr1`, `parkTextVolErr2` are drawn in `cE_chatlist.cpp:2343-2361`. |
| `*_clanText.h` | Clan system dialogue strings: formation prompts, membership requirements, registration instructions. | **Not included anywhere in `src/`** — no `#include` directive references any `*_clanText.h` file, and neither `runmap3d.vcxproj` nor any `.cpp` includes them. The clan system switched to a file-based approach: `tjclan.cpp` reads from `CLANMESSAGE_DIR` (`"image/clanImage/Help/clanText.msg"`) at runtime via `ReadMessage()`. The `*_clanText.h` files are legacy artifacts. |

### Language-Exclusive or Unique Files

| File | Language | Content |
|---|---|---|
| `src/shared/Language/Chinese/C_TimeLimit.h` | Chinese | Internet-café mandatory play-time limit warning strings (`MSG_TL_1_00` through `MSG_TL_X_45`). Has its own `#ifndef` include guard (`_C_TIMELIMIT_H_20070625_`). Included unconditionally (no `#ifdef` guard) at `src/server/OnSever.cpp:127` via `#include "Language\\Chinese\\c_TimeLimit.h"`. |
| `src/shared/Language/thai/th_zhoon.h` | Thai | Single broken line: `char *LuckyBox = LuckyBox";` — missing opening quote, will not compile. **Entirely excluded from the build**: not listed in `runmap3d.vcxproj` or `.filters`, and no `#include` directive references it. An incomplete placeholder; Thai builds use `char *sinLuckyBox` from `src/shared/Language/thai/th_sinMsg.h` instead. |
| `src/shared/Language/veitnam/v_event.h` | Vietnam | Two strings for the "Event Girl" random-spawn event (capture success / capture failure messages in Vietnamese). |
| `src/shared/Language/English/E_Set_EventSpawn.h` | English (mismatched) | Event-spawn configuration constants and NPC dialogue arrays for field event node 42. **The file content is in Shift-JIS Japanese** despite being placed in the English directory. Any English build that compiles this file will display Japanese NPC text for event-spawn 42. No dispatch `.cpp` including this file was found in the source tree — it may be excluded from the active build. |
| `src/shared/Language/Japanese/J_Set_EventSpawn.h` | Japanese | Correct Japanese event-spawn configuration. Also appears to have no dispatch `.cpp`. |
| `src/shared/Language/Japanese/j_font.h` | Japanese | `#define j_font "NV Gothic"` (Shift-JIS encoded characters). |
| `src/shared/Language/Brazil/b_font.h` | Brazil | `#define j_font "NV Gothic"` — identical macro name to the Japanese file. Copy-paste artifact; Brazil builds use `"Comic Sans MS"` as determined by `HoLogin.cpp:681`. |

---

## Multibyte String Utilities (`src/shared/Language/jts.cpp`)

The `jts.cpp` / `jts.h` module provides **byte-level character classification** for languages whose encoding uses multi-byte sequences. There are no ICU or standard-library helpers; everything is hand-coded byte-range checks.

**Known declaration bug**: `jts.h:16` declares `int CheckJTS(int num)` with only **one** parameter, but the implementation at `jts.cpp:64` takes two: `int CheckJTS(char* SaveFile, int num)`. The header declaration is wrong. This likely means any file that includes `jts.h` and calls `CheckJTS` directly will see a signature mismatch. In practice, `CheckJTS` is only called internally within `jts.cpp` (by `GetCharacterJTS`) — no external call sites were found.

**Actual external call sites** (only `src/client/HoBaram/HoLogin.cpp` includes `jts.h`):
- `IsJTS(UserCharacterNewName)` — Japanese character-name validation (`HoLogin.cpp:2604`)
- `IsENG(UserCharacterNewName)` — English character-name validation (`HoLogin.cpp:2616`)
- `IsTHAI(UserCharacterNewName)` — Thai character-name validation (`HoLogin.cpp:2634`)
- `IsTaiwan(UserCharacterNewName)` — Taiwan character-name validation (`HoLogin.cpp:2651`)

### Shift-JIS Functions (prefix: `JTS` / no prefix)

| Function | Signature | Return value meaning |
|---|---|---|
| `GetTXT` | `int GetTXT(char *FileName, char *SaveFile)` | -1 = file not found; 0 = `strlen(SaveFile) > MAXTXTFILE` after read (but the buffer was already filled, so this check is after the fact); 1 = success. Reads up to `MAXTXTFILE` (516) bytes via `fread`. The `strlen > MAXTXTFILE` check can never trigger usefully because `fread` already capped at 516 bytes. |
| `CheckJTS` | `int CheckJTS(char *SaveFile, int num)` (header declares 1-param — mismatch) | 2 = Shift-JIS lead byte (0x81–0x9F range) with valid trail; 1 = ASCII (0x21–0x7E) or half-width kana (0xA1–0xDF); -1 = unrecognised. **BUG at `src/shared/Language/jts.cpp:66`**: the 0xE0–0xEF lead-byte branch uses `*(SaveFile+num)*0xff` (multiply) instead of `*(SaveFile+num)&0xff` (bitwise AND), making that branch dead. Characters in the 0xE0–0xEF Shift-JIS range will be misclassified as -1. |
| `GetCharacterJTS` | `char *GetCharacterJTS(char *SaveFile, char *SaveCh, int num)` | Walks to the `num`-th character (1-based index), copies it (1 or 2 bytes) into `SaveCh`. Uses the buggy `CheckJTS` internally. |
| `CheckJTS_ptr` | `int CheckJTS_ptr(char *SaveFile, int pos)` | 1 = ASCII/kana at `pos`; 2 = Shift-JIS lead byte at `pos`; 3 = Shift-JIS trail byte at `pos` (lead at `pos-1`); 4 = CR (0x0D); 5 = LF (0x0A); -1 = unknown. Uses correct byte-range checks (no multiply bug). |
| `GetCharacter_ptr` | `char *GetCharacter_ptr(char *SaveFile, int pos)` | Returns pointer to the start of the character at or containing byte position `pos`. Internally calls `CheckJTS_ptr`. |
| `GetPointerPos` | `int GetPointerPos(char *SaveFile, int pos)` | Returns the canonical byte-offset of the start of the character at or containing `pos`. Contains a fall-through bug: `case 5` has no `break` before `case -1`. |
| `IsJTS` | `int IsJTS(char *SaveFile)` | Returns -1 if the entire string is valid Shift-JIS; otherwise returns byte offset of first violation. |
| `IsENG` | `int IsENG(char *SaveFile)` | Returns -1 if string contains only `[0-9A-Za-z()[\]_-]` (digits 0x30–0x39, uppercase 0x41–0x5A, lowercase 0x61–0x7A, plus special chars 0x28, 0x29, 0x5B, 0x5D, 0x5F, 0x2D); otherwise returns first invalid byte offset. Used for English character-name validation. |

### Big5 / Traditional Chinese Functions (suffix: `_T`)

| Function | Behavior |
|---|---|
| `Check_T(char *SaveFile, int num)` | Returns 1 if byte at `num` < 0x80 (ASCII); 2 if Big5 lead byte (0xA1–0xF9) with valid trail (0x40–0x7E or 0xA1–0xFE); -1 otherwise. |
| `GetCharacter_T(char *SaveFile, char *SaveCh, int num)` | Walks to `num`-th character, copies 1 or 2 bytes into `SaveCh`. |
| `Check_ptr_T(char *SaveFile, int pos)` | Same return codes as `CheckJTS_ptr` but using Big5 byte ranges. |
| `GetCharacter_ptr_T(char *SaveFile, int pos)` | Delegates to `CheckJTS_ptr` (not `Check_ptr_T`) — possible intentional reuse since Shift-JIS and Big5 lead-byte ranges overlap sufficiently for cursor movement. |
| `GetPointerPos_T(char *SaveFile, int pos)` | Also delegates to `CheckJTS_ptr`. Same fall-through bug on `case 5`. |
| `IsTaiwan(char *SaveFile)` | Returns -1 if entire string is valid Big5; otherwise returns the first invalid byte offset. |

### Thai Functions

| Function | Behavior |
|---|---|
| `CheckTHAI_ptr(char *SaveFile, int pos)` | Returns 1 for ASCII alpha (0x21–0x7E); 2 for a two-byte Thai sequence where the current byte is exactly `0x01` or `0x02` (lead byte) and the next byte is in 0xD4–0xFF or 0x00–0x4A; 4 for CR; 5 for LF; -1 otherwise. **NOTE**: Standard TIS-620 Thai is a single-byte codepage (0xA0–0xFF). The 0x01/0x02 lead byte scheme here is a non-standard internal private encoding, not TIS-620. The condition `(*(SaveFile + pos) == 1) && (*(SaveFile + pos) == 2)` at `jts.cpp:201` uses `&&` where `||` is needed — this makes the `return 2` branch unreachable. The function is effectively broken for two-byte Thai sequences. |
| `IsTHAI(char *SaveFile)` | Validates string against the same Thai byte ranges. **BUG at `jts.cpp:440`**: the digit-range condition uses `>= 0x30 && >= 0x39` (both `>=`) instead of `>= 0x30 && <= 0x39`, so digits `0x30`–`0x38` (0–8) always match (because `val >= 0x30` is true and `val >= 0x39` is true for val >= 0x39, but `val >= 0x30 && val >= 0x39` evaluates the second operand independently). Actually: for bytes 0x30–0x38 (chars '0'–'8'), `>= 0x30` is true and `>= 0x39` is false, so the whole condition is false — these are NOT matched. Only bytes `>= 0x39` pass the digit condition, meaning '9' and all characters from 0x39 onward hit the digit branch. Letters 0x41–0x5A and 0x61–0x7A are handled by separate correct conditions. The net effect: digits '0'–'8' (0x30–0x38) are misclassified as invalid and will cause `IsTHAI` to truncate a Thai character name at the first digit '0'–'8'. |

---

## Font and Charset Selection (`src/client/HoBaram/HoLogin.cpp:565–768`)

At application startup, a `CreateFont` call is made inside a long `#ifdef` chain. Each block selects a GDI charset constant and typeface appropriate for the region. The resulting `Font` handle is the GDI font for all in-game UI text rendered via `TextOut`. Note: English with `_CUSTOM_FONT` creates `hFont` (not `Font`) — this is a likely bug where two different handle variables are used:

| Language Macro | GDI Charset Constant | Typeface | Height | Handle var |
|---|---|---|---|---|
| `_LANGUAGE_ENGLISH` + `_CUSTOM_FONT` | `DEFAULT_CHARSET` | `"Comic Sans MS"` | 16 | `hFont` |
| `_LANGUAGE_ENGLISH` (no `_CUSTOM_FONT`) | `DEFAULT_CHARSET` | `"Comic Sans MS"` | 16, width 7 | `Font` |
| `_LANGUAGE_TAIWAN` | `CHINESEBIG5_CHARSET` | `"MingLiu"` | 12 | `Font` |
| `_LANGUAGE_JAPANESE` | `SHIFTJIS_CHARSET` | `"MS GOTHIC"` | 12 | `Font` |
| `_LANGUAGE_CHINESE` | `GB2312_CHARSET` | `"SimSun"` | 12 | `Font` |
| `_LANGUAGE_VEITNAM` | `VIETNAMESE_CHARSET` | `"Tahoma"` | 16 | `Font` |
| `_LANGUAGE_BRAZIL` | `ANSI_CHARSET|FS_LATIN1` | `"Comic Sans MS"` | 16 | `Font` |
| `_LANGUAGE_ARGENTINA` | `DEFAULT_CHARSET|FS_LATIN2` | `"Tahoma"` | 16 | `Font` |
| `_LANGUAGE_THAI` + `_CUSTOM_FONT` | `THAI_CHARSET`, `OUT_TT_PRECIS`, `ANTIALIASED_QUALITY` | `"MS Sans Serif"` | 13, `FW_THIN` | `Font` |
| `_LANGUAGE_THAI` (no `_CUSTOM_FONT`) | `THAI_CHARSET`, `OUT_TT_PRECIS`, `DRAFT_QUALITY`, `VARIABLE_PITCH|FF_SWISS` | `"FreesiaUPC"` | 20 | `Font` |
| `_LANGUAGE_KOREAN` | `HANGEUL_CHARSET` | `"굴림체"` (EUC-KR encoded) | 12 | `Font` |

This is separate from the bitmap texture-atlas font (`FontImage`) used for special HUD text. See `docs/engine/fonts-and-text.md` for the full text-rendering pipeline.

---

## `JOB_DATA_CODE` Structure and `JobDataBase` Array

Each language directory defines `JOB_DATA_CODE JobDataBase[]` in its `*_JobCode.h` file. The array provides per-job localised names and is consumed at `src/client/sinbaram/sinItem.cpp:4278–4294` in `SearchSpecialItemJob()` to build item job-restriction tooltip text.

```cpp
// src/shared/Language/English/e_JobCode.h:1
JOB_DATA_CODE JobDataBase[] = {
    // { szName1, szName2, JobBitCode, JobBodyCode, BroodCode [, height, stats...] }
    { "Mechanician", "Mechanician", JOB_CODE_MECHANICIAN, 2, BROOD_CODE_TEMPSKRON, 65,2,2,2,2,2,0 },
    // ...
    { "","", 0,0,0 }    // null-terminating sentinel
};
```

Field meanings:
- **`szName1`** — displayed name (formal)
- **`szName2`** — name used in item restriction label (`SearchSpecialItemJob` at `src/client/sinbaram/sinItem.cpp:4291–4292`)
- **`JobBitCode`** — bitmask matching the item's job-restriction field
- **`JobBodyCode`** — body-type index for model selection
- **`BroodCode`** — tribe code (`BROOD_CODE_TEMPSKRON` or `BROOD_CODE_MORAYION`)
- Optional trailing fields: model height + initial stat offsets (present only for tier-1 base jobs)
- Sentinel: `{""," ",0,0,0}` terminates the array

`SearchSpecialItemJob` is called at `src/client/sinbaram/sinItem.cpp:3473`. The dispatch mechanism is in `src/shared/fileread.cpp:6135-6172`, which contains a chain of `#ifdef _LANGUAGE_*` blocks each `#include`-ing the matching `*_JobCode.h`. This selects exactly one `JOB_DATA_CODE JobDataBase[]` definition per build. `E_JobCode.h` is also listed in `runmap3d.vcxproj:608` as `ClInclude` (for IDE browsing), which is consistent — the actual compile-time dispatch is the `fileread.cpp` block.

---

## `sinMsg.cpp` Architecture Detail

`src/client/sinbaram/sinMsg.cpp` is the primary concentrator of client UI strings for the sinbaram layer. Its structure:

1. **Lines 1–12**: Include directives (`sinLinkHeader.h`, `Language/Language.h`).
2. **Lines 13–858**: `#ifdef _LANGUAGE_KOREAN` block — entire Korean string set defined inline. Covers: `sMessageBox[100]` (game message strings), `sMessageBox2[20]` (yes/no dialog boxes), `sMessageBox3[MESSAGE3_MAX]` (extended dialog boxes), skill-info labels (damage names, area names, stat names), item-related strings (quantity labels, gold display, aging result text), quest strings, event strings, siege/castle strings, premium-item description strings, monster code names, town names, ability/special names.
3. **Lines 861–891**: Per-language `#ifdef / #include` dispatch for the 8 non-Korean languages.

The English equivalent (`src/shared/Language/English/e_sinMsg.h`) is a **complete** definition file. It defines `sMessageBox[100]`, `sMessageBox2[20]`, `sMessageBox3[MESSAGE3_MAX]`, `sinAbilityName[50]`, `sinSpecialName[50]`, `Attack_RateName`, `DamageName`, and all other globals declared in `sinMsg.h`. The claim that these are "Korean-only" is incorrect — the English build compiles fully.

---

## Text Layout: Proportional vs. Fixed Width

In `src/client/sinbaram/sinItem.cpp:4048–4241`, tooltip text centering uses language-specific logic:

- **Korean**: Uses `SetTextXposi = (ItemBoxPosi.x + (158/2)) - (Textlen*3)` — a fixed-width approximation (3 pixels per byte), consistent with the fixed-pitch Gulim-che font (`sinItem.cpp:4048`).
- **All other locales** (Vietnam, Thai, Brazil, Argentina, Chinese, English): Uses `GetTextExtentPoint32(hdc, test, lstrlen(test), &sizecheck)` followed by `SetTextXposi = ItemBoxPosi.x + (((ItemBoxSize.x*16) - sizecheck.cx) / 2)` — proportional-width GDI measurement. Each locale has its own `#ifdef` block at `sinItem.cpp:4051–4111`.

Additional language-specific width adjustments appear at `sinItem.cpp:4214–4241` for the same set of locales.

---

## Profanity Filter (`src/shared/CurseFilter.cpp`)

The profanity filter loads runtime word-list files and has **no compile-time language dependency** (no `#ifdef _LANGUAGE_*` in `CurseFilter.cpp`). The calling code in `HoLogin.cpp` uses language guards to decide which check function to apply.

### Loading Functions

| Function | Obfuscation | Notes |
|---|---|---|
| `LoadCurses(filename)` | XOR via `PassCode` | Chat word-list; obfuscated before distribution |
| `LoadCursesID(filename)` | XOR via `PassCodeID` | Account/character-name word-list; different XOR key |
| `LoadCursesDebug(filename)` | None (plaintext) | Debug-build equivalent of `LoadCurses` |
| `LoadCursesDebugID(filename)` | None (plaintext) | Debug-build equivalent of `LoadCursesID` |

Both lists are stored in static char arrays of `MAX_CURSE_STRING` (32768) bytes. Files are line-delimited; each line is `<curse_word><TAB><replacement>`.

### Runtime API

| Function | Behavior |
|---|---|
| `IsCurse(str)` | Returns `true` if `str` matches any word in the chat list. Strips spaces before matching. DBCS-aware (advances two bytes for multibyte lead bytes). |
| `IsCurseID(str)` | Same but uses the ID (character-name) word-list. |
| `BadTaiwanID(str)` | Taiwan-specific ID validation. **Confirmed** (`src/shared/CurseFilter.cpp:410-413`): the body is simply `return IsCurseID(str);` — it delegates entirely to the standard ID curse-word check with no additional Taiwan-specific logic. |
| `ConvertString(str, max_len)` | Replaces matched words in-place with the tab-delimited replacement. |
| `ConvertStringTHAI(str, max_len)` | Thai-specific variant. |
| `ConvertStringTaiwanChat(str, max_len)` | Taiwan-specific chat variant. |

### Call Sites in `HoLogin.cpp`

| Location | Language guard | Check |
|---|---|---|
| `src/client/HoBaram/HoLogin.cpp:2338` | `_LANGUAGE_CHINESE` | `IsCurseID(UserCharacterNewName)` — blocks character name if curse found |
| `src/client/HoBaram/HoLogin.cpp:2379` | `_LANGUAGE_JAPANESE` | `IsCurseID(UserCharacterNewName)` — same |
| `src/client/HoBaram/HoLogin.cpp:2635` | `_LANGUAGE_THAI` | `IsTHAI(result>=0) && IsCurse(UserCharacterNewName)==0` — Thai name validation with curse check combined |
| `src/client/HoBaram/HoLogin.cpp:2643` | `_LANGUAGE_THAI` | `IsCurse(UserCharacterNewName)!=0` — clears the name field if profanity detected |

Note: The English block at line 2615–2630 uses `IsENG()` for character validation but does **not** call `IsCurse`/`IsCurseID` — English builds have no profanity check for character names.

---

## Client vs. Server Differences

| Aspect | Client | Server |
|---|---|---|
| String tables used | All files in `Language/` plus `sinMsg.cpp`, `HoTextFile.cpp`, `TextMessage.cpp`, etc. | Only `Server/ServerMsg.h` and `Server/PartyMsg.h` dispatch headers |
| `language.h` inclusion | Via `sinLinkHeader.h` (pulled into all sinbaram code at `src/client/sinbaram/sinLinkHeader.h:29`) and direct includes | Via `Server/ServerMsg.h`, `Server/PartyMsg.h`, and any server `.cpp` that includes `Language/language.h` |
| Font selection | `HoLogin.cpp` `CreateFont` at startup | N/A — server has no display |
| JTS utilities | Used in `HoLogin.cpp` for character-name validation | Not used |
| IME (`_IME_ACTIVE`) | Chinese client only — activates `ImeClass` | N/A |
| Feature flags (`_ON_MAP`, `_ON_PET`, etc.) | Gates entire UI subsystems | Same macros exist in server build but affect different code paths (e.g., field-level access checks) |
| Packet XOR | `_PACKET_PASS_XOR` byte compiled into `src/shared/smwsock.cpp` packet encode/decode routines (lines 1214–1219, 1359–1364, 2551–2711). Sets `bEncXor`/`bDecXor` fields; applied in `EncodePacket2()` at `smwsock.cpp:2755` via `ch^bEncXor`. When `_PACKET_PASS_XOR` is **not** defined (Korean and Japanese builds), `bEncXor` and `bDecXor` are set to 0, disabling payload XOR — confirming Korean/Japanese builds shipped without packet XOR obfuscation. | Same define applies to server packet handling via the same `smwsock.cpp` |

---

## Non-Obvious Conventions and Gotchas

1. **Source file encoding is inconsistent and unlabelled.** Korean files are EUC-KR (CP949). Japanese files are Shift-JIS. English files are ASCII. The repository has no BOM markers, no `.editorconfig` encoding hints, and no file-encoding metadata. Editors that auto-detect encoding will likely corrupt Korean/Japanese files on save.

2. **`#include` paths use Windows backslash.** All `#include "Language\\Korean\\..."` directives use `\\` (MSVC convention). These will fail to compile with GCC/Clang without modification.

3. **Korean is the reference language; `sinMsg.cpp` and `HoTextFile.cpp` inline Korean strings directly.** Other languages implement the same globals in per-language `*_sinMsg.h` and `*_HoTextFile.h` files. The Korean directory therefore lacks `k_HoTextFile.h` and `k_sinMsg.h` — those don't exist. This is intentional.

4. **`e_TextMessage.h` starts with `#include "TextMessage.h"`.** This means the translation unit that includes `e_TextMessage.h` (i.e., `TextMessage.cpp`) will double-include `TextMessage.h`. Since `TextMessage.h` has no include guard (it contains only `extern` declarations, not definitions), the re-include is benign but redundant.

5. **`j_font` define name clash between Japanese and Brazil.** Both `j_font.h` files (`src/shared/Language/Japanese/j_font.h` and `src/shared/Language/Brazil/b_font.h`) define `#define j_font "NV Gothic"`. If both were reachable from the same translation unit, the compiler would warn about redefinition. In practice only one is active per build, but the name collision is confusing given Brazil actually uses `"Comic Sans MS"` (set in `HoLogin.cpp:681`).

6. **`th_zhoon.h` is entirely excluded from the project.** The file (`src/shared/Language/thai/th_zhoon.h:1`) is not listed in `runmap3d.vcxproj` or `runmap3d.vcxproj.filters`, and no `#include` directive in `src/` references it. It would fail to compile anyway — its sole line is `char *LuckyBox = LuckyBox";` (missing the opening double-quote, a syntax error). It is a placeholder that was never completed and never integrated.

7. **`E_Set_EventSpawn.h` contains Japanese text, not English.** The file at `src/shared/Language/English/E_Set_EventSpawn.h` was apparently copied from the Japanese version and renamed. The NPC dialogue arrays contain Shift-JIS Japanese strings. No dispatch `.cpp` was found that includes this file, so it may be excluded from the active build.

8. **Philippines is a sub-define of English.** `_LANGUAGE_PHILIPIN` works alongside `_LANGUAGE_ENGLISH`. Philippines-specific overrides (different website URL in clan text, different server-shutdown message) are implemented as `#ifdef _LANGUAGE_PHILIPIN` blocks nested inside `#ifdef _LANGUAGE_ENGLISH` regions — see `src/shared/Language/English/e_clanText.h:27` and `src/shared/Language/English/e_ServerMsg.h:271`.

9. **`CheckJTS` has a multiplication bug for 0xE0–0xEF Shift-JIS lead bytes.** At `src/shared/Language/jts.cpp:66`, `*(SaveFile+num)*0xff` should be `*(SaveFile+num)&0xff`. The multiply produces a large integer that never falls in the 224–239 (0xE0–0xEF) range check, so that entire lead-byte range is silently misclassified as -1. The pointer-based sibling `CheckJTS_ptr` uses correct logic.

10. **`IsTHAI` has a digit-range bug at `jts.cpp:440`.** The condition `(>= 0x30) && (>= 0x39)` should be `(>= 0x30) && (<= 0x39)`. The effect is that digits '0' through '8' (0x30–0x38) are misclassified as invalid, causing `IsTHAI` to truncate a Thai character name at the first of those digits.

11. **`CheckTHAI_ptr` two-byte branch is unreachable.** At `jts.cpp:201`, the condition `(*(SaveFile+pos)==1) && (*(SaveFile+pos)==2)` uses `&&` where `||` is needed — a byte can't be both 0x01 and 0x02 simultaneously. The entire two-byte Thai detection in this function is dead code.

12. **`MAXTXTFILE` = 516 caps all text files read by `GetTXT`.** Files longer than 516 bytes will be silently truncated. The post-read length check (`nStrlen > MAXTXTFILE`) can never trigger because `fread` already limited the read.

13. **Combat rate constants `ATTACK_RATE`/`DEFENSE_RATE` (70/80) live in `language.h`.** These are not language-dependent but are defined there. Anyone editing `language.h` to change the active language may miss these constants are in the same file.

14. **`_LOG_` macro and `MAKELOG` are also in `language.h`.** A logging facility (writes a text file while client runs) is controlled by commenting in `#define _LOG_` and `#define szLOG_FILENAME "_log_.txt"` at `src/shared/Language/language.h:38–39`. Unrelated to localization but shares the file.

15. **`sinCraftItem_Client.h` has duplicate dispatch blocks.** Japanese (`_LANGUAGE_JAPANESE`) and Taiwan (`_LANGUAGE_TAIWAN`) blocks appear twice in the dispatch section (lines 882–887 and again 894–900). This causes the respective language header to be double-included in those builds, likely producing duplicate-definition linker errors.

16. **`_PACKET_PASS_XOR` and `_LANGUAGE_ENGLISH_NEXTUP` are confirmed dead defines.** Exhaustive grep of the entire source tree finds zero consumption points for either macro outside `language.h`. They are either remnants of features removed before open-source release or placeholders for planned functionality.

---

## Connection to Other Subsystems

- **Fonts and Text Rendering** (`docs/engine/fonts-and-text.md`): The `CreateFont` charset and typeface selection in `HoLogin.cpp` is entirely driven by `_LANGUAGE_*`. The `_IME_ACTIVE` flag activates the `ImeClass` wrapper. The `_CUSTOM_FONT` flag alters font parameters and creates `hFont` instead of `Font` for English.

- **Network / Packets** (`docs/networking/protocol-packets.md`): `_PACKET_PASS_XOR` is a per-region byte for packet stream XOR obfuscation defined in `language.h`. Confirmed present in defines but **no consumption point exists** in the source tree — dead code.

- **Anti-Cheat / Security** (`docs/systems/anticheat-and-security.md`): Per-language `XTRAP_CONFIG_ARG` strings are in `language.h` (now fully commented out, lines 151–195). `_XIGNCODE_SERVER` remains active unconditionally.

- **Items** (`docs/gameplay/items.md`): `JobDataBase[]` from `*_JobCode.h` is used at `src/client/sinbaram/sinItem.cpp:4290–4292` for item job-restriction labels. Crafting data (`sinCraftItem_Client.h` / `sinCraftItem_Server.h`) goes through language dispatch.

- **Skills** (`docs/gameplay/skills.md`): `src/client/sinbaram/sinSkill_Info.h` is a language-dispatch header that selects the skill name and description initializer-list. All skill display strings are locale-specific.

- **Character/Job System** (`docs/gameplay/players-classes-stats.md`): `JOB_DATA_CODE JobDataBase[]` provides per-job display names for character selection and item restriction tooltip text.

- **Quests** (`docs/gameplay/quests-and-npc.md`): `*_QuestMsg.h` provides `mgQuestName[][4]` arrays mapping quest indices to names and `.Msg` file paths. Dispatched via `TextMessage.cpp`.

- **Data files (`.inf`, `.npc`, `.zhoon`, etc.)**: Game-data files under `bin/Server/GameServer/` and `bin/Client/` always use Korean EUC-KR key strings (prefixed with `*`) regardless of the active `_LANGUAGE_*` build. The localization system covers only compiled-in UI strings; it does not affect key names in data files. See `docs/data/npc-script-format.md`.
