# Materials and Blend Modes

## Purpose

The active client translates these asset material semantics into typed
`MaterialDescriptor`, WorldBatchState and shaders in `src/render`; it does not
execute Direct3D 7 device calls. The historical API equations below explain
the preserved blend behavior. Current native state contracts are specified in
[render device and states](render-device-and-states.md) and
[render pipeline](../architecture/render-pipeline.md).

Each native model mesh references a `smLib3d::Material`; retained world meshes
decode it into `MaterialDescriptor` during mesh building. Procedural effects
use mutable `Priston::Render::EffectMaterial` slots, owned by
`EffectMaterialGroup` in `src/render/materials/EffectMaterials.{h,cpp}`. These
records are not native model materials or serialized FILE32 records. Their CPU
geometry path uses ConfigureProjectedMaterial, ConfigureProjectedOpacity and
ConfigureItemOverlayMaterial in `src/render/scene/ProjectedGeometry.cpp` to prepare native
projected layers. Both consume the shared TextureOperation decoder. Arbitrary
argument selection, complement/alpha replication and programmable alpha
combiners are absent: alpha multiplies texture alpha; the selection underlay
has an explicit tint program. World and projected shaders share the RGB
arithmetic fragment within each shader language.

The historical implementation names and SDK constants below describe asset
provenance and the original equations, not active device calls. Current typed
submission, layer packing, disabled-code policy and shader execution are
specified in [material decoding and layer execution](render-device-and-states.md#material-decoding-and-layer-execution).
None of these runtime changes alters frozen material bytes or FILE32 layout.

## Procedural material ownership

`EffectMaterialGroup` owns a zero-initialized material-slot array. Slot indices
remain stable until `Close`; closing releases each retained base/animation
texture reference before freeing the array. Copy construction and assignment
are forbidden. `CreateTextureMaterial` rejects exhausted capacity or a failed
texture acquisition before publishing a slot. `AddTexture` requires an existing
nonnegative material index and fewer than eight base layers; failure leaves the
layer count and reference ownership unchanged. Animation replacement acquires
all requested frames before releasing the previous animation, preserving the
original material when acquisition fails. Frame masks, frame-speed shifts and
the automatic-animation flag retain their procedural timing semantics.

`TextureRegistry` owns the shared effect/UI texture references; actual GPU
images belong to the existing backend texture caches. The registry's recursive
mutex exists for the entire registry lifetime, including `Init`/`Remove` cycles.
Insertion, lookup, release and reset hold that mutex. Recursion preserves the
existing outer critical-section calls and insertion's nested name lookup.
Reset is an application lifetime boundary: callers must release materials and
other references before invalidating the registry's slots. It is not eviction
of a GPU cache generation or a concurrent asset reload operation.

The process-wide material entry points still own the game effect/UI table.
`CloseMaterial` clears both the group and its public slot pointer.
`IncTextureFrame` advances the frame counter; `ReSwapMaterial` stamps a material
with that counter and clears its obsolete reduced-surface flag. Neither performs
GPU eviction. Texture preloading/restoration delegates to the callbacks installed
by `RenderDevice`; dedicated servers leave those GPU callbacks unset. The image
decoder, path resolution, mip generation and frame-pinned GPU residency remain
with their existing owners, as described in [texture loading](textures-and-image-loading.md).

The registry asks the renderer for a slot's image once. `TextureRegistry::Add`
queues each slot it names (new or reused); `ReadTextures()` asks only for the
queued slots still in use, and `EffectMaterialGroup::ReadTextures` and
`ReadMaterialTextures` take their materials' queued slots the same way, so a
texture shared by several materials or reads is asked for once. A renderer that
drops its images queues every named slot again: `RestoreTextures` after its
reload callback, and `smSetTextureRenderCallbacks` when a renderer connects.
Reads do not pump window messages: the loader no longer re-enters the
application's message handling (nor the network dispatch, which deferred its
packets while it did) in the middle of a load. The `material-ownership` test
checks that a read asks only for the newly named textures, a reused slot's new
texture, every texture after a restore, and a material's pending texture alone.

## Native metallic/roughness and unlit materials

The Model/Pose mesh path decodes native materials into the existing
`MaterialDescriptor`. The stage renderers share their draw ordering, bounds,
texture residency and frame lifetime with Priston draws. Shading model 0 keeps
the historical equations below; 1 selects metallic/roughness and 2 selects
unlit. Importing a Priston model retains its material model; it does not
automatically replace the authored shading with PBR.

