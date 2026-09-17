# Field 24: Thorn Crawler model load failure

## Evidence

The Windows x64 server crash reproduced on 2026-09-17 after entering field 24
(Tempskron Cave). The full crash dump identifies the actor model as
`char\monster\Monthorncrowler\Monthorncrowler.ini`. `smCHAR::SetMotionFromCode`
was selecting WALK (`0x50`) with a null `smMotionInfo`; the faulting read was
`MotionCount` at null + `0x1598c`. `STG_AREA::OpenMonster` continued after the
model loader failed. Spawn selection explains why entering the map does not
always fail immediately.

The INX contains a group count followed by four 16-byte name slots:

| Offset | Bytes / meaning |
| --- | --- |
| `0xc0` | High-detail group count = 1 |
| `0xc4..0xd3` | `Monthorncrowler-` (16 bytes) |
| `0xd4..0xd5` | `H`, NUL in the next, unused slot |
| `0x104` | Default-detail group count = 1 |
| `0x108..0x117` | `Monthorncrowler-` (16 bytes) |
| `0x118..0x119` | `L`, NUL in the next, unused slot |

The complete names are **17 characters**, not 16. Both correspond exactly to
the SMD's object names, whose fields are 32 bytes. The historical INI writer
in `AddModelDecode` uses unbounded `lstrcpy` into the 16-byte group slot; this
explains how a name can occupy the next unused slot. The binary reader's
requirement for a NUL inside each 16-byte slot rejected these existing assets.

The installed client/server INX, SMD and SMB are byte-identical. The INX is the
95,268-byte extended variant with 16 motions; the mesh has two objects and
three materials; the skeleton has 18 objects. Both SMD/SMB use version 0.62.
The installed client's G8 TGA decodes to 256 x 256 RGBA. Server model loading
uses simulation material metadata and does not upload/decode textures.

An alternative `Monthorncrowler` set supplied from another client has the
67,084-byte INX variant and a different SMB/SMD, but **the same overflowing
group names at the same offsets**. Replacing the files alone would therefore
not fix the original rejection. Both sets passed the corrected INX/SMB/SMD
fixture on Windows and Linux. The alternative assets were not installed.

Installed INX SHA-256:
`8e11d30741a08fe9d3945c90e2374ea60e2e57dfacedbc4d79086c76d6b4dc76`

Alternative INX SHA-256:
`5eeb0fec354901ffa4406c1b5350b6a7692d627c0daf6d1a1f8463fbf696024b`

## Correction and limits

The disk and runtime struct sizes remain unchanged. Group selection first
matches the bounded 16-byte slot against actual SMD object names. If it has
no match, only the **last active name** may extend into unused slots, with a
NUL required inside the group's 64-byte storage. It cannot consume another
active name or cross the group boundary. It must still match a complete SMD
object name. Failed selection leaves the existing selection unchanged.

The reader retains file-size, count, item-list and file-path validation. This
is explicit compatibility for the legacy writer's spill into unused slots;
it does not truncate the H/L suffix, change offsets, or rewrite asset files.

The synchronous actor loader now returns its real result, logs the failing
model and retains the previous model references if replacement fails. A new
failed actor stays inactive. Primary and grouped monster spawns cancel and
roll back their monster count before registering an actor whose model failed.
Animation selection also refuses a missing/out-of-range motion table, and
optional secondary models are checked before accessing their names.

## Validation

`model-group-boundary` reproduced rejection before the parser change. Tests
cover both INX layouts, full-width names, a last name spanning unused slots,
adjacent active slots, unknown/unterminated names, count limits, unterminated
paths and truncated files. `thorn-crawler-assets` additionally reads the
installed INX, attaches the real skeleton to the mesh and selects both groups.

Windows x64 Release: 24/24 tests passed. Linux x64 Release/OpenGL: 46/46 tests
passed, including 18 GPU-labelled tests. Client and server rebuilt on both
platforms. The user subsequently confirmed the Thorn Crawler loads and appears
in field 24. A separate client crash on Grand Smash was traced to effect file
enumeration, not this model index; see `grand-smash-resource-crash.md`.

Crash dumps are local diagnostics under the ignored build directory; they
are not committed because they contain process memory.
