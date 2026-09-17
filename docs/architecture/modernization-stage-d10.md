# D10: model ownership and codec extraction

Based on main `20251f4`, the approved D8/D9 merge. Work continues without
subagents. This step changes organization, not rendering or gameplay policy.

| Owner | Extracted responsibility |
| --- | --- |
| assets/models/ModelPreload.cpp | Model/face/armor/item/NPC preload, folder loading and conditional mesh checksums |
| game/actors/ActorAppearance.cpp | Armor, hair, face/job and big-head model changes |
| game/actors/ActorModelCatalog.cpp | Ten existing model tables and the shared armor directory |
| serialization/ZeroRunCodec.cpp | Four generic compression/decompression definitions |
| persistence/characters/PotionRecordDecode.cpp | Decoder with server potion accounting effects |

playsub.cpp shrinks from 5,067 to 3,745 lines. playmodel.h shrinks from 1,126 to
18 lines and now contains declarations; its tables have one definition in the
catalog. The original pointer szArmorDirectory loses internal linkage so preload
and appearance share that same definition. No duplicate tables or state copies
were introduced. Public codec declarations move into ZeroRunCodec.h, forwarded
by playsub.h. Existing client/server roles and _CHECK_MESH branches are preserved.

ChatTextLayout.h moves byte-identically into the existing presentation/ui/text
directory, with three consumer includes updated. The empty src/ui directory is
removed. No directories were added. Original encodings, numeric behavior,
simulation timing, wire/disk formats and table data remain unchanged.

MinGW exposed four pre-existing std::max deduction errors in HoMessageBox.cpp:
int and Windows LONG differ as C++ types. Explicit int/LONG template arguments
make the intended conversions compile. The same errors were reproduced using
the pre-move source. This narrow portability repair changes no layout algorithm.

## Evidence

- [Extraction manifest](stage-d10-source-extractions.json): original offsets,
  byte hashes, symbols and remaining-source hash; all extracted function bodies
  and table data match the baseline.
- [Move manifest](stage-d10-source-moves.json): chat header and consumer hashes,
  including the explicit Windows portability repair.
- Preprocessed comparison: 27 function definitions and ten tables match for
  client and server; 29 definitions with _CHECK_MESH. Original compile-database
  target roles/definitions remain intact, with five equivalent unit additions.
- Linux Release client/server build and link pass; 42/42 offscreen software
  CTest pass (18 GPU tests). Twenty MinGW x64 syntax checks cover both roles,
  the extracted/remaining units and affected consumers, including _CHECK_MESH.
- Current inventory/review: 842 files, 304 active units, 34 absent from this
  build, 479 headers and 25 shaders; 61 targeted annotations. This remains
  structural triage with targeted review, not full semantic proof of every file.

No FPS improvement is claimed. Generic codec bounds and remaining item/event
ownership need separate semantic work. In parallel, the user reported banner
shadow patches/trembling and positional jumps even with a stationary camera and
player. Rendering/shaders were not edited in this step; that report remains an
open temporal regression requiring its own reproduction and correction.

Subsequent status: [the separate shadow correction](shadow-solar-continuity.md)
at `22ae684` reproduces and corrects a solar projection jump. On 2026-09-17 the
user reported that everything appeared correct and approved D10 and that fix
for integration into main. The combined build passes 43 CTest.
