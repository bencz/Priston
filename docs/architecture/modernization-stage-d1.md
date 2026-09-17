# D1: shadow material composition and redundant screen uploads

Branch `modernization/stage-d1-world-rendering` is based on C9 `90ce80c`.
C9 and D1 were merged into main at `d911a04` after user approval. This is the first D
increment; the [progress map](modernization-progress.md) records unfinished work
without presenting stage C or the overall performance target as complete.

## Shadow masks are not illuminated geometry

The old world shader applied directional visibility to every material. For a
Shadow blend (`destination * source`), a receiver already darkened by visibility
S was multiplied by a mask also darkened by S, producing S². InverseShadow
(`destination * (1 - source)`) had a corresponding incorrect factor. These
materials could also enter the depth shadow pass because legacy camera-depth
writing was treated as proof that they were physical occluders.

`render/passes/ShadowMaterialPolicy.h` now owns that distinction for both OpenGL
and D3D11, in static and skinned paths. Masks preserve their authored blend and
camera-depth behavior, but do not receive or cast directional shadows. A separate
alpha opacity layer restores its own receiver parameters. Genuine opaque/alpha
geometry continues to cast; independently overlapping authored masks still blend.
Cascade matrices, bias, PCF, sun and resolution are unchanged.

The GPU regression draws a real receiver with half directional visibility and a
half-intensity mask. Before the fix its red channel was 32 instead of 64. Both
mask modes now produce 64; two authored masks correctly produce 32. Depth readback
checks that masks do not occlude while opaque/alpha geometry still does.

This reproduces a rendering defect, but is not proof that it caused the supplied
Ricarten wall waves: the base Ricarten/forest SMD material audit found no such
blend modes. Receiver slope/overlap/cascade behavior in that scene remains open.

## Screen font-atlas path

Linux TextOut on a screen DC already emits glyph-atlas commands and never writes
the CPU screen bitmap. ReleaseDC nevertheless marked that bitmap dirty, uploaded
its entire zero-filled storage and queued a transparent full-screen quad. Updates
also forced a world-replay barrier. This happened beyond F9 wherever screen DCs
were used. TestEngine's retained UI avoids that compatibility path entirely.

ReleaseDC now skips bitmap presentation for atlas-only screen contexts. Explicit
CPU access through Lock/GetSurfaceDesc conservatively retains the old path, and
image surfaces still receive rasterized glyphs. Resize resets exposure along with
the new zeroed storage. Windows GDI still writes the bitmap and is unchanged.

Hidden 1280x720, single-sample GTX 1050 Ti / driver 580.178.04 fixture: two text
contexts per frame, 30 frames/sample, five samples after ten warmup frames. The
old path uploaded 7,372,800 screen bytes/frame; the new path uploads zero. Pixel
hash `4148240314202411267` matches. Explicit CPU-written red pixels still present.
[Raw before/after runs](../benchmarks/stage-d1-screen-text.csv) record elapsed
CPU/submission/swap/completion time, not the complete MMO or MSAA 8x workload.

| Run | Before median ms | After median ms |
| --- | ---: | ---: |
| 1 | 0.828376 | 0.019647 |
| 2 | 0.826156 | 0.017230 |

While testing the rebuilt client, the user subsequently reported 100–140 FPS
depending on players/monsters/NPCs. The supplied 1920x1011 MSAA 8x screenshot
shows 135.7 FPS, CPU submit 3.08 ms, Present 4.00 ms, GPU frame 3.43 ms/world
1.55 ms/UI 0.07 ms. Its camera, location and time differ from the earlier wall
sample: this supports improvement in that scene but is not a controlled
before/after ratio or proof of stable 144 FPS. Actor preparation, palettes,
equipment draws and pacing are the next profiling priority. The wall-wave
report has not yet been visually resolved.

## Validation

Linux Release client/server builds. 39/39 software-offscreen tests and 16/16 GPU
tests on NVIDIA pass. The final zero-upload regression assertion also passes
in a targeted software-offscreen run. MinGW x64 syntax checks cover
the shared compatibility bridge and modified D3D11 renderer; native Windows
runtime remains unverified. Logs are `/tmp/priston-d1-{build,tests,nvidia,mingw}.log`.

No sub-agents, game-rule edits, translations, full-screen launches or TestEngine
mutations. The rebuilt client still requires same-scene FPS and visual feedback;
neither 144 FPS nor elimination of all reported waves is claimed.
