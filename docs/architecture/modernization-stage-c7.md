# C7: reuse identical stage constant-buffer contents

C6 was accepted and merged/pushed at `6b155de`. This increment lives on
`modernization/stage-c7-uniform-uploads`. It was accepted through gameplay
testing and merged/pushed to `main` at `d74886f`. Work continues with
[C8 visibility and diagnostics](modernization-stage-c8.md).

## Executed path and organization

`SceneReplayPass`, `DirectionalShadowPass` and `PointShadowPass` call the stage
renderer for world, skinned actor and shadow draws. Static/skinned color and
shadow paths share one private 1200-byte stage constant buffer per backend.
GPU uploads use `glBufferSubData` in OpenGL and `Map(WRITE_DISCARD)` in D3D11.
Material, lights and
matrices can differ between batches, but texture identity alone does not change
this block and many consecutive batches can have identical constants.

`render/resources/ConstantBufferCache.h` owns the last uploaded byte sequence.
Each backend routes every stage upload site through its member
`UpdateStageConstants`. Byte-identical contents reuse the existing GPU buffer;
any changed byte triggers the original upload path. There is no hash collision,
epsilon, pointer-identity shortcut, draw reordering or shader alteration.

The cache follows the physical buffer across world/skinned/shadow programs.
Bindings are still established on every entry, even after another renderer
replaces binding point zero. Shutdown/Initialize invalidate the cache; resetting
statistics does not. D3D11 only commits the CPU copy after a successful map and
unmap. OpenGL retains its existing valid-context, allocated-private-buffer
contract; it does not add per-draw `glGetError` polling or new context-loss
recovery. No outside code writes either private buffer. All production constants
originate from value-initialized instances; the layout is exactly 300 floats,
including reserved fields and local-shadow metadata. See the complete
[shader data layout](../engine/lighting-and-shadows.md#shader-data-layout)
for offsets and CPU/HLSL/GLSL agreement requirements.

Storage is one 1200-byte cached payload plus validity bookkeeping per renderer.
Palettes and bone lighting
keep their existing uploads. MSAA, cascade resolution, shadow filtering, solar
movement, animation, game rules, binary formats and client/server conditionals
remain unchanged. Existing `constantBufferUpdates`/`constantBufferBytes`
counters now count only actual GPU uploads.

## Measurements and limits

The recorded workload below uses a 784-byte stage block; its byte counts are
not the current 1200-byte upload size. The cache compares `sizeof(StageShaderConstants)`
bytes, including the local-shadow tail, and reports actual uploaded bytes.

Reference for this microbenchmark: Linux x64 Release, GCC 16.2.1 `-O3`,
i9-11900K, GTX 1050 Ti, NVIDIA 580.178.04. Hidden SDL offscreen OpenGL 3.3 context,
64x64, single sample, no swap synchronization. This intentionally isolates stage
submission: 256 textured draws of a small overlapping triangle, one white
texture, no point lights, actors or shadows. Each case receives ten warmups and
five measured samples per process; two before/after runs were alternated.

The baseline executable was copied before modifying the OpenGL renderer, which
was still C6. Both executables use the same benchmark draw workload. The current
fixture adds assertions outside benchmark mode. No other scene parameters or
shader sources changed. Test-only `glFinish` and timer-query readback occur after
CPU submission timing; production rendering adds no synchronization.

Median [min, max], milliseconds, ten samples per case:

| Payload sequence | CPU before | CPU after | GPU interval before | GPU interval after |
| --- | --- | --- | --- | --- |
| All identical | .044 [.043,.047] | .0245 [.023,.025] | .137 [.136,.138] | .024 [.023,.026] |
| Every batch changes | .044 [.044,.057] | .051 [.048,.060] | .137 [.136,.138] | .137 [.135,.138] |
| Groups of eight identical | .045 [.042,.057] | .027 [.026,.028] | .137 [.136,.137] | .038 [.038,.039] |

All cases retain 256 draws and RGBA FNV hash `63b5a88d6b07be53`. Baseline
uploads are 256 / 200704 bytes per sample. Identical constants need one upload
on the first measured frame and zero thereafter. Mixed groups need 32 uploads /
25088 bytes (87.5% fewer). The fully varying case still needs 256 uploads, except
its first frame needs 255 because its first batch matches the preceding case.

The fully varying case adds approximately 7 microseconds of CPU work per 256
draws in this fixture. This is a measured tradeoff, not a universal speedup. GPU
intervals include command-stream bubbles and do not isolate shader execution.
These measurements establish neither game frame-time improvement nor the target
1080p/MSAA8/100-actor 144 FPS 1% low. Actual-game hit rates and frame-time impact
remain to be measured with the existing frame metrics.

Raw samples: [stage-c7-uniform-uploads.csv](../benchmarks/stage-c7-uniform-uploads.csv).
Reproduce the current measurement with:

```sh
SDL_VIDEODRIVER=offscreen build/PristonStageUniformUploadTests --benchmark
```

## Validation

- Linux Release client/server build passes; 30/30 software-offscreen tests pass.
- All 11 GPU fixtures pass on the real GTX 1050 Ti, including current-frame
  shadows, small solar movement, animated caster snapshots and scene barriers.
- New GPU assertions check draw preservation, upload reduction, visibly different
  UV and alpha results, A/B/A transitions, another renderer replacing the binding,
  shadow-to-color buffer reuse and Shutdown/Initialize.
- CPU cache checks cover all words, the final byte, exact NaN payloads, copied
  ownership, skipped commit/retry and storage invalidation.
- Pipeline smoke RGBA matches C6 exactly:
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.
- MinGW x64 syntax validation covers D3D11StageRenderer and its shared callers;
  Windows runtime/performance remains unverified.

Local logs: `/tmp/priston-stage-c7-{build,tests,nvidia,mingw,smoke}.log`,
`/tmp/priston-stage-c7-{before,after}-{1,2}.log`. No fullscreen client run was used.