Native Priston textures carry `Texture::alphaCoverage` independently of blend
mode. The source import boundary sets this for TGA images and separate opacity
maps, retaining it after conversion to PNG. The base image's flag selects alpha
testing; animated materials use the currently selected image. Starting at stage
1, the first coverage image terminates the base modulation chain and is drawn
by the existing secondary alpha pass. Subsequent stages are not folded into
that pass. A missing preceding stage still terminates the chain. Material
`opacityMap` and transparency continue to control late-pass ordering and depth
writing independently; coverage alone does not reorder a material. World and
shadow batch capture consume the same coverage metadata. Native PBR/unlit
materials instead retain their explicit `AlphaMode` and semantic opacity map.
See the [texture chunk schema](smd-smb-v2-format.md#directory-nine-32-byte-entries)
for serialization and the limitation of already-converted older PNG references.

Priston color submission requires a present, resident base texture, for both
static and skinned geometry. A missing binding, empty/directory-only source
entry, failed image decode or pending upload suppresses the surface; it cannot
fall back to an opaque vertex-colored polygon. The shadow path applies the same
base requirement. Secondary modulation stops at the first absent or unavailable
stage, and a secondary opacity pass requires its selected texture. These rules
depend on `ShadingModel::Priston`, not on whether the batch uses the native asset
container. Native PBR/unlit materials retain their explicit untextured behavior.

Native non-Priston bindings use canonical GPU slots: 0 base color, 1 normal,
2 roughness, 3 metallic, 4 occlusion, 5 emissive, 6 opacity and 7 lightmap.
A lightmap (sRGB) is baked light for unlit materials, multiplying `COLOR_0`
before the classic world lighting, and baked sky visibility for
metallic/roughness ones, multiplying only their ambient light and specular
occlusion; sun and lamps stay dynamic. Duplicate semantics, more than eight
bindings and Height/Layer semantics are rejected by mesh preparation. A missing authored GPU texture suppresses
that batch; an authored material without any textures is rendered normally.
Roughness, metallic, occlusion and opacity each retain their independent RGBA
channel selector, even when bindings share one image. A texture read by these
semantics through a single channel only is stored as that channel in red (BC4),
and its bindings' selector becomes 0; see
[block-compressed textures](textures-and-image-loading.md#block-compressed-physically-based-textures). Per-binding UV-set and
transform selection is baked into the native vertex UVs.

Sampling state belongs to each material binding, independently of cached image
identity. Repeat, clamp-to-edge and mirrored-repeat, nearest/linear magnification
and all six glTF minification modes are decoded into typed TextureSampling.
The stage renderer caches the finite sampler combinations for its device
(`VulkanStageRenderer::ResolveMaterialSamplers`; Priston materials use the
shared world sampler on every stage) and releases them on shutdown. Each
sampler is combined with its stage's image in the eight elements of material
texture binding 8. Trilinear bindings (linear magnification and
`LINEAR_MIPMAP_LINEAR`) sample with 16x anisotropic filtering, or the device's
`maxSamplerAnisotropy` when lower, so ground and walls keep detail at grazing
angles.

PBR samples sRGB color/emissive textures through hardware decoding; normal and
scalar maps use linear formats. `AssetTextureUsage` makes upload interpretation
explicit: Source honors the image color space, Normal forces a linear format
and renormalized mip filtering, ScalarR..ScalarA keep one channel, and
PristonColor retains display-encoded RGB in a linear-format GPU texture with
byte-domain mip filtering. Source, Normal and scalar textures are block-compressed
(BC7, BC5, BC4) when the device supports it. Native Priston
materials select PristonColor; their existing modulation shader must not receive
hardware-linearized sRGB values. Cache identity distinguishes these effective
formats/filtering policies without copying an embedded image for each usage.
The BRDF uses GGX with perceptual roughness
clamped to [0.045,1], alpha=roughness^2, correlated Smith visibility and Schlick
Fresnel with F0=mix(0.04,baseColor,metallic). The ambient term's diffuse
visibility (material occlusion times lightmap) is also multiplied by the
screen-space ambient occlusion through Jimenez's multiple-bounce fit
`PbrMultiBounce`, which lets bright albedo recover light inside cavities, and
the specular occlusion derives from the result; see
[screen-space ambient occlusion](lighting-and-shadows.md#screen-space-ambient-occlusion-and-contact-shadows).
The ambient specular radiance comes from the backdrop probe, from the local
reflection probe inside its parallax box and from screen-space reflections by
their confidence (see
[local reflection probe](lighting-and-shadows.md#local-reflection-probe) and
[screen-space reflections](lighting-and-shadows.md#screen-space-reflections)).
Geometric specular antialiasing
(Tokuyoshi and Kaplanyan 2019, `PbrFilteredRoughness`) then widens the lobe by
the screen-space variance of the final shading normal: with
`variance = 0.25 * (|ddx n|^2 + |ddy n|^2)` the squared alpha becomes
`saturate(alpha^2 + min(2 variance, 0.18))`, so highlights of normal-mapped or
distant surfaces do not alias into sparkles. Specular terms (directional, local
and image-based) are multiplied by the multiple-scattering compensation
`1 + F0 (1 / E - 1)` (`PbrEnergyCompensation`), where E is the directional
albedo of the lobe at F0 = 1 from Karis's analytic fit of the split-sum table at
the filtered roughness and N.V; rough metals no longer lose the energy of
interreflected microfacet rays. Ambient light comes from the
[environment probe](lighting-and-shadows.md#image-based-ambient-environment-probe)
when a backdrop was captured, otherwise from a uniform approximation. Diffuse is
`(1-F)*(1-metallic)*baseColor/pi`; directional and selected local lights evaluate
incidence once and multiply their own shadow visibility. Directional receiver
evaluation omits its legacy incidence factor in this branch. Normal maps affect
illumination only; depth-plane shadow bias uses geometric derivatives.

The tangent is orthogonalized against the interpolated normal. Missing/degenerate
tangents, nonzero normal UV set, rotation or nonidentity UV scale select a
cotangent frame from the actual normal-map UV derivatives. A degenerate derivative
frame uses the unperturbed normal. Only the X and Y normal-map components are
read; Z is `sqrt(max(1 - x^2 - y^2, 1e-8))`, computed before X and Y multiply
normalScale.
Camera direction uses cameraPosition, not the independently chosen shadow focus.

Without a captured backdrop, ambient is a uniform approximation:
`ambientRGB * (base*(1-metal)*(1-F0)*V + F0*(1-0.5*roughness)*SO)`, where the
visibility `V = mix(1,occlusionSample,occlusionStrength) * lightmap` and the
specular occlusion `SO = saturate((nv + luma(V))^exp2(-16*roughness-1) - 1 + luma(V))`
(Lagarde). The probe path applies V to irradiance and SO to the prefiltered
reflection in the same way. Emission adds the linear emissive
factor times its optional map. Unlit uses base plus emission without lighting,
except on world surfaces, which take classic display-referred authored light;
see [unlit world surfaces](lighting-and-shadows.md#unlit-world-surfaces).
GLB materials select collision, water, ice, draw order and hidden walls through
typed `extras`; see the [GLB authoring guide](glb-authoring.md).

Layers (`smLib3d::MaterialLayers`, glTF clearcoat, sheen and diffuse
transmission, `priston_subsurface`) shade on top of that base in `ShadePbr`,
each factor times its optional map (`PbrLayerScalar`, `PbrLayerColor`), as in
Filament and the glTF specifications:

- **Clearcoat:** a second GGX/Smith lobe (`PbrLayerLight`) with a dielectric's
  Fresnel (F0 = 0.04) on the coat's normal: the geometric shading normal, or
  the coat's own normal map through the cotangent frame of its coordinates
  (`PbrCoatNormal`); its roughness is clamped and specular-antialiased like
  the base's. Its ambient reflection reads the probes along the reflection
  about the coat's normal at its roughness (`PbrRadiance`) through the
  split-sum table at F0 = 0.04.
- **Sheen:** Estevez and Kulla's Charlie distribution and fitted
  visibility (bounded by one, as the glTF sample viewer evaluates it), times the sheen colour, for direct lights; the
  ambient takes the probes' radiance at the sheen roughness times the lobe's
  directional albedo, the environment BRDF table's blue channel (integrated
  on the CPU at load). The fitted visibility gains energy at grazing angles below a sheen
  roughness of about 0.15; the table limits the albedo to one.
- **Base below the layers:** every base term (ambient and direct) is scaled by
  `(1 - clearcoat * F_coat(N_coat.V)) * (1 - max(sheenColor) * E_sheen(N.V))`,
  so the layers add no energy.
- **Diffuse transmission:** the diffuse lobe (`PbrDiffuseLight`) reflects
  `1 - t` of the light on the lit side and passes `t` times the transmission
  colour from behind (Lambert on `-N.L`); the ambient diffuse likewise takes
  `t` of the irradiance along `-N` (`PbrIrradiance`). Metals transmit nothing.
- **Subsurface:** the diffuse incidence wraps per channel past the terminator,
  `saturate((N.L + w) / (1 + w)^2)` with `w` the subsurface colour (Green's
  energy-conserving wrap), so skin reddens where light turns away.

Layer maps take the texture stages the core maps leave free, in binding
order, never stage 0 (`MaterialSlot`); `materialLayerStages` carries each
map's stage and channel and the mask of their stages, which the core maps
skip (`PbrCoreStage`).
On world surfaces `base` takes the authored light and night offset in display
terms first ([details](lighting-and-shadows.md#unlit-world-surfaces)). No path
has screen-space or planar reflections. The result is encoded once to sRGB,
mixed with the display-referred fog like every classic draw, and converted back
to linear light for the scene target (`SceneOutput`).

OPAQUE ignores source coverage, MASK compares combined vertex/base-factor/base-
texture/opacity alpha with the authored cutoff, and BLEND uses source-alpha
compositing with depth writes disabled. OPAQUE/MASK output alpha one after the
cutout decision. Native masked shadow casters use the same factor, vertex alpha,
base alpha, opacity channel and binding samplers; untextured opaque meshes also
cast depth. Blend materials are excluded by the existing depth-write caster
policy. These runtime contracts do not alter frozen Priston disk material codes.

`asset-rendering` checks rendered pixels and depth on the configured backend.
Optional `hq-rendering` uses the GLB fixtures and saves color captures under the
build directory. CPU GLB/SMD equality, GPU texture readback and rendered output
are separate checks; captures do not prove gameplay or post-processing parity.

## Active opacity and shadow interpretation

Material names, apparent glass painted into RGB, and a visible LENS flare do
not establish optical transmission. The active boundaries are:

| Authored input | Current interpretation and owner |
|---|---|
| `SMMAT_BLEND_ALPHA` | Source-alpha compositing, not a declaration that the surface is transparent. `ImportAse.cpp::ReadMaterial` defaults ordinary Priston materials to the corresponding native `BlendMode::Alpha`, preserving the removed group's default. With texture and vertex alpha 255, the surface remains opaque. |
| `MapOpacity`, a usable `NameA`, or a `.tga` primary image | `RenderMesh.cpp::BatchUsesAlphaTest` enables cutout testing. `CaptureShadowBatchState` captures the opacity stage and UV offset for the shadow passes. A material-level opacity flag does not make all its texels transparent. |
| Embedded TGA alpha | `ImageDecode` preserves it; `PrepareWorldTexture` gives it precedence over an external opacity image, including a `NameA` that repeats the same TGA path. RGB brightness is not substituted for embedded alpha. |
| BMP without an opacity image | World decoding supplies alpha 255. Neither black RGB nor an unused fourth BMP channel is a world-transparency contract. |
| `Transparency` | The ASE stage's `SetVertexShade` bakes positive transparency into vertex alpha as `255 - BYTE(Transparency * 255)`. SMD loading preserves serialized vertex alpha; it does not repeat this bake. `FillBatchMaterial` selects the late pass for nonzero transparency and disables depth writes above 0.2. |
| `SMMAT_BLEND_COLOR`, `SHADOW`, `LAMP`, `ADDCOLOR`, `INVSHADOW` | `MaterialDescriptor.h::BlendOccludes` is false: both descriptor builders (`AssetMesh.cpp::Describe`, `RenderMesh.cpp::FillMaterialDescriptor`) select the late pass and disable depth writes regardless of `Transparency`, so these surfaces never cast shadows. A glow texel over black or a mask texel over white leaves the destination unchanged; writing depth made later geometry behind them fail the depth test (Pilai's `ep001.bmp` lamp column showed the sky through the fountain square). Only `NONE` and `ALPHA` follow the classic `Transparency` rule. |
| `TwoSide` | Controls color-pass face culling, not transmission. Shadow casters use two-sided rasterization to retain thin geometry. |
| `pass:` / `notpass:` and `SMMAT_STAT_CHECK_FACE` | Collision policy, not a light-pass-through flag. `wall:` / `sMATS_SCRIPT_NOTVIEW` instead removes stage faces from rendered geometry under the gameplay display mask. |
| `SelfIllum` | The projected CPU path selects the full-white RGB override described below. It preserves alpha and is not a transmission or emitted-light declaration. The retained world descriptor does not currently carry this override; do not assume that path implements self-illumination because the FILE32 field is loaded. |

Runtime map-lamp glows explicitly leave SelfIllum zero: ADDCOLOR uses source
RGB squared and ignores alpha as a blend factor, so a full-white override would
erase their visibility/exposure fade. Their emitter-colored emission is packed
without surface lighting and submitted without depth writes. This policy does
not reinterpret any SMD material; see [map-lamp compositing](lighting-and-shadows.md#authored-map-lamps-and-lens-sprites).

`ShadowMaterialPolicy::BatchCastsShadow` includes depth-writing materials except
authored multiplicative shadow masks. For Priston cutouts, the shadow fragment
program (`shadow.frag`) discards sampled alpha below `max(alphaRef, 60/255)`;
native `MASK` casters clip at exactly their `alphaCutoff`;
surviving samples write ordinary opaque depth. Partial alpha above that threshold
does **not** produce proportionally attenuated or colored transmitted light.
Consequently the camera's blended appearance and a depth-map shadow are different
contracts. Neither transmissive glass nor volumetric absorption is implemented by
the current shadow map. A future material transmission contract must distinguish
glass from opaque frames without changing frozen material codes or interpreting
every alpha-blended surface as glass.

## Equipment overlay capture

`presentation/actors/ActorRender.cpp` brackets the equipment pattern draw with
`SetItem2PassTexture(smCharToolTexMixCode, smCharToolTexScroll)` and a reset.
The source selection remains owned by smLib3d; `GetItemOverlayTexture` borrows
the selected texture and form code only during bridge submission. Aging/craft
callers in `game/world/playsub.cpp` select SCROLL4 through SCROLL10. The bridge
uses the existing `BatchTextureOffset` formula at captured render time:
`u = (((time >> 6) & 255) / 256.0) * scrollMultiplier`, `v = 0`.
It passes the resolved pair, not a mutable global or form code, with the actor.

WorldPass loads the image through the existing linear world texture cache.
WorldFrameResources pins its native texture resource and captures the material
override while the source material is live. Resetting equipment selection,
reusing a pattern for another actor, or evicting the cache cannot change an
already captured draw. The pin is released with the frame snapshot on the
render thread while the device/context still exists.

Native Priston materials use the same rule when `Material::textureMode == 0`
and `ResolveAssetBatchTexture` resolves a base image. Capture reads the native
base texture's `alphaCoverage` in place of `smTEXTUREHANDLE::MapOpacity` and
modifies only the frozen batch descriptor. The native Model and actor resource
remain unchanged. This capture path supports both GPU skinning and the CPU
fallback; it does not require a legacy material or texture-handle adapter.

For a MULTIMIX material with a base image and a successfully loaded overlay:

- Stage 0 modulates base image by vertex diffuse and retains its authored UV
  offset; stage 1 adds the overlay RGB. Alpha multiplies both image alphas.
- Stages 2 through 7 and the separate secondary-opacity pass are disabled.
  Alpha testing is selected by the base image's MapOpacity. Material blend,
  culling and depth-write policy remain unchanged.
- Stage 1 uses authored UV1 when present, otherwise UV0, then adds the captured
  overlay scroll. Actor batches split on secondary-UV availability to make this
  choice uniform for every face in a draw. Static and skinned programs use the
  same contract without an extra geometry copy or CPU-skinning fallback.
- Selection underlays use only the base image and tint; the overlay does not
  contaminate that pass. Shadow caster capture remains the original material
  silhouette, not the colored equipment overlay.

Absent/failed overlay images retain the ordinary material. Animated materials
also retain their ordinary world path; current equipment callers do not request
an animated overlay material. This is not an implementation of arbitrary UV
generation: reflection/projection forms outside the active equipment scroll
callers are not added by this contract. The retained projected-geometry path
continues to prepare its own UVs in `Priston::Render::ProjectedGeometry`.

## Asset and historical reference

The subsystem covers:

- The three-layer material representation (`F_MATERIAL` on disk → `ASE_MATERIAL` at parse time → `smMATERIAL` at runtime).
- Texture binding (up to 8 simultaneous slots, each pointing to an `smTEXTUREHANDLE`).
- The seven `SMMAT_BLEND_*` modes and their exact D3D7 blend-factor equations.
- The `MapOpacity` flag and its interaction with alpha testing.
- The `SelfIllum` float and its effect on vertex colour assembly.
- The `Transparency` float and its control of depth-buffer writes.
- The historical BMP offscreen colour-key mechanism, its separation from world textures, and the near-black avoidance clamp.
- The TGA / alpha-paired transparency mechanism.
- The animation material frame-cycling system.
- Material creation paths (`AddMaterial`, `CreateTextureMaterial`, `CreateAnimationMaterial`).

---

## Key Files

| File | Role |
|------|------|
| `smd_format.h` (removed) | On-disk binary layout `F_MATERIAL` (320 bytes), verified with `static_assert`. |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Runtime struct `smMATERIAL`, parse-intermediary `ASE_MATERIAL`, texture handle `smTEXTUREHANDLE`, all `SMMAT_BLEND_*` and `SMTEX_*` constants (lines 528–658). |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) | Class declarations `smTEXTURE`, `smMATERIAL_GROUP`, `smSWAPTEXTURE`; `MATRIAL_MAX`=5000, `SWAPTEXTURE_MAX`=64. |
| `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) | `AddMaterial()`, `CreateTextureMaterial()`, `CreateAnimationMaterial()`, `DrawSurfaceFromDib()`, `LoadDibSurface()`, `LoadDibSurfaceAlpha()`. |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) | `ReadASE_MATERIAL()`: parses `.ase` text files; populates `ASE_MATERIAL`; decodes blend-type keywords from material name. |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) | `SetD3DRendState()`, `SetD3DRendStateOnlyAlpha()`, `SetItem2PassD3DRendState()`, `SetD3DRendBuff()`, `SetD3DRendBuff2()`, `SetD3DRendBuff3()`, `RenderD3D()`. |
| `smDsx.cpp` (removed) | `RenderDevice::InitRender()` — global default pipeline states including `AlphaTestDepth=60` (line 422). |
| `src/presentation/effects/HoNewParticleMgr.cpp` | Runtime creation with `SMMAT_BLEND_LAMP` for particles. |
| `src/presentation/ui/login/HoLogin.cpp` | Runtime creation with `SMMAT_BLEND_ALPHA` for UI overlays. |

---

## Data Structures

### `F_MATERIAL` — On-Disk Binary (320 bytes)

Defined in `smd_format.h` (removed).  Written and read verbatim in the `.smd`/`.smb` binary stream.  All pointer fields (`smTexture[8]`, `smAnimTexture[32]`) store the original 32-bit pointer value at the time of export — these values are meaningless at load time and are discarded; textures are located by name.

```cpp
struct F_MATERIAL {             // 320 bytes — smd_format.h:119
    uint32_t InUse;             // usage marker (0 = unused; non-zero = face count)
    uint32_t TextureCounter;    // number of active texture slots [0..8]
    uint32_t smTexture[8];      // saved 32-bit ptrs — IGNORED on load
    uint32_t TextureStageState[8]; // per-slot D3DTOP_* operator
    uint32_t TextureFormState[8];  // per-slot UV-coord mode (smTEXSTATE_FS_*)
    int32_t  ReformTexture;     // non-zero if any slot has non-default FormState
    int32_t  MapOpacity;        // TRUE if opacity/alpha textures present
    uint32_t TextureType;       // SMTEX_TYPE_MULTIMIX or SMTEX_TYPE_ANIMATION
    uint32_t BlendType;         // SMMAT_BLEND_*
    uint32_t Shade;             // shading flag
    uint32_t TwoSide;           // TRUE → D3DCULL_NONE
    uint32_t SerialNum;         // material serial number
    F_FCOLOR Diffuse;           // float r,g,b   (smFCOLOR mirror)
    float    Transparency;      // 0.0 = opaque; > 0.2 disables Z-write
    float    SelfIllum;         // non-zero → vertex RGB clamped to 0xFFFFFF
    int32_t  TextureSwap;       // texture swap flag
    int32_t  MatFrame;          // frozen animation frame
    int32_t  TextureClip;       // TRUE → use lpD3DTextureLarge if available
    int32_t  UseState;          // usage/script bitmask (sMATS_SCRIPT_*)
    int32_t  MeshState;         // SMMAT_STAT_CHECK_FACE | render-latter | water …
    int32_t  WindMeshBottom;    // wind-mesh base code (0 = not wind mesh)
    uint32_t smAnimTexture[32]; // saved 32-bit ptrs — IGNORED on load
    uint32_t AnimTexCounter;    // number of animation frames
    uint32_t FrameMask;         // frame index bitmask for auto-cycling
    uint32_t Shift_FrameSpeed;  // right-shift amount applied to RendStatTime
    uint32_t AnimationFrame;    // explicit frame index OR SMTEX_AUTOANIMATION(0x100)
};
static_assert(sizeof(F_MATERIAL) == 320, "F_MATERIAL");  // smd_format.h:295
```

`F_FCOLOR` (smd_format.h:81) is `{ float r, g, b; }` — 12 bytes, identical layout to `smFCOLOR` (smType.h:496–498).

### `smMATERIAL` — Runtime Struct

Defined in `smType.h` (removed; now `src/core/GameUnits.h`).  Mirrors `F_MATERIAL` field-for-field but uses real pointers.  The entire material array is `smMaterial[MATRIAL_MAX]` (heap, smTexture.cpp).

```cpp
struct smMATERIAL {                            // smType.h:592
    DWORD              InUse;                  // 0 = free slot
    DWORD              TextureCounter;         // active slots [0..8]
    smTEXTUREHANDLE   *smTexture[8];           // texture handle ptrs
    DWORD              TextureStageState[8];   // per-slot D3DTOP_* op
    DWORD              TextureFormState[8];    // per-slot smTEXSTATE_FS_*
    int                ReformTexture;          // any FormState != NONE?
    int                MapOpacity;             // TRUE if alpha textures bound
    DWORD              TextureType;            // MULTIMIX or ANIMATION
    DWORD              BlendType;              // SMMAT_BLEND_*
    DWORD              Shade;                  // TRUE = enable shading
    DWORD              TwoSide;                // TRUE = D3DCULL_NONE
    DWORD              SerialNum;              // serial number
    smFCOLOR           Diffuse;               // float r,g,b
    float              Transparency;           // 0.0 = opaque; >0.2 no Z-write
    float              SelfIllum;             // >0 → bypass lighting
    int                TextureSwap;            // swap to VRAM flag
    int                MatFrame;              // freeze animation at this frame
    int                TextureClip;            // use lpD3DTextureLarge
    int                UseState;              // sMATS_SCRIPT_* bitmask
    int                MeshState;             // SMMAT_STAT_* bitmask
    int                WindMeshBottom;         // wind/water script code
    smTEXTUREHANDLE   *smAnimTexture[32];      // animation frames
    DWORD              AnimTexCounter;         // number of animation frames
    DWORD              FrameMask;             // bitmask for frame index
    DWORD              Shift_FrameSpeed;       // RendStatTime right-shift
    DWORD              AnimationFrame;         // frame selector or SMTEX_AUTOANIMATION
};
```

#### Field Details

**`InUse`** — non-zero if the slot is occupied.  Set to `TRUE` (1) by `AddMaterial()`.  The comment in `smd_format.h` states the disk value is actually a face counter, not a boolean — but at runtime it is treated as a presence flag.

**`TextureCounter`** — number of active entries in `smTexture[]`.  Range 1–8.  The MULTIMIX path in `SetD3DRendState()` iterates `[0, TextureCounter)`.

**`smTexture[8]`** — pointers to `smTEXTUREHANDLE` objects, one per texture slot.  Slot 0 is the primary (diffuse) texture.  Slots 1–7 are additional textures for multi-texture blending.  Null if unused.

**`TextureStageState[8]`** — per-slot `D3DTOP_*` colour-operation override.  When zero, `SetD3DRendState()` defaults to `D3DTOP_MODULATE`.  Non-zero values are passed directly to `SetTextureStageState(cnt, D3DTSS_COLOROP, …)`.  Set from `ASE_MATERIAL::BitmapStateState[]` which is populated from blend-stage keywords embedded in map filenames in `ReadASE_MATERIAL()`.

**`TextureFormState[8]`** — per-slot UV coordinate generation mode.  Set from `ASE_MATERIAL::BitmapFormState[]`.  Constants:

| Value | Name | Meaning |
|-------|------|---------|
| 0 | `smTEXSTATE_FS_NONE` | Standard UV (smType.h:501) |
| 1 | `smTEXSTATE_FS_FORMX` | U from world-space X (smType.h:502) |
| 2 | `smTEXSTATE_FS_FORMY` | U from world-space Y (smType.h:503) |
| 3 | `smTEXSTATE_FS_FORMZ` | U from world-space Z (smType.h:504) |
| 4 | `smTEXSTATE_FS_SCROLL` | Auto-scrolling UV (smType.h:505) |
| 5 | `smTEXSTATE_FS_REFLEX` | Reflection mapping (smType.h:506) |
| 6–14 | `smTEXSTATE_FS_SCROLL2..10` | Scroll at different speeds (smType.h:508–516) |
| 15–18 | `smTEXSTATE_FS_SCROLLSLOW1..4` | Slow-scroll variants (smType.h:520–523) |

**`ReformTexture`** — accumulated sum of non-zero `TextureFormState` values over all slots.  When non-zero, `AddMaterial()` increments `smMATERIAL_GROUP::ReformTexture`, and the renderer applies UV-generation transforms (handled in `SetD3DRendBuff()`).

**`MapOpacity`** — `int` flag (`TRUE`/`FALSE`).  When `TRUE`, `SetD3DRendState()` enables the alpha test: `ALPHATESTENABLE=TRUE`, `ALPHAREF=AlphaTestDepth(60)`, `ALPHAFUNC=D3DCMP_GREATEREQUAL`.  This means any pixel whose alpha value is less than 60/255 ≈ 23.5% is discarded.

**`TextureType`** — selects the texture binding path in `SetD3DRendState()`:
- `SMTEX_TYPE_MULTIMIX` (0x0000): uses `smTexture[]` array; up to 8 simultaneous textures (smType.h:639).
- `SMTEX_TYPE_ANIMATION` (0x0001): uses `smAnimTexture[]` array; exactly one texture active per frame (smType.h:640).

**`BlendType`** — selects D3D7 alpha-blend factors.  See the [Blend Modes section](#blend-modes) below.

**`Shade`** — shading flag.  Set to `TRUE` by `AddMaterial()`; passed to `CreateTextureMaterial()` as a parameter.

**`TwoSide`** — when non-zero, `SetD3DRendState()` sets `D3DCULL_NONE`; when zero, `D3DCULL_CW` (smRend3d.cpp:3975–3978).

**`SerialNum`** — material serial number.  Set during export/save; used to identify materials.

**`Diffuse`** — `smFCOLOR { float r, g, b; }`.  Diffuse colour components.  Copied from `ASE_MATERIAL::Diffuse` in `AddMaterial()` (smTexture.cpp:873).  Used by the blink-colour script path.

**`Transparency`** — floating-point transparency value from the ASE material block.  Two concrete effects:
1. When `Transparency == 0.0f` and no wind/water script overrides apply, `MeshState` is set to `SMMAT_STAT_CHECK_FACE` (collision enabled) in `AddMaterial()` (smTexture.cpp:881–882).
2. When `ZWriteAuto` is non-zero on the `smRENDER3D` object, `SetD3DRendState()` sets `D3DRENDERSTATE_ZWRITEENABLE=FALSE` if `Transparency > 0.2f`.

**`SelfIllum`** — floating-point self-illumination value.  When non-zero, `RenderD3D()` calls `SetD3DRendBuff2()` instead of `SetD3DRendBuff()`.  `SetD3DRendBuff2()` writes `(*((DWORD*)rv->bCol)) | 0x00FFFFFF` — i.e., forces vertex RGB to all-ones while preserving the vertex alpha, effectively bypassing scene lighting.

**`TextureSwap`** — enables the `smSWAPTEXTURE` large-texture VRAM management path.

**`MatFrame`** — when non-negative, freezes the animation material at this specific frame rather than auto-cycling.

**`TextureClip`** — when `TRUE`, `SetD3DRendState()` uses `lpD3DTextureLarge` instead of `lpD3DTexture` for each slot where the large texture is available (smRend3d.cpp:3800–3802).  This activates the large-texture VRAM swap path for high-resolution ground tiles.

**`UseState`** — copied from `ASE_MATERIAL::ScriptState`.  Carries `sMATS_SCRIPT_*` bitmask flags for wind effects, water, render-latter ordering, blink-colour script, animation frame counts, collision overrides, ice, etc.

For static stage rendering, `sMATS_SCRIPT_NOTVIEW (0x0400)` is the authoritative
hidden-material flag. The ASE `wall:` script produces it. StageMesh filters
`material.UseState & hiddenMaterialMask` before building any color/shadow
triangles; gameplay initializes that mask to NOTVIEW. Collision keeps the
original faces and uses the independent MeshState flags. Setting the debug
mask to zero rebuilds the mesh with hidden faces included. A bitmap named
WALL or a particular diffuse color is not itself a visibility rule. See
[stage geometry and visibility](stage-and-map-system.md#geometry-visibility-and-ownership).

**`MeshState`** — mesh collision and render-order state:
- Bit 0 (`SMMAT_STAT_CHECK_FACE` = 0x00000001): face collision enabled (smType.h:649).
- Additional bits carry script state codes (render-latter, water, ice) OR'ed in by `AddMaterial()`.

**`WindMeshBottom`** — wind mesh base code (0 = not a wind mesh).  One of `sMATS_SCRIPT_WINDZ1`, `sMATS_SCRIPT_WINDX1`, `sMATS_SCRIPT_WINDX2`, `sMATS_SCRIPT_WINDZ2`, `sMATS_SCRIPT_WATER`, or a blink-colour time code (`dwBlinkTimeCode[]`), set by `AddMaterial()` based on script flags.  The modern renderer carries it as `MaterialDescriptor::displacement` (from `WindMeshBottom`, or from `smLib3d::Material::displacementEffect` for imported assets; none with a blink-colour script) and moves the vertices on the GPU; see [wind and water](lighting-and-shadows.md#wind-water-and-leaf-transmission).

**`smAnimTexture[32]`** — array of animation frame texture handles.  Only used when `TextureType == SMTEX_TYPE_ANIMATION`.

**`AnimTexCounter`** — number of valid entries in `smAnimTexture[]`.

**`FrameMask`** — bitmask applied to the time-derived frame index: `frame = (RendStatTime >> Shift_FrameSpeed) & FrameMask`.  For `AnimTexCounter=N`, `FrameMask = N-1` (requires N to be a power of two).

**`Shift_FrameSpeed`** — right-shift count applied to `RendStatTime` before masking.  Larger value = slower animation.  Overrideable per-material via `anim:` script syntax in `AddMaterial()` (smTexture.cpp, AnimCount path).

**`AnimationFrame`** — when `== SMTEX_AUTOANIMATION` (0x100), auto-cycling is active.  Otherwise treated as an explicit constant frame index.

---

### `ASE_MATERIAL` — Parse Intermediary

Defined in `smType.h` (removed; now `src/core/GameUnits.h`).  Populated by `ReadASE_MATERIAL()` in `smRead3d.cpp`.  One `ASE_MATERIAL` per material parsed from an `.ase` file; passed to `AddMaterial()` which creates the runtime `smMATERIAL`.

```cpp
struct ASE_MATERIAL {
    int       Regist;               // reference count (incremented by AddMaterial)
    int       RegistNum;            // index in smMaterial[] where this was registered
    int       TextureCounter;       // number of texture slots populated
    DWORD     UseCounter;           // ASE sub-material use count
    smFCOLOR  Diffuse;              // Diffuse r,g,b
    float     Transparency;
    float     SelfIllum;
    DWORD     TwoSide;
    DWORD     ScriptState;          // sMATS_SCRIPT_* bitmask from material name
    char      BITMAP[8][64];        // texture file paths
    DWORD     BitmapStateState[8];  // D3DTOP_* per slot
    DWORD     BitmapFormState[8];   // smTEXSTATE_FS_* per slot
    char      MAP_OPACITY[64];      // opacity/alpha map filename (empty = none)
    float     UVW_U_OFFSET[8];      // UV offset per slot
    float     UVW_V_OFFSET[8];
    float     UVW_U_TILING[8];      // UV tiling per slot
    float     UVW_V_TILING[8];
    float     UVW_ANGLE[8];         // UV rotation per slot
    int       SubPoint;             // sub-material index
    int       BlendType;            // decoded SMMAT_BLEND_* (0 = unset)
};
```

**`BITMAP[8][64]`** — populated when `ReadASE_MATERIAL()` encounters a `*MAP_DIFFUSE` / `*BITMAP` block.  The global variable `BitmapDiffuse` is set to 1 to track that a diffuse map was found.

**`MAP_OPACITY[64]`** — populated when `*MAP_OPACITY` / `*BITMAP` is found (`BitmapDiffuse=0` path).  When non-empty, every diffuse texture will be paired with this opacity map when loaded.  The exception for multi-texture: when `TextureCounter > 1`, only slots `[0, TextureCounter-2]` are paired; the last slot is loaded without the opacity map (smTexture.cpp:AddMaterial).

**`ScriptState`** — derived from keyword substrings in the material name string.  Scripts such as `"anim2:"`, `"anim4:"`, `"WIND:"`, `"WATER:"`, `"NOTPASS:"`, `"PASS:"`, etc.

**`BlendType`** — decoded from material name keywords by matching against `MaterialFormBlend[]` (smRead3d.cpp:240–245).  Zero means "use default".

---

### `smTEXTUREHANDLE` — Texture Object

Defined in `smType.h` (removed; now `src/core/GameUnits.h`).

```cpp
struct smTEXTUREHANDLE {
    char              Name[64];           // filename of colour image
    char              NameA[64];          // filename of alpha/opacity image (empty = none)
    DRZTEXTURE2       lpD3DTexture;       // D3D7 managed texture (VRAM)
    DIRECTDRAWSURFACE lpDDSurface;        // DD7 surface (system or managed)
    DRZTEXTURE2       lpD3DTextureLarge;  // high-res VRAM texture for TexClip path
    DIRECTDRAWSURFACE lpDDSSysMemory;     // system-memory copy for swap
    int               Width, Height;      // texture dimensions in pixels
    int               UsedTime;           // LRU timestamp for swap management
    int               UseCounter;         // reference count
    int               MapOpacity;         // TRUE if texture contains alpha channel
    DWORD             TexSwapMode;        // swap mode flag
    smTEXTUREHANDLE  *TexChild;           // child handle (mip-map chain)
};
```

**`Name[64]`** / **`NameA[64]`** — when `NameA[0] != '\0'`, `smCreateTexture()` takes the alpha-texture path, loading both images and merging the alpha into the surface.  `MapOpacity` is set to `TRUE` on the handle (smTexture.cpp:3581, 4208).  When `NameA[0] == '\0'`, the non-alpha path runs, `MapOpacity=FALSE` on the handle (smTexture.cpp:3429, 4194).

**`MapOpacity`** on the handle is the per-texture alpha flag.  `SetD3DRendState()` sums `MapOpacity` across all bound slots: `MapOpacity += lpMaterial->smTexture[cnt]->MapOpacity`.  Any non-zero sum activates alpha testing.

**`lpD3DTextureLarge`** — the high-resolution version of this texture, swapped into VRAM on demand.  Used when `TextureClip` is set on the material.  Managed through the `smSWAPTEXTURE` pool (smTexture.h:36–45, SWAPTEXTURE_MAX=64).

---

### `smMATERIAL_GROUP` — Material Container

Declared in `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`).  On-disk mirror `F_MATERIAL_GROUP` (smd_format.h:109, 88 bytes).

```cpp
class smMATERIAL_GROUP {
    DWORD  Head;
public:
    smMATERIAL *smMaterial;      // pointer to material array (heap)
    DWORD  MaterialCount;         // next free slot index
    int    ReformTexture;         // count of materials with non-NONE FormState
    int    MaxMaterial;           // allocated slot count (= MATRIAL_MAX = 5000)
    int    LastSearchMaterial;
    char   szLastSearchName[64];
    // Methods: Init, Close, AddMaterial, CreateTextureMaterial, AddTexture,
    //          ChangeMaterialToAnimation, CreateAnimationMaterial, ReadTextures,
    //          FindMaterialFromTextureName, FindNextMaterialFromTextureName, …
};
```

`MATRIAL_MAX` is 5000 (`smTexture.h:167`).  The array is heap-allocated in `Init()`.

---

## Blend Modes

All seven `SMMAT_BLEND_*` constants are defined in `smType.h` (removed; now `src/core/GameUnits.h`).  The D3D7 blend states are applied in the `switch(lpMaterial->BlendType)` block inside both `SetD3DRendState()` and `SetItem2PassD3DRendState()` (smRend3d.cpp).  The blend equation is always:

```
result = src × SrcBlendFactor  +  dst × DstBlendFactor
```

where `src` is the incoming fragment colour/alpha and `dst` is the current framebuffer value.

### `SMMAT_BLEND_NONE` — 0x00

```
smType.h:652
D3DRENDERSTATE_ALPHABLENDENABLE = FALSE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_ONE
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_ONE
```

`ALPHABLENDENABLE=FALSE` means the framebuffer blending stage is bypassed entirely; the source fragment replaces the destination unconditionally (subject only to alpha test and Z test).  The SRCBLEND/DESTBLEND settings are irrelevant when alpha-blending is disabled but are set to ONE/ONE as defaults.

**Equation:** `result = src` (replace)

**Usage:** Fully opaque surfaces that must not blend.

---

### `SMMAT_BLEND_ALPHA` — 0x01

```
smType.h:653
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_SRCALPHA
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_INVSRCALPHA
```

Standard alpha-blending.  The fragment alpha channel (which may come from a TGA texture alpha or from a paired opacity-map greyscale) controls transparency.

**Equation:** `result = src × srcA + dst × (1 − srcA)`

**Default:** `AddMaterial()` sets `BlendType = SMMAT_BLEND_ALPHA` at smTexture.cpp:819 before doing anything else.  This value is only overridden if `aseMaterial->BlendType != 0` (smTexture.cpp:877–878).

**ASE keyword:** `"BLEND_ALPHA:"` in material name (smRead3d.cpp:241).

**Usage:** UI overlays (`HoLogin.cpp`), most transparent mesh materials.

---

### `SMMAT_BLEND_COLOR` — 0x02

```
smType.h:654
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_SRCCOLOR
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_INVSRCCOLOR
```

Colour-channel blending.  Each RGB channel of the source texture independently controls how much of the source vs destination is shown for that channel.

**Equation:** `result = src × srcRGB + dst × (1 − srcRGB)`

**ASE keyword:** `"BLEND_COLOR:"` in material name (smRead3d.cpp:242).

**Usage:** Effects where colour channels modulate transparency independently (e.g. coloured glass where the blue channel is more opaque than red).

---

### `SMMAT_BLEND_SHADOW` — 0x03

```
smType.h:655
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_ZERO
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_SRCCOLOR
```

The source fragment is completely discarded (`SRCBLEND=ZERO`); the destination is darkened by the source's RGB colour.

**Equation:** `result = dst × srcRGB`

A white source (`srcRGB = 1,1,1`) leaves destination unchanged.  A black source (`srcRGB = 0,0,0`) produces black.  This mode is used to cast shadows: the shadow texture's darker pixels darken the underlying scene pixels proportionally.

**ASE keyword:** `"BLEND_SHADOW:"` in material name (smRead3d.cpp:244).

**Usage:** Projected shadow decals.

---

### `SMMAT_BLEND_LAMP` — 0x04

```
smType.h:656
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_SRCALPHA
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_ONE
```

Additive alpha blending.  Source is scaled by its own alpha and added to the destination without darkening it.

**Equation:** `result = src × srcA + dst`

The destination never becomes darker; the material can only add light (hence "LAMP").  Common for glowing effects, particle halos, fire, lens flares.

**ASE keyword:** `"BLEND_LAMP:"` in material name (smRead3d.cpp:245).

**Usage:** Particle materials in `HoNewParticleMgr.cpp`, effect materials in `HoEffectResMgr.cpp`.

---

### `SMMAT_BLEND_ADDCOLOR` — 0x05

```
smType.h:657
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_SRCCOLOR
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_ONE
```

Colour-channel additive blending.  Source RGB (not alpha) scales the contribution, and the result is added to destination.

**Equation:** `result = src × srcRGB + dst`

Differs from LAMP in that the alpha channel is not involved in the scaling.  A fully bright `srcRGB=(1,1,1)` adds the full source colour.  A dim `srcRGB=(0.5,0.5,0.5)` adds half.

**ASE keyword:** `"BLEND_ADDCOLOR:"` in material name (smRead3d.cpp:243).

**Usage:** Additive glow effects where the colour of the glow matters more than its alpha transparency.

---

### `SMMAT_BLEND_INVSHADOW` — 0x06

```
smType.h:658
D3DRENDERSTATE_ALPHABLENDENABLE = TRUE
D3DRENDERSTATE_SRCBLEND         = D3DBLEND_ZERO
D3DRENDERSTATE_DESTBLEND        = D3DBLEND_INVSRCCOLOR
```

Inverse-shadow blending.  Like SHADOW but uses the inverse of the source colour to scale the destination.

**Equation:** `result = dst × (1 − srcRGB)`

A white source (`srcRGB = 1,1,1`) zeroes the destination (maximum darkening / masking).  A black source (`srcRGB = 0,0,0`) leaves the destination unchanged.  Opposite behaviour to SHADOW.

**No ASE keyword.**  `SMMAT_BLEND_INVSHADOW` does not appear in `MaterialFormBlend[]` (smRead3d.cpp:240–245, `MATS_BLEND_MAX=5`).  It can only be set programmatically at runtime by calling `CreateTextureMaterial()` or `ChangeMaterialToAnimation()` with `BlendType=SMMAT_BLEND_INVSHADOW` directly.

**Usage:** Masking effects (e.g. overlay that blacks out portions of a scene where the source is bright).

---

### Blend Mode Summary Table

| Constant | Value | ALPHABLENDENABLE | SRCBLEND | DESTBLEND | Equation |
|----------|-------|-----------------|----------|-----------|----------|
| `SMMAT_BLEND_NONE` | 0x00 | FALSE | ONE | ONE | `result = src` |
| `SMMAT_BLEND_ALPHA` | 0x01 | TRUE | SRCALPHA | INVSRCALPHA | `src×A + dst×(1−A)` |
| `SMMAT_BLEND_COLOR` | 0x02 | TRUE | SRCCOLOR | INVSRCCOLOR | `src×RGB + dst×(1−RGB)` |
| `SMMAT_BLEND_SHADOW` | 0x03 | TRUE | ZERO | SRCCOLOR | `dst×srcRGB` |
| `SMMAT_BLEND_LAMP` | 0x04 | TRUE | SRCALPHA | ONE | `src×A + dst` |
| `SMMAT_BLEND_ADDCOLOR` | 0x05 | TRUE | SRCCOLOR | ONE | `src×RGB + dst` |
| `SMMAT_BLEND_INVSHADOW` | 0x06 | TRUE | ZERO | INVSRCCOLOR | `dst×(1−srcRGB)` |

Evidence: smRend3d.cpp, `SetD3DRendState()` blend switch at lines 3887–3928; `SetItem2PassD3DRendState()` blend switch at lines 3700–3740.

---

## MapOpacity: Alpha Texture Mechanics

`MapOpacity` exists at two levels: the `smTEXTUREHANDLE::MapOpacity` field (per-texture) and the `smMATERIAL::MapOpacity` field (per-material, TRUE/FALSE aggregate).

### Per-Texture Level

When `smTexture.Add(bitmap, opacityBitmap)` is called, it fills both `handle->Name` and `handle->NameA`.  `smCreateTexture()` then detects `NameA[0] != '\0'` and takes the alpha path:

1. `LoadDibSurfaceAlpha(Name, NameA)` is called.
2. The colour image and alpha image are loaded independently.
3. Their pixels are merged: `a` channel in the final ARGB surface is taken from the alpha image.
   - 8-bit alpha source: `a = alphaPixel` (direct grayscale, smTexture.cpp).
   - 24/32-bit alpha source: `a = (R+G+B)/3` (channel average).
   - TGA 32-bit colour: `a` from native channel index 3 (smTexture.cpp).
4. `handle->MapOpacity = TRUE` is set (smTexture.cpp:3581, 4208).

When only `Name` is provided (no opacity map), `handle->MapOpacity = FALSE` (smTexture.cpp:3429, 4194).

The pixel format used for alpha textures is `ddTextureFormat` (located by `GetPixelFormatAlphaTexture()`, targeting ≥8-bit alpha).  Non-alpha textures use `ddDefaultTextureFormat`.

### Per-Material Level

`AddMaterial()` sets `smMaterial[MatNum].MapOpacity = TRUE` if any texture was loaded with an opacity map, `FALSE` otherwise (smTexture.cpp:831, 862).

### Alpha Test in `SetD3DRendState()`

`SetD3DRendState()` accumulates `MapOpacity` by summing across all bound texture slots:

```cpp
// smRend3d.cpp, SetD3DRendState, SMTEX_TYPE_MULTIMIX path
if ( lpMaterial->smTexture[cnt]->MapOpacity ) {
    MapOpacity += lpMaterial->smTexture[cnt]->MapOpacity;
    if ( cnt > 0 ) {
        renderDevice.SetTexture(cnt, 0);   // unbind secondary opacity texture
        MapDualRend = TRUE;
    }
}
```

After the texture-binding loop (smRend3d.cpp:3981–3986):

```cpp
if ( MapOpacity ) {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);   // = 60
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
} else {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
}
```

`AlphaTestDepth` is an `smRENDER3D` member initialised to 60 by `RenderDevice::InitRender()` at `smDsx.cpp:646`.  With `D3DCMP_GREATEREQUAL`, pixels pass if `pixelAlpha >= 60` (0–255 scale), i.e., approximately 23.5% opacity threshold.  Pixels below this threshold are discarded.

### Dual-Render Path (MapDualRend)

When `MapOpacity` is found at a secondary slot (`cnt > 0`), the primary render pass clears that slot (`SetTexture(cnt, 0)`) and sets `MapDualRend = TRUE` (smRend3d.cpp:3805–3809).  After the first `DrawPrimitive` call, `RenderD3D()` checks `RendAlphaFlag` (which was set from `MapDualRend`) and, if true, calls `SetD3DRendStateOnlyAlpha()` followed by a second `DrawPrimitive` call using the same vertex buffer (smRend3d.cpp:4121–4127).

`SetD3DRendStateOnlyAlpha()` (smRend3d.cpp:4002) rebuilds the texture stage state to bind only the opacity-map texture at slot 0 with `D3DTOP_MODULATE` for both colour and alpha, and forces `SRCBLEND=SRCALPHA`, `DESTBLEND=INVSRCALPHA` regardless of the material's `BlendType`.

---

## SelfIllum: Vertex Colour Override

`smMATERIAL::SelfIllum` is a float copied from `ASE_MATERIAL::SelfIllum` in `AddMaterial()` (smTexture.cpp:871).

When `SelfIllum != 0`, `RenderD3D()` calls `SetD3DRendBuff2()` instead of the normal `SetD3DRendBuff()` (smRend3d.cpp:4111).

Inside `SetD3DRendBuff2()` (smRend3d.cpp:3302), the vertex colour write becomes:

```cpp
*((DWORD *)(RenderBuff++)) = (*((DWORD *)rv->bCol)) | 0x00FFFFFF;
```

The bitwise OR with `0x00FFFFFF` forces the RGB bytes of the vertex colour to 0xFF 0xFF 0xFF (full white) while preserving byte index 3 (alpha, `SMC_A=3` from smType.h).  This means the geometry receives no modulation from scene lighting — the diffuse texture is displayed at full brightness independent of any light sources.

The consequence: a `SelfIllum != 0` material appears as if it emits its own light.  The actual `SelfIllum` float value does not control the intensity; any non-zero value triggers the full-white override.

---

## Transparency: Z-Write Control

`smMATERIAL::Transparency` is a float copied from `ASE_MATERIAL::Transparency` (smTexture.cpp:870).

In addition to the stage vertex-alpha bake described above, it affects:

1. **Collision (MeshState):** When `Transparency == 0.0f` and no overriding script flags are set, `AddMaterial()` sets `MeshState = SMMAT_STAT_CHECK_FACE` (0x00000001), enabling floor-collision geometry checking (smTexture.cpp:881–882).  A non-zero `Transparency` clears this bit (smTexture.cpp:887), so transparent materials are not used as collision surfaces by default.

2. **Z-write disable:** When `smRENDER3D::ZWriteAuto` is non-zero, `SetD3DRendState()` evaluates `Transparency > 0.2f` (smRend3d.cpp:3989–3993):
   - If true: `D3DRENDERSTATE_ZWRITEENABLE = FALSE` — the fragment does not update the depth buffer.
   - If false: `D3DRENDERSTATE_ZWRITEENABLE = TRUE` — normal depth writes.

   `ZWriteAuto` is an `smRENDER3D` member.  Its initial value and the locations where it is toggled are in `smRend3d.cpp` and the game's render loop.

   The native renderer applies this rule only to occluding blends (`NONE`, `ALPHA`); see the blend table above.

---

## Historical Offscreen Colour Key (Not World-Texture Alpha)

BMP files loaded by `LoadDibSurface()` do not have an alpha channel in the file.  To support transparency, the engine sets a DirectDraw colour key on the resulting surface immediately after rasterising the bitmap data (smTexture.cpp:2656–2658):

```cpp
DDCOLORKEY ColKey;
ColKey.dwColorSpaceLowValue  = RGB(0, 0, 0);
ColKey.dwColorSpaceHighValue = RGB(255, 255, 255);
lpDDSurface->SetColorKey(DDCKEY_SRCBLT, &ColKey);
```

This was an offscreen-surface source-blit key. The specified range covers all
RGB colors; it is not evidence of a black-only alpha rule for 3D materials.
Its effective behavior also depended on the blit's flags, and the historical
UI callers commonly used `NOCOLORKEY`. The world texture creation path did not
apply this surface key. See the [texture loading reference](textures-and-image-loading.md)
for the separate offscreen and world paths. Current world BMP decoding explicitly
sets alpha to 255; an opacity image, not this removed API call, supplies cutouts.

### Near-Black Avoidance Clamp

To prevent artists from accidentally making pixels transparent by using very dark (but not pure black) colours, `DrawSurfaceFromDib()` (smTexture.cpp:2664) clamps near-black pixels before writing them (smTexture.cpp:2762–2765):

```cpp
if ( (r+g+b) > 0 && r < 9 && g < 9 && b < 9 ) {
    r = g = b = 9;
}
```

**Condition:** the pixel is not pure black (`r+g+b > 0`) AND all three channels are below 9 (i.e., r ∈ [1,8], g ∈ [1,8], b ∈ [1,8]).

**Action:** all three channels are set to 9, producing `RGB(9,9,9)` — dark grey, not black, not colour-key transparent.

**Consequence:** pixels satisfying the stated three-channel predicate are
brightened to RGB(9,9,9), while pure black is unchanged. This is an RGB decoding
rule, not proof that black texels become transparent. It also affects opacity
images whose RGB is later converted into alpha. A pixel with only one channel
below 9 does not necessarily satisfy the predicate and must not be described
as universally clamped.

### Alpha-Texture Transparency (TGA and Opacity-Map Paired)

When `NameA` is set on a texture handle, `LoadDibSurfaceAlpha()` merges the colour and alpha images at the pixel level and uploads an ARGB surface to D3D.  The resulting surface's alpha channel is used by the D3D7 pipeline for alpha blending (via SRCALPHA/INVSRCALPHA in BLEND_ALPHA) and for alpha testing (ALPHATESTENABLE with ALPHAREF=60).

For TGA 32-bit images, the fourth byte of each pixel is taken as the alpha directly.  For BMP or 24-bit sources used as the alpha image, the average of R+G+B is computed to derive the greyscale alpha value.

---

## `TextureStageState` per-Slot Operators

Each texture slot carries a `D3DTOP_*` operator in `TextureStageState[cnt]`.  In `SetD3DRendState()`:

```cpp
if ( lpMaterial->TextureStageState[cnt] )
    renderDevice.SetTextureStageState(cnt, D3DTSS_COLOROP, lpMaterial->TextureStageState[cnt]);
else
    renderDevice.SetTextureStageState(cnt, D3DTSS_COLOROP, D3DTOP_MODULATE);
```

Zero means use the default `D3DTOP_MODULATE`.

In `ReadASE_MATERIAL()`, texture filenames may embed blend-stage keywords.  `smRead3d.cpp` defines `BS_SCRIPT_MAX=7` such keywords mapped to `D3DTOP_*` values:

| Keyword | D3D7 Op |
|---------|---------|
| `BS_MODULATE` | `D3DTOP_MODULATE` |
| `BS_MODULATE2X` | `D3DTOP_MODULATE2X` |
| `BS_MODULATE4X` | `D3DTOP_MODULATE4X` |
| `BS_ADD` | `D3DTOP_ADD` |
| `BS_ADDSIGNED` | `D3DTOP_ADDSIGNED` |
| `BS_ADDSIGNED2X` | `D3DTOP_ADDSIGNED2X` |
| `BS_SUBTRACT` | `D3DTOP_SUBTRACT` |

All texture slots also have their `D3DTSS_ALPHAOP` hardcoded to `D3DTOP_MODULATE` with `D3DTA_TEXTURE` × `D3DTA_CURRENT` in `SetD3DRendState()`.

---

## Global Default Pipeline State

`RenderDevice::InitRender()` establishes the global render state baseline at `smDsx.cpp:615–646`:

| State | Value | Source line |
|-------|-------|-------------|
| `D3DRENDERSTATE_ZENABLE` | TRUE | smDsx.cpp:618 |
| `D3DRENDERSTATE_ZWRITEENABLE` | TRUE | smDsx.cpp:619 |
| `D3DRENDERSTATE_ZFUNC` | `D3DCMP_LESSEQUAL` | smDsx.cpp:620 |
| `D3DRENDERSTATE_SPECULARENABLE` | TRUE | smDsx.cpp:637 |
| `D3DRENDERSTATE_COLORKEYENABLE` | FALSE | smDsx.cpp:638 |
| `D3DRENDERSTATE_TEXTUREMAPBLEND` | `D3DTBLEND_MODULATE` | smDsx.cpp:640 |
| `D3DRENDERSTATE_ALPHABLENDENABLE` | TRUE | smDsx.cpp:642 |
| `D3DRENDERSTATE_DESTBLEND` | `D3DBLEND_INVSRCALPHA` | smDsx.cpp:643 |
| `D3DRENDERSTATE_SRCBLEND` | `D3DBLEND_SRCALPHA` | smDsx.cpp:644 |
| `smRender.AlphaTestDepth` | 60 | smDsx.cpp:646 |

`D3DRENDERSTATE_TEXTUREMAPBLEND=D3DTBLEND_MODULATE` is a D3D7 legacy state.  Each call to `SetD3DRendState()` also sets it to `D3DTBLEND_MODULATE` again before applying blend-mode states (smRend3d.cpp:3883, `SetD3DRendState` body), so this is effectively overridden per-material-batch.

---

## Material Creation Paths

### Path 1: From ASE File — `AddMaterial()`

Source: `smTexture.cpp:804`.

1. Caller: `ReadASE_MATERIAL()` populates an `ASE_MATERIAL`; mesh-loading code calls `AddMaterial(aseMaterial, szScript)`.
2. `MatNum = MaterialCount++` — allocate next slot.
3. `BlendType` default: `SMMAT_BLEND_ALPHA` (always set first).
4. `TwoSide` copied from ASE data.
5. Texture loading:
   - If `MAP_OPACITY[0] == '\0'`: all `BITMAP[]` slots are loaded without alpha (`smTexture.Add(BITMAP[cnt])`).  `MapOpacity = FALSE`.
   - If `MAP_OPACITY` is non-empty and `TextureCounter == 1`: single texture loaded with opacity map (`smTexture.Add(BITMAP[0], MAP_OPACITY)`).  `MapOpacity = TRUE`.
   - If `MAP_OPACITY` is non-empty and `TextureCounter > 1`: slots `[0, TextureCounter-2]` are paired with `MAP_OPACITY`; slot `[TextureCounter-1]` is loaded without opacity.  `MapOpacity = TRUE`.
6. `Transparency`, `SelfIllum`, `Diffuse`, `UseState` copied from ASE data.
7. `TextureType = SMTEX_TYPE_MULTIMIX`.
8. If `aseMaterial->BlendType != 0`, override `BlendType` with the ASE-parsed value.
9. Collision state: if `Transparency == 0` and no script overrides, `MeshState = SMMAT_STAT_CHECK_FACE`.
10. Script processing: wind mesh, water, render-latter, ice, blink-colour, animation set from `ScriptState` bits.
11. Animation detection: if `szScript` contains `"anim2:"`, `"anim4:"`, `"anim8:"`, or `"anim16:"`, the material is converted to animation type with frame-speed parsing; `ChangeMaterialToAnimation()` is called.
12. `aseMaterial->Regist++`, `RegistNum = MatNum`.

### Path 2: Programmatic — `CreateTextureMaterial()`

Source: `smTexture.cpp:1021`.

```cpp
int CreateTextureMaterial( char *szBitmap, char *szOpacity, int TwoSide,
                            int Shade, DWORD TexSwap, DWORD BlendType );
```

1. `MatNum = MaterialCount++`.
2. `MapOpacity = FALSE` (forced, even if `szOpacity` is provided) at smTexture.cpp:1041.
   - Exception: if `szOpacity != NULL`, the texture is loaded with the opacity map via `smTexture.Add(szBitmap, szOpacity)` — which sets `MapOpacity=TRUE` on the `smTEXTUREHANDLE`.  However the material-level `MapOpacity` field is forced to FALSE at smTexture.cpp:1041.  UNVERIFIED: whether this is intentional or a latent bug where the handle-level `MapOpacity` flag still triggers alpha testing in `SetD3DRendState()` (since `SetD3DRendState` reads `lpMaterial->smTexture[cnt]->MapOpacity` from the handle, not the material's `MapOpacity` field directly).
3. `BlendType` set directly from the parameter.
4. `Transparency = 0`, `TextureType = SMTEX_TYPE_MULTIMIX`, `TextureCounter = 1`.

Used by `HoLogin.cpp`, `HoNewParticleMgr.cpp`, `HoEffectResMgr.cpp`.

### Path 3: Animation Material — `CreateAnimationMaterial()` / `ChangeMaterialToAnimation()`

Source: `smTexture.cpp:1164` (`CreateAnimationMaterial`) / `smTexture.cpp:1129` (`ChangeMaterialToAnimation`).

```cpp
int CreateAnimationMaterial( char **szBitmap, int NumTex,
                              DWORD BlendType, int AutoAnimMode );
int ChangeMaterialToAnimation( smMATERIAL *lpMaterial, char **szBitmap,
                                int NumTex, DWORD BlendType, int AutoAnimMode );
```

- Allocates `NumTex` texture handles into `smAnimTexture[]`.
- Sets `TextureType = SMTEX_TYPE_ANIMATION`.
- Sets `AnimTexCounter = NumTex`.
- Sets `FrameMask = NumTex - 1` (requires NumTex to be a power of two).
- `AnimationFrame = SMTEX_AUTOANIMATION` (0x100) if `AutoAnimMode == TRUE`.
- `MapOpacity = FALSE`, `Transparency = 0`.

---

## ASE Material Name Parsing

`ReadASE_MATERIAL()` in `smRead3d.cpp` scans the material name string for embedded keywords.

### Blend Type Keywords (smRead3d.cpp:238–245)

Parsed via `MaterialFormBlend[MATS_BLEND_MAX]` where `MATS_BLEND_MAX = 5` (smRead3d.cpp:238–245):

```
"BLEND_ALPHA:"    → SMMAT_BLEND_ALPHA    (0x01)
"BLEND_COLOR:"    → SMMAT_BLEND_COLOR    (0x02)
"BLEND_ADDCOLOR:" → SMMAT_BLEND_ADDCOLOR (0x05)
"BLEND_SHADOW:"   → SMMAT_BLEND_SHADOW   (0x03)
"BLEND_LAMP:"     → SMMAT_BLEND_LAMP     (0x04)
```

`SMMAT_BLEND_INVSHADOW` (0x06) is **not** in this table.  It has no ASE keyword and cannot be specified in an exported `.ase` file.

### Script State Keywords

Script keywords are searched in the material name string and OR'ed into `ASE_MATERIAL::ScriptState`.  Examples include `"WIND:"`, `"WATER:"`, `"NOTPASS:"`, `"PASS:"`, `"anim2:"`, `"anim4:"`, `"anim8:"`, `"anim16:"`, `"BLINK_COLOR:"`, and others — all processed in `ReadASE_MATERIAL()`.

### Material Deduplication

`ReadASE_MATERIAL()` computes a checksum over the raw `ASE_MATERIAL` bytes.  If a previously registered material has the same `BITMAP[0]` filename and the same checksum, the new material shares the existing registration (`Regist > 0`, `RegistNum` points to the existing slot) without creating a duplicate runtime material.

---

## Animation Material Frame Selection

When `TextureType == SMTEX_TYPE_ANIMATION`, `SetD3DRendState()` (smRend3d.cpp:3835–3856) does:

```cpp
if ( lpMaterial->AnimationFrame == SMTEX_AUTOANIMATION )
    cnt = (RendStatTime >> lpMaterial->Shift_FrameSpeed) & lpMaterial->FrameMask;
else
    cnt = lpMaterial->AnimationFrame;
renderDevice.SetTexture(0, lpMaterial->smAnimTexture[cnt]->lpD3DTexture);
```

`RendStatTime` is a `DWORD` on `smRENDER3D`, incremented each frame.  `Shift_FrameSpeed` (default varies; overrideable via `anim:N:speed` suffix in material script) controls how quickly the counter advances relative to frame count.  `FrameMask` masks the shifted counter to a valid index.

`SMTEX_AUTOANIMATION = 0x100` (smType.h:644).

`SetMaterialAnimFrame(smMATERIAL*, int frame)` can pin a specific frame by setting `AnimationFrame = frame` (not SMTEX_AUTOANIMATION).

---

## Large-Texture (TexClip) Path

When `TextureClip` is set on a material, `SetD3DRendState()` passes `TexClip=TRUE`, and for each texture slot where `lpD3DTextureLarge != NULL`, the large texture is bound instead of the normal one:

```cpp
if ( TexClip == TRUE && lpMaterial->smTexture[cnt]->lpD3DTextureLarge )
    renderDevice.SetTexture(cnt, lpMaterial->smTexture[cnt]->lpD3DTextureLarge);
else
    renderDevice.SetTexture(cnt, lpMaterial->smTexture[cnt]->lpD3DTexture);
```

`smSWAPTEXTURE` (smTexture.h:36–45) manages up to `SWAPTEXTURE_MAX=64` large-texture VRAM slots.  `SetLargeTexture()` on `smTEXTURE` swaps a handle's large texture into VRAM.  `DeleteSwapTexture()` frees a slot.  The `UsedTime` field in `smSWAPTEXTURE` enables LRU eviction.

---

## Item Two-Pass Render State (`SetItem2PassD3DRendState`)

A special path exists for rendering drop-items with an overlay texture.  When `s_lpItem2PassTexHandle` is non-null (set by `SetItem2PassTexture()`), `RenderD3D()` calls `SetItem2PassD3DRendState()` instead of `SetD3DRendState()` (smRend3d.cpp:4100–4107).  `SetItem2PassD3DRendState()` is defined at smRend3d.cpp:3604.

This function:
- Binds `lpMaterial->smTexture[0]` at stage 0 with `D3DTOP_MODULATE`.
- Binds `s_lpItem2PassTexHandle` at stage 1 with `D3DTOP_ADD`.
- Disables stages 2–7.
- Applies the same `BlendType` switch as `SetD3DRendState()`.

The result is a two-texture composite: base item texture multiplied by vertex colour, then the overlay texture added on top.

---

## Render Dispatch (`RenderD3D`)

Per-material rendering flow in `smRENDER3D::RenderD3D(int MatNum)` (smRend3d.cpp:4084):

```
if TextureCounter == 0 && AnimTexCounter == 0  → return FALSE

if RendMatrial[MatNum].MatrialCounter > 0:
    if s_lpItem2PassTexHandle:
        RendAlphaFlag = SetItem2PassD3DRendState(&smRendMaterial[MatNum])
    else:
        RendAlphaFlag = SetD3DRendState(&smRendMaterial[MatNum], FALSE)

    if SelfIllum != 0:
        rendcnt = SetD3DRendBuff2(RendBuff, MatNum, FALSE)
    else if UseState & sMATS_SCRIPT_BLINK_COLOR:
        rendcnt = SetD3DRendBuff3(RendBuff, MatNum, FALSE, sColors)
    else:
        rendcnt = SetD3DRendBuff(RendBuff, MatNum, FALSE)

    DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TEXTURE[TextureCounter+TexCnt], RendBuff, rendcnt)

    if RendAlphaFlag:
        SetD3DRendStateOnlyAlpha(&smRendMaterial[MatNum], FALSE)
        DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TEXTURE[TextureCounter], RendBuff, rendcnt)

if RendMatrial[MatNum].TexClip_MatrialCounter > 0:
    RendAlphaFlag = SetD3DRendState(&smRendMaterial[MatNum], TRUE)  // TexClip=TRUE
    ... vertex buffer build ...
    DrawPrimitive(...)
    if RendAlphaFlag: second DrawPrimitive with SetD3DRendStateOnlyAlpha(..., TRUE)
```

`D3DFVF_TEXTURE[N]` is an array of FVF descriptors indexed by `TextureCounter`; each FVF includes one UV pair per active texture.

---

## Data and Control Flow Summary

```
ASE file
  └─ ReadASE_MATERIAL()               [smRead3d.cpp]
       │  keyword scan → BlendType, ScriptState, BITMAP[], MAP_OPACITY
       │  deduplication checksum
       └─ ASE_MATERIAL (parse intermediary)
            └─ AddMaterial()           [smTexture.cpp]
                 │  smTexture.Add(bitmap, opacity) → smTEXTUREHANDLE
                 │    LoadDibSurface()   → BMP colour-key + near-black clamp
                 │    LoadDibSurfaceAlpha() → merge colour+alpha images
                 │    smCreateTexture() → allocate D3D surface, set MapOpacity
                 └─ smMATERIAL[] slot populated
                      │
Per-frame render loop:
  └─ RenderD3D(MatNum)                [smRend3d.cpp]
       ├─ SetD3DRendState()
       │    ├─ bind smTexture[0..TextureCounter-1] via SetTexture()
       │    ├─ set TextureStageState[cnt] (D3DTOP_*)
       │    ├─ BlendType switch → SRCBLEND, DESTBLEND, ALPHABLENDENABLE
       │    ├─ TwoSide → CULLMODE
       │    ├─ MapOpacity sum → ALPHATESTENABLE, ALPHAREF=60, ALPHAFUNC=GREATEREQUAL
       │    └─ Transparency+ZWriteAuto → ZWRITEENABLE
       ├─ SetD3DRendBuff / SetD3DRendBuff2(SelfIllum) / SetD3DRendBuff3(BlinkColor)
       │    └─ fills float stream for DrawPrimitive
       ├─ DrawPrimitive (first pass)
       └─ if MapDualRend: SetD3DRendStateOnlyAlpha() + DrawPrimitive (second pass)
```

---

## Constants and Magic Numbers

| Constant | Value | Location |
|----------|-------|----------|
| `SMMAT_BLEND_NONE` | 0x00 | smType.h:652 |
| `SMMAT_BLEND_ALPHA` | 0x01 | smType.h:653 |
| `SMMAT_BLEND_COLOR` | 0x02 | smType.h:654 |
| `SMMAT_BLEND_SHADOW` | 0x03 | smType.h:655 |
| `SMMAT_BLEND_LAMP` | 0x04 | smType.h:656 |
| `SMMAT_BLEND_ADDCOLOR` | 0x05 | smType.h:657 |
| `SMMAT_BLEND_INVSHADOW` | 0x06 | smType.h:658 |
| `SMTEX_TYPE_MULTIMIX` | 0x0000 | smType.h:639 |
| `SMTEX_TYPE_ANIMATION` | 0x0001 | smType.h:640 |
| `SMTEX_AUTOANIMATION` | 0x100 | smType.h:644 |
| `SMMAT_STAT_CHECK_FACE` | 0x00000001 | smType.h:649 |
| `MATRIAL_MAX` | 5000 | smTexture.h:167 |
| `SWAPTEXTURE_MAX` | 64 | smTexture.h:13 |
| `MATS_BLEND_MAX` | 5 | smRead3d.cpp:238 |
| `AlphaTestDepth` | 60 | smDsx.cpp:646 |
| Near-black clamp threshold | 9 (r,g,b) | smTexture.cpp:2762 |
| `Transparency` Z-write threshold | 0.2f | smRend3d.cpp:3991 |
| `F_MATERIAL` on-disk size | 320 bytes | smd_format.h:295 |
| `F_MATERIAL_GROUP` on-disk size | 88 bytes | smd_format.h:294 |
| `fONE` (fixed-point 1.0) | 256 | smType.h:21 |
| `FLOATNS` (shift for fixed-point) | 8 | smType.h:22 |

---

## Surprising / Implicit Behaviours

1. **`SMMAT_BLEND_INVSHADOW` is unreachable from ASE files.** `MaterialFormBlend[]` has only 5 entries (MATS_BLEND_MAX=5); INVSHADOW has no keyword.  Any `.ase` file cannot encode this blend mode.  It must be set programmatically by engine code.

2. **`AddMaterial()` default BlendType is ALPHA, not NONE.** Every material that loads from an ASE file defaults to `SMMAT_BLEND_ALPHA` unless the material name contains a blend keyword.  This means alpha-blending is on by default for all scene materials, including fully opaque ones that have no alpha channel.  For opaque materials, this is non-harmful only because the vertex alpha is 0xFF and there is no meaningful alpha channel in the texture — but it is not free: the D3D7 fixed-function pipeline still executes the blend equation.

3. **Multi-texture + opacity map: last texture slot is NOT paired with the opacity map.** When `TextureCounter > 1` and `MAP_OPACITY` is set, slots `[0, TextureCounter-2]` get the opacity map in `NameA`, but slot `[TextureCounter-1]` does not.  The second `DrawPrimitive` pass (`SetD3DRendStateOnlyAlpha`) then uses the first opacity-map texture found at `cnt > 0` — meaning the opacity map from slot 0 is reused for the secondary pass, not from the last slot.

4. **The `MapDualRend` trigger requires `cnt > 0`.** If `MapOpacity` is only set on `smTexture[0]` (the first slot), `MapDualRend` is NOT set (`cnt > 0` is false for slot 0 — see smRend3d.cpp:3805–3809).  Alpha testing still activates (because `MapOpacity` sum is non-zero), but no second pass occurs.  The dual-render pass only fires if a secondary slot (cnt≥1) has `MapOpacity=TRUE`.

5. **`SetD3DRendStateOnlyAlpha()` overrides the material BlendType.** Regardless of what `BlendType` is set on the material, the second-pass function always forces `SRCBLEND=SRCALPHA`, `DESTBLEND=INVSRCALPHA`.  Combined with `ALPHATESTENABLE=FALSE` being set unconditionally at the end (smRend3d.cpp:4078 — which follows an earlier conditional that may have set it TRUE), the second pass is always alpha-blended even for e.g. SMMAT_BLEND_SHADOW materials.

6. **Near-black clamp does not apply to alpha-paired loads.** `DrawSurfaceFromDib()` is called from both the non-alpha path and the first stage of the alpha path (`LoadDibSurfaceAlpha` for the colour image calls `DrawSurfaceFromDib`).  The alpha image's pixels also go through `DrawSurfaceFromDib()`, meaning near-black alpha values (r+g+b in (0,8] with all channels < 9) are clamped to (9,9,9) — i.e., a grayscale alpha value in [1,8] per channel gets pushed to 9.  For an 8-bit grayscale alpha source where the alpha is read directly as `a = dAddrAlpha[pBuffAl]`, the clamp still applies because the alpha image's colour data goes through `DrawSurfaceFromDib()` first.  UNVERIFIED: whether the alpha extraction (`a = ...`) happens before or after the clamp in all code paths.

7. **`Transparency == 0.0f` means "solid enough for collision", not "alpha = 0".** A completely transparent visual material (e.g., invisible barrier) must have a non-zero `Transparency` to avoid having `SMMAT_STAT_CHECK_FACE` cleared — the naming is counterintuitive.

8. **`SelfIllum` is binary, not a gradient.** Any non-zero value (including 0.001f) produces full-white vertex RGB.  There is no lerp or scaling.

9. **`DDCOLORKEY_SRCBLT` with range `[RGB(0,0,0), RGB(255,255,255)]` is set on every BMP-loaded surface, even if the surface is intended to be opaque.** Colour-key transparency is technically active on all BMP surfaces.  Only pure-black pixels are affected in practice, but opaque BMP textures that have any black pixels in them will show transparency where those pixels appear.

---

## Cross-References

- [render-device-and-states.md](render-device-and-states.md) — `RenderDevice` class, `SetRenderState` wrappers, `InitRender()` global state baseline.
- [textures-and-image-loading.md](textures-and-image-loading.md) — `smTEXTURE` class, `Add()`, `ReadTexture()`, `smSWAPTEXTURE`, MIP map loading, DIB pixel-format negotiation.
- [lighting-and-shadows.md](lighting-and-shadows.md) — `sLight` vertex-colour assembly, scene-light interaction with vertex colours that `SetD3DRendBuff2()` overrides via `| 0x00FFFFFF`.
- [smd-smb-format.md](smd-smb-format.md) — `F_MATERIAL` on-disk binary layout, `F_MATERIAL_GROUP`, and the file-reading/writing code.
- [geometry-models-and-skinning.md](geometry-models-and-skinning.md) — how mesh faces reference material indices and how `RenderD3D()` is invoked per material.
- [ase-to-smd-conversion.md](ase-to-smd-conversion.md) — `ReadASE_MATERIAL()` details, keyword tables, `ASE_MATERIAL` population.
