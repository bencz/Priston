# Vertex Lighting and Shadows

## Active renderer contract

The active CMake client renders through `src/render` using OpenGL or D3D11.
It has GPU skinning, per-pixel local lights and three directional shadow maps.
Gameplay submits through the native engine contracts in
`src/render/bridge/GameRenderDevice.h`, not an emulated DX7/8/9 device.
Fixed-point asset lighting, ordered texture operations and authored shadow
polygons are content semantics; none requires an old DirectX SDK or runtime.
See [Native render contracts](render-device-and-states.md#native-render-contracts)
for vertex layouts, typed state, fog units and CPU surface ownership.
The detailed legacy reference below explains the fixed-point lighting and
authored blend semantics that the modern shaders preserve; its Direct3D 7
device descriptions, old paths and line numbers are historical, not the active
GPU implementation. `src/shared/smLib3d` corresponds to today's
`src/smLib3d`; `src/client/makeshadow.cpp` is now
`src/presentation/effects/makeshadow.cpp`.

### Producers, capture and selection

`GameRenderDevice.cpp::CaptureFramePointLights` caches separate world-only and
world-plus-object lists by `smRender.LightStateRevision()`. Object lights are
included only when `bApplyRendObjLight` is true. Each pool is clamped to
REND_LIGHT_MAX (64), world lights are appended first, and the combined capacity
is 128. Registration entries with nonpositive Range or all-zero RGB are omitted.
World position and radius are divided by fONE (256); color RGBA remains in
signed legacy byte units, not normalized linear radiance.

`FramePointLights` owns `RenderPointLight lights[128]` plus an unsigned count.
Each light is eight floats (32 bytes): positionRange contains world XYZ and
radius, color contains RGBA. WorldFrameResources copies count and only its
active records into the frame snapshot. Source cache revisions and later actor
submissions cannot mutate captured lights. Inactive capacity is unspecified.

`SelectBatchPointLights(frame, batch, anchor, constants)` returns 0 for a null
output pointer. Otherwise it clears both eight-entry GPU arrays and the count
while preserving the lighting-quality flag. With neither valid batch bounds
nor an anchor it returns no lights. For each of at most 128 candidates:

1. Require positive radius, finite squared radius and reciprocal, and finite
   position and all four color channels.
2. Compute squared distance to the nearest point of the world AABB. A valid
   AABB takes precedence even if an anchor is supplied. For unknown bounds,
   use distance to the anchor.
3. Reject distanceSquared >= rangeSquared. For survivors, score =
   max(abs(R), abs(G), abs(B)) × (1 - distanceSquared/rangeSquared).
4. Maintain a descending, fixed-size top-eight array by insertion. Equal
   scores preserve candidate order. Negative color channels are legitimate.
5. Copy selected colors and XYZ; convert radius to **1/range²** in the GPU
   array. Unselected slots stay zero; set the count to the number selected.

Static and skinned draws select after batch visibility/material checks.
Skinned batches use their animated per-bone AABBs, so a light touching a hand,
weapon or large attachment is not rejected merely because the actor pivot is
outside its radius. Per-batch selection statistics count candidate tests and
selected lights, not unique lights across the frame. More than eight overlapping
lights still require prioritization; there is no tiled/clustered light list.

### Shader data layout

`StageShaderConstants` is a 784-byte, 16-byte-register-aligned contract shared
by C++, HLSL and GLSL std140. Matrices use the existing shared row-vector memory
convention (HLSL row-major compilation; GLSL's matrix upload interpretation).
Offsets are asserted in RenderMesh.h; changing a declaration in one backend
alone is invalid. These are runtime GPU constants, **not a serialized format**.

| Offset | Bytes | Field | Meaning |
|---:|---:|---|---|
| 0 | 64 | worldViewProjection | Camera transform |
| 64 | 16 | colorAdjustment | Signed RGBA additions in legacy light units |
| 80 | 16 | fogColor | Normalized fog color |
| 96 | 16 | fogParameters | x enable; y start depth; z reciprocal span |
| 112 | 16 | colorClipParameters | x enable; y start depth; z level rate |
| 128 | 16 | colorClipTarget | Normalized distance-color target |
| 144 | 4 | alphaRef | Normalized alpha-test threshold |
| 148 | 12 | shadowReceiverOrigin | World-space focus subtracted before interpolation/derivatives |
| 160 | 128 | textureStages[8] | xy UV offset, z enable, w TextureOperation |
| 288 | 128 | pointLightPositionRange[8] | xyz world position; w inverse squared radius |
| 416 | 128 | pointLightColor[8] | Signed RGBA light contributions |
| 544 | 16 | pointLightParameters | x count; y pixel lighting when >0.5; z/w reserved |
| 560 | 192 | lightViewProjection[3] | Near/middle/far light transforms |
| 752 | 16 | shadowParameters | strength, receiver bias, reciprocal map size, valid cascade count |
| 768 | 16 | shadowCascadeCoverage | xyz receiver/capture ratios; w transition width |

The extra interpolators carry raw legacy light RGBA and distance color-clip
level alongside the existing diffuse/specular, UVs, fog and shadow coordinates.
Both static and skinned vertex programs provide the same fragment interface.
Do not interpret the overflow channel called specular as a microfacet BRDF.

### Pixel and vertex local-light modes

WorldPass sets the quality flag from `PRISTON_POINT_LIGHTING`, read once at
first submission. Exactly `vertex` selects 0; unset/empty/`pixel`/unrecognized
values select 1. Changing it requires a process restart. Direct backend callers
control the flag themselves; zero-initialized constants retain vertex mode.

For each selected light, at surface position P:

```text
attenuation_i = max(1 - dot(P - lightXYZ_i, P - lightXYZ_i) * inverseRangeSquared_i, 0)
localRGBA     = sum(colorRGBA_i * attenuation_i)
L             = authoredOrBoneLightRGBA + colorAdjustment + localRGBA
diffuseRGBA   = clamp(L / 255, 0, 1)
overflowRGB   = clamp((L.rgb - 256) / 255, 0, 1)
clipLevel     = clamp(floor(max(clipW - clipStart, 0) * clipRate), 0, 255) / 256
diffuseRGBA  *= 1 - clipLevel
overflowRGB   = lerp(overflowRGB, colorClipTarget.rgb, clipLevel)
```

clipLevel is zero when disabled; its upper limit is 255/256 in both backends,
matching the legacy ShiftLight bound. Pixel mode interpolates the raw
authored/bone light and clip level, then evaluates local lights at the
interpolated world position before the same split. Vertex mode performs the
sum/split before interpolation. With zero selected lights the pixel shader
uses the existing interpolated diffuse/overflow instead of recomputing them:
this preserves clamp order on unlit/baked meshes.

Texture operations execute in stage order, clamping RGB after each operation;
alpha always modulates. The overflow channel is then added with saturation.
Directional visibility scales RGB, alpha below alphaRef is discarded, and fog
interpolates RGB toward fogColor. Dynamic alpha therefore still affects cutouts.
Point lights have no normal-based cosine or own shadow maps, and directional
visibility currently scales the combined material color, including local light.
Those compatibility choices are not an energy-conserving PBR light model.

### Directional shadow lifecycle and filter

ModernRenderSystem owns three map generations plus each cascade's snapping
phase. SetDirectionalShadowFrame enables collection only for an enabled frame
with strength >0.001 and allocated maps. Strength is clamped to [0,1]. Passing
null ends collection without discarding pending work; disabling a frame resets
pending/valid cascade state and snapping phases.

| Cascade | Receiver radius | Capture radius | Depth extent |
|---|---:|---:|---:|
| Near | 350 | 384 | 1800 |
| Middle | 1250 | 1344 | 3200 |
| Far | 5200 | 5376 | 7000 |

Units are floating world units. Maps request 3072² each with a 2048² allocation
fallback. D3D11 uses R32_TYPELESS storage, D32_FLOAT DSVs and R32_FLOAT SRVs;
OpenGL uses DEPTH_COMPONENT24. All three projections/maps update together.
Focus-motion phase is retained in bounded fractional texels so stationary
focus plus moving sunlight does not induce snapping jumps.

Captured stage submissions require active collection and color depth-write
permission. Ordinary actor color submissions cast with colorAdjustment.a >=
-0.5, excluding vanish/after-image duplicates independently of the color pass's
depth-write flag. Explicit CaptureActorShadow supports off-camera collection.
Backend material eligibility additionally requires writesDepth and excludes
Shadow/InverseShadow blend masks. Material cutouts use their captured opacity
texture, UV offset and at least 60/255 alpha reference.

Actor coarse rejection tests captured batch geometry against the cascade's
six light-space planes, not a circle around the actor anchor. Unknown/no batch
bounds are not evidence of invisibility. Backend per-batch clipping remains in
force, and fully rejected skinned draws avoid palette uploads.

The shader selects the first covering cascade (XY extent strictly inside
receiver/capture ratio and projected Z within [0,1]), with smoothstep
crossfades over normalized width 0.08. The far edge fades toward visibility 1.
For each map, a continuous 5×5 tent spans 6×6 texel centers: 36 comparisons,
implemented as nine gathers or equivalent scalar reads. The reference at each
texel is receiver depth extrapolated with the plane gradient minus 0.00001,
clamped to [0,1]. Gradient derivatives use focus-relative positions and a
scaled Jacobian; they are computed before divergent/discard paths.

Geometric incidence comes from the receiver's screen-space position
derivatives and light direction. With zero incidence, map sampling is skipped
inside near/middle coverage; far-edge fading and outside-map visibility are
still honored. The final modulation is
`RGB *= lerp(1, filteredVisibility * incidence, shadowStrength)`, with the
far/outside adjustments above. Shadow/InverseShadow masks bypass this modulation
because the destination has already received directional shadows.

See [render pipeline](../architecture/render-pipeline.md) for current-frame
versus early-replay fallback ordering, snapshot ownership, presentation and
reproducible GPU checks. These invariants apply to both GPU backends.

## Legacy lighting reference

## Purpose

The following sections retain the detailed reference for the smLib3d
**legacy vertex lighting and authored shadow-polygon pipeline**. They cover the static
directional light, the two per-vertex N·L computation paths, the sLight
accumulator and its split into diffuse/specular byte channels, baked stage
lighting, runtime dynamic lights, the SelfIllum emissive override, blend-mode
based "shadow" polygons, and the true contents of `makeshadow.cpp`. All claims
are cited to a file and line number. Items that could not be confirmed by
reading source are marked UNVERIFIED.

The original **Direct3D 7 fixed-function, per-vertex software lighting** path
had no hardware T&L, stencil shadow volume or depth shadow map. This limitation
does not describe the active modern renderer above. The word "shadow" in material blend-mode names refers
to a darkening multiply achieved by specific D3D blend-factor pairs.

---

## Fixed-Point Arithmetic Recap

All integer world coordinates and normals use `fONE = 256` as the unit of 1.0,
with `FLOATNS = 8` as the shift count (i.e. `x >> 8` converts from fixed to
integer units).

| Constant | Value | File:Line |
|---|---|---|
| `fONE` | 256 | `src/shared/smLib3d/smType.h:21` |
| `FLOATNS` | 8 | `src/shared/smLib3d/smType.h:22` |
| `DEFAULT_CONTRAST` | 300 | `src/shared/smLib3d/smType.h:40` |
| `DEFAULT_BRIGHT` | 160 | `src/shared/smLib3d/smType.h:41` |

---

## Key Structs

### smRENDVERTEX  (`src/shared/smLib3d/smType.h:221–242`)

The in-flight per-vertex working structure that carries lighting state through
the pipeline.

| Field | Type | Purpose |
|---|---|---|
| `tx, ty, tz` | `int` | World position (fixed-point) |
| `ClipStatus` | DWORD | Clip-plane membership flags |
| `xy[2]` | `float` | Projected screen position (set by `DxProjectionWork`) |
| `zb` | `float` | Z-buffer value |
| `rhw` | `float` | Reciprocal homogeneous W |
| `nx, ny, nz` | `int` | Camera-space normal (written by `AddObjectVertex`) |
| `sLight[4]` | `short[4]` | Accumulated lighting (range −∞ to 540, clamped) |
| `bCol[4]` | `BYTE[4]` | Final diffuse colour sent to D3D (0–255) |
| `bSpe[4]` | `BYTE[4]` | Specular overflow channel (sLight 256–511 maps to 0–255 here) |
| `lpSourceVertex` | pointer | Back-pointer to source `smVERTEX` |

Channel index order is BGRA (not RGBA): `SMC_B=0, SMC_G=1, SMC_R=2, SMC_A=3`
(`src/shared/smLib3d/smType.h:59–62`).

### smRENDLIGHT  (`src/shared/smLib3d/smType.h:256–263`)

One slot in either the world (`smRendLight[]`) or object (`smRendObjLight[]`)
dynamic light pools.

| Field | Type | Purpose |
|---|---|---|
| `type` | int | Light type flags (e.g. `SMLIGHT_TYPE_OBJ = 0x00008`) |
| `x, y, z` | int | World position (fixed-point) |
| `rx, ry, rz` | int | Camera-space position (computed at registration) |
| `Range` | int | Attenuation radius (fixed-point) |
| `dRange` | int | `(Range>>8)^2` — squared integer radius for fast cull |
| `r, g, b, a` | int | Light colour (0–255 range integer) |

### smMATERIAL  (`src/shared/smLib3d/smType.h:592–634`)

The per-material descriptor that controls blend mode, SelfIllum, and alpha
behaviour. Key fields relevant to lighting:

| Field | Type | Notes |
|---|---|---|
| `BlendType` | DWORD | One of the `SMMAT_BLEND_*` constants |
| `SelfIllum` | float | Non-zero → forces RGB to white (see Section 6) |
| `MapOpacity` | int | TRUE → enables alpha test at `AlphaTestDepth` |
| `Transparency` | float | > 0 → reduces alpha; > 0.2 → disables Z-write |
| `Diffuse` | smFCOLOR | Per-material colour modulation (used in ASE import) |
| `TwoSide` | DWORD | TRUE → `D3DCULL_NONE` for this material |

---

## 1. Static Directional Light (`pLight`)

### Declaration

```cpp
// src/shared/smLib3d/smRend3d.cpp:28–29
// static POINT3D pLight = { -fONE, 1, fONE/2 };   // commented alternative
static POINT3D pLight = { fONE/4, fONE/2, -fONE };
```

In integer fixed-point units with `fONE=256`:

| Component | Value |
|---|---|
| `pLight.x` | 64 |
| `pLight.y` | 128 |
| `pLight.z` | −256 |

`pLight` is a file-scope `static` inside `smRend3d.cpp`. It is not a member of
any class. It can be overridden at runtime via:

```cpp
// src/shared/smLib3d/smRend3d.cpp:4239–4244
void smSetRendLightVect( int x, int y, int z )
{
    pLight.x = x;
    pLight.y = y;
    pLight.z = z;
}
```

The stage system has a separate, independent light vector stored in
`smSTAGE3D::VectLight` (see Section 3).

---

## 2. Per-Vertex N·L Lighting in `AddObjectVertex()`

### Location

`src/shared/smLib3d/smRend3d.cpp`, function `smRENDER3D::AddObjectVertex()`.

### Path Selection

The object file header flag `OBJ_HEAD_TYPE_NEW_NORMAL = 0x80000000u`
(`src/smtoase/smd_format.h:275`) selects between two lighting paths.

### Path A — NEW_NORMAL (warm-tinted)

Lines `1459–1473`:

```cpp
if( dwObjHead & OBJ_HEAD_TYPE_NEW_NORMAL )
{
    // Normal is the DIFFERENCE: (stored world pos) - (vertex world pos).
    // This encodes the direction from vertex to a reference point,
    // not a geometric face normal.
    x = sv->nx - sv->x;
    y = sv->ny - sv->y;
    z = sv->nz - sv->z;

    // N·L dot product. pLight is fixed-point, so >> FLOATNS gives an integer.
    gShade = ((x * pLight.x) + (y * pLight.y) + (z * pLight.z)) >> FLOATNS;

    gShade = abs(gShade);       // absolute value (both faces lit)
    gShade = gShade / 140;      // contrast divisor

    // Warm-tinted baseline: DEFAULT_BRIGHT - 50 = 110
    r = g = b = DEFAULT_BRIGHT - 50;   // 110

    r += gShade;
    g += int(gShade * 0.93f);
    b += int(gShade * 0.84f);   // blue channel darkest → warm tint
}
```

**Lighting equation (NEW_NORMAL path):**

```
gShade = abs( dot(delta_normal, pLight) >> 8 ) / 140
R = 110 + gShade
G = 110 + int(gShade * 0.93)
B = 110 + int(gShade * 0.84)
```

The `abs()` means the sign of the dot product is discarded — both front and
back faces receive the same computed brightness. The divisor 140 (hard-coded)
acts as a contrast control, compressing the output range.

### Path B — Legacy (grey, no tint)

Lines `1474–1481`:

```cpp
else
{
    // sv->nx / ny / nz are the raw vertex normals from the SMD file.
    gShade = ((sv->nx * pLight.x) + (sv->ny * pLight.y) + (sv->nz * pLight.z)) >> FLOATNS;

    gShade /= DEFAULT_CONTRAST + 64;   // = 300 + 64 = 364
    gShade += DEFAULT_BRIGHT  + 48;    // = 160 + 48 = 208

    r = g = b = gShade;                // achromatic (no tint)
}
```

**Lighting equation (legacy path):**

```
gShade = dot(vertex_normal, pLight) >> 8
gShade = gShade / 364 + 208
R = G = B = gShade
```

The baseline of 208 is high — a vertex with a zero-dot-product normal
(perpendicular to `pLight`) receives nearly full brightness. This path does NOT
take the absolute value, so back faces with a negative dot product can go below
the baseline, down toward 0.

### sLight Storage

After either path, `r, g, b` are written into `sLight[]`:

```cpp
// src/shared/smLib3d/smRend3d.cpp:1484–1488
sColor = RendVertex[ nRendVertex ].sLight;
*sColor++ = (short)r;   // sLight[SMC_B]
*sColor++ = (short)g;   // sLight[SMC_G]
*sColor++ = (short)b;   // sLight[SMC_R]
*sColor   = 255;        // sLight[SMC_A]
```

Note: `sLight` is indexed by the `SMC_*` constants where `SMC_B=0, SMC_G=1,
SMC_R=2, SMC_A=3`. The assignment order above writes in sequential index order
0, 1, 2, 3, so `sLight[0]=r, sLight[1]=g, sLight[2]=b` — but those slots are
`SMC_B`, `SMC_G`, `SMC_R` respectively. The naming reflects BGRA byte order in
memory.

---

## 3. Stage Baked Vertex Lighting (`SetVertexShade`)

Stage geometry lighting is **baked at load time** by `smSTAGE3D::SetVertexShade()`
(`src/shared/smLib3d/smStage3d.cpp:1192–1300`). This is called once when the stage
map is loaded, not per frame.

### Stage Light Vector

The stage has its own directional light vector, separate from the renderer's
`pLight`:

```cpp
// src/shared/smLib3d/smStage3d.cpp:365–367  (smSTAGE3D constructor)
VectLight.x = fONE;       // 256
VectLight.y = -fONE;      // -256
VectLight.z = fONE / 2;   // 128
```

`VectLight` is an instance field (`src/shared/smLib3d/smStage3d.h:49`) and can be
overridden before `SetVertexShade()` is called. Login code at
`src/client/HoBaram/HoLogin.cpp:774–776` sets it from a config value.

### SetVertexShade Algorithm

1. **Normal accumulation**: For every face, compute the cross-product normal
   `pn` via `SetNormal()`. Each face's `VectNormal[0/1/2]` (short[3]) is set.
   Each vertex accumulates the normals of all adjacent faces
   (`src/shared/smLib3d/smStage3d.cpp:1236–1241`).

2. **Per-vertex average**: `normal[cnt] /= NormalCnt[cnt]`
   (`src/shared/smLib3d/smStage3d.cpp:1250–1252`).

3. **Shade computation and vertex colour modulation**
   (`src/shared/smLib3d/smStage3d.cpp:1260–1277`):

```cpp
if( isSetLight )
{
    gShade = ((pn.x * pLight.x) + (pn.y * pLight.y) + (pn.z * pLight.z)) >> FLOATNS;
    gShade /= Contrast;    // smSTAGE3D::Contrast, default DEFAULT_CONTRAST = 300
    gShade += Bright;      // smSTAGE3D::Bright,   default DEFAULT_BRIGHT   = 160

    r = Vertex[ cnt ].sDef_Color[ SMC_R ];
    g = Vertex[ cnt ].sDef_Color[ SMC_G ];
    b = Vertex[ cnt ].sDef_Color[ SMC_B ];

    r = ( r * gShade ) >> 8;   // modulate existing vertex colour
    g = ( g * gShade ) >> 8;
    b = ( b * gShade ) >> 8;

    Vertex[ cnt ].sDef_Color[SMC_R] = r;
    Vertex[ cnt ].sDef_Color[SMC_G] = g;
    Vertex[ cnt ].sDef_Color[SMC_B] = b;
    Vertex[ cnt ].sDef_Color[SMC_A] = 255;
}
```

**Stage lighting equation:**

```
gShade = dot(avg_face_normal, VectLight) >> 8
gShade = gShade / Contrast + Bright       // default: /300 + 160
sDef_Color.R = (sDef_Color.R * gShade) >> 8
sDef_Color.G = (sDef_Color.G * gShade) >> 8
sDef_Color.B = (sDef_Color.B * gShade) >> 8
```

This modulates the vertex's pre-existing base colour rather than replacing it.
Vertices initialised by `AddVertex()` start with `sDef_Color = 255/255/255/255`
(`src/shared/smLib3d/smStage3d.cpp:1047–1078`), so by default the modulation is
equivalent to setting the channel to `gShade`.

4. **Transparency alpha**: After shading, any face whose material has
   `Transparency > 0` sets all three of that face's vertices to
   `sDef_Color[SMC_A] = 255 - (BYTE)(transp * 255)`
   (`src/shared/smLib3d/smStage3d.cpp:1285–1292`).

### AddVertexLightRound — Baked Point Lights

`smSTAGE3D::AddVertexLightRound()` (`src/shared/smLib3d/smStage3d.cpp:1303–1373`)
adds a baked point-light contribution on top of `sDef_Color`. Unlike the
runtime dynamic lights this uses a real `sqrt()` for accurate distance
attenuation. Clamped at 360 per channel (`src/shared/smLib3d/smStage3d.cpp:1355–1357`).

```
dRange = ((Range/256)*72 >> 8)^2
dist = sqrt( dx*dx + dy*dy + dz*dz )
eLight = fONE - ((Range>>8 - dist) << 8 / dRange)
dr = r * eLight >> 8
sDef_Color.R += dr   (clamped to 360)
```

### AddDynLight — Stage Light List

`smSTAGE3D::AddDynLight()` (`src/shared/smLib3d/smStage3d.cpp:1385–1401`) stores a
light into `smLight[]` / `nLight` — the stage's own dynamic light list (`int
nLight`, `smLIGHT3D *smLight` in `smStage3d.h:42–32`). This is a **separate
pool from the renderer's `smRendLight[]`**. How `smLight[]` is consumed at draw
time is UNVERIFIED — it was not traced to a renderer path in the code read.

---

## 4. Dynamic Lights (Runtime, Per-Frame)

### Renderer Light Pools

The renderer (`smRENDER3D`) maintains two pools declared in `smrend3d.h:117–124`:

| Pool | Array | Count | Flag |
|---|---|---|---|
| World lights | `smRendLight[64]` | `nRendLight` | no `SMLIGHT_TYPE_OBJ` |
| Object lights | `smRendObjLight[64]` | `nRendObjLight` | `SMLIGHT_TYPE_OBJ` set |

Pool capacity: `REND_LIGHT_MAX = 64` (`src/shared/smLib3d/smrend3d.h:48`).

### AddDynamicLight Registration

`smRENDER3D::AddDynamicLight(type, x, y, z, r, g, b, a, Range)`
(`src/shared/smLib3d/smRend3d.cpp:534–692`) routes by the `SMLIGHT_TYPE_OBJ`
(`= 0x00008`, `src/shared/smLib3d/smType.h:137`) bit in `type`:

- If `type & SMLIGHT_TYPE_OBJ` is set → stored in `smRendObjLight[]`
- Otherwise → stored in `smRendLight[]`

At registration time the world position `(x, y, z)` is transformed into
camera space and stored as `(rx, ry, rz)` using the current camera rotation
matrix (`mCamera._11` etc.). The squared integer radius is precomputed:

```cpp
dRange = Range >> FLOATNS;   // integer radius
smRendLight[n].dRange = dRange * dRange;
```

Object lights are cleared per-object; `bApplyRendObjLight` (`smrend3d.h:121`)
controls whether object lights are applied.

World lights are cleared once per frame via `ClearLight()`. `src/client/HoBaram/HoLogin.cpp:1981`
calls `smRender.ClearLight()` before registering dynamic lights each frame.

### SetDynamicObjLight (`src/shared/smLib3d/smRend3d.cpp:2239–2288`)

Applied to each visible vertex during `GeomVertex2D()` if
`bApplyRendObjLight && nRendObjLight`.

Distance cull: only runs when `z < ccDistZMin + (6*64)`.

For each of the `nRendObjLight` lights:

1. Axis-aligned bounding-box pre-test: `abs(sv->tx - light.rx) < light.Range`
   etc. for all three axes.
2. If inside: compute squared Euclidean distance in integer (post-shift):
   `dist = sx*sx + sy*sy + sz*sz` where `sx = (sv->tx - light.rx) >> FLOATNS`.
3. If `dist < light.dRange`: compute power and add to `sLight`.

```cpp
drg = drange >> FLOATNS;   // integer range
power = (drange - dist) / drg;
r = (light.r * power) >> FLOATNS;
g = (light.g * power) >> FLOATNS;
b = (light.b * power) >> FLOATNS;
a = (light.a * power) >> FLOATNS;
AddLight( sv, r, g, b, a );
// clamp each sLight channel to 540
```

**Attenuation formula:**
```
power = (R^2 - d^2) / R    where R = Range >> 8 (integer radius)
channel_contribution = light_channel * power >> 8
```

Power is zero at the boundary (`d^2 == dRange`) and peaks near the light's
camera-space position.

### SetDynamicLight (`src/shared/smLib3d/smRend3d.cpp:2292–2338`)

Identical algorithm applied to the world (`smRendLight[]`) pool. Applied when
`nRendLight > 0`.

### sLight Clamp

Both `SetDynamicObjLight` and `SetDynamicLight` clamp `sLight[R/G/B]` to 540
after each light is added (`src/shared/smLib3d/smRend3d.cpp:2280–2282`,
`2328–2330`):

```cpp
if ( sv->sLight[SMC_R] > 540 ) sv->sLight[SMC_R] = 540;
```

This allows headroom above 255 for the specular overflow channel.

---

## 5. Per-Vertex Processing Pipeline: `GeomVertex2D()`

`smRENDER3D::GeomVertex2D(int ColorEffect)` (`src/shared/smLib3d/smRend3d.cpp:2588–2644`)
executes the following sequence for every visible vertex:

1. `DxProjectionWork(rv)` — perspective-divide, fill `rv->xy`, `rv->zb`,
   `rv->rhw`.
2. `SetDynamicObjLight(rv, z)` — add object dynamic lights (if enabled).
3. `SetDynamicLight(rv, z)` — add world dynamic lights (if `nRendLight > 0`).
4. `AddLight(rv, Color_R, Color_G, Color_B, Color_A)` — add global renderer
   colour tint (unconditional).
5. `SetRendColor(rv)` — convert `sLight[]` short values into `bCol[]`+`bSpe[]`
   bytes.
6. `SetColorZclip(rv, z)` — distance fog blend towards `ccBackColor`
   (only in `ColorEffect == TRUE` path).

Steps 2–4 all accumulate into `sLight[]`. Step 5 converts the accumulator to
the final byte channels sent to D3D.

### SetRendColor: sLight → bCol + bSpe (`src/shared/smLib3d/smRend3d.cpp:2422–2438`)

```cpp
for( cnt=0; cnt<4; cnt++ ) {
    col = sv->sLight[ cnt ];
    spe = 0;
    if ( col < 0   ) { col = 0; spe = 0; }
    if ( col > 255 ) { spe = col - 256; col = 255; }
    if ( spe > 255 ) spe = 255;
    sv->bCol[ cnt ] = col;
    sv->bSpe[ cnt ] = spe;
}
```

Mapping:

| `sLight` range | `bCol` | `bSpe` |
|---|---|---|
| < 0 | 0 | 0 |
| 0–255 | `sLight` | 0 |
| 256–511 | 255 | `sLight - 256` |
| 512–540 (max clamped) | 255 | 255 |

`bSpe` is the specular overflow written as the D3D vertex specular colour.
`D3DRENDERSTATE_SPECULARENABLE = TRUE` is set at device init
(`src/shared/smLib3d/smDsx.cpp:637`).

### AddLight: Global Colour Tint (`src/shared/smLib3d/smRend3d.cpp:2410–2419`)

```cpp
sv->sLight[ SMC_R ] += r;
sv->sLight[ SMC_G ] += g;
sv->sLight[ SMC_B ] += b;
sv->sLight[ SMC_A ] += a;
```

`Color_R/G/B/A` are renderer fields (`smRENDER3D::Color_R` etc.) that allow a
global colour overlay on all vertices. They represent an additive signed delta
in `sLight` units.

---

## 6. SelfIllum (Emissive Override)

### Trigger

`smMATERIAL::SelfIllum` is a `float` field (`src/shared/smLib3d/smType.h:613`). When
it is non-zero, the material uses `SetD3DRendBuff2()` instead of
`SetD3DRendBuff()` to fill the draw buffer.

```cpp
// src/shared/smLib3d/smRend3d.cpp:4110–4115
if ( smRendMaterial[MatNum].SelfIllum != 0 )
    rendcnt = SetD3DRendBuff2( RendBuff, MatNum, FALSE );
else if( smRendMaterial[MatNum].UseState & sMATS_SCRIPT_BLINK_COLOR )
    rendcnt = SetD3DRendBuff3( RendBuff, MatNum, FALSE, sColors );
else
    rendcnt = SetD3DRendBuff( RendBuff, MatNum, FALSE );
```

The same logic applies for the TexClip (large-texture clipped) pass at lines
4139–4146.

### Effect

In `SetD3DRendBuff2()` (`src/shared/smLib3d/smRend3d.cpp:3302–3470`), the diffuse
colour word is OR-ed with `0x00FFFFFF` before being written to the D3D vertex
buffer:

```cpp
// src/shared/smLib3d/smRend3d.cpp:3340
*((DWORD *)(RenderBuff++)) = (*((DWORD *)rv->bCol)) | 0x00FFFFFF;
```

`bCol` is BGRA in memory. `0x00FFFFFF` has bits set in positions B, G, and R
but leaves the A byte (`0x00______`) at zero in the mask. Because the OR forces
the lower 24 bits to 1, the resulting diffuse RGB is always `(255, 255, 255)` —
white — regardless of what the lighting computation placed in `bCol.R/G/B`. The
alpha byte (`bCol[SMC_A]`, the highest byte in the DWORD when stored in
little-endian BGRA) is unchanged.

**SelfIllum does not suppress the base lighting computation.** The `sLight`
calculation in `AddObjectVertex()`, `GeomVertex2D()`, and `SetRendColor()` runs
normally. `SetD3DRendBuff2()` overwrites the result at the last step (buffer
fill) rather than bypassing the pipeline.

The specular colour word is forced to zero: line 3341 writes `0x00000000` into
the specular slot, removing any specular overflow for self-illuminated materials.

---

## 7. Blend Modes

### Constants (`src/shared/smLib3d/smType.h:652–658`)

```c
#define SMMAT_BLEND_NONE      0x00
#define SMMAT_BLEND_ALPHA     0x01
#define SMMAT_BLEND_COLOR     0x02
#define SMMAT_BLEND_SHADOW    0x03
#define SMMAT_BLEND_LAMP      0x04
#define SMMAT_BLEND_ADDCOLOR  0x05
#define SMMAT_BLEND_INVSHADOW 0x06
```

### D3D Blend State Assignments (`src/shared/smLib3d/smRend3d.cpp:3885–3927`)

The blend states are set in `SetD3DRendState()`:

| BlendType | `SRCBLEND` | `DESTBLEND` | Output equation | `ALPHABLENDENABLE` |
|---|---|---|---|---|
| NONE (0x00) | `D3DBLEND_ONE` | `D3DBLEND_ONE` | `src + dst` (write-through) | FALSE |
| ALPHA (0x01) | `D3DBLEND_SRCALPHA` | `D3DBLEND_INVSRCALPHA` | `src * srcA + dst * (1-srcA)` | TRUE |
| COLOR (0x02) | `D3DBLEND_SRCCOLOR` | `D3DBLEND_INVSRCCOLOR` | `src * src_rgb + dst * (1-src_rgb)` | TRUE |
| SHADOW (0x03) | `D3DBLEND_ZERO` | `D3DBLEND_SRCCOLOR` | `dst * src_rgb` | TRUE |
| LAMP (0x04) | `D3DBLEND_SRCALPHA` | `D3DBLEND_ONE` | `src * srcA + dst` | TRUE |
| ADDCOLOR (0x05) | `D3DBLEND_SRCCOLOR` | `D3DBLEND_ONE` | `src * src_rgb + dst` | TRUE |
| INVSHADOW (0x06) | `D3DBLEND_ZERO` | `D3DBLEND_INVSRCCOLOR` | `dst * (1-src_rgb)` | TRUE |

**SHADOW** is a multiplicative darkening blend: the source polygon's RGB
`src_rgb` scales the destination pixel down. A uniform grey polygon with
`src_rgb = (0.5, 0.5, 0.5)` halves the brightness of everything beneath it.
The source polygon is not itself visible; only its darkening effect on the
framebuffer survives.

**INVSHADOW** is the complement: `dst * (1 - src_rgb)`. A bright source (near
white) will push the destination toward black; a dark source leaves the
destination unchanged. This inverts the darkening direction compared to SHADOW.

**LAMP** is additive with alpha, used for light-flare and glow polygons.

**NONE** writes opaque with no blending.

### Texture Modulation

Before the blend-factor switch, the code sets:

```cpp
// src/shared/smLib3d/smRend3d.cpp:3883
renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
```

The `D3DTBLEND_MODULATE` setting multiplies the texture colour by the vertex
diffuse colour (`bCol`). This is the fixed-function legacy blend state for
D3D3; it is overridden by texture-stage state setup when multi-texture is used.

### Alpha Test (`src/shared/smLib3d/smRend3d.cpp:3980–3987`)

When `MapOpacity == TRUE`:

```cpp
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);  // default 60
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
```

`AlphaTestDepth` is initialised to 60 at device init (`src/shared/smLib3d/smDsx.cpp:646`).
Fragments with alpha < 60 are discarded.

### Z-Write Auto-Disable (`src/shared/smLib3d/smRend3d.cpp:3989–3994`)

When `ZWriteAuto == TRUE` (can be set externally):

```cpp
if ( lpMaterial->Transparency > 0.2f )
    renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
```

`ZWriteAuto` is `FALSE` by default (`src/shared/smLib3d/smDsx.cpp` init). It must be
explicitly enabled if the caller wants automatic Z-write suppression for
transparent surfaces.

### Back-Face Culling (`src/shared/smLib3d/smRend3d.cpp:3975–3978`)

```cpp
if ( lpMaterial->TwoSide )
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
```

---

## 8. Material Draw Ordering

`smRENDER3D::AddRendMaterialList()` (`src/shared/smLib3d/smRend3d.cpp:2441–2457`)
decides where each material goes in the draw order list `RendMatrialList[]`:

- **Front of list** (`RendMatrialList[0..RMatListCnt-1]`): materials where
  `MapOpacity == FALSE` AND `Transparency == 0` — i.e. fully opaque.
- **Rear of list** (`RendMatrialList[RMatListRearCnt+1..nMaterial-1]`):
  materials where `MapOpacity == TRUE` OR `Transparency != 0`.

The rear list is filled from the back of the array inward (ring-buffer technique):
`RendMatrialList[ RMatListRearCnt-- ] = MatNum`.

`RenderD3D()` (`src/shared/smLib3d/smRend3d.cpp:4171–4236`) draws:

1. Front list (opaque, front-to-back, skipping `sMATS_SCRIPT_RENDLATTER` items).
2. Rear list (transparent, rear-to-back, skipping `sMATS_SCRIPT_RENDLATTER`).
3. Deferred `RENDLATTER` items (both opaque and transparent).
4. After all materials: Z-write is restored if `ZWriteAuto`.

The outline-pass (`RenderD3D_OutLine()`) runs before all material passes if
`isRenderOutLine > 0`.

---

## 9. The Shadow System

### What Exists

The original shadow-polygon path described in this subsection has **no
dedicated depth-shadow projection system**. The following are absent from that
legacy path, not from the modern renderer:

- Stencil shadow volume
- Shadow map / depth texture
- Planar projection matrix
- CASTSHADOW / RECVSHADOW material flags (these constants do not exist anywhere
  in the codebase — confirmed by exhaustive source grep)

Legacy authored shadow effects are produced by **polygon geometry
with SMMAT_BLEND_SHADOW or SMMAT_BLEND_INVSHADOW material blend types**.
Artists or the effect system place flat darkening polygons near the ground
beneath characters or objects. These polygons are drawn as normal mesh geometry
with the SHADOW blend type; the blend equation `dst * src_rgb` darkens whatever
was already in the framebuffer beneath the polygon.

The size, shape, and position of these shadow polygons must be maintained by
game logic or effect keyframe animation. The renderer itself has no awareness
that a polygon is a "shadow" — it simply applies the blend mode specified in the
material.

### SMMAT_BLEND_SHADOW Blend Equation

```
D3DBLEND_SRCBLEND  = D3DBLEND_ZERO
D3DBLEND_DESTBLEND = D3DBLEND_SRCCOLOR
output = framebuffer_colour * polygon_rgb
```

A polygon with vertex colour `(0, 0, 0)` produces pure black (full occlusion).
A polygon with vertex colour `(200, 200, 200)` / 255 ≈ `0.78` darkens to ~78%
brightness. The vertex lighting pipeline (Sections 2–6) applies normally, so
the polygon's RGB at the `bCol` stage determines the darkening factor.

### SMMAT_BLEND_INVSHADOW Blend Equation

```
D3DBLEND_SRCBLEND  = D3DBLEND_ZERO
D3DBLEND_DESTBLEND = D3DBLEND_INVSRCCOLOR
output = framebuffer_colour * (1 - polygon_rgb)
```

A white polygon (255, 255, 255) blacks out the destination completely. A black
polygon leaves it unchanged.

### Cause of Shadow Polygon Flicker / Artefacts

Because shadow polygons are coplanar (or near-coplanar) with the floor or
ground mesh they darken, they compete with the underlying geometry for Z-buffer
priority. The engine does **not** apply a polygon-offset (D3DRS_SLOPESCALEDEPTHBIAS
or similar) to shadow polygons. The exact draw order relative to the floor
mesh depends on which material was registered in `RendMatrialList` first.
Combined with the fixed-point depth calculation in the software projection path,
this produces Z-fighting: on some frames or from some camera angles the shadow
polygon wins the depth test and is drawn; on others it is occluded by the floor.
No dedicated Z-fighting mitigation was found in the codebase for this case.
Additionally, since shadow polygons have `MapOpacity == FALSE` and
`Transparency == 0` they are placed in the **opaque front** draw bucket, meaning
they are drawn before transparent materials but in an unspecified order relative
to other opaque geometry.

---

## 10. `makeshadow.cpp` — Actual Contents

`src/client/makeshadow.cpp` (`src/client/makeshadow.h`) does **not** contain any shadow
rendering code. The sole declaration in `makeshadow.h` is `void mksInit()`.
The file contains:

| Symbol | Purpose |
|---|---|
| `mksInit()` | Self-contained test stub: hardcoded vertex array, calls `CollisionLineVSPolygon`, prints results |
| `smDRotateXMatrixSin(smDMATRIX*, int, int)` | Builds a rotation matrix about X using precomputed sin/cos integer values |
| `smDRotateYMatrixSin(smDMATRIX*, int, int)` | Same for Y axis |
| `smDRotateZMatrixSin(smDMATRIX*, int, int)` | Same for Z axis |
| `smFRotateXMatrixSin(smFMATRIX*, float, float)` | Float-matrix X rotation |
| `smFRotateYMatrixSin(smFMATRIX*, float, float)` | Float-matrix Y rotation |
| `smFRotateZMatrixSin(smFMATRIX*, float, float)` | Float-matrix Z rotation |
| `smVectMatrix(smFMATRIX*, POINT3D*, POINT3D*, POINT3D*)` | Computes face normal via cross product, builds a frame aligned to that normal, stores its inverse |
| `CollisionLineVSPolygon(...)` | Ray-vs-triangle intersection; returns the world-space collision point |

These utilities support the stage/collision system (`CheckSolid`, `GetHeight`,
etc.) but are completely unrelated to the visual shadow blend-mode polygons.

---

## 11. Complete Lighting Equation Summary

For a typical object vertex (NEW_NORMAL path) with one dynamic world light:

```
// Step 1: AddObjectVertex — directional component
delta_normal  = (sv->nx - sv->x, sv->ny - sv->y, sv->nz - sv->z)
gShade        = abs( dot(delta_normal, pLight) >> 8 ) / 140
sLight.R      = 110 + gShade
sLight.G      = 110 + int(gShade * 0.93)
sLight.B      = 110 + int(gShade * 0.84)
sLight.A      = 255

// Step 2: SetDynamicLight — one world light contribution
power         = (light.dRange - dist^2) / (light.dRange >> 8)
sLight.R     += (light.r * power) >> 8    (clamped: sLight.R = min(sLight.R, 540))
sLight.G     += (light.g * power) >> 8
sLight.B     += (light.b * power) >> 8

// Step 3: AddLight — global renderer tint
sLight.R     += Color_R
sLight.G     += Color_G
sLight.B     += Color_B
sLight.A     += Color_A

// Step 4: SetRendColor — split to bCol / bSpe
if sLight.R <= 255:
    bCol.R = sLight.R;  bSpe.R = 0
else:
    bCol.R = 255;       bSpe.R = sLight.R - 256   (clamped to 255)

// Step 5 (SelfIllum only): SetD3DRendBuff2 override
bCol (DWORD) |= 0x00FFFFFF   // forces R=G=B=255 in the vertex buffer word
bSpe (DWORD)  = 0x00000000

// Final D3D submission:
// vertex diffuse = bCol, vertex specular = bSpe
// D3DTBLEND_MODULATE: pixel = texture_rgb * bCol_rgb
// BlendType controls framebuffer blend (see Section 7)
```

---

## Cross-References

- [engine/particles-and-shadows.md](particles-and-shadows.md) — Documents
  `makeshadow.cpp` in context of the broader collision and particle system;
  covers `scDYNLIGHT` (a particle-system dynamic light mechanism separate from
  `smRENDER3D::AddDynamicLight`).
- [engine/smlib3d-overview.md](smlib3d-overview.md) — Overall engine
  architecture, fixed-point math summary, device initialisation.
- [engine/smd-smb-format.md](smd-smb-format.md) — Binary format of `.smd`
  object files including the `OBJ_HEAD_TYPE_NEW_NORMAL` header flag that
  selects the lighting path.
- [engine/geometry-models-and-skinning.md](geometry-models-and-skinning.md) —
  Covers `smOBJ3D::RenderD3D()` and how object meshes are submitted for
  rendering (the caller of `AddObjectVertex`).

---

## Open Questions / UNVERIFIED Items

- **`smSTAGE3D::smLight[]` consumer**: `AddDynLight()` stores lights in the
  stage's own `smLight[]` array. Where in the draw call path these lights are
  applied to stage vertices was not traced. It may be that `DrawStage()` calls
  `smRender.AddDynamicLight()` for each entry, bridging the two pools.
  UNVERIFIED — `DrawStage()` was not read in full.

- **Actual `SelfIllum` value range**: `smMATERIAL::SelfIllum` is a `float` and
  only tested for `!= 0`. Whether the numeric value modulates anything (e.g.
  blend factor) beyond the binary on/off branch was not found in the code read.
  The OR-with-0x00FFFFFF in `SetD3DRendBuff2` is the only observed effect;
  the float value is not used in that function's body.

- **`smSetRendLightVect` call sites**: The function is defined at
  `src/shared/smLib3d/smRend3d.cpp:4239`. Its call sites were not systematically
  searched; it is known to be called in character/stage drawing to update
  `pLight` between render passes.

- **Multiple `SetD3DRendState` overloads**: There are at least three call sites
  for blend-state setup: the main path (lines 3885–3927), the Item2Pass path
  (around line 3700), and the OutLine path (around line 4317). The
  SHADOW/INVSHADOW handling in the Item2Pass and OutLine paths was not read in
  detail. The equations documented in Section 7 are from the main path only.
