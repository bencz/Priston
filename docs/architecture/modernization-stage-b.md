# Stage B — ownership and x64 boundaries

Branch: `modernization/stage-b-memory-x64`, based on approved Stage A `6db902a`.
This change repairs allocation lifetime and checked size conversions. It changes
no combat formulas, simulation timing, packet layouts, serialized field widths,
shadow settings, MSAA settings or draw ordering. `_W_SERVER` remains in place.

## Implemented changes

- Character attack lists, copied-item lists, stage arrays and server allocation
  arrays now use the deallocator matching `new[]`. The server character-array
  allocation is also released on shutdown. `lpAttackDamageList_BlessCastle` is
  borrowed; no second owner or extra deallocation was introduced. Ownership of
  the main BlessCastle list can transfer to Valhalla, clearing the previous owner.
- Model and stage ASE parsers use local `std::unique_ptr<T[]>` scratch storage.
  Repeated mapping channels replace their previous buffers safely, and premature
  EOF frees scratch arrays. Model-loader callers stop on parser failure and free
  their partial object/pattern. Failed material registration is propagated rather
  than used as a negative material index.
- Image animation loading validates the existing 30-frame storage limit, uses
  fixed local filename storage, preserves legacy lowercase suffixes, and propagates
  INI/material failures. Failed reloads preserve the previously working animation.
- Material registration checks capacity and its eight texture slots. Animation
  conversion acquires new frame references before committing, releases them on
  failure, and releases replaced animation/unused mix-layer references on success.
  Failed creation does not consume another material slot. The existing frame mask,
  frame speed, blend choice and supported valid counts are preserved.
- D3D11 mesh, skinned mesh and UI uploads check byte widths/row pitch before
  narrowing to 32-bit API fields. Oversized inputs fail instead of wrapping the
  allocation size. No rendering-quality fallback is introduced.
- SMD/SMB model-object and stage disk structures have explicit size and critical
  offset assertions: 2,236 and 262,260 bytes respectively. Runtime pointers remain
  native x64; serialized relocation fields remain 32 bits.

The actual ASE parser reproduced an `operator new[]` versus `operator delete`
error with the AddressSanitizer allocator before the fix. The same fixture passes
afterward, including repeated scratch allocation and truncated-file cleanup.
These fixtures use temporary files only and do not launch the client or server.

## Validation

The CTest suite includes the existing regression tests plus:

| Test | Behavior checked |
| --- | --- |
| `legacy-ase-memory` | Actual model/stage scratch lifetime and premature EOF; top-level truncated model cleanup |
| `render-buffer-bounds` | UINT32 byte limits, overflow rejection, zero dimensions and unchanged output on failure |
| `legacy-record-boundary` | Existing record codec zeroes runtime pointer bytes, preserves the legacy character tail and rejects truncated/invalid records |
| `material-ownership` | Capacity rejection, failed animation rollback, slot counts and release of replaced references |
| `animation-image-bounds` | Actual INI loader rejects 0/31 frames, preserves a working animation on failure and preserves generated filenames |

Release client/server builds and the full 15-test suite pass on Linux. Tests run
with `SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1`; the GPU query test is
functional software validation, not a graphics-performance measurement.
Allocator/leak-sanitizer runs pass for ASE, material and image-animation fixtures.
Those runs use Clang's ASan runtime with the built libraries; they verify allocator
pairing/leaks on those paths, not complete instrumentation of every legacy memory
access. Server shutdown and BlessCastle lifetime paths still need live scenario
coverage. D3D11 source and boundary tests receive MinGW x64 syntax checks; Windows
GPU execution remains a separate validation requirement.

## Boundaries deliberately preserved

The project already requires a 64-bit toolchain. `ModelIndex.cpp` supports the two
legacy INX sizes (67,084 and 95,268 bytes); SMD/SMB use `*_FILE32` records, and
`LegacyRecordData` explicitly converts the native character tail. Tests preserve
these boundaries; widening legacy disk placeholders would corrupt assets.

The audit also confirmed that some current player-info packets and
`GetCharInfoCode` still operate on native `smCHAR_INFO`, whose runtime pointer
changes the layout relative to the old 32-bit client. This branch **does not change
those packets or checksums**. Changing their representation requires a separate
compatibility/migration design and golden packet evidence, not a mechanical
pointer-width edit.

Other work remains separately scoped: capacity policy in the old projected
renderer, render-scene extraction/replay, shadow pass quality, measured SIMD work,
and networking organization. This stage is not a claim that all memory bugs are
eliminated, that every old client protocol interoperates, or that 144 FPS/AAA
quality has already been achieved. Merge requires the owner's approval before
continuing to the next stage.
