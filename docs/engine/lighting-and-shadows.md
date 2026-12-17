# Vertex Lighting and Shadows

## Active renderer contract

The active CMake client renders through `src/render` using Vulkan, the only
backend (`src/render/backends/vulkan`).
It has GPU skinning, per-pixel local lights, three directional shadow maps and
a budgeted omnidirectional shadow atlas for authored local emitters.
Gameplay submits through the native engine contracts in
`src/render/bridge/GameRenderDevice.h`, not an emulated DX7/8/9 device.
Fixed-point asset lighting, ordered texture operations and authored shadow
polygons are content semantics; none requires an old DirectX SDK or runtime.
See [Native render contracts](render-device-and-states.md#native-render-contracts)
for vertex layouts, typed state, fog units and CPU surface ownership.
The detailed legacy reference below explains the fixed-point lighting and
authored blend semantics that the modern shaders preserve; its Direct3D 7
device descriptions, old paths and line numbers are historical, not the active
GPU implementation. Procedural fixed-point lighting and geometry are owned by
`src/render/scene/ProjectedGeometry.cpp`; the old `smRend3d.cpp` class/file is
removed. `src/presentation/effects/makeshadow.cpp` is now
`src/presentation/effects/makeshadow.cpp`.

The procedural emitter uses one `BuildProjectedVertices` implementation with
`ColorMode::Surface`, `Unlit` or `Blink`. Unlit preserves alpha, forces white
diffuse RGB and suppresses specular. Surface/Blink attenuate diffuse and specular
alpha at distance when the opacity pass requests it, with attenuation taking
precedence over blink. Their separate reflection UV formulas and scrolling phase
rules are specified in [procedural geometry](software-render-pipeline.md#typed-projected-geometry-buildprojectedvertices).
This output is independent of native model GPU skinning and PBR evaluation.

### Native model base lighting

`ActorFrameMesh::UpdateAssetPose` consumes the immutable mesh's `vertexLighting`
mode and optional `lightingVectors` alongside independently normalized normals
and tangent frames. These vectors preserve source magnitude; unit shading normals
cannot substitute for them. The [native mesh schema](smd-smb-v2-format.md) specifies
the reader/writer representation and older-file defaults. `Pose::Skin` deforms
PristonEndpoint vectors with the mesh's linear rigid or weighted joint transforms;
PristonVector vectors follow only the root linear transform. Neither adds position
or asset origin. PBR and unlit material runs retain their source color stream.

`RenderDevice::DrawModel` captures the current `smGetRendLightVect` direction and
passes the caller's positive, finite `presentationScale` (default 1). Actor body
and head pass `ObjectVertexScale/256` when set; companions pass 336/256. Stage props
pass their draw scale. Equipment uses unscaled actor sockets, with its own animated
or pulse deformation retained. The mesh update divides the lighting vector by
presentationScale before Q8 conversion because the original pipeline evaluated
base light before that visual enlargement. This does not remove bone or tool scale.
Non-finite or out-of-I32-range Q8 components reject the draw through the bridge's
existing error path. Native floating pose evaluation retains its precision; it
does not reproduce every intermediate truncation of the old Q8 matrix pipeline.

`RenderMath.cpp::EvaluatePristonVertexLight` is the shared calculation. For signed
Q8 vector N and light L, `q = dot(N,L) >> 8` uses 64-bit accumulation. Endpoint
mode sets `s = abs(q)/140` using integer division and emits
`(110+s, 110+int(float(s)*0.93f), 110+int(float(s)*0.84f), 255)`.
Vector mode emits `(208+q/364)` in each RGB channel and alpha 255. Results remain
signed 16-bit values, including values above 255 consumed by the overflow-light
shader path. The native output is logical RGBA; the retained software caller maps
those channels into its BGRA `SMC_*` slots explicitly. CPU native mesh construction
without a light-direction argument retains source/default colors.

HoSky and the effect manager's ZeroNormal presentation variants explicitly select
Color mode, clear the authored lighting stream and use RGB 208. Their intentional
constant illumination must not be re-enabled by source mesh metadata. Authored
effect variants retain the vectors. Stage-prop GPU deformation caching includes
animation frame, presentation scale and all three light-direction components;
static props therefore update base light when the world direction changes.

### Producers, capture and selection

Actor ground effects use immutable `ActorFrameMesh` resources created by
`CreatePatShadow`, `CreatePatShadow2` and `CreatePatIceFoot` in `app/playmain.cpp`.
`PatShadow[4]` and `PatIceFoot[2]` retain shared CPU geometry until `ClosePat3D`.
The two small shadows and footprints use two triangles; the two larger shadows
use a 3-by-3 grid and eight triangles. Their half-extents remain fixed-point
inputs, converted to floating world units at construction. Footprint V is
reversed. Large-shadow triangle `(1,2,4)` retains U=0 at its first corner;
face-corner vertices preserve that UV difference instead of forcing a single
UV onto the shared grid vertex. Vertex light is RGB 255 for the self-illuminated
shadow material and 208 for footprints, alpha 255. Shadow materials retain Shadow
blend and self illumination; footprints retain Alpha blend and their authored
material defaults. Classic forced the vertex color of self-illuminated materials
to white, so the blob multiplies the ground by its texture alone and its white
border is neutral. `ConfigureShadowReceiver(..., selfIlluminated)` keeps that
for self-illuminated Shadow/InverseShadow masks: the global tint
(`colorAdjustment`, darkened at night and in rain) is zeroed and fog blends toward
the neutral value (white for Shadow, black for InverseShadow) instead of the fog
color. Without it the 128x128 `bshadow.bmp` showed as a dark square around the
actor whenever the directional shadow is off (rain, interiors). Authored stage
shadow masks keep tint and fog.

`presentation/actors/ActorRender.cpp` applies the existing shadow visibility,
distance, death-fade and CSM-selection conditions before `RenderDevice::DrawMesh`.
Its root stays at `(pX,PHeight+fONE,pZ)` with the actor's existing corrected yaw.
`ActorEffects.cpp` draws each ice footprint with its recorded position/angles,
expires it at alpha 200 and restores global tint, render type and depth-write
state. Geometry preparation does not update those gameplay counters. Captured
draws own their GPU data and images independently of resource reset at shutdown.

`GameRenderDevice.cpp::CaptureFramePointLights(includeObjectLights)` caches two
lists by `smRender.LightStateRevision()`: world-only and world-plus-object.
Ordinary pattern draws pass `bApplyRendObjLight`; stage props always include
object lights because their mesh lighting is not baked. Static stages explicitly
exclude that pool, regardless of the current actor-lighting flag: their authored
vertex colors already contain its illumination. Each pool is clamped to
REND_LIGHT_MAX (64), world lights are appended first, and the combined capacity
is 128. Registration entries with nonpositive Range or all-zero RGB are omitted.
World position and radius are divided by fONE (256); color RGBA remains in
signed legacy byte units, not normalized linear radiance (photometric lamps:
byte light times squared world units, see
[photometric lamps](#photometric-lamps-exposure-and-sphere-lamps)). The type bit
`smLIGHT_TYPE_PHOTOMETRIC` and the fixed-point `sourceRadius` become
`RenderPointLight::photometric` and `sourceRadius`.

`FramePointLights` owns `RenderPointLight lights[128]` plus an unsigned count.
Each light contains eight floats followed by the native bool castsShadow:
positionRange contains world XYZ and radius, color contains RGBA. This is
runtime data, not a serialized layout. WorldFrameResources copies count and only its
active records into the frame snapshot. Source cache revisions and later actor
submissions cannot mutate captured lights. Inactive capacity is unspecified.

`SelectBatchPointLights(frame, batch, anchor, constants)` returns 0 for a null
output pointer. Otherwise it clears both eight-entry GPU arrays and the count
and the authored-lamp mask and reserved parameter, while preserving the
lighting-quality flag. With neither valid batch bounds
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
selected lights, not unique lights across the frame. The eight-light selection
applies only to vertex-local quality; pixel quality uses the clustered list
below, and batches skip the selection entirely.
Solid stage surfaces with `SMMAT_BLEND_NONE` **or** `SMMAT_BLEND_ALPHA`, zero
Transparency and no render-latter flag are partitioned into 512-world-unit XZ
cells by triangle centroid. ALPHA is common even on opaque legacy terrain;
leaving it in one map-wide material batch makes unrelated rooms compete for
the same eight lights. Spatial grouping changes neither asset triangles nor
collision geometry. Bounds still cover whole triangles, including those crossing
cell boundaries. Native (metallic/roughness or unlit) material cells with fewer
than 256 triangles merge per material into 2048-unit cells (four by four fine
cells), which reduces draws and lets them reach the level-of-detail threshold;
classic stages keep their 512-unit cells.

### Clustered point lights

With pixel lighting (`pointLightParameters.y > 0.5`), static and skinned draws
take their lamps from per-view clusters
(`render/shared/LightClusters.{h,cpp}`) instead of eight per-batch slots.
The view is divided into 16 x 9 screen tiles and 24 camera-distance slices,
logarithmic between 32 and 16384 world units (slice =
`log(max(d,32)) * scale + bias`). `BuildLightClusters` tests each usable
light's sphere against the tile boundary planes of the draw's
world-view-projection (the plane `ndc = a` of an axis is that axis' row minus
`a` times the w row, normalised, so every boundary passes through the eye and a
tile's two planes bound a wedge in front of it): a column or row is covered when
the sphere reaches its wedge, and the covered slices span the camera distances
`d - r .. d + r`. A sphere wholly behind the eye or beyond the far distance is
skipped. Each covered cluster sets the light's bit in its 128-bit mask
(`kMaxFramePointLights` is 128), so no cluster drops a light. Projecting the
eight corners of each light's range box instead (the whole screen when a corner
was behind the camera) listed lights far beyond their reach: on the GTX 1050 Ti
the night crowd benchmark's world pass (Ricarten, Ultra, 1920x1009) took
10.26 ms with those boxes and 9.83 ms with the planes; 32 x 18 tiles saved
another 0.07 ms, within the noise, for four times the masks.

The GPU data is one `uint` buffer: the light table, bound as a uniform buffer at
Vulkan binding 36 (after the stage textures), then the cluster masks, bound as a
`R32G32B32A32_UINT` uniform texel buffer at source binding 19 (offset by
`kVulkanTextureBindingBase`). The table is 8192 bytes, so the masks' view starts
on a 256-byte boundary.

| Words | Content |
|---|---|
| 0 .. 128*16-1 | Fixed light table, 16 words per frame light (float bits): position XYZ, 1/range², RGBA color, resident point-shadow layer or -1, 1 for authored-lamp incidence, 1 for photometric falloff, the emitting sphere's radius, and the colour as photometric receivers take it (RGB, then zero). Unused lights are zero. |
| 2048 .. 2048+3456*4-1 | One 128-bit mask per cluster, bit i for frame light i |

`lightClusterParameters` (offset 1776) holds viewport width and height, slice
scale and bias; width zero disables clusters and restores the per-batch arrays.
A frame without lights, or whose lights reach none of the view's clusters (the
game zeroes its night lamps by day), has width zero, and the outdoor surfaces
then skip the lamp evaluation for their (empty) vertex lamps: the cluster fetch
alone cost 0.46 ms of the High world pass at noon in Ricarten.
The shader finds the cluster from the pixel position and the world distance to
`cameraPosition`, fetches its mask (`PointLights`) and takes its lights lowest
first (`NextPointLight`, `findLSB`) with the same attenuation, incidence and
point-shadow visibility as the per-batch path, whose eight lights form the low
bits of the same kind of set. A cluster lists every light that reaches any of
its pixels, so the loop first reads only a light's position and 1/range² and
skips the light when the pixel lies beyond its range, where both falloffs are
exactly zero; colour, shadow layer and shape are read only for lights that reach
the pixel. The table is read from constant memory: an earlier layout kept it and
per-cluster index lists in texel buffers, a chain of dependent fetches per light
(index, position, then colour and shape), and the night world pass above took
10.56 ms with it against 10.26 ms with the masks and the uniform table.
`LightClusterCache` keeps four entries keyed by viewport, camera, matrix, the
lights and the resident shadow emitters, so all draws of one view share one
build. A light list with a revision (`FramePointLights::revision`: the bridge's
light state revision, odd for the list with object lights) is known by it
instead of its lights, so a draw no longer copies and compares every light: at
night with 300 actors the lookups took 0.46 ms of the recording threads' time a
frame and take 0.19 ms and the backend uploads a buffer slot only when its generation changes
(host-visible buffers renamed like dynamic meshes).
In the classic stage fragment path, a pixel without any reaching lamp keeps the
interpolated vertex light, as before.

### Photometric lamps, exposure and sphere lamps

Classic lamps keep their contract: color in signed byte light (255 is the full
lamp) with the falloff `1 - d^2/r^2`. A stage lamp flagged `LightPhotometric`
(GLB `priston_lamp_photometric`, see [GLB authoring](glb-authoring.md#9-lamps-stages-only))
holds glTF's luminous intensity in candela and falls off physically.

Exposure. Outdoors the scene is lit photometrically (see
[outdoor light](#outdoor-time-of-day-and-weather-lighting)) and its exposure is
the daylight model's: scene light per cd/m^2 `H = pi * radiancePerLux`, a white
Lambertian surface under `E` lux showing `E * H / pi`. Interiors keep the
classic display-referred light and a camera exposure EV100
(`presentation/environment/PhotometricExposure.h`): 15 by day and 4 at night, the
night lamp curve (`NightLampIntensity`) blending toward it so that photometric
lamps reach full brightness exactly when classic night lamps do
(`PhotometricExposureEv100`), with `H = 1 / (1.2 * 2^EV100)` (ISO 12232
saturation-based sensitivity, K = 12.5, q = 0.65). `WorldPresentation`
publishes the frame's `H` (`CurrentSceneExposure`, which the app's lamp scale
reads) and hands it to the renderer in `EnvironmentLightingFrame::sceneExposure`
(mesopic vision); it is presentation state, read nowhere by gameplay. One world unit is 3.5 cm (a classic player is 50
units, 1.75 m).

Conversion. A lamp of intensity `I` at `d` units gives illuminance
`E = I / (0.035 d)^2` lux; a white diffuse surface then shows the exposed
luminance `E * H / pi`, which is the light multiplier (255 in bytes).
`SetStageDynLight` therefore registers a photometric lamp with color
`I * 255 * H / (pi * 0.035^2)` in byte light times squared world units
(`PhotometricLampScale`), the `smLIGHT_TYPE_PHOTOMETRIC` type bit and its
sphere radius, without the darkness scaling of classic non-night lamps (the
exposure already makes them faint by day and distinct at dusk).

Falloff (`render/shared/PointLightFalloff.h` on the CPU, `PointLightAttenuation`
in `stage_constants.glsl`). Photometric attenuation is
`window^2 / max(d^2, radius^2, 1)` with `window = saturate(1 - (d/r)^4)`
(Karis 2013): the inverse square of distance, never closer than the emitting
sphere or one unit, ending smoothly at the range. Vertex lighting, per-pixel
and clustered lamps, physically based materials and the legacy CPU vertex path
(`ProjectedGeometry::SetDynamicLight`) all use it. Batch selection, cluster
order and point-shadow ranking compare lamps by `PointLightStrength`, their
largest channel at the receiver distance (or at a quarter of the range when no
receiver is known), so photometric and classic lamps rank by what they
deliver.

Sphere lamps. A lamp's emitting radius (`Light::radius`, GLB
`priston_lamp_radius`, zero for a point) reaches the GPU as
`pointLightShape.y` (and cluster word 11). Physically based materials shade it
with Karis's representative point (`PbrSphereLight` in `pbr.glsl`): diffuse
toward the centre, specular toward the point of the sphere closest to the
reflected ray, with the GGX distribution widened to
`alpha' = alpha + radius / (2 distance)`. Near the peak this is Karis's
`(alpha / alpha')^2` renormalization; evaluating the widened distribution
directly avoids the distribution's numeric floor, which otherwise clips the
highlight of very smooth surfaces. Classic materials have no lamp specular and
use the radius only to bound the falloff.

Direct light on physically based materials. A classic light multiplier `m`
shows a white diffuse surface `m` times its albedo; the Lambertian BRDF's
`1 / pi` therefore needs the irradiance `pi * m`. Lamps and the sun on
metallic/roughness materials are multiplied by `pi`, which makes a white PBR
surface under a lamp or the sun as bright as a classic one. (Before this
correction they were about pi times dimmer.)

`environment-probe-render` checks on Vulkan that a photometric lamp
lights a surface by its intensity over the squared height, falls off with the
inverse square and is limited by its sphere, and that a sphere lamp lights the
highlight of a mirror whose reflected direction passes beside its centre,
where a point lamp leaves none. `photometric-lighting` checks the falloff, the
strengths and the exposure arithmetic; `stage-rendering-contracts` the GLB
import, native round trip and export of the flag and radius.

### Shader data layout

`StageShaderConstants` is a 2000-byte, 16-byte-register-aligned contract
in three regions, each mirrored by one std140 block of `stage_constants.glsl`:
`StageDraw` (binding 0, offsets 0-607: the material, its pass switches and the
instance), `StageLights` (binding 38, 608-1167: the batch's selected point
lights) and `StageView` (binding 37, 1168-1999: camera, sun, probes, sky and screen
inputs). Replay compares and uploads each region on its own
(`VulkanStageRenderer::UpdateStageConstants`), so a draw that changes only its
material writes 608 bytes, and the view and the clustered frame's empty batch
lights are written once per change. A field that varies between the draws of
one pass belongs in `StageDraw`. Within one draw call (a mesh's batches, a
caster's ranges) every batch starts from the call's `StageDraw` block, and
after the first draw the call tells `UpdateStageConstants` that `StageView`
(and `StageLights` with light clusters) stayed the call's, so neither is
compared or bound again; `static_assert`s in `VulkanStageRenderer.cpp` keep
every field set per batch or range inside `StageDraw`. With the same bytes
uploaded, submission went from 3.67 to 3.53 ms with 30 actors and from 12.79
to 12.58 ms with 300 (Ricarten at noon, three rounds).
Matrices keep the shared memory convention (GLSL column-major `M * v` over the
C++ row-vector matrices). Offsets are asserted in RenderMesh.h;
the C++ structure and the block must change together. These are runtime GPU constants, **not a serialized format**.

| Offset | Bytes | Field | Meaning |
|---:|---:|---|---|
| 0 | 16 | colorAdjustment | Signed RGBA additions in legacy light units |
| 16 | 16 | fogColor | Normalized fog color |
| 32 | 16 | colorClipParameters | x enable; y start depth; z level rate |
| 48 | 4 | alphaRef | Normalized alpha-test threshold |
| 52 | 12 | shadowReceiverOrigin | World-space focus subtracted before interpolation/derivatives |
| 64 | 128 | textureStages[8] | xy UV offset, z enable, w TextureOperation |
| 192 | 16 | shadowParameters | strength (opacity for environment receivers), receiver bias, reciprocal map size, valid cascade count |
| 208 | 16 | pointShadowParameters | x exclusive upper slot bound (0..4), not occupied count; y reciprocal face resolution; z near plane; w reserved |
| 224 | 16 | environmentAmbient | RGB the sky's light on an upward surface, linear pre-exposed radiance of a white Lambertian surface; w enables the outdoor (photometric) path when >0.5 |
| 240 | 16 | environmentToSun | xyz surface-to-sun direction; w 1 for world surfaces that take authored light, with or without the outdoor environment (0 for backdrops and additive/shadow-mask batches) |
| 256 | 16 | ambientOcclusion | X 1 when the draw reads the scene occlusion (captured draws carry 1 as a request that replay resolves), Y ambient and Z contact strength, W relative distance tolerance. See [screen-space ambient occlusion](#screen-space-ambient-occlusion-and-contact-shadows) |
| 272 | 16 | actorOutlineOffset | xy clip displacement multiplied by W; z additive [0,1]-convention clip depth; w enables selection underlay |
| 288 | 16 | actorOutlineColor | Normalized captured RGB tint; alpha reserved |
| 304 | 16 | actorMaterialParameters | x selects base UVs for an equipment overlay without authored secondary UVs; y the floor's light under an actor (outdoors its linear authored light, the tint of a character; indoors the share of the ambient; zero without a floor); z one for an animated model; w one when the batch's vertex light is computed from the light direction (a classic character, `MeshBatch::computedLight`) |
| 320 | 16 | actorOrigin | XYZ added after weighted skinning; W reserved zero. Captured independently for color and shadow submissions. |
| 336 | 16 | actorSkinLight | XYZ resolved game light direction in Q8; W is 256/presentationScale. |
| 352 | 16 | previousActorOrigin | Camera depth with motion only: a skinned caster's origin in the previous frame |
| 368 | 16 | materialBaseColor | Linear RGBA factor for native materials |
| 384 | 16 | materialEmissiveRoughness | Linear emissive RGB, roughness factor W |
| 400 | 16 | materialParameters | x shading model (0 Priston, 1 metallic/roughness, 2 unlit); y metallic; z normal-map scale; w occlusion strength |
| 416 | 16 | materialAlpha | x AlphaMode (0 source, 1 opaque, 2 mask, 3 blend); y cutoff; z double-sided; w derive tangent frame from normal-map UVs |
| 432 | 16 | materialChannels | x roughness, y metallic, z occlusion, w opacity source channel, each 0..3 |
| 448 | 16 | materialHeight | X height-map depth (0 disables parallax), Y its channel, Z bit mask of the stages displaced with it; W reserved zero |
| 464 | 16 | materialCoat | X clearcoat, Y its roughness, Z its normal-map scale, W sheen roughness. See [material layers](materials-and-blend-modes.md) |
| 480 | 16 | materialSheen | RGB sheen colour, W diffuse transmission |
| 496 | 16 | materialTransmission | RGB diffuse transmission colour |
| 512 | 16 | materialSubsurface | RGB subsurface wrap around the terminator |
| 528 | 32 | materialLayerStages[2] | Stage plus eight times the channel of each layer map, -1 for none; the last element the mask of the stages they take |
| 560 | 16 | lodParameters | X mesh LOD cross-fade dither: 0 draws every pixel, t>0 keeps pixels whose ordered-dither rank is below t, -t keeps the others; YZW reserved zero. See [mesh level of detail](../architecture/render-pipeline.md#mesh-level-of-detail) |
| 576 | 16 | surfaceMotion | X classic displacement script, Y transmission of a thin two-sided cut-out (nonzero marks it as thin foliage: see leaf transmission), ZW render clock of this and the previous frame in seconds |
| 592 | 16 | atmosphere | A backdrop drawn as the [physical sky](sky-and-atmosphere.md): X 1, or 2 for painted scenery seen through the air; Y classic light per sky-view radiance, Z unused, W the scenery's share of the sky's colour |
| 608 | 128 | pointLightPositionRange[8] | xyz world position; w inverse squared radius |
| 736 | 128 | pointLightColor[8] | Signed RGBA light contributions |
| 864 | 128 | pointLightShape | Per selected lamp: X 1 for photometric falloff, Y radius of the emitting sphere in world units; ZW zero |
| 992 | 16 | pointLightParameters | x count; y pixel lighting when >0.5; z selected authored-lamp bitmask (bits 0..7, exactly represented as float); w reserved zero |
| 1008 | 32 | pointLightShadowSlots[8] | Two packed float4s; selected batch light to resident layer index, or -1 |
| 1040 | 128 | pointLightLevel[8] | Per selected light: its colour as photometric receivers take it, `sign(c) |c / 255|^1.4 * 255` per channel (`Photometry::PointLightLevel`, once per light instead of per pixel); W zero |
| 1168 | 64 | worldViewProjection | Camera transform |
| 1232 | 64 | previousViewProjection | The previous frame's world-to-clip matrix: camera depth with motion, and color draws with screen reflections |
| 1296 | 192 | lightViewProjection[3] | Near/middle/far light transforms |
| 1488 | 16 | fogParameters | x enable; y start depth; z reciprocal span; w share of the fog removed for the field (world draws) |
| 1504 | 16 | colorClipTarget | Normalized distance-color target |
| 1520 | 16 | cameraPosition | World-space camera XYZ; W reserved zero. Distinct from the shadow focus origin. |
| 1536 | 16 | environmentSunlight | RGB the dominant light (sun or moon) at normal incidence, linear pre-exposed radiance, including time and weather; w ground albedo |
| 1552 | 16 | photometricLight | Outdoor receivers: X a stage lamp's radiance per level^1.4 at the reference distance, Y an effect light's; ZW zero |
| 1568 | 16 | environmentColorBase | Outdoor receivers: RGB the environment's share of `colorAdjustment` (the classic night offset and sky tint), which they leave out; W zero |
| 1584 | 16 | shadowCascadeCoverage | xyz receiver/capture ratios; w transition width |
| 1600 | 16 | shadowCascadeTexel | XYZ texel size of the near/middle/far cascade maps in normalized map units; W reserved zero |
| 1616 | 16 | rayTracing | X longest traced sun shadow ray in world units, Y one for the cascades' 5x5 tent filter (zero: the 3x3 tent); ZW reserved zero |
| 1632 | 64 | pointShadowPositionRange[4] | Resident emitter XYZ and raw radius; unused/invalid slots are zero |
| 1696 | 16 | pointShadowStrength[4] | One float4; visibility blend strength 0..1 per layer, zero for unused/invalid layers |
| 1712 | 16 | environmentProbe | X 1 when the environment probe holds a captured backdrop; Y its highest specular mip; ZW reserved zero. See [image-based ambient](#image-based-ambient-environment-probe) |
| 1728 | 16 | localProbeCenter | Local probe capture position, W 1 when valid |
| 1744 | 16 | localProbeMin | Parallax box minimum, W highest specular mip |
| 1760 | 16 | localProbeMax | Parallax box maximum; W reserved zero |
| 1776 | 16 | lightClusterParameters | X viewport width (0 disables clusters), Y height, Z slice scale, W slice bias. See [clustered point lights](#clustered-point-lights) |
| 1792 | 16 | outputParameters | X 1 when the draw writes the linear HDR scene, 0 when it writes display-encoded color; Y texture level-of-detail bias (log2, -0.5 for jittered draws); ZW temporal jitter in normalized device coordinates. See [temporal antialiasing](filter-effects.md#temporal-antialiasing-and-motion-blur) |
| 1808 | 16 | screenReflection | X strength (0 disables), Y longest ray and Z thickness in world units, W roughness where screen reflections end |
| 1824 | 16 | screenDepth | XY view depth `w = y / (z - x)` of the camera depth, Z 1 for perspective, W noise phase |
| 1840 | 16 | indirectLight | X 1 when the draw reads the [screen-space indirect light](#screen-space-indirect-light); YZW reserved zero |
| 1856 | 16 | atmosphereSun | XYZ unit direction toward the sun along its true arc |
| 1872 | 16 | atmosphereSunColor | RGB the sun's light at the viewer through the air (sky-view units): its disc, aureole and the cirrus's light |
| 1888 | 16 | atmosphereMoon | XYZ the physical sky's moon direction, W radiance of its lit disc (0: none) |
| 1904 | 16 | atmosphereNight | X cosine of the moon's angular radius, Y the stars' brightness, Z the starry sky's turn (radians), W the aurora's brightness |
| 1920 | 16 | cloudShadow | The [clouds' shadow map](sky-and-atmosphere.md#clouds) on outdoor surfaces: X its extent (0: none) and YZ its centre in world units, W the shadow's strength (the sun's share through the weather's clouds) |
| 1936 | 16 | atmosphereEffects | X the rainbow (0..1), Y how far the cloud deck closes the low sky, Z the grey of an overcast sky without drawn clouds, W the cirrus cover |
| 1952 | 16 | atmosphereAir | RGB the air's optical depth straight up (the stars' extinction toward the horizon), W the morning mist veiling the sun |
| 1968 | 16 | atmosphereDrift | XY the cirrus's drift (km, wrapping every `kCirrusTile`), Z the sky's clock (seconds, wrapping every `kSkyClockPeriod`: the aurora's waving and the stars' twinkle), W 1 while the clouds' image holds clouds |
| 1984 | 16 | atmosphereFlash | XYZ the unit direction of a lightning strike's glow on the clouds, W its radiance (sky-view units, 0: none) |

The extra interpolators carry raw legacy light RGBA, distance color-clip
level and smooth world-space shading normal alongside diffuse/specular, UVs,
fog and the receiver position. In environment mode, and always for native
materials, the diffuse interpolator instead carries raw vertex-local RGBA (zero
in pixel-local mode); diffuse is reconstructed in the fragment program. With
this reuse the interface is thirteen vectors (`world_interface.glsl`),
including the separate centroid and pixel-centre UV pairs (with the position,
the sixteen-output budget kept from the former Direct3D 10.0 target).
Cascade light-space positions are computed per fragment from the receiver
position. The mode is uniform per draw.
Both static and skinned vertex programs provide the same fragment interface.
For Priston materials, the overflow channel called specular is not a microfacet
BRDF. Native PBR/unlit draws reuse its three components plus the color-clip
interpolator for tangent XYZW; the draw-uniform shading model selects this
interpretation without adding an interpolator.

### Pixel and vertex local-light modes

WorldPass sets the quality flag from the `PointLighting` graphics setting on
every submission ([graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx)): `vertex` selects 0 and
`pixel` (the default) selects 1, so a change applies on the next frame. Direct backend callers
control the flag themselves; zero-initialized constants retain vertex mode.

For each selected light, at surface position P:

```text
attenuation_i = max(1 - dot(P - lightXYZ_i, P - lightXYZ_i) * inverseRangeSquared_i, 0)
incidence_i   = max(dot(surfaceNormal, normalize(lightXYZ_i - P)), 0)
                # pixel-mode authored lamps; otherwise 1
visibility_i  = eligible pixel-mode atlas shadow, otherwise 1
local_i       = colorRGBA_i * attenuation_i * incidence_i * visibility_i
localRGBA     = sum(local_i)
baseRGBA      = authoredOrBoneLightRGBA + colorAdjustment
baseRGBA.rgb *= SkyAmbient(normal) + environmentSunlight.rgb * sunIncidence * sunVisibility
               # only when environmentAmbient.w > 0.5; alpha is unchanged
L             = baseRGBA + localRGBA
diffuseRGBA   = clamp(L / 255, 0, 1)
overflowRGB   = clamp((L.rgb - 256) / 255, 0, 1)
clipLevel     = clamp(floor(max(clipW - clipStart, 0) * clipRate), 0, 255) / 256
diffuseRGBA  *= 1 - clipLevel
overflowRGB   = lerp(overflowRGB, colorClipTarget.rgb, clipLevel)
```

clipLevel is zero when disabled; its upper limit is 255/256,
matching the legacy ShiftLight bound. Pixel mode interpolates the raw
authored/bone light and clip level, then evaluates local lights at the
interpolated world position before the same split. Vertex mode performs the
sum/split before interpolation when environment lighting is disabled. The
environment path interpolates base light and (in vertex-local mode) local RGBA
separately, applies the per-pixel sun/sky multiplier, then sums and splits.
Without environment lighting and with zero selected lights, the pixel shader
uses the existing interpolated diffuse/overflow instead of recomputing them.
With selected pixel lights it reconstructs light from interpolated raw channels
even where the local contribution is zero. This distinguishes the no-light
vertex clamp order from the per-fragment local-light path.

Texture operations execute in stage order, clamping RGB after each operation;
alpha always modulates. The overflow channel is then added with saturation.
Outside environment mode directional visibility scales RGB; alpha below alphaRef is discarded, and fog
interpolates RGB toward fogColor. Dynamic alpha therefore still affects cutouts.
Pixel-mode authored lamps use the same smooth, camera-facing shading
normal as sunlight (geometric fallback for missing normals). The CPU carries
their provenance in pointLightParameters.z independently of atlas residency:
an over-budget lamp still cannot illuminate the back of a thin surface. This
cosine also applies in interiors; it is not gated by the outdoor sky palette.
It does not affect untyped effects/player fill or vertex-local mode. Those retain
the authored distance-only behavior. Object-only lights are not submitted for
static stage receivers; their baked vertex contribution is left unchanged.
The local-light fragment functions (`point_shadow.glsl`) evaluate receiver derivatives
and geometric/smooth normal normalization only when the draw has an authored
lamp mask or a nonzero atlas slot bound. The branch uses uniform constants,
not per-fragment attenuation, so derivatives are defined for the whole quad.
Distance-only, unshadowed effects need neither normal; attenuation, light
selection, signed colors and the final clamp order remain identical. This
eliminates unnecessary arithmetic in source; actual GPU benefit depends on
compiler scheduling and must be measured with identical pixels and workloads.
Eligible emitters apply their own shadow visibility before the local sum.
Outdoors, directional
visibility affects only the direct-sun part of base light, not the diffuse sky,
local lights or texture stages that select/add their own color. Without an
environment frame the compatibility path scales combined material RGB by
directional visibility, including local light.
Those compatibility choices are not an energy-conserving PBR light model.

### Outdoor time-of-day and weather lighting

`app/WorldPresentation.cpp` owns the presentation policy and publishes an
`EnvironmentLightingFrame` by value through RenderDevice. The policy in
`presentation/environment/EnvironmentLighting.h` consumes
`GetInterpolatedGameTimeOfDayMinutes()`, WeatherMode, WeatherSwitch and DarkLevel;
it never advances or changes the world clock. The shared constants in
`game/world/GameTime.h` are consumed by both the server/gameplay and presentation:
800 milliseconds per game minute, dawn at 04:00, glow at 22:00 and darkness at
23:00. A game day is 1,152,000 ms (19.2 real minutes); presentation does not define
a different day length or a symmetric 04:00..20:00 solar day.

The main-server `smTRANSCODE_CONNECTED.LParam` initializes dwGameWorldTime via
integer division by GAME_WORLDTIME_MIN. The existing WM_TIMER path maintains
the synchronized client minute between messages; the CHECK_NETSTATE reply's
SParam corrects drift greater than ten game minutes. Accepted corrections
immediately rebuild hour/minute and reset the interpolation timestamp. The
optional debug offset is interpreted as signed int32 before positive modulo
1440. Rendering interpolates at most 0.999 of that current minute; it cannot
advance a separate clock or cross an hour/night boundary ahead of the maintained
clock. One sample per world frame feeds colors, solar direction and shadow
eligibility. See [client clock ownership](../networking/client-netplay.md#world-clock-ownership).

Outdoor means a valid current StageField whose State is not DUNGEON, ROOM or
ACTION. Indoor fields retain authored lighting, not the outdoor palette. The
clear-sky BackImageCode index is 0 for 04:00..22:00, 1 for 22:00..23:00 and 2
otherwise. GAME_HOUR_NIGHT remains the 24-hour boundary, not a later night-start
rule. Weather and special sky overrides retain their own selection policies.

HoSky owns the authored base-light parameters; its sky file and the physical
sky of open fields are described in [sky and atmosphere](sky-and-atmosphere.md).
In ordinary outdoor skies,
`UpdateSkyLighting` samples `presentation/environment/SkyLighting.h` once per
four simulation ticks. RGB offsets and darkness interpolate **together**, over
ten synchronized game minutes (8 seconds at the server rate), using smoothstep.
The initial sample adopts the current sky immediately. A changed sky code or
authored target starts from the current floating-point sample; repeated samples
at a frozen game time cannot advance the blend. Midnight wraps the elapsed
interval; a small backward clock correction clamps to the start. Long unchanged
day periods stay at the target, rather than restarting after twelve hours.

During darkening, the target darkness D1 is raised only as necessary to satisfy
`D1 >= D0 + targetColor[c] - sourceColor[c]` for every channel. This preserves
authored color offsets while ensuring that `color[c] - darkness` cannot grow
brighter during the transition. For the standard day/glow sky values (day
D=1, RGB=0,0,-10; glow D=24, RGB=28,0,-30), the effective glow darkness is 29.
Night D=145, RGB=-50,0,10 remains unchanged. Globals are rounded to integers
after evaluating the shared float blend. HoSky's LightDelay does not defer
color separately in this path. Sky texture/fog fades retain their existing
animation counters. For the cloud/rain dome (`FIELD_BACKIMAGE_RAIN`, weather
mode 1/2), lighting instead resolves the current map's `BackImageCode[SkyPeriod]`
through HoSky's shared code-to-profile mapping. Rain's visual dome profile has
`LightDark=1` in the bundled sky file; it is not a night-lighting target.
Thus entering/leaving rain retains the current day/glow/night lighting blend
and night-lamp intensity instead of restarting at daylight darkness. The
environment resolver applies cloud/rain transmission and tint separately.
The opt-in gameplay `weather-lighting` test parses the actual sky configuration
through `HoSky::Create` and checks clear/cloud/rain night, dawn while the rain
dome remains selected, and interior/special-sky exclusions. It exercises profile
selection and darkness, not a rendered gameplay scene or precipitation timing.
Changing dome textures does not itself change the lighting-profile identity.
Debug skies, interiors and nonstandard overrides use the authored fallback;
leaving that fallback reinitializes the outdoor blend. DarkLevel_Fix is still
applied afterward in debug mode. Sky selection, fog and precipitation retain
their existing owners and authored settings.

Outdoors the light is photometric, ported from Etervale's light model
(`PristonPhotometry`, `PristonDayNightCycle`): the sun, the moon and the sky in
lux, shown through a camera exposure, with the map's authored vertex light as
the art's tint. The sun direction comes from `ResolveEnvironmentDirection`,
shared with actor base lighting and shadow projections: 04:00 dawn, 12:00 solar
noon, 23:00 sunset. Morning and afternoon each cover half the solar arc but have
different durations. The normalized direction uses (cos(phase*pi),
sin(phase*pi), 0.35), then raises Y to at least 0.42 while preserving azimuth
and unit length. The float direction is never quantized through the legacy
fixed-point light vector before shadow projection; only the actor compatibility
light gets that conversion. At night the moon follows the night arc, phase
`(N-1380)/300` for a night minute N (plus 1440 below 240), vector
`(-cos(phase*pi), sin(phase*pi), 0.35)` with the same normalization and minimum,
west to east over 23:00..04:00, continuously across midnight and at the shared
endpoints.

The weather's weights come from `WeatherPresentation`
([sky and atmosphere](sky-and-atmosphere.md#clouds)): cloud 0..1, rain the
cycle's density 0..1, a break in the clouds passing the sun (`SunBreak`) and the
lightning's flash, eased by steady-clock real time, not frame count or
accelerated game time; the first sample adopts the current weather; with
WeatherSwitch disabled they ease to clear. The resolver clamps finite weights to
[0,1], substitutes zero for nonfinite weights and ensures cloud >= rain. A break
lets through at least `kSunBreakLight` (70%) of the direct beam; a flash adds
`kFlashShare` (1.0) of the horizontal illuminance as sky light of
`kFlashColor` (0.82, 0.88, 1), computed after the exposure, so the scene
brightens instead of the exposure following it.

#### Daylight model

`ResolveEnvironmentLighting` (`presentation/environment/EnvironmentLighting.h`)
evaluates `ResolvePhotometricDaylight`
(`presentation/environment/PhotometricDaylight.h`; its constants and formulas,
shared with the renderer, are `render/shared/Photometry.h`) for the sun's true
elevation `e` (below the horizon at night) and the shading direction's
incidence:

```text
airMass   = 1 / (sin e + 0.50572 (e_deg + 6.07995)^-1.6364)      (Kasten and Young)
sun       = 120000 lux * exp(-0.25 airMass) * clamp(e_deg + 0.5, 0, 1)
sky       = 1200 + 20000 sin(e)^0.8 lux, below the horizon 1200 exp(e_deg / 1.6)
keys      = Etervale's sun and ambient colour keys at the same position of its
            05:30..18:45 day (KeyHour), 00:00 to 24:00
sunHue    = keys.sun * exp(-(0.04, 0.09, 0.20) (airMass - 1)), unit luminance
skyHue    = lerp(hue(keys.ambient), hue(0.78, 0.9, 1.2), 0.6 clamp(e_deg/30) clamp((e_deg+4)/10))
moon      = lum(level(keys.sun)) * 0.5 * clamp(-(e_deg + 2) / 6, 0, 1)
night sky = level(keys.ambient) * 0.5                             level(c) = 10 lux * c^1.4
transmit  = (1 - 0.75 cloud) (1 - 0.68 rain) (1 - rain)
skyLux    = max(skyHue * (sky (1 - cloud) + 0.35 cloud (sun sin e + sky)), night sky)
direct    = (sun > moon ? sunHue * sun : moonHue * moon) * transmit
E_h       = lum(direct) * toSun.y + lum(skyLux)
EV100     = clamp(log2(E_h * 100 / 250), -4, 17)                 (incident meter, C = 250)
comp      = EV100 >= 15 ? 0.5 : 0.5 - 1.9 (1 - exp(-(15 - EV100) / 6))
radiancePerLux = (pi 0.4 / 2^EV100) 2^comp / pi
ambient   = skyLux * radiancePerLux,  sunlight = direct * radiancePerLux
```

A white horizontal surface under the metered light shows `2^comp`: half a
stop above one by day (the original textures are dark), dimmed toward 1.9
stops below as the light falls, so a low sun reads as evening and the night
stays dark instead of adapting to the day's level. A low sun passes through more
air: it reddens and weakens while the sky's share grows, and the shade under a
high sun reads blue against it. The moon rises as the sun sinks from 2 to 8
degrees below the horizon. A slightly hazy sky (Linke turbidity about 3); an
overcast sky diffuses 35% of the clear day's light and rain leaves no direct
light. In the crowd benchmark's Ricarten view (GTX 1050 Ti, PBR Neutral) the
frame matches Etervale at the same hours: mean, 10th and 90th percentile of the
image's luma 29/3/63 against 28/2/66 at night, 64/13/138 against 66/19/130 at a
low morning sun.

Lamps take the same scale (`lampRadiance`, `effectRadiance`): a classic lamp's
level `c` (byte / 255) gives `10 c^1.4` lux; a stage lamp (one with authored
incidence) twice that at 150 world units, by the inverse square of the distance
held inside 45 units and windowed to its range by `(1 - (d/r)^4)^2`; an effect
light (spells, hits) keeps its radial `1 - d^2/r^2` with at least 12% of the
horizontal daylight, so it still reads at noon (`PointLightContribution` in
`stage_constants.glsl`). The level `c^1.4` (signed, per channel) is computed once per light on the CPU
(`Photometry::PointLightLevel`) and travels with the batch's lights (`pointLightLevel`) and the cluster table; the
night crowd benchmark (Ricarten, 30 actors, 200% scale) measured 0.24 ms of the world pass for it per pixel. Photometric lamps carry their radiance already
(`PhotometricLampScale` at the scene exposure). The frame's ground albedo (0.2)
is in `environmentSunlight.w`, its exposure and EV100 feed the
[automatic exposure](filter-effects.md#automatic-exposure), and `colorBase`
holds the environment's share of the colour adjustment (`-DarkLevel +
BackColor`), which outdoor receivers subtract so that only gameplay tints
remain.

Classic surfaces outdoors (`ShadeClassicPhotometric` in `stage.frag`) compose
their texture stages over their authored vertex light as the original renderer
did, which gives the albedo in display terms, then light it linearly:

```text
albedo   = sRGBDecode(stages(texture, saturate(authored)))      (a character: white times its floor's light)
radiance = albedo * (SkyAmbient(n) * ao + sunlight * visibility * n.l + lamps)
           + albedo * (colorAdjustment - colorBase) / 255         (gameplay tints)
```

The authored light already holds the surroundings' occlusion and bounce, so
the sky is the analytic hemisphere (`SkyAmbient`): an upward surface takes the
sky, a downward one the ground, which reflects sky and sun
(`albedo * (ambient + sunlight * toSun.y)`), and the rest the cosine-weighted
mix `ambient (1 + n.y)/2 + ground (1 - n.y)/2`. A character (computed vertex
light) has no authored light: its tint is the linear authored light of the floor
under it (Etervale's `PristonStageLightField`) and its ambient takes the local
probe's light of the world around it (`PbrIrradiance`). Like the original there
is no specular lobe; the shine layers add to the albedo and follow the light.
Distance fog and the colour clip blend in linear light; the result is written
as linear light to the HDR scene.

The stages and the alpha test come before the light: the screen derivatives
of the position (the shading normal, the shadow receiver's plane and the lamps'
incidence) are taken first, then a cutout's rejected texel discards inside the
sun's shadow term right after them, so alpha-tested foliage pays neither the
cascade filter, the ambient occlusion's taps (`ResolveSceneOcclusion` fetches
them once, after the rejection) nor the lamp loop for its transparent texels.
The lamps take those derivatives as arguments (`EvaluateShadowedPointLights`
with `worldDx`, `worldDy`), since derivatives after a discard are undefined;
the physically based path samples its emission stage with the other stages,
before the shadow term.

Distance fog outdoors takes the colour of the sky behind the surface
(`SceneFogRadiance` in `pbr.glsl`): with a valid backdrop probe and outdoor
light, the probe is read along the view ray at half its specular mips, the
ray's elevation halved and limited to tangents -0.03..0.3 (the horizon band
where the domes paint their haze, so a tall distant structure takes the sky
close behind its base), plus the forward scattering of the sun or moon,
`sunlight * 0.2 * HG(g = 0.7)` (Schlick's approximation of Henyey-Greenstein).
Distant buildings blend into the horizon behind them and glow toward a low sun.
Without a probe or outdoor light, and for overlay and shadow-mask batches, the
classic fog colour stays.

`EnvironmentLightingFrame::sunlight/toSun` and the matching GPU constant names
hold the **dominant directional light**, sun by day or moon by night; one
directional light reuses the same three shadow cascades. Outdoors,
WorldPresentation sets the directional shadow strength to
`DirectionalShadowOpacity(environment)` and requests shadows when it exceeds
0.001, regardless of SkyPeriod; interiors retain authored lighting. Receivers
take `ambient + directional * visibility`, so a fully shadowed surface loses
the directional share of its light:

```text
share   = max over RGB of directional / (ambient + directional)  (channels with directional > 0)
t       = clamp((share - 0.045) / (0.08 - 0.045), 0, 1)
opacity = t*t*(3-2*t)
```

A clear noon and clear moonlight give opacity 1; full rain leaves no direct
light, opacity 0, no cascade is updated and receivers take the unshadowed path.
Partial weather and the dawn/dusk and moon handoffs fade through the range
instead of switching. `shadowParameters.x` carries this opacity. Environment
receivers return the cascade result unchanged when the opacity is 1 and
otherwise `lerp(uncovered, shadowed, opacity)`, where uncovered is the
incidence term (1 for PBR, which applies incidence in its BRDF). Legacy
receivers without environment lighting keep applying `shadowParameters.x` as
blend strength at their call site. When maps are unavailable, direct light
still uses smooth incidence with visibility one. No hidden renderer clock or
ptReg.rgx keys exist for this policy.

`environment-lighting` checks the hues of dawn, dusk, noon and night, the
air mass and the sun and sky curves, that a white horizontal surface shows the
day's key at noon and is dimmed at night, the lamp and effect scales, that the
late day never brightens again, the continuity of the level over the whole
cycle and the weather; `vulkan-shadow-receivers` and `environment-probe-render`
check the linear shading, lamps, fog and night offsets on the GPU.

WorldPass copies environment constants into each immutable world snapshot;
changing the caller's frame later does not recolor queued draws. Backdrop actor
draws opt out. BeginFrame, Shutdown and CompleteWorld reset the active frame;
CompleteWorld replays captured world lighting before clearing it for effects
and UI/hover portraits. Additive/AdditiveColor and Shadow/InverseShadow batches
disable the environmental base multiplier and keep the classic display-referred
path. The shared material policy restores the enable flag from source
constants for every subsequent batch. Projected particles and screen UI use
different shaders and do not consume this frame.

### Unlit world surfaces

A native unlit material drawn as a world surface (`environmentToSun.w`) takes
its `COLOR_0` (linear per glTF) times the lightmap as baked light. Outdoors it
is the albedo's tint and the photometric light lights it, as on a classic
stage:

```text
authored = saturate((legacyLight.rgb - colorAdjustment.rgb) / 255) * lightmap
light    = authored * (SkyAmbient(N) * ao + sunlight * saturate(dot(N, toSun)) * shadow)
         + (colorAdjustment - colorBase) / 255 + lamps
radiance = albedo * light + emission
```

Indoors it keeps the classic display-referred order, the night offset applied
in display terms:

```text
light    = (sRGB(authored) * 255 + colorAdjustment.rgb) * ao + lamps
display  = sRGB(sRGBDecode(sRGB(albedo) * saturate(light / 255)) + emission)
```

`N` includes the normal map. Applying the darkness offset in linear light and
encoding afterwards darkened white vertices by about 31% instead of the classic
57% for a night offset of 145; the display-domain order reproduces the classic
result indoors. Emission adds linear light and is not clamped, so it can
exceed white for bloom. Backdrops and additive or shadow-mask batches clear the
flag and remain plain unlit. The `environment-probe-render` test checks the
indoor night offset, and outdoors that the sky's light lights the content
linearly, the environment's colour base leaves it unchanged, a gameplay tint
adds `albedo * tint / 255`, emission adds unscaled and the sun adds its share,
with the backdrop untouched. Authoring rules are in the
[GLB guide](glb-authoring.md#7-how-unlit-world-surfaces-are-lit).

Metallic/roughness world surfaces take the authored light and a colour offset
in display terms, then light the result linearly:

```text
base.rgb = albedo * sRGBDecode(saturate(sRGB(authored) + offset / 255))
```

where the offset is the whole `colorAdjustment` indoors and only the gameplay
tints outdoors. Without an offset this is exactly `albedo * COLOR_0`.
`environment-probe-render` checks that an indoor night frame equals the day
frame's linear colour scaled by `sRGBDecode(1 - 110/255)` and that outdoors the
environment's offset leaves the surface unchanged.

### Wind, water and leaf transmission

Classic material scripts move vertices (`wind_z1:`, `wind_z2:`, `wind_x1:`,
`wind_x2:`, `water:`; see the [ASE script table](ase-to-smd-conversion.md)).
The original CPU renderer applied them in `ProjectedGeometry` only; the modern
renderer carries the code in `MaterialDescriptor::displacement` (legacy
`WindMeshBottom` or the asset's `displacementEffect`, never with a blink-colour
script) and displaces on the GPU (`SurfaceDisplacement` in
`stage_constants.glsl`) in the world, shadow, camera-depth and point-shadow
vertex programs alike, so shadows, occlusion and motion vectors follow the
moving geometry.

- Wind sways the whole material along its axis as the original did, about a
  tenth of the original 8 (`_1`) or 32 (`_2`) unit reach: a slow sway (2.7 s)
  and a faster one (1.1 s) whose phase travels across the world in waves 1,200
  units long, so neighbouring trees do not move in lockstep, plus a 2.4 Hz
  flutter across the canopy. The original's constant offset of most of the
  reach is not reproduced: leaves stay where they were modelled.
- Water wobbles each vertex horizontally exactly as the original did:
  `x += 16 sin(2 pi (x/4 + t/8.192 s))`, and z alike.

The render clock is the frame's first draw's `renderTime`, wrapped to 65.536 s
(`kSurfaceClockPeriodMilliseconds`, which every frequency divides) and carried
with the previous frame's in `surfaceMotion.zw`; the camera depth's motion pass
displaces the previous position with the previous clock. Batch bounds grow by
`MaterialDisplacementReach` (1.5, 6 or 23 units), displaced batches are
time-variant for cached point shadows, and depth replays do not merge batches
with different scripts.

Thin foliage. A thin two-sided cut-out (alpha-tested, or a native Mask
material, with no face culling and an occluding blend: leaves, grass, cloth,
hair cards; `surfaceMotion.y` = `kLeafTransmission` 0.45, set by
`ConfigureSurfaceMotion`, `ThinSheet()` in the shaders) stands for a volume of
foliage. Each light reaches it by the card's orientation to that light,
whichever face the camera sees (`ThinSheetIncidence`):

```text
incidence = mix(|n.l|, 1, kThinSheetWrap)        kThinSheetWrap = 0.5
sun       = incidence + 0.45 * 0.65 * f^4         f = max(dot(-v, l), 0)
```

`v` is the direction toward the viewer: the second term is the forward
scattering toward a viewer looking into the sun through the leaves
(`LeafTransmission`). The sun's share is multiplied by the shadow map's
visibility at the leaf without incidence, so only leaves the sun reaches
through the canopy glow; authored lamps take the same incidence. The shading
normal of other surfaces faces the camera (`SurfaceShadingNormal`): on a card
that would make a light behind the visible face unlit and, as the card swayed
through edge-on to the camera or the camera moved, flip it between lit and
unlit, flickering across a canopy. Physically based thin cut-outs orient the
normal toward each light for their BRDF instead. Opaque two-sided surfaces
(walls) keep the camera-facing normal, so a lamp behind a wall does not light
its visible face. The cut-out itself stays opaque: alpha testing, depth and
blending are unchanged. `environment-probe-render` checks that a leaf seen from
its unlit side takes at least the light of its lit side, that a lamp behind a
leaf lights it like one in front while an opaque panel stays dark behind, that
a front-lit leaf gains no forward scattering, and that wind and water scripts
change the image between two render times while a material without a script
stays byte-identical.

### Image-based ambient (environment probe)

Physically based materials receive their ambient light from the backdrop the
game draws: the sky domes and distant scenery submitted as backdrop models
(`DrawMesh(..., backdrop = true)`, for example HoSky's `DrawModel`). Priston
materials keep their authored vertex lighting, so classic content is unchanged.

Capture. Every backdrop draw is captured a second time into a dedicated
`WorldFrameResources` (`environmentResources_`) that replay flushes do not clear.
At EndFrame, after the shadow fallbacks and before composition,
`ModernRenderSystem::UpdateEnvironmentProbe` redraws them into a 128x128 sRGB
capture cube, one face at a time, each around its own snapshot's camera
position. `BuildCubeFaceViewProjection` (render/shared/EnvironmentProbe) builds a
90 degree face frustum in the renderer's left-handed row-vector convention.
Vulkan (with its flipped viewport) stores faces top-down as the rasterizer
writes them, which is the order the cube is sampled in, so faces need no flip
or winding change. Each face is first cleared to the frame's fog
color, which fills the lower hemisphere where no backdrop draws. The probe
saves and restores the viewport and scissor; the capture has no depth buffer,
so backdrops draw in submission order as on screen.

Cadence. Two probes alternate: materials sample one while the other recaptures
one face per frame, then filters one level per frame
(`VulkanEnvironmentProbe::FilterStep`: the capture's mips and the first specular
level, each further level, then the irradiance), then they swap, so the sky's
animation and lighting reach reflections within thirteen frames. Filtering the
whole probe on the sixth frame made a 0.30 ms peak every sixth frame (p95 and
p99, Ricarten at noon with a backdrop, GTX 1050 Ti); in steps the peak is
0.14 ms and the mean 0.043 ms instead of 0.079. Starting a refresh at most every
quarter of a second would have saved about 0.03 ms more at 130 frames a second,
but the probe's phase would follow the wall clock instead of the frames, and
was not taken. A new backdrop (another identity: its batch count,
skinning and base textures, `EnvironmentSignature`), the first capture and a
renderer whose second probe failed to allocate capture all six faces and filter
at once into the probe in use.

Filtering (`environment.frag`, drawn with `fullscreen.vert`).
The capture's mip chain is generated in linear light through its sRGB view.
The specular cube (RGBA16F, 128x128, six mips) holds GGX-prefiltered radiance
for perceptual roughness mip/5, with 64 importance samples per texel that read
the capture mip matching each sample's solid angle. Mip 0 is the unfiltered
capture. The irradiance cube (RGBA16F, 16x16) holds the cosine-weighted mean
radiance (irradiance/pi) from 256 samples. Its alpha is the backdrop's mean
luminance, the average of the capture's six 1x1 face mips. The split-sum
environment BRDF (RGBA16F, 64x64) is computed once on the CPU for the renderer's
GGX distribution and height-correlated Smith visibility; its blue channel is the
directional albedo of the sheen lobe (material layers, see
[materials](materials-and-blend-modes.md)).

Shading (`PbrAmbient` in the PBR shaders). With `environmentProbe.x` set:

```text
scale = luma(environmentAmbient.rgb) / max(irradiance.a, 0.02)
s     = min(scale, 1)
F90   = max(1 - roughness, F0)
F     = F0 + (F90 - F0) * (1 - N.V)^5
(A,B) = brdf(N.V, roughness)
reflected = s * specular(reflect(-V, N), roughness * 5) + (scale - s) * irradiance(N)
ambient = (scale * irradiance(N) * base * (1 - metallic) * (1 - F)
           + reflected * (F0 * A + F90 * B)) * occlusion
```

Reflections take the captured sky at most at its own level (`s`): when the
ambient asks for more light than the capture holds (a dark night dome with a
brighter horizon band), the remainder reflects as a uniform sky instead of
amplifying the band. The grazing reflectance `F90 = max(1 - roughness, F0)` keeps
rough surfaces from turning mirror-bright at their silhouette; direct lights use
the same `F90` in `PbrBrdfLobes` for the specular and the diffuse `(1 - F)`.

The scale keeps the time-of-day ambient level: the backdrop contributes
direction, color and reflections, while the lighting keys keep deciding how
bright the ambient is, including night darkness. Without a probe (interiors,
login screens, the first frame, or failed probe allocation) the uniform
approximation remains:
`environmentAmbient * (base * (1 - metallic) * (1 - F0) + F0 * (1 - 0.5 * roughness))`.
The probe captured at EndFrame is used from the next frame; its validity is
written into each non-backdrop draw's constants at submission. Inside the local
probe's box, its roughest level replaces `scale * irradiance(N)` (or the uniform
ambient) and its prefiltered specular replaces the backdrop's, each by its
coverage (see [local reflection probe](#local-reflection-probe)).

Source bindings 12 (specular), 13 (irradiance) and 14 (BRDF), each with the
probe's trilinear clamp sampler (Vulkan cube sampling is seamless). With the
local probe (15), the scene occlusion (16), the screen reflections' inputs (17,
18) and the light-cluster buffer (19 as words, 20 as four-word texels) the stage
program uses 21 texture bindings (descriptor bindings 8-28). Probe resources are optional: when their allocation or shader compilation
fails the renderer logs once and keeps the sky ambient (`SkyAmbient`).

The `environment-probe` test checks the face matrices against the sampling
convention, half-float conversion and the BRDF table's
energy bounds. `environment-probe-render` draws a backdrop sphere whose color
encodes its direction and checks, on Vulkan, that mirrors facing +Y, +X
and +Z reflect the predicted directions, that a rough surface follows the
irradiance around its normal, and that the frame before the first capture uses
the sky ambient. It also checks the directional sky ambient (upward, wall and
downward baked surfaces, the ground's reflection of the sun) and the sky fog
(classic colour without outdoor light, the sky behind along +X and +Z, the
horizon band when looking down, the sun's forward scattering).

### Screen-space ambient occlusion and contact shadows

World surfaces are darkened where nearby geometry hides the sky (ground-truth
ambient occlusion, GTAO) and where a short ray toward the sun hits geometry
that the shadow maps are too coarse to resolve (contact shadows). Both come
from the frame's camera depth (`passes/CameraDepthPass.cpp`,
`render/shared/AmbientOcclusion.{h,cpp}`, `ModernCameraDepth` and
`ModernAmbientOcclusion` (the `Vulkan*` classes), shaders `ambient_occlusion.frag`,
`ambient_occlusion_filter.frag` and `occlusion_receiver.glsl`). The same depth
pass writes the motion vectors of temporal antialiasing and motion blur (see
[temporal antialiasing](filter-effects.md#temporal-antialiasing-and-motion-blur)).

Activation. The renderer creates the two programs while the `AmbientOcclusion`
or `ContactShadows` graphics setting is on ([graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx))
and releases them when both are turned off; a change applies on the next frame. A frame is a screen-space frame when
the occlusion, temporal, motion blur or volumetric light programs exist and the
scene target holds linear HDR light. The first world draw of the frame (stage, or
non-backdrop actor) names the frame camera: its `worldViewProjection` and
`cameraPosition` (`TagFrameView`). A draw is tagged (`ambientOcclusion.x = 1`
in its captured constants) when it has the same camera position and
`SameCameraView` accepts its matrix: compared relative to the camera, every
column within half a percent of its largest element. The stage passes the
legacy rotation matrix while actors build the angle-based camera, so the two
views agree only up to fixed-point rounding; portraits, the zoom map and other
cameras differ by far more. Backdrops and draws after `CompleteWorld` (effects,
portraits) are never tagged. During a screen-space frame the stage and actor
shadow casters are captured even when no shadow is active, because the pass
draws them.

Camera depth. In `CompleteWorld`, recorded beside the local atlas and the
cascades (the caster arena is released once all of them replayed it; see
[parallel recording](../architecture/render-pipeline.md#frame-state-and-completion-conditions)),
the camera depth pass (`PlanCameraDepth`, `RecordCameraDepth`) binds the single-sample
32-bit float depth target of the scene size (with the RG16F motion target in a
frame that needs motion) and replays every captured caster through the camera
matrix with the view's level of detail (`DrawShadowCasters`,
`ShadowCascadeReplay::viewLod`). This is the shadow caster set: depth-writing
batches except shadow masks, alpha-tested cutouts at the shadow reference.
Unlike the cascades, which cast from both faces, the camera view culls each
range as the color pass does: `ShadowCascadeReplay::cameraView` keeps batches of
different `CullMode` in separate ranges and `BeginShadowPass(context, motion, true)` binds
back-face culling per range, without the casters' depth bias. Open single-sided
geometry seen from behind (a Ricarten spire seen from below) therefore stays out
of the depth, where it would cover sky with a surface that reflections, the
volumetric march and the temporal resolve would trust. The
draws are counted as `depthPrepassDraws`, not `shadowDraws`, under the GPU
`cameraDepth` scope. The pass only prepares the occlusion constants:
`ResolveAmbientOcclusion` evaluates and filters them after the point and
directional shadow passes (GPU `ambientOcclusion` scope), so that a frame with
`RayTracing` can trace against the ray scene those passes built.

Occlusion (`ambient_occlusion.frag`, half resolution, RGBA16F). Each texel
evaluates one full-resolution pixel of its 2x2 block (alternating diagonally),
reconstructs camera-relative positions through the inverse of the camera matrix
translated to the camera (`BuildAmbientOcclusionConstants`, precise far from the
world origin), and takes its
normal from the closer depth neighbour on each axis. GTAO (Jimenez et al. 2016,
after XeGTAO) integrates two perpendicular slices with six steps per side over
a 24-unit radius, at most 12% of the target height on screen, with XeGTAO's
distance falloff and cosine-weighted arc integral. Slice directions are taken
from eight vectors on the texel lattice ((1,0), (5,1), (5,2), (3,2), (1,1),
(2,3), (2,5), (1,5) and their quarter turns), and samples sit at whole
multiples of them, so every sample lies exactly on its slice line: rounding
cannot push a plane's own samples above its tangent, and flat ground stays
exactly unoccluded. The direction (one of eight) and the step offset follow
two ordered 4x4 ranks. The pass writes the unclamped slice average.

Reconstruction. A perspective's homogeneous w depends on the depth alone, so
the inverse is applied without the x and y terms of its w (zero but for
rounding, 2e-10 in the test camera): `reconstruction` holds its columns, and a
depth d at device coordinates (x, y) unprojects to
(xyz0 + x xyz1 + y xyz2 + d xyz3) / (w0 d + w1), ten multiply-adds instead of
sixteen, with the whole matrix's precision (relative 1e-7 near the camera,
3e-6 at depth 0.995, against the projection inverted in double). The pass went
from 3.32 to 3.22 ms at 200% render scale (Ricarten, 30 actors, GTX 1050 Ti).
Reading the samples from a half-resolution copy of the even texels' depth
moved the image by 0.13 of 255 but cost 0.2 ms more: the copy took longer than
the camera depth's reads it spared.

Ray-traced occlusion. While the frame's ray scene is built (`RayTracing` on a
GPU with ray queries, see
[Vulkan backend](../architecture/vulkan-backend.md#ray-traced-sun-shadows-raytracing)),
`AmbientOcclusionRayFragment` (`ambient_occlusion.frag` with
`PRISTON_RAY_QUERY`) replaces the horizon search: from the same reconstructed
position and normal, offset by 0.2% of the camera distance plus 0.05 units,
four cosine-weighted rays per texel (a rotated spiral of the disc, rotated per
pixel and frame by the ranks) are traced through the shadow casters within
the 24-unit radius. A hit at distance t occludes with XeGTAO's falloff
(`saturate(t * mul + add)`: fully up to 0.385 of the radius, not at all at the
radius), and the visibility is one minus the mean; cutouts keep their alpha
test. Unlike the camera depth, the scene holds surfaces outside the view and
behind silhouettes (an overhang above the camera, the far side of a pillar).
`rayParameters.xyz` carries the camera relative to the scene's origin. The
traced pass writes sun visibility one: the stage's traced sun ray already
finds the contacts the march below looks for, so `resolvedContactShadows_`
stays off. The filter, power and fade below are shared.

Contact shadow. When a sun shadow frame is active and contact shadows are
enabled, the same pass marches eight steps over 5 units from the surface
(offset along its normal by 0.2% of the camera distance) toward the sun. The
first sample that lies behind the camera depth by more than 0.1% of the
distance and less than a 3-unit thickness occludes, weighted by how close the
hit is; the result fades out toward 900 units.

Filter (`ambient_occlusion_filter.frag`). A 5x5 box with half-weighted borders,
exactly one 4x4 period of the ranks, averages texels whose camera distance is
within 4% of the centre's, in two passes of five taps: the rows
(`AmbientOcclusionRowFilterFragment`, each texel keeping its own distance),
then the columns over them. On a surface the separable weights are the box's;
across depth edges each pass weighs against its own centre. It took the pass
from 3.23 to 3.08 ms at 200% (mean image difference 0.15 of 255). Averaging before the nonlinear steps matters: a
pixel's two slices scatter around the true visibility on both sides, and only
their average over all directions converges. The filter then applies XeGTAO's
final power 2.2 (floor 0.03) and fades occlusion out between 1500 and 2500
units. Texels without a surface keep visibility one.

The indirect light below is gathered, written and filtered only by the
`PRISTON_AO_INDIRECT` programs (`AmbientOcclusionIndirectFragment`,
`AmbientOcclusionIndirectFilterFragment` and the traced program), in frames
whose constants enable it; the others render the occlusion target alone. A
classic scene has no physically based receivers, and writing and filtering an
unused second RGBA16F target cost 0.54 ms of the 1.55 ms occlusion pass (Ricarten
noon, Ultra, GTX 1050 Ti). The horizon search itself is about 0.8 ms (half the
steps saved 0.39 ms), the contact-shadow march about 0.15 ms.

Receivers. `PopulateAmbientOcclusion` resolves each replayed draw's request:
x one, y ambient occlusion strength (one, zero with
`AmbientOcclusion=off`), z contact strength (one when this frame's
pass marched toward the sun), w the 4% distance tolerance.
`ConfigureShadowReceiver` clears the request for shadow masks and additive
batches. `SceneOcclusion` reads the four nearest filtered texels and weights
them bilinearly and by how well their distance matches the fragment's; a
fragment no texel describes, such as a translucent surface in front of the
camera depth, stays unoccluded. Ambient visibility then scales:

| Surface | Occluded term |
|---|---|
| Classic stage, no outdoor environment | The whole baked vertex light, before specular |
| Classic stage, outdoor environment | `environmentAmbient`; the sun term keeps the directional shadow |
| Unlit (baked) physically based world | The authored ambient part, as on classic stages |
| Metallic/roughness | The diffuse visibility with Jimenez's multiple-bounce fit, and the derived specular occlusion |

Display-referred light is scaled by `DisplayOcclusion` (the sRGB encoding of
the visibility), so occlusion is applied in linear light in every path. Sun
visibility multiplies `EvaluateDirectionalShadowCore`, and thus every receiver
of the directional shadow. Local lights are not occluded.

Early replay. A barrier before `CompleteWorld` replays part of the world
before this frame's pass. Those draws reuse the previous result when the
camera matrix is unchanged; otherwise they are not occluded, as the previous
texels would not align. EndFrame still renders the camera depth (motion only)
for the frame's temporal effects while the casters remain.

Temporal rotation. In a frame that temporal antialiasing accumulates,
`filterParameters.w` carries the jitter phase: the slice direction rotates by
one of the eight lattice directions and the step offset advances by the golden
ratio, so the history integrates eight times the directions of one frame.

Cost. Measured on a GTX 1050 Ti with the crowd benchmark (Ricarten, 8x MSAA):
the pass takes about 1.2 ms at 1920x1009 and 4.5 ms at 3840x2018, and the
receivers add about 0.5 ms and 1.9 ms of world time respectively.

Tests: `ambient-occlusion` checks the matrix inverse, the camera-relative
constants, the reconstruction against the projection inverted in double, and
the settings; `ambient-occlusion-render` (Vulkan, through the generic API)
draws a floor and a wall and checks that open floor is untouched, that both
sides of the crease darken, the crease to about the half sky (190 of 241,
within 10) and evenly along the wall (a filter without its column pass leaves
175), that the depth draws are counted apart from shadows and that an early
replay reuses the unchanged camera's result.

### Screen-space indirect light

The occlusion removes the part of the sky that nearby geometry hides; that
geometry reflects light of its own onto the surface. The occlusion pass
estimates it from the same horizons (horizon-based indirect lighting, Mayaux
2018): along each slice, a sample that raises a side's horizon covers the arc
between the old and the new horizon angle, and adds the light it shows in the
previous frame's resolved scene (the history screen reflections read, at the
sample's position reprojected through the previous camera) weighted by that
arc's share of the cosine-weighted visibility integral and the projected
normal's length, averaged over the slices. Arcs add up to at most the occluded
share, so a surface enclosed by a surface of radiance L receives L times
the occluded share of its hemisphere. A ray-traced frame keeps the traced
occlusion and runs the horizons for the light alone.

The pass writes the light (RGB) to a second half-resolution RGBA16F target;
the filter averages it with the occlusion's weights and fades it out with
the occlusion between 1500 and 2500 units. Receivers read it at binding 22
with the occlusion's bilateral weights (`gSceneIndirect`), and physically
based materials add it to their diffuse ambient after the occlusion, with the
base colour, `1 - metallic`, the Fresnel complement and the transmission's
complement of the diffuse ambient (`PbrAmbient`). Light already includes the
previous frame's indirect light, so it accumulates bounces.

Activation. `IndirectLight` (graphics setting, on in High and Ultra) with
`AmbientOcclusion`, in a frame where a tagged world draw has a
metallic/roughness batch (`NoteIndirectReceiver` at capture; classic and baked
worlds skip the work), while the previous resolved scene continues the view: the
conditions of screen reflections (the temporal history exists at the output
size and the camera moved less than the cut distance), which set
`indirectParameters.x` and `previousViewProjection` (relative to the current
camera) in `PlanCameraDepth`. `PopulateAmbientOcclusion` sets
`indirectLight.x` for tagged draws when this frame's pass evaluated it.

Cost on a GTX 1050 Ti at 1920x1009 (crowd benchmark, Ricarten, 30 actors):
evaluating the light for every texel raises the occlusion pass from 1.12 to
1.47 ms by day and from 1.15 to 1.49 ms at night (measured with the receiver
check bypassed). Ricarten's classic stage has no receiver, so there the pass
keeps its 1.11 ms with the setting on.

Limits: the 24-unit occlusion radius bounds the reach (contact bounce, not
room-scale light); only surfaces the camera depth shows emit, and a sample
outside the previous frame's image adds nothing; classic and baked materials
keep their authored light.

Tests: `environment-probe-render` draws a white matte floor, seen from above,
before a wall that emits red, with local probes off, and checks that with
`IndirectLight` the floor at the wall's foot turns red (181 to 220 in red,
fading out about 16 units from the wall) while the open floor and the floor
without the setting keep their ambient.

### Local reflection probe

The backdrop probe holds only the sky and distant scenery. Physically based
surfaces also reflect the world around the player from a local probe
(`passes/LocalProbePass.cpp`, a second and third `ModernEnvironmentProbe`
created with a capture depth buffer). It is captured above the player (the
shadow focus raised 40 units, else the camera) and recaptured when the player
moved 200 units or after 5 seconds, which follows time of day and weather. A
capture renders one cube face per frame into the probe not in use, from the
frame's stage snapshots and rigid non-backdrop actors (props; skinned
characters move and are left out), with occlusion, screen reflections, jitter
and the local probe itself disabled; after the sixth face the probe is
GGX-prefiltered and the two swap. The capture clears to zero: its alpha is
coverage, premultiplied and prefiltered with the color, so directions where
the probe saw only sky keep the backdrop probe. Only frames whose world view
called `RequestWorldViewEffects` capture or apply it.

`LocalReflection` in `pbr.glsl` intersects the reflected ray with the parallax
box (500 units to each side, from 60 units below the player to 400 above,
`localProbeMin` and `localProbeMax`) and reads the probe toward that point
(Lagarde and Zanuttini 2012); the result replaces the backdrop's specular
radiance by its coverage times a weight that fades over the box's outer 15%.
The `LocalProbes` graphics setting disables it.

Indirect diffuse light. The same probe lights the diffuse ambient of
metallic/roughness materials: `PbrAmbient` reads its roughest level
(GGX-prefiltered at roughness one, a broad lobe close to the cosine lobe of
irradiance) along the surface normal, box-projected like reflections, and
replaces the backdrop's irradiance (without it, the sky ambient) by its
coverage times the box weight. Both hold cosine-weighted mean radiance, so the
substitution keeps units. The probe holds the world around the player as it was
drawn (sun with its shadows, lamps, baked light), so this is one bounce of
indirect light: a white wall facing a sunlit red wall turns red, and a surface
under an overhang takes the overhang's light instead of the sky's. Captures
render with the local probe disabled, so the bounce does not feed back. Classic
Priston and unlit (baked) stages keep their authored light, which already
contains the artists' indirect light.

Classic characters. Characters whose light the sun computes (Priston vector or
endpoint lighting, `MeshBatch::computedLight`, `actorMaterialParameters.w`)
have no authored light: outdoors their ambient is the irradiance along the
shading normal with the local probe's light by its coverage (`PbrIrradiance`),
in the same linear radiance as the world it captured, so a side facing a lit
red wall is redder and brighter than one facing a dark wall. GPU-skinned and
CPU-deformed characters take the same flag from their batches.
`environment-probe-render` checks that such a character facing an off-screen
red wall shifts toward red once the probe is captured.

Floor light for actors. The classic world baked shade into its floors' vertex
light, but an actor's sky ambient is the same in a dark alley as in the open.
`StageLightField` (`render/shared/StageLightField.{h,cpp}`), built once per
stage upload, keeps the floors: depth-writing, occluding (opaque or the classic
default alpha blend) triangles without cut-outs whose normal has `|n.y| >= 0.6`,
binned into a 128-unit XZ grid, each vertex holding the luminance of its
display-referred light (`light / 255`, clamped). Its reference level is the
area median of the floors' light (Ricarten: median 0.86, 90th percentile 1.0).
For each world actor draw, `FloorAmbientShare` samples the stages drawn this
frame and the previous one at the actor's anchor: five taps (the anchor and 24
units along +-X and +-Z), each the highest floor from 400 units below to 40
above, interpolated barycentrically (`FloorLight`). Outdoors their mean,
decoded to linear light (at least that of 0.2), travels in
`actorMaterialParameters.y` and tints a classic character as the stage's vertex
light tints the stage (Etervale's `PristonStageLightField`): a character in a
dark alley darkens with the floor. Indoors the mean over the reference level,
clamped to [0.2, 1], is the share of the ambient it shows. Zero means no
floor. The stage upload log
reports `floorTriangles` and `floorReferenceLight`. `stage-light-field` checks the
floor filter (walls, cut-outs and additive layers excluded, classic alpha floors
included), the height window under roofs, the reference level, the clamped
share and the blend across a floor edge.

### Screen-space reflections

`ScreenReflection` (`screen_reflection.glsl`) traces the reflection of a
physically based surface whose roughness is below 0.6 through the frame's
camera depth: 24 steps along the world-space ray with quadratically growing
length up to 250 units and an interleaved-gradient offset that the temporal
resolve integrates. A sample that lies behind the camera depth by less than a
6-unit thickness plus the step length is a crossing; four bisection steps
refine it. The hit point is projected by the previous frame's camera
(`previousViewProjection` in color draws) and the previous frame's temporally
resolved scene is read there (bilinear by four `texelFetch`), as a forward
renderer cannot read the frame it is drawing. The confidence fades with the
roughness, toward the screen edges, beyond 60% of the ray length and for rays
that point toward the camera, and replaces the probes' specular radiance. View
depth comes from the camera matrix's depth row (`screenDepth`, as the motion
blur does). Reflections need this frame's camera depth before the color replay
and a valid temporal history of the same size and continuous view;
the `ScreenReflections` graphics setting disables them.

Ray-traced reflections. While the frame's ray scene is built (`RayTracing`,
see [Vulkan backend](../architecture/vulkan-backend.md#ray-traced-sun-shadows-raytracing)),
`StageFragmentRayQuery` traces the reflected ray through the scene's casters
instead (0.05 units off the surface, up to the same 250 units, cutouts
alpha-tested), so rays toward the camera and surfaces off screen or behind
others reflect too. The closest hit's triangle gives its position, geometric
normal, authored vertex light (packed into the pose) and base color: the
range's base image, filtered as a ray cone (Akenine-Moller et al. 2019) whose
width starts at the receiver's pixel footprint and widens by twice the squared
roughness per unit of distance, times the native material's base color
factor. A hit the camera sees (its view depth within the 6-unit thickness of
the camera depth, inside the screen) takes the previous resolved scene as a
screen-space hit does, blended by the screen-edge fades; any other is shaded
(`ShadeRayHit`) as the stage and native programs shade it, with the
receiver's environment, night offset and selected lamps (distance only):
classic surfaces take their authored light times the sky ambient and the sun
(one traced shadow ray) in display terms, decoded to linear; native ones their
linear albedo times the same light; unlit ones their albedo times their
authored light. The confidence fades with the roughness and beyond 80% of the
ray length; a ray that hits nothing leaves the probes' radiance. The capture
keeps one range per base image for this (`ShadowCascadeReplay::colorTextures`);
base images share the scene texture array with the cutouts and are left out
past three quarters of its capacity (the hit then takes the base color factor
alone), so shadows never lose their cutouts.

`environment-probe-render` checks on Vulkan that a mirror floor reflects
an on-screen red wall through screen reflections, that a mirror reflects a
wall behind the camera, off screen, through the local probe, and that a matte
panel in the mirror's place shifts toward the wall's red through the probe's
diffuse irradiance. On a device with ray queries it also checks that, with
local probes off, the mirror shows the wall behind the camera only when
reflections are traced.

### Volumetric sunlight

Sunlight and lamp light scattered toward the camera by the air (`volumetric.frag`,
`PrepareVolumetricLight` and `ResolveTemporalEffects` in
`passes/TemporalPass.cpp`, `render/shared/VolumetricLighting.{h,cpp}`,
`ModernVolumetricLight`, `VulkanVolumetricLight`). The air is a light haze of
about 2 km visibility: it attenuates what lies behind it by its transmittance
and adds the light it scatters toward the camera, so air toward the sun
brightens, light shafts remain where casters shadow it, and lamps glow in the
air close around them with the shadows of what stands between them and the
air. The classic per-draw fog keeps its own extinction on top.

Activation. The programs exist while the `VolumetricLight` graphics setting is
not `off`; a change applies on the next frame. A frame scatters when its world
view called `RequestWorldViewEffects` and this frame's camera depth was rendered
before the replay; `CompleteWorld` builds the constants after the cascades and
the point shadows were planned (`BuildVolumetricConstants`,
`SelectVolumetricLamps`). Sunlight scatters when this frame's directional
cascades are ready and the outdoor environment lighting is enabled; otherwise
(interiors, rain without cascades) only lamps scatter, and the pass runs only
when lamps are selected. The scattered sunlight is the environment's
directional colour (`EnvironmentLightingFrame::sunlight`, which holds the
moonlight at night) times `kVolumetricIntensity`, so dawn, dusk, clouds, rain
and darkness scale it exactly as they scale the sun on surfaces. The daylight
balance gives the sun about 0.85 at noon (0.34 under the classic split), so the
intensity is 0.3: a slightly softer haze than before that balance.

Field haze. A field may remove part of the air's haze: `sFIELD::HazeReduction`
(presentation only, zero by default) becomes `EnvironmentLightingFrame::haze`
(one minus the reduction) in `WorldPresentation`. The volumetric density, and so
the scattered sun and lamp light, is multiplied by it, and world draws carry the
reduction in `fogParameters.w`, which scales the classic distance fog
(`vFogAmount`). Ricarten removes 20%; every other field keeps its haze.

Froxel grid. The light is evaluated in a grid over the view (`VolumetricGrid`):
square screen tiles of at least eight pixels, about 64 rows (16-pixel tiles at
1080p, 120 x 64 columns), and 64 slices at the `high` quality (32 at `low`)
spaced exponentially from 10 to 3000 units from the camera
(`kVolumetricNear`, `kVolumetricFar`): a slice is about 9 units deep at 100
units and 280 at 3000. Distances are along each column's ray, so slices are
spherical shells. Each pass renders one fragment per column into a
column-sized target and writes RGBA16F volumes (storage images):

1. Scattering (`PRISTON_VOLUMETRIC_SCATTER`). Through its slices, each column
   evaluates one point per froxel, jittered per frame within the tile (Halton
   2/3 over eight phases) and within the slice (Halton 5 offset per column by
   interleaved-gradient noise), and stores the light scattered per unit length
   with the density. Density is exponential height fog:
   `kVolumetricDensity` at the ground under the player (the shadow focus
   height, else the camera's), halving every `ln 2 / falloff` units above it
   and constant below. Sunlight scatters within `kVolumetricDistance` (1000
   units, the near and middle cascades) with one depth comparison
   (`texelFetch`) in the first cascade whose receiver coverage contains the
   point (a ray's light-clip position is affine in its distance, so each
   cascade's camera point and ray direction are transformed once per column)
   and the Henyey-Greenstein phase: with g = 0.7 the scattering straight
   toward the sun is about 70 times that at right angles, so a camera with the
   sun behind it sees almost none. Each lamp within range adds its falloff with
   an isotropic phase (below) and, when it has a point-shadow map this frame,
   its shadow.
2. Resolve (`PRISTON_VOLUMETRIC_RESOLVE`). Each froxel's centre is projected
   into the previous frame's grid (the previous camera relative to this one)
   and the history read there (trilinear) is clamped to the minimum and maximum
   of this froxel and its six face neighbours this frame, widened by half that
   range (the single jittered samples bound it; changed light and moved casters
   leave no trails). The 3 x 3 x 3 neighbourhood it replaced cost 0.14 ms more
   at 200% render scale (Ricarten crowd benchmark, GTX 1050 Ti: 1.37 to
   1.23 ms by day, 1.54 to 1.41 ms at night) for the same image. Cutting each
   column's march at the farthest surface of its tile and the tiles around
   saved at most 0.11 ms there (every froxel cut), while finding that distance
   conservatively from the camera depth cost 0.47 ms: the scatter is not where
   the pass spends its time, and the march stays whole. The history's alpha counts its frames: the current frame weighs
   their reciprocal, down to `kVolumetricCurrentWeight` (1/16), so a new
   history is the plain mean of its frames, then a moving average. The result
   is the next frame's history and is integrated front to back: across a slice
   of depth `d` and density `s` the light adds
   `transmittance * scattering * (1 - exp(-s d)) / s` (energy conserving) and
   the transmittance falls by `exp(-s d)`; each froxel stores the light up to
   its slice's far boundary. The first frame, a resize, a camera cut (more
   than 400 units) or a point projected outside the grid takes the current
   evaluation alone.
3. Composite (full resolution). Each pixel's distance (the camera depth, the
   far distance for the sky and beyond it) selects the integrated light and
   transmittance at that boundary with one trilinear read; nearer than the
   first boundary both fade to no haze (no light, transmittance one). In
   linear HDR light, before the temporal resolve, motion blur, bloom and
   exposure, the resolved scene becomes `scene * transmittance + light`: the
   haze replaces what it hides instead of lifting the whole image. The pass
   writes the light and the transmittance and blends them into the resolved
   scene itself (`ONE`, `SRC_ALPHA`, the scene's alpha kept), without a
   full-resolution target of its own.

Lamps. World draws pass their light sets through `CollectVolumetricLamps`, which
keeps the frame's distinct authored map lamps (`RenderPointLight::castsShadow`;
the player's night fill light and effect lights have no visible emitter and do
not scatter). `SelectVolumetricLamps` keeps up to 16 whose range meets the view
frustum, ordered by reference strength times `range / max(distance, range)`, so
the lamps around the camera come first. At a point at distance `d` from a lamp
of range `r` inside it:

```text
classic      (1 - d^2/r^2) * min(c^2 / d^2, 1),   c = kVolumetricLampCore * r
photometric  1/max(d^2, sphere radius^2, 1) - 1/r^2
radiance     density * (color / 255) / 4 * kVolumetricLampIntensity * falloff * shadow
```

A lamp that shows a white surface at multiplier `m` (irradiance `pi m`)
scatters `density * m / 4` per unit with the isotropic phase, times
`kVolumetricLampIntensity`. The classic falloff, which lights surfaces almost
evenly through the whole range, is windowed for the air by the inverse square
beyond the lamp's core (`lampColor.w` carries minus the core distance; a
positive value is a photometric lamp's nearest distance): the air glows around
the lamp instead of filling its whole sphere, and the intensity lets that glow
stand out of the light haze. The core is wide enough (a third of the range)
for the froxels to sample the glow evenly; a narrower peak than a froxel
aliases with the jitter. Outdoors a classic lamp's multiplier is the radiance
it gives a surface at its core distance in the photometric light model
(`c^1.4 * lampRadiance * 150^2 / max(core, 45)^2`, `SelectVolumetricLamps`'
`lampRadiance`), so the air's glow keeps its ratio to the lamp's pool of light.
A selected lamp
that owns a valid point-shadow slot this frame (matched by position,
`SamePointShadowLight`) takes one depth comparison in that slot's face toward
the point, blended by the slot's fade strength: the air behind an animated
model (the only lamp-shadow casters) stays dark. Lamps without
a slot scatter unshadowed. Night lamps fade with their colour, so they glow only
when they shine.

| Constant | Value | Meaning |
|---|---|---|
| `kVolumetricDensity` | 0.00007 per unit | Extinction at the ground: about 2 km visibility (3.912 / (density / 0.035 m)) |
| `kVolumetricHeightFalloff` | 1/220 per unit | Density halves every 152 units of height |
| `kVolumetricDistance` | 1000 units | Sunlight scatters within it (the near and middle cascades) |
| `kVolumetricNear` / `kVolumetricFar` | 10 / 3000 units | The grid's first and last slice boundaries |
| `kVolumetricSlices` / `kVolumetricLowSlices` | 64 / 32 | Slices at the high / low quality |
| `kVolumetricCurrentWeight` | 1/16 | Smallest weight of the current frame in the history |
| `kVolumetricAnisotropy` | 0.7 | Henyey-Greenstein g |
| `kVolumetricIntensity` | 0.3 | Scattered radiance per unit of the directional light |
| `kVolumetricLampIntensity` | 4.0 | Scale of the lamps' physical in-scattering |
| `kVolumetricLampCore` | 0.35 | Share of a classic lamp's range within which the air takes its own falloff |
| `kMaxVolumetricLamps` | 16 | Lamps per frame |

The values were tuned in the crowd benchmark facing a low morning sun
(`--minute 330`) through Ricarten's trees: shafts appear under
canopies and roofs, and backlit foliage takes a light veil without losing its
detail; from the usual camera behind the player the image is unchanged. Against
the per-pixel march it replaced (half resolution, 16 samples per ray, lamps
unshadowed in closed form) the default Ricarten views differ by at most a few
display levels (mean 0.07 by day, 0.96 at night, where lamps are now shadowed),
and the pass costs 0.68 ms by day and 0.87 ms at night instead of 1.19 and 1.20 ms
on a GTX 1050 Ti at 1920x1009 (crowd benchmark, 30 actors). Shafts are as fine
as the tiles (16 pixels at 1080p), the scattered light is single (no multiple
scattering) and translucent effects drawn in front of the camera depth take the
air behind them. With the haze attenuating the scene and the lamps' glow held
near them, Ricarten at midnight (crowd benchmark, no actors) has a mean image
level 8% above the same view without volumetric light; a denser haze that only
added light (0.0003 per unit) raised it 25% and the median 55%, a milky veil
over the whole night.

Tests: `volumetric-lighting` checks the constants (inverse camera, the previous
camera's reprojection, normalized sun, clamped sunlight, the grid's columns,
rows and slices at both qualities and at 4K, rejected inputs, the lamp-only
pass) and the lamp selection (effect, negative and off-screen lights excluded,
nearest first, the cap, the colour scale and photometric shape);
`volumetric-light-render` (on Vulkan) looks toward a low sun and checks that
unshadowed air scatters evenly, that the air under a roof covering half the
view scatters nothing while the other half keeps its light, that a frame
without sunlight (right after sunlit frames) or without world-view effects
stays black and that consecutive frames without temporal antialiasing differ
by at most one display level; indoors it checks that a classic and a
photometric lamp light the air of the rays passing them and not the others,
that an effect light does not, that a lamp switched off leaves no glow in the
air the next frame, and that a lamp with a point-shadow map leaves
the air behind a wall dark while the open side keeps its light (measured once
the lamp's shadow faces are resident; each measurement settles 16 frames, two
cycles of the jitter).

### Smooth shading normals versus geometric shadow planes

WorldVertex carries a float3 normal at byte 12, bound as `aNormal` at location
10 (`R32G32B32_SFLOAT`), after position 0, light 1 and UVs 2..9.
CPU-deformed actor meshes use decoded authored endpoint normals where available;
the static stage stream retains its computed surface normals. Neither path
changes vertex/index counts, authored hard edges or model LOD selection.

Classic terrain (SMD/ASE stages) carries one flat normal per triangle: its
collision plane reversed (`smLib3d::HasPlaneShadingNormals` recognises such a
mesh). The original game lit terrain with baked vertex colours, which run
continuously across faces. Sun incidence with flat normals turns every triangle
into a visible facet, with a light step along each edge. `StageMesh::BuildFromAsset`
therefore smooths the render normals of these meshes (`SmoothFacetedNormals`,
`kTerrainCreaseDegrees` 60): each vertex takes the corner-angle weighted mean
of the plane normals at its position that lie within 60 degrees of its own. A
gentle fold of a hill becomes continuous, while walls and cliff edges stay sharp.
Positions are matched exactly across materials, so texture borders do not split
the shading. Meshes with authored normals or tangents (GLB stages, normal-mapped
materials) are left unchanged. Collision planes, the asset and its SMD2 file
do not change; only the GPU normal does (lighting and the directional shadow's
normal offset). `mesh-lod`
covers the fold, the wall and the classification. `PristonMeshLodTests --stage`
reports `planeShadedMeshes` for a real stage (`fore-3.smd`: 1/1).

Classic models (characters, monsters, NPCs, items and scenery models: meshes
with Priston vertex lighting and no normal map) sometimes store vertex normals
reversed or missing. `smLib3d::Model` repairs their shading normals when it is
created, from every load path (legacy 0.62 SMD/SMB, converted SMD2, ASE):
`RepairShadingNormals` gives a vertex whose authored normal points away from
the surface at its bind-pose position (the area-weighted normal of every
triangle there, welded within 0.01 units), or is missing, that surface normal.
Every other vertex keeps the artist's smoothing: low-polygon creatures (Hopy's
belly, robes) meet at folds sharper than any crease angle, and splitting their
corners there (the 60-degree rule this replaced) shaded them in facets under
the sun and lamps. Classic geometry winds clockwise around its outward normal
(the conversion mirrors an axis); a mesh whose area-weighted authored normals
mostly point the other way (a mirrored mesh) takes the opposite orientation. Skinned positions are stored in
bind space and rigid ones in their node's space, so the bones bring the normals
along as before. The authored vectors stay the input of the classic vertex
lighting (`lightingVectors`); collision, animation and files are unchanged.

Additive material layers (texture operations 5-7: ADD, ADDSIGNED, ADDSIGNED2X,
the classic shine and glow layers) add to the albedo the stages compose over
the authored light, so outdoors the light that lights the surface lights the
shine too: a sphere-mapped shine does not glow in the shade.

The 96-byte SkinnedVertex keeps its existing layout: position at 0, float4 normal
at 12, bone index at 28, eight UV pairs at 32. BuildActorVertexNormal has already
subtracted vertex position for endpoint normals and divided xyz by fONE;
normal.w identifies that encoding. Do not subtract position in the shader.
For endpoint normals the color vertex program applies the bone linear
inverse-transpose using cofactors, correcting determinant sign before
normalizing. Translation is excluded. This supports nonuniform scale and the
engine's mirrored Y/Z conversion without another matrix palette or CPU pose
upload. |determinant| <=1e-12, zero normals, or older non-endpoint encoding
produce a zero shading normal and use the geometric fallback.

The fragment program normalizes the interpolated shading normal for N dot L,
orienting it into the camera-facing geometric hemisphere for two-sided content.
If its squared length is <=1e-12 it uses the position-derivative normal.
Smooth interpolation affects illumination and the directional normal offset.
Local shadow receiver-plane gradients still come from geometric position derivatives;
using the smooth normal for depth extrapolation would introduce self-shadowing
on a flat triangle. This restores smooth light across authored soft edges, not
extra geometry: silhouette facets in low-polygon assets remain real geometry.

### Authored map lamps and lens sprites

`smLIGHT3D` stores map-light position/radius in fONE fixed-point units, signed
short RGB channels and the existing type bits: NIGHT 0x00001, LENS 0x00002,
OBJ 0x00008 and DYNAMIC 0x80000. These file-format fields are unchanged.
`app/playmain.cpp::SetStageDynLight` registers nearby DYNAMIC entries through
the typed smRENDER3D overload. Registration preserves type in smRENDLIGHT;
the untyped effect/player-fill overload explicitly clears type to zero when
reusing a slot. OBJ selects the separate object-only light pool.
GLB stages author these lamps as `KHR_lights_punctual` point lights; node
extras select NIGHT, LENS and OBJ (see the
[GLB authoring guide](glb-authoring.md#9-lamps-stages-only)).

NIGHT lamps use the interpolated DarkLevel, not the binary NightDayTime flag,
and the rain the client shows (`ShownRain`, 0..1), which lights them by day as
in Etervale:

```text
t = clamp((DarkLevel - 24) / 120, 0, 1)
intensity = 0.90 * max(t*t * (3 - 2*t), rain)
registeredChannel = trunc(authoredChannel * intensity)
```

They are off through darkness 24 in a dry day, fade smoothly during twilight
and reach 90% of authored intensity at darkness 144 or in a downpour. The
exposure's night blend takes the curve without the rain. The same curve naturally fades them
out as the environment brightens. Non-NIGHT dynamic map lights retain their
existing `(channel * DarkLevel) >> 8` scaling. No world-clock or sky-file values
are changed by this presentation policy. `presentation/environment/StageLighting.h`
owns the curve; full-night intensity is not a per-frame normalization against
the changing sky target.

`DrawLightImage` handles a separate LENS representation. `StageLighting.h` owns
the presentation policy: a 56-world-unit halo and a compact 24-unit core, both
using the existing smooth radial `glow02.bmp`. `glow01.bmp`'s photographic ring
and star streaks are not used by map lamps. Both use asynchronous source-depth visibility;
a hidden source has no replacement sprite drawn through the occluder. NIGHT
lamps use the same intensity curve as registration; other LENS entries use one.
For finite visibility V and lamp intensity I, clamp both to [0,1] and set
`energy = V*I`, halo RGB amplitude `sqrt(0.18*energy)` and core amplitude
`sqrt(0.60*energy)`. Round each amplitude times 255 into a diffuse intensity
byte. For authored emitter channels C, normalize each nonnegative channel by
`M = max(R,G,B,0)` and multiply its diffuse intensity by `sqrt(max(C,0)/M)`,
rounding again into bytes. When M is zero, use a neutral white tint: LENS-only
records need not contain dynamic-light color. Alpha retains the intensity byte.
ADDCOLOR contributes source RGB squared, so this makes each sprite's added
energy linear in visibility and twilight, apart from byte quantization. With
white texture centers, their summed contribution is bounded by `0.78*V*I`
before byte rounding (0.702 at full night), with the authored light's normalized
chromaticity in added RGB energy. The texture retains its radial shape. These are artistic
byte-domain exposure limits, not physical radiance, bloom or tone mapping.
The compact core carries most of the source energy; the wider halo stays weak.
The actual radial texture is not white at its center, and ADDCOLOR squares that
texture sample as well as the diffuse amplitude. A bound on peak exposure alone
does not establish that a lamp reads as lit. The asset-backed GPU fixture therefore
checks both source contrast (at least 85 byte-domain luminance units above its
dark reference background, weights 0.2126/0.7152/0.0722) and a center RGB ceiling
of 219, plus at most 12 added channel units outside the compact core. These are
controlled reference-scene acceptance limits, not HDR photometry or a promise
that additive overlap can never saturate an arbitrary bright background.

`playmain.cpp::InitStageLightMaterials` creates the two runtime materials with
ADDCOLOR and **SelfIllum zero**. It does not modify any loaded model material.
The projected SelfIllum path forces diffuse RGB to white and therefore cannot
represent a fading ADDCOLOR sprite: alpha alone does not attenuate that blend.
A failed material allocation leaves the corresponding layer absent; submission
rejects negative material indices. `DrawLightImage` clips source-anchored quads,
then uses `DxProjectionWork` and `SetRendColor` directly, without applying surface
lighting. `GeomVertex2D(FALSE)` is not an unlit API: it still applies dynamic,
object and global light before color packing. Lamp emission must not receive
illumination from other lamps or inherit a gameplay light adjustment.

The lens proxy uses projected depth 0.001 after projection, but **never writes
scene depth**. A local scope disables both explicit depth writing and smRender's
`ZWriteAuto` material override, restoring both previous values even on unwind.
Thus an additive quad, including its black texture border, cannot occlude a
second lens or subsequent effects. This scope changes neither world-material
depth policy nor the depth used by the source visibility query. Queries for all
sources are captured before these quads. Their shared scheduling/fade behavior
is specified in [depth visibility smoothing](../architecture/render-pipeline.md#depth-visibility-smoothing).
Completed falling coverage applies immediately; only reappearance is smoothed.
Unknown coverage starts hidden. GPU query latency and the four-frame refresh
cadence remain; this is not a synchronous, zero-latency visibility guarantee.

The glow policy does not reduce the actual emitter's range or illumination.
Its visibility query retains the existing 64-world-unit camera-facing depth
offset, clamped at the 16-unit near plane instead of discarding sources within
80 units. Screen XY stays at the original emitter projection. The quad uses
`smRENDER3D::BillboardDepth::Source`: unlike ordinary particle billboards, it
does not subtract 24 units from view Z before projecting X/Y. Both core and
halo therefore remain centered on the emitter as the camera moves. The
opt-in gameplay `lamp-projection` test exercises the actual smLib3d quad builder
against GetRect2D at multiple resolutions, signed map translations and near/far
distances. It also invokes production material initialization and DrawLightImage,
checks packed RGB with nonzero global surface-light adjustments, and checks
automatic/explicit depth-write restoration. Ordinary particle offsets retain
their existing default behavior. The shared projected-material GPU checks
(run on Vulkan)
exercise overlapping proxies in either draw order, later depth-tested effects,
and independent front/back source queries followed by a moving blocker.
With `--lamp-assets <client asset directory>` (CTest passes the
`tests/assets_test/Client` copies of `image/glow01.bmp` and `glow02.bmp` when
present) the fixtures also decode the actual glow textures and verify
full/partial/hidden shader output; `--evidence <directory>` optionally stores
lossless reference captures.
Those controlled fixtures are not representative in-game visual acceptance.
The probe avoids treating the fixture as its own occluder. This is an approximate
source proxy, not glass transmission or exact geometry visibility. The sprites
are not physical lights, shadow casters or light-volume meshes. Their visibility
probe does not produce a shadow on the floor; the atlas below performs that job.

### Interior torches and baked-stage receivers

The stage-format OBJ bit identifies a receiver split: `smRendObjLight` supplies
runtime light to models, while the static stage already contains authored
lighting in `sDef_Color`. It does not prohibit an emitter from owning a shadow
atlas slot. The bundled assets illustrate why a visible flame is not sufficient
evidence that a dynamic light exists:

| Field | Static SMD | Authored `smLight` entries | Light type |
|---:|---|---:|---|
| 13 | `field/dungeon/dun-1.smd` | 97 | All `DYNAMIC | OBJ` (`0x80008`) |
| 14 | `field/dungeon/dun-2.smd` | 0 | No runtime emitter records |
| 23 | `field/dungeon/dun-5.smd` | 192 | All `DYNAMIC | OBJ` (`0x80008`) |

These are source-asset counts, not simultaneously active lights; registration,
frame capacity, per-batch selection and atlas residency impose separate limits.
The flame geometry/material animation and the illumination records are distinct
representations. The bridge does not select a lighting algorithm by field code.

- Actors that enable object lighting, and animated/static model props, receive
  the registered OBJ emitter's positive, normal-aware dynamic term. In pixel
  mode, eligible resident emitters multiply that term by their own visibility.
- Static stage geometry receives the world-light pool only. OBJ lights are not
  added again and are not subtracted from its authored vertex colors. The
  same exclusion applies to vertex and pixel quality. Ordinary non-OBJ stage
  lights retain their dynamic-light path.
- Consequently, an OBJ torch cannot project dynamic occlusion into its already
  baked illumination on a static floor or wall. A moving actor can occlude
  dynamic light received by other models, but that does not remove the baked
  glow behind it. With no runtime emitter record, a flame does not by itself
  illuminate models or allocate a point-shadow slot.
- Independent emitter visibility affects only the selected dynamic contribution,
  not a dark overlay on the combined scene color. Untyped player fill and spell
  lights do not inherit an authored emitter's slot merely by overlapping it.
  The shader's `pointLightParameters.w` remains reserved zero.

SMD stores accumulated/clamped vertex RGBA, not ambient and per-emitter bake
layers. Runtime light RGB/radius and current DarkLevel scaling cannot reconstruct
the original separable contribution or undo clipping and texture-baked occlusion.
The renderer therefore does not estimate a removable baked-light term. A fully
dynamic or rebaked interior requires a defined source-lighting/material contract;
stored vertex color must not be treated as unlit albedo.

### Local point-shadow atlas and scheduling

`PointShadowPass` collects visible candidates and schedules rendering;
`render/shared/PointShadowCache.h` owns selection, stable slot identity,
retirement fades and the face key comparison that schedules work. The backend shadow-target
implementations own allocation, API bindings and viewport restoration. Both
backends expose the same typed interface to the shared passes. The local and
directional passes reuse the stage/actor caster replay, immutable ShadowFrameResources,
captured skinning palettes, per-face ClipVolume culling and alpha-cutout material
policy. No extra simulation/animation update occurs for each cube face.

`ShadowFrameResources::CaptureBatches` also captures a compact broad phase in
`ShadowBatchGroup` records. Submissions with at least sixteen batches get one
group per sixteen consecutive entries, including a partial last group. Each
record holds float XYZ minima/maxima and a validity flag, without material,
texture or model ownership. The union is accumulated during the existing capture
loop, not by another per-face geometry scan. Zero-index-count entries contribute
no bounds. Any nonempty entry with unknown, non-finite or reversed bounds
disables rejection for its entire group. Grouping includes every nonempty
batch regardless of material eligibility, so a per-submission blend override
cannot invalidate the bounds.

The shared `ReplayShadowBatches` first rejects a group wholly outside the current
light clip volume. Accepted or unbounded groups still use the original per-batch
eligibility and clip tests. The coordinate-array overload of `ClipVolume::Intersects`
uses the same support vertex, plane order and `-0.01f` tolerance as its MeshBatch
overload; there is no normalized-plane or center/extents arithmetic replacement.
Skipping a group does not flush or combine pending ranges by itself: the next
accepted batch must still pass the original contiguous-index and material-state
checks. Texture slots retain their original batch indices. No sorting, geometry
copy, GPU readback or per-face allocation is introduced.

The backend receives these groups from the captured snapshot for static,
CPU-deformed and GPU-skinned shadow submissions. The metadata must correspond
to the exact captured batch order and pose; it is not valid for a subsequently
updated source resource. Snapshot clear discards group contents while retaining
capacity, including when a later small submission reuses the slot. Direct
backend callers can omit group metadata; an absent or incorrectly sized group
array uses the ordinary traversal. Empty-batch whole-mesh draws retain their
existing path. The skinned-shadow tested/rejected counters describe executed
per-batch clip tests; groups rejected beforehand do not add synthetic tests.
Actual shadow draw/triangle counters retain their command meanings.

Static and skinned depth submissions use the fragment-less shadow programs
(`ShadowVertex` / `ShadowSkinnedVertex` without a fragment stage) for ranges
whose resolved `alphaRef` is zero, and the `ShadowFragment` programs only for
alpha-tested ranges: `ShadowFragment` has no color/depth output or side effects
outside its alpha-discard branch. Transitions within a submission select the
appropriate program; masked materials keep their base/opacity sampling,
channels, UV offsets and samplers. Depth testing/writing (`LESS_OR_EQUAL`),
the constant caster bias (`kShadowCasterBias`, 30, no slope term), geometry and
range order are unchanged. This applies to directional and local maps. The
camera-depth pass reuses these programs culled like the color pass and without
bias; with motion it writes the motion target's red/green channels.

Each cascade and each local-atlas update opens one stage-renderer shadow pass
on its context after its first target selection (`BeginShadowPass(context)`) and
closes it (`EndShadowPass`) before the shadow map's `EndCascades` (atlas
`EndPass`) restores the context's targets; the pass state belongs to the
context, so cascades recording in parallel do not share it. Between these calls
only shadow-map target, clear, face-copy and viewport calls
and GPU timestamp queries may use the context; no color, UI, projected or
upload work is interleaved. The Vulkan context records only the state that
changed since the previous draw (program/pipeline, raster and blend state,
vertex/index buffers, uniform ranges and descriptors). Each range sets
its stage constants and, when alpha-tested, its cutout texture at material
binding 0 with `shadowAlphaSampler_` for Priston ranges or the material's own
sampler for native masks. Palette uploads are ring ranges per submission.
`EndShadowPass` releases only what a standalone draw would have released: the
cutout texture binding.

Shadow draws issued outside a pass (direct backend users and tests) bind
everything they use and release the cutout binding per call. Draw ranges, order, constants, alpha thresholds and depth output are
the same inside and outside a pass; `AssetRenderingTests` compares both paths
for static/skinned and native-mask/Priston-cutout casters in distinct screen
quadrants, across two cascades and with scratch or cached palettes.

Caster replay keeps one `StageShaderConstants` value per view and
overwrites only `alphaRef` and `actorOrigin` for each submission (zero origin
for stage and CPU-deformed actors, the captured asset origin for GPU-skinned
actors). The uploaded bytes equal those of a fresh per-submission copy, so the
content-based constant cache behaves as before.

`ShadowBatchTraversal` merges adjacent index ranges after eligibility and
per-view culling. Opaque ranges do not require a common color material. Cutout
ranges additionally require the same resolved opacity image, alpha reference
and both UV offsets. A culled/absent range creates an index gap that cannot be
bridged. Range order, surviving triangles, texture identity and animated UVs
remain unchanged. The same policy is used for static and skinned geometry;
it never merges across geometry buffers, poses or submissions.
Draw counters count resulting GPU commands; triangle counters count submitted
triangles. The optional `PristonShadowBatchStateTests --benchmark-stage FILE`
mode, run from `bin/Client`, loads actual frozen stage bytes and reports CPU
traversal, draw ranges and triangles for three sun projections and six faces of
the first dynamic lamp, with and without grouped rejection. It models resident texture identities without uploading
them, so it is not a gameplay FPS or GPU benchmark.

The F9 overlay reports the three sun GPU spans and the independent `local`
point-shadow span. `n/a` means that pass was not measured in that completed
sample, not zero cost. The asynchronous sample age applies to all displayed
GPU passes; their spans can overlap the world interval and must not be summed
as independent portions of the frame.

WorldPresentation supplies the player's fixed-point focus for the world pass.
Collection is independent of directional-light enablement, including indoor
and night frames. Only map emitters carrying DYNAMIC provenance qualify;
spell flashes, player fill and other untyped lights do not consume this budget.
Candidates require finite position/RGBA, radius >24 and <=16384 world units and
at least one positive RGB channel. Their influence AABB (XYZ plus/minus radius)
must intersect the submission's camera clip volume; an off-screen emitter can
therefore still shadow visible ground. Distance to the player ranks candidates
but is not a shadow cutoff. For focus distance d and radius r:

```text
reach = min(r + 350, 1600)
score = max(R,G,B) / (1 + d*d / (reach*reach))
score *= 1.15  if the same XYZ/radius already owns a resident layer
```

At most 128 distinct XYZ/radius candidates are retained; duplicates from actor
and stage submissions update one entry. Stable top-four selection keeps each
existing emitter in its own layer, even when relative ranking changes. Equal
scores retain insertion order. The 15% preference reduces slot churn. A losing
owner retains its depth while strength fades to zero over 0.2 seconds; only then
can another source acquire the layer. A replacement starts invalid and fades
in after its first complete render. Fade steps use elapsed steady-clock time,
clamped to 0..0.1 seconds per update, not simulation ticks or an assumed FPS.
Initial scene assignments start at full strength once rendered. Emitters beyond
the resident budget remain unshadowed; this is not an unlimited-light renderer.

Lamps cast the shadows of animated models only (characters, monsters, players
and props drawn through the actor path). The stage casts none: its occlusion of
its own lamps is part of its authored vertex light, as in the original renderer
and in Etervale. Each resident slot keeps one depth image per face, drawn from
the animated models that reach that face. Keys decide what is redrawn; nothing
is refreshed on a timer, and a scene whose animated models do not move renders
no point-shadow views at all.

Casting the whole stage would make swaying foliage shadow its own leaves from
the lamps, a pattern that changes whenever a face is redrawn, and costs about
3.7 ms at night in Ricarten for sixteen lamps (crowd benchmark, Ultra, 30
actors, GTX 1050 Ti); four lamps with animated casters cost about 0.15 ms.

- Face key (per slot face): an order-independent combination of the keys of the
  actor submissions whose casting-batch bounds intersect both the cube of
  influence and the face frustum. An actor key hashes its pose revision,
  alphaRef, world anchor, asset origin and, for its casting batches, the batch
  index, base-texture/alpha-test/alpha-stage/blend state, the alpha UV offset
  and the texture handles replay can sample (stage 0 and the alpha stage). The
  same face lists are the only actors drawn into the face.

`ActorResources::PoseRevision`
is a render-thread, backend-local monotonically assigned generation: successful
CPU deformation/upload and skinned-palette evaluation assign a new value;
unchanged pose-cache hits retain it. Resource replacement cannot reuse an old
pose generation. The revision is runtime-only and changes no model bytes.
Appearance, deformation, movement and removal therefore change the key of every
face the actor reaches, including faces of a retiring map. Actor bounds are the
union of captured world bounds of its casting batches, not object pivots; absent
or malformed bounds fail open.

Native metallic/roughness and unlit batches participate even without a base
texture: their material factors can define an opaque or masked caster by
themselves. Requiring `ShadowBatchState::hasBaseTexture` for these batches would
exclude poses that the native shadow replay accepts. Priston batches retain
their base-image requirement, and every casting batch must satisfy
`BatchCastsShadow`. This classification is conservative: final mask-image
availability and alpha coverage remain the responsibility of shadow replay;
listing an actor for a face does not force an otherwise ineligible batch to draw.
The rule applies to both CPU-deformed and GPU-skinned actor resources.

Per frame, after selection, every face that was never drawn since its slot
was assigned is drawn, and every face whose key changed is redrawn when a
receiver of this frame can sample it: its receiver box (the light-range cube
cut at the light along the face's dominant axis) intersects the clip volume of
at least one point-shadow receiver draw. Receiver clip matrices are collected
from the same draws that feed candidate selection, up to eight distinct
matrices; more distinct matrices redraw every changed face. A skipped face keeps
its pending key, so it is redrawn exactly when it next becomes sampleable. A
redraw clears the face and draws that face's actors. There is no budget,
because a current receiver must not sample a previous pose's silhouette; it
includes retiring maps.

A slot becomes valid once all six faces exist; depth testing keeps the nearest
caster independently of drawing order. Face lists, actor keys and bounds are
members that reuse capacity.

F9's `Local shadows` row reports the last completed frame's distinct collected
candidates, valid occupied maps with nonzero strength (including retiring maps),
and emitters with at least one rebuilt face. These are light counts, not faces,
draws, all map lamps or proof that a particular visible receiver has a shadowed
light. A static scene reports zero rebuilt emitters. A disabled collection has
zero candidates; retained cache maps may still exist after leaving the world.
This row and the independent local GPU span help distinguish caster churn from
caster/receiver errors without synchronous GPU readback.

The same emitter counts are recorded per source frame in the optional metrics
CSV. `pointShadowDraws` separates local caster draws from the combined shadow
draw count; `pointShadowCpuMs` measures inclusive CPU selection, key computation
and submission, independently of the asynchronous GPU `pointShadows` span.
Candidate collection and first atlas allocation precede that CPU scope.
`pointLightsTested` and `pointLightsSelected` count batch selections rather than
unique emitters or fragment lighting operations. See the
[frame trace contract](../architecture/render-pipeline.md#frame-counter-and-trace-contract)
for column positions, unavailable samples and counter reset semantics.

One depth texture array holds 24 slices of 512x512: four slots times six
faces, slice `slot * 6 + face` (`PointShadowFaceSlice`), 6,291,456 depth texels
(24 MiB at 32 bits/texel, excluding driver overhead). Vulkan uses a
`D32_SFLOAT` 2D-array image rendered one slice at a time and sampled with
`texelFetch` at source texture binding 11, after material stages 0..7 and
directional maps 8..10. Allocation failure disables local shadows without
disabling lighting. Each redrawn face is cleared individually, so the other
faces remain intact. One target/viewport save/restore scope
(`BeginPass`/`EndPass`) covers all faces drawn in a frame.
Face order is +X,-X,+Y,-Y,+Z,-Z; receivers load cell `(x, y)` of the face's
slice with the top-left texture origin.
Each face uses a 90-degree perspective, near plane 24 (`kPointShadowNearPlane`)
and far plane equal to the emitter's radius. Geometry closer than the near plane
cannot occlude that source. Ricarten's lanterns enclose their light within 12
units, which blacked out the lamp, and their frame bars, within 24, cast hard
wedges on the ground and across passing characters.

A lamp carried or mounted on an animated model (a lantern on a prop) must not
shadow its own light: a small caster (bounding radius at most 64 units) whose
bounding sphere comes within 24 units of the lamp is part of its fixture and
casts nothing from that lamp (`IsLampFixture`, `render/shared/LampFixtures.h`).
Larger casters always cast.
Actors cast into the atlas with the level of detail their view drew
(`ShadowCascadeReplay::viewLod`, part of each actor's cache key), so a coarse
level is not shadowed by its own finer triangles.

Animated models (characters, monsters, players and props drawn through the
actor path; `actorMaterialParameters.z`, set by `DrawMesh` for every
non-backdrop actor draw) take no lamp shadows: they cast onto the stage, but
nothing shadows them from a lamp. Their low-polygon bodies are shaded with
smooth normals, while faceted silhouettes (their own and other models') block
a lamp along polylines of whole triangles; under a lamp high above (a Ricarten
street lamp at about 67 degrees) the hat brim, arms and facets beyond the
geometric terminator cut hard, pose-dependent edges across the smooth shading
that swept over the body as it animated. A shadow map four times finer (2048
per face) produced the same edges, so they are the geometry's, not resolution,
bias or acne; moving the shadow test onto the smooth surface (Hanika's
terminator lift), a normal offset of 1.5 texels and a wider tent filter each
left them in place. Receivers skip the lookup for animated models.

Animated models also take the light each lamp reflects off the ground, the
lamp counterpart of the ground term of `SkyAmbient`: the level ground around
the receiver takes the lamp at its incidence from above and reflects it by the
ground albedo (`environmentSunlight.w`, `Photometry::kGroundAlbedo` 0.2) over
`(1 - n.y) / 2` of the surface's hemisphere (`LampGroundBounce`). It is added
for lamps with incidence and shadowed with their direct light (a lamp behind a
wall lights neither the receiver nor the ground beside it), and only with an outdoor
environment, whose albedo is zero otherwise. Classic receivers add it to the
lamp's light share; native materials reflect it with the Lambertian lobe.
`shadow-artifacts` checks that neither an animated nor a
stage occluder darkens an animated receiver, that the stage casts no lamp
shadow on the floor while an animated occluder does, and that a model leaning
away from the lamp brightens with the ground albedo while the stage does not.
The runtime does not shift emitters out of housings, enlarge the near plane to
ignore a fixture, or exclude materials by texture filename. Correcting enclosed
emitters requires explicit content/light placement or material transmission
semantics, not an arbitrary global shadow-bias increase.

The receiver chooses the largest absolute component of P-lightXYZ (ties X,
then Y), projects into that face and compares against its perspective depth:
`reference = far/(far-near) * (1 - near/faceDepth) - 0.000002`. The final term
is a normalized-depth rounding allowance, not a world-space slope offset.
Each PCF tap corrects the reference to the receiver plane at that texel center.
For geometric normal N, offset P-lightXYZ, D=dot(N,offset), scale=far/(far-near),
and the normal's face-space right/up components:

```text
gradientUV = -scale*near/D * (2*Nright, originSign*2*Nup)
tapReference = reference + dot(gradientUV, tapUV - receiverUV)
originSign = -1 (top-left target origin: 4 * kTargetUvScaleY)
```

Geometric derivatives and light offsets are computed in focus-relative space;
at night the origin follows the point-shadow focus instead of retaining the
last daytime sun focus. Reconstructing large absolute world coordinates before
taking derivatives is not equivalent numerically. The gradient is zero when
abs(D)<=0.00001. Perspective depth is affine over the
UV projection of a plane, so this corrects the footprint without an ever-larger
bias that detaches contact shadows. Derivatives are evaluated before per-light
branches. Four depth comparisons with bilinear weights give continuous 2x2 PCF; one `textureGather` at the 2x2
texels' shared corner reads the four depths (the clamp-to-edge sampler repeats the border texels as the clamped cells
do), where four `texelFetch` cost 0.26 ms more of the night crowd benchmark's world pass at 200% scale. Texel
coordinates clamp to the chosen cell, so adjacent atlas emitters cannot bleed
into each other. This is not a cross-face seamless cubemap filter.

Batch selection matches each eligible light's XYZ/raw radius to an atlas slot;
the GPU receives -1 for unshadowed lights. Visibility attenuates only that light's
RGBA contribution before the authored diffuse/overflow split, preserving ambient
and other lights. Effective visibility is `lerp(1, filteredVisibility, layerStrength)`.
Multiplicative Shadow/InverseShadow material masks do not receive local or
directional visibility again. Vertex-lighting mode does not sample local shadows.

CompleteWorld updates the atlas before color replay when no earlier barrier has
replayed color. Otherwise the whole frame retains previous-map behavior and the
scheduled layers update at EndFrame. A first frame without an older map is unshadowed in
that fallback path. Map identity and constants change together; a new emitter
must never sample the previous emitter's face. Ending the world disables local
receiving/capture for effects and UI portraits. Missing candidates clear receiver
matching metadata; invalid/reassigned slots never publish their previous depth.
Shutdown clears borrowed backend bindings before destroying the atlas.

The `PointShadows=off` or `PointLighting=vertex` graphics setting disables
local shadow collection from the next focus configuration. The default High
preset enables local shadows. The extra views/filtering have a GPU/CPU cost; the fixed budget is
not a promise of a particular game-frame rate or shadows for every city light.

### Directional shadow lifecycle and filter

ModernRenderSystem owns three map generations plus each cascade's snapping
phase. SetDirectionalShadowFrame enables collection only for an enabled frame
with strength >0.001 and allocated maps. The first such request attempts map
allocation at the sizes of the shadow quality, with Low's sizes as the fallback.
Failure is retained until renderer shutdown/reinitialization or a shadow quality
change, rather than retrying an expensive failed allocation every frame.
Login/UI-only or disabled-shadow sessions do not allocate these maps. Once
created, maps remain resident until shutdown or a shadow quality change, which
sizes them again and renders the cascades anew; disabling a frame invalidates
content but does not cause repeated allocate/free churn.
Strength is clamped to [0,1]. Passing
null ends collection without discarding pending work; disabling a frame resets
pending/valid cascade state and snapping phases.

| Cascade | Receiver radius | Capture radius | Depth extent | Map (Low / High / Ultra) |
|---|---:|---:|---:|---:|
| Near | 350 | 384 | 1800 | 1536² / 2048² / 3072² |
| Middle | 1250 | 1344 | 3200 | 1536² / 2048² / 3072² |
| Far | 5200 | 5376 | 7000 | 1024² / 1024² / 1536² |

Units are floating world units. The depth extent is the distance from the focus
plane to either end of the orthographic range along the light, so each map
spans twice that extent. The far map has about half the linear density of the
others (7 world units per texel at 1536²): it receives only distant, small
on-screen geometry, and the middle/far crossfade hides the change. If any cascade
of the preferred set fails to allocate, Low's set is requested.

The sizes follow the shadow quality (`ModernRenderSystem::DirectionalShadowResolution`):
the Low and High presets use quality Low. Ricarten at noon with 30 actors at 200%
render scale (GTX 1050 Ti) measured the three cascades at 0.68 + 0.36 + 0.12 ms with
the former 3072²/3072²/1536² for every quality, 0.42 + 0.24 + 0.11 ms at High's
sizes and 0.28 + 0.17 + 0.12 ms at Low's (frame −0.37 and −0.55 ms). At the
benchmark camera and a close camera about 250 units from the crowd, High's maps are
indistinguishable from the former and Low's soften the actors' shadow edges
slightly (mean pixel difference 0.55 and 0.93 of 255). The maps
are `D32_SFLOAT` depth images sampled as textures. All three projections/maps update together, each snapping
its focus phase to its own texel size; `shadowCascadeTexel.xyz` carries the
three texel sizes to the receivers.
The local atlas is allocated independently, only after collection
finds a visible eligible authored lamp, not merely when a focus is supplied.
Disabled local shadows, vertex-local lighting, no lamps and effect-only lights
therefore allocate no atlas. Allocation failure disables local collection until
reinitialization; unshadowed local lighting remains available. First
allocation during an active frame does not change the bound color targets.
Focus-motion phase is retained in bounded fractional texels so stationary
focus plus moving sunlight does not induce snapping jumps.

Captured stage submissions require active collection and color depth-write
permission. Ordinary actor color submissions cast with colorAdjustment.a >=
-0.5, excluding vanish/after-image duplicates independently of the color pass's
depth-write flag. Explicit CaptureActorShadow supports off-camera collection.
Backend material eligibility additionally requires writesDepth and excludes
Shadow/InverseShadow blend masks. Material cutouts use their captured opacity
texture, UV offset and at least 60/255 alpha reference. Legacy cutout casters
sample that alpha with a dedicated trilinear, wrap-addressed sampler without
anisotropic taps (`shadowAlphaSampler_`; the color pass keeps
16× anisotropic filtering). Seen from the light, grazing leaves and cloth would
otherwise take up to sixteen taps per shadow texel; the mip-filtered test only
softens coverage of nearly edge-on cutouts. Native masked materials keep their
authored samplers.

Actor coarse rejection tests captured batch geometry against the cascade's
six light-space planes, not a circle around the actor anchor. Unknown/no batch
bounds are not evidence of invisibility. Backend per-batch clipping remains in
force.

Every cascade also omits casters whose shadows no receiver in the camera's view
takes (`ShadowCascadeReplay::receivers`, a `SunReceiverView`): the frame camera's
six planes, normalized and moved out by twice the cascade's filter reach plus
`kSunReceiverMargin` (32 units: the receivers' normal offset and the softest
penumbra's search), and the direction toward the sun. A caster's box swept away
from the sun can only reach that volume across a plane the sweep faces, so a box
wholly outside a plane the sweep does not face is skipped. The cascades are refit
every frame for this camera, so the skip holds for the frame; a frame that
captures a local probe face or the ray scene reads the maps from elsewhere and
draws every caster, and so does a frame without the frame camera. Missing or
inverted bounds fail open. In the crowd benchmark at noon (Ricarten, 30 actors)
the shadow draws fall from 987 to 905 with the default top-down camera and to 879
looking along the street, where the middle cascade takes 0.33 ms instead of 0.39
and the far one 0.11 instead of 0.14; the images are identical.

The middle and far maps omit casters that no receiver sampling them can see
(`ShadowCascadeReplay::innerMatrix`/`limit`). All cascades share one orthographic light
orientation, so a caster only occludes receivers with the same light-space XY.
A receiver samples cascade *k* only when its XY in cascade *k−1* lies beyond
that cascade's blend-free core, `receiverRadius/captureRadius − 0.08`.
Cascade *k* therefore skips every group, batch or actor whose world bounds
project, with all eight corners, strictly inside that core shrunk by
thirteen texels of cascade *k* (`kShadowCascadeFilterReach`: the soft-shadow
disk reads up to nine texels from a receiver, whose normal offset moves it up to
2.4) and by 0.0001 NDC for CPU/GPU rounding. The inner cascade's matrix is
the one built earlier in the same update, so snapping phases agree. Missing,
non-finite or inverted bounds fail open. The test runs in the shared
`ReplayShadowBatches` group and batch pre-tests and in the
actor pre-test, where a fully excluded actor also skips its palette upload.
Culling does not change any sampled depth: with the crowd fixture the replayed
images are byte-identical, while directional shadow draws fall from 1,514 to
972 per frame by day.

The same `ShadowCascadeReplay` sets `viewLod` for all three directional
cascades: a stage, prop or actor batch casts the index range its main view drew in this frame
(`ShadowBatchState::viewFirstIndex`/`viewIndexCount`, the finer level while it
cross-fades), and its base range when that view drew none. Receivers therefore
never meet a caster coarser than their own surface. Local (point) shadow maps
always cast base ranges. See
[mesh level of detail](../architecture/render-pipeline.md#mesh-level-of-detail).

The shader selects the near or middle cascade by XY extent alone (strictly
inside the receiver/capture ratio) and the far cascade by XY extent with
projected Z within [0,1]. A near/middle receiver outside its cascade's depth
range compares a clamped reference instead of falling through to a map that
omits the inner casters; that requires geometry more than 1,800 (near) or 3,200
(middle) world units off the focus plane along the light. Transitions use smoothstep
over normalized width 0.08. While the temporal resolve integrates (projection
jitter in `outputParameters.zw`), each pixel of a transition samples one cascade,
the outer one where interleaved gradient noise (rotated per frame) falls below the
blend; without jitter both cascades are filtered and crossfaded, since a dithered
choice shows as noise there. The far edge fades toward visibility 1.

The tents read raw depth with `textureGather` (`uShadowDepth`, binding 27, the
point-clamped sampler) and compare every texel with one reference per receiver
(`MakeShadowReceiver`, after Etervale's `CascadeVisibility`). The receiver
moves along its shading normal, turned toward the light, by 0.8 to 2.4 texels
of the cascade (`0.8 + 1.6 (1 - |n.l|)`, a normal offset) and its light depth
toward the light by 0.5 to 2 texels (`0.5 + 1.5 (1 - |n.l|)`), less
kShadowReceiverDepthBias, clamped to [0,1]; the texel's world size and the light
depth per world unit come from the cascade matrix. The wide penumbra disk below
reads the same maps through a comparison sampler (`uShadowMap`, binding 8,
`VK_COMPARE_OP_LESS_OR_EQUAL` with linear filtering) at that reference.
The near and middle filter follows the `ShadowQuality` graphics setting
(`rayTracing.y` one for the wide tent): `high` uses a continuous 5×5 tent over
6×6 texel centers (nine gathers, weights `max(3 − |d|, 0)` per axis normalized
by 81; 0.4 ms of the world pass at 1080p on a GTX 1050 Ti), `low` (the Low,
Medium and High presets) the continuous 3×3 tent over 4×4
texel centers (four gathers, `max(2 − |d|, 0)` normalized by 16) and `ultra`
the soft shadows below. The far map always uses the 3×3 tent; at its half
density this keeps the far penumbra close to that of a full-density 5×5 map.

This receiver replaced a per-texel receiver-plane reference (the plane's depth
gradient from the screen derivatives through each cascade matrix, extrapolated
to every gathered texel, with a crease tolerance from the shading normal's
lean). Its arithmetic per texel and its registers made the sun's visibility
cost about 3 ms of the High world pass at noon, more than Etervale's whole lit
pass. In Ricarten at noon (crowd benchmark, 30 actors, GTX 1050 Ti, 1920x1009)
the world pass went from 4.45 to 3.67 ms at Low, 5.40 to 4.58 ms at High and
8.60 to 6.40 ms at Ultra. The price is the bias: a blocker nearer its receiver
than about two texels along the light (half a world unit in the near cascade,
two in the middle one) casts nothing, where the plane kept contacts down to a
quarter unit. `vulkan-shadow-receivers` checks that a blocker four texels away
keeps its shadow at every cascade scale, that sloped receivers do not shadow
themselves, and (`CheckShadowCrease`) that a concave crease of faceted ground
draws no line whether the receiver is shaded with its own plane or with
smoothed normals.

Soft shadows (percentage-closer soft shadows, near and middle maps, the
`ultra` shadow quality of the Ultra preset), as Etervale's PCSS. The sun and
the moon are discs 0.53 degrees across (`kShadowSunTangent` = 0.0093 in
`shadowParameters.z`; zero, on the other qualities, keeps the fixed tent and
skips the blocker search), so a shadow's penumbra widens by the caster's height
above the receiver times that tangent: sharp where a post meets the ground,
soft under a high canopy. The 3×3 tent keeps a contact as sharp as it is and
collects its blockers' depths; two rings of corner gathers three and five
texels out let casters beyond it widen the penumbra outward. From the mean
blocker depth, `PenumbraTexels` converts the depth difference to world units
and then to texels through the cascade matrix itself. A penumbra radius up to
1.5 texels keeps the tent's result; a wider one blends over 1.5 more texels
into sixteen hardware bilinear comparisons on a Poisson disk of that radius (at
most nine texels), turned per pixel by interleaved gradient noise and, while
the temporal resolve integrates, per frame by the temporal phase
(`shadowCascadeTexel.w`). The far map keeps its fixed tent.
`vulkan-shadow-receivers` (`SoftShadowChecks.h`) checks that a caster high
above its receiver casts a penumbra at least twice the tent's, that deep
shadow and open light keep their values, and that a contact shadow is
byte-identical to the fixed filter.

Incidence uses the interpolated authored world normal where valid, with a
camera-facing geometric normal as fallback; the same normal sets the normal
offset.
With zero incidence, map sampling is skipped
inside near/middle coverage; far-edge fading and outside-map visibility are
still honored. Outside an environment frame the final modulation is
`RGB *= lerp(1, filteredVisibility * incidence, shadowStrength)`, with the
far/outside adjustments above. Shadow/InverseShadow masks bypass this modulation
because the destination has already received directional shadows.
With an outdoor environment frame, coverage fades only visibility toward one,
retaining normal incidence beyond the last cascade. Sky and direct sunlight
combine before local lights and material operations using the equations above.

With `RayTracing` on a GPU with ray queries, the filtered cascade visibility
is replaced by one shadow ray per pixel through the frame's casters (a point
of the sun's disc per pixel, integrated by temporal antialiasing; cutouts keep
their alpha test); coverage, far fade, incidence and strength stay as above.
See [Vulkan backend](../architecture/vulkan-backend.md#ray-traced-sun-shadows-raytracing).

See [render pipeline](../architecture/render-pipeline.md) for current-frame
versus early-replay fallback ordering, snapshot ownership, presentation and
reproducible GPU checks.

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
| `fONE` | 256 | `smType.h` (removed; now `src/core/GameUnits.h`) |
| `FLOATNS` | 8 | `smType.h` (removed; now `src/core/GameUnits.h`) |
| `DEFAULT_CONTRAST` | 300 | `smType.h` (removed; now `src/core/GameUnits.h`) |
| `DEFAULT_BRIGHT` | 160 | `smType.h` (removed; now `src/core/GameUnits.h`) |

---

## Key Structs

### smRENDVERTEX  (`smType.h` (removed; now `src/core/GameUnits.h`))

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
(`smType.h` (removed; now `src/core/GameUnits.h`)).

### smRENDLIGHT  (`smType.h` (removed; now `src/core/GameUnits.h`))

One slot in either the world (`smRendLight[]`) or object (`smRendObjLight[]`)
dynamic light pools.

| Field | Type | Purpose |
|---|---|---|
| `type` | int | Light type flags (e.g. `SMLIGHT_TYPE_OBJ = 0x00008`) |
| `x, y, z` | int | World position (fixed-point) |
| `rx, ry, rz` | int | Camera-space position (computed at registration) |
| `Range` | int | Attenuation radius (fixed-point) |
| `dRange` | int | `(Range>>8)^2` — squared integer radius for fast cull |
| `falloffDivisor` | int | `dRange >> 8`, with zero replaced by one; computed by both `ProjectedGeometry::AddDynamicLight` overloads alongside `dRange` |
| `r, g, b, a` | int | Light colour (0–255 range integer) |

### smMATERIAL  (`smType.h` (removed; now `src/core/GameUnits.h`))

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
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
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
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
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

`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`), function `smRENDER3D::AddObjectVertex()`.

### Path Selection

The object file header flag `OBJ_HEAD_TYPE_NEW_NORMAL = 0x80000000u`
(`smd_format.h` (removed)) selects between two lighting paths.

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
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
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
(`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)). This is called once when the stage
map is loaded, not per frame.

### Stage Light Vector

The stage has its own directional light vector, separate from the renderer's
`pLight`:

```cpp
// `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)  (smSTAGE3D constructor)
VectLight.x = fONE;       // 256
VectLight.y = -fONE;      // -256
VectLight.z = fONE / 2;   // 128
```

`VectLight` is an instance field (`smStage3d.h` (removed; now `src/game/world/Stage.h`)) and can be
overridden before `SetVertexShade()` is called. Login code at
`src/presentation/ui/login/HoLogin.cpp:774–776` sets it from a config value.

### SetVertexShade Algorithm

1. **Normal accumulation**: For every face, compute the cross-product normal
   `pn` via `SetNormal()`. Each face's `VectNormal[0/1/2]` (short[3]) is set.
   Each vertex accumulates the normals of all adjacent faces
   (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)).

2. **Per-vertex average**: `normal[cnt] /= NormalCnt[cnt]`
   (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)).

3. **Shade computation and vertex colour modulation**
   (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)):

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
(`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)), so by default the modulation is
equivalent to setting the channel to `gShade`.

4. **Transparency alpha**: After shading, any face whose material has
   `Transparency > 0` sets all three of that face's vertices to
   `sDef_Color[SMC_A] = 255 - (BYTE)(transp * 255)`
   (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)).

### AddVertexLightRound — Baked Point Lights

`smSTAGE3D::AddVertexLightRound()` (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`))
adds a baked point-light contribution on top of `sDef_Color`. Unlike the
runtime dynamic lights this uses a real `sqrt()` for accurate distance
attenuation. Clamped at 360 per channel (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)).

```
dRange = ((Range/256)*72 >> 8)^2
dist = sqrt( dx*dx + dy*dy + dz*dz )
eLight = fONE - ((Range>>8 - dist) << 8 / dRange)
dr = r * eLight >> 8
sDef_Color.R += dr   (clamped to 360)
```

### AddDynLight — Stage Light List

`smSTAGE3D::AddDynLight()` (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)) stores a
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

Pool capacity: `REND_LIGHT_MAX = 64` (`smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`)).

### AddDynamicLight Registration

`smRENDER3D::AddDynamicLight(type, x, y, z, r, g, b, a, Range)`
(`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)) routes by the `SMLIGHT_TYPE_OBJ`
(`= 0x00008`, `smType.h` (removed; now `src/core/GameUnits.h`)) bit in `type`:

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

World lights are cleared once per frame via `ClearLight()`. `src/presentation/ui/login/HoLogin.cpp:1981`
calls `smRender.ClearLight()` before registering dynamic lights each frame.

### SetDynamicObjLight (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

Applied to each visible vertex during `GeomVertex2D()` if
`bApplyRendObjLight && nRendObjLight`.

Distance cull: only runs when `z < ccDistZMin + (6*64)`.

For each of the `nRendObjLight` lights:

1. Axis-aligned bounding-box pre-test: `abs(sv->tx - light.rx) < light.Range`
   etc. for all three axes.
2. If inside: compute squared Euclidean distance in integer (post-shift):
   `dist = sx*sx + sy*sy + sz*sz` where `sx = abs(sv->tx - light.rx) >> FLOATNS`.
3. If `dist < light.dRange`: compute power and add to `sLight`.

```cpp
drg = light.falloffDivisor; // cached (drange >> FLOATNS), with zero replaced by one
power = (drange - dist) / drg;
r = (light.r * power) >> FLOATNS;
g = (light.g * power) >> FLOATNS;
b = (light.b * power) >> FLOATNS;
a = (light.a * power) >> FLOATNS;
AddLight( sv, r, g, b, a );
// clamp RGB sLight channels to 540; alpha is not clamped here
```

**Attenuation formula:**
```
R = Range >> 8                         // integer radius
divisor = (R*R) >> 8; if(divisor == 0) divisor = 1;
power = (R*R - d^2) / divisor          // integer division
channel_contribution = light_channel * power >> 8
```

Power is zero at the boundary (`d^2 == dRange`) and peaks near the light's
camera-space position.

The squared radius and `falloffDivisor` are derived together when a light is
inserted. Actor/world passes may temporarily set `Range` to zero and restore it;
the axis tests suppress the light during that interval without changing either
derived value. Native GPU light capture still observes `Range` and the existing
light-state revision; the cached CPU divisor is not a shader or serialized field.

### SetDynamicLight (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

Identical algorithm applied to the world (`smRendLight[]`) pool. Applied when
`nRendLight > 0`.

### sLight Clamp

Both `SetDynamicObjLight` and `SetDynamicLight` clamp `sLight[R/G/B]` to 540
after each light is added (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`),
`2328–2330`):

```cpp
if ( sv->sLight[SMC_R] > 540 ) sv->sLight[SMC_R] = 540;
```

This allows headroom above 255 for the specular overflow channel.

---

## 5. Per-Vertex Processing Pipeline: `GeomVertex2D()`

`smRENDER3D::GeomVertex2D(int ColorEffect)` (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))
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

### SetRendColor: sLight → bCol + bSpe (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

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
(`smDsx.cpp` (removed)).

### AddLight: Global Colour Tint (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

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

`smMATERIAL::SelfIllum` is a `float` field (`smType.h` (removed; now `src/core/GameUnits.h`)). When
it is non-zero, the material uses `SetD3DRendBuff2()` instead of
`SetD3DRendBuff()` to fill the draw buffer.

```cpp
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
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

In `SetD3DRendBuff2()` (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)), the diffuse
colour word is OR-ed with `0x00FFFFFF` before being written to the D3D vertex
buffer:

```cpp
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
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

### Constants (`smType.h` (removed; now `src/core/GameUnits.h`))

```c
#define SMMAT_BLEND_NONE      0x00
#define SMMAT_BLEND_ALPHA     0x01
#define SMMAT_BLEND_COLOR     0x02
#define SMMAT_BLEND_SHADOW    0x03
#define SMMAT_BLEND_LAMP      0x04
#define SMMAT_BLEND_ADDCOLOR  0x05
#define SMMAT_BLEND_INVSHADOW 0x06
```

### D3D Blend State Assignments (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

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
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
renderDevice.SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
```

The `D3DTBLEND_MODULATE` setting multiplies the texture colour by the vertex
diffuse colour (`bCol`). This is the fixed-function legacy blend state for
D3D3; it is overridden by texture-stage state setup when multi-texture is used.

### Alpha Test (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

When `MapOpacity == TRUE`:

```cpp
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);  // default 60
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
```

`AlphaTestDepth` is initialised to 60 at device init (`smDsx.cpp` (removed)).
Fragments with alpha < 60 are discarded.

### Z-Write Auto-Disable (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

When `ZWriteAuto == TRUE` (can be set externally):

```cpp
if ( lpMaterial->Transparency > 0.2f )
    renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
```

`ZWriteAuto` is `FALSE` by default (`smDsx.cpp` (removed) init). It must be
explicitly enabled if the caller wants automatic Z-write suppression for
transparent surfaces.

### Back-Face Culling (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))

```cpp
if ( lpMaterial->TwoSide )
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
```

---

## 8. Material Draw Ordering

`smRENDER3D::AddRendMaterialList()` (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`))
decides where each material goes in the draw order list `RendMatrialList[]`:

- **Front of list** (`RendMatrialList[0..RMatListCnt-1]`): materials where
  `MapOpacity == FALSE` AND `Transparency == 0` — i.e. fully opaque.
- **Rear of list** (`RendMatrialList[RMatListRearCnt+1..nMaterial-1]`):
  materials where `MapOpacity == TRUE` OR `Transparency != 0`.

The rear list is filled from the back of the array inward (ring-buffer technique):
`RendMatrialList[ RMatListRearCnt-- ] = MatNum`.

`RenderD3D()` (`smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)) draws:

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

`src/presentation/effects/makeshadow.cpp` (`src/presentation/effects/makeshadow.h`) does **not** contain any shadow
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
power         = (light.dRange - dist^2) / light.falloffDivisor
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

## Additional lighting contracts and verification limits

- **`smSTAGE3D::smLight[]` consumer contract**: `app/playmain.cpp::SetStageDynLight`
  registers eligible nearby DYNAMIC entries through `smRender.AddDynamicLight`.
  The modern bridge captures their position, radius, color and provenance for
  world/actor lighting. See [authored map lamps](#authored-map-lamps-and-lens-sprites)
  for intensity and lens-sprite behavior; registration is not performed by the
  GPU stage draw itself.

- **Actual `SelfIllum` value range**: `smMATERIAL::SelfIllum` is a `float` and
  only tested for `!= 0`. Whether the numeric value modulates anything (e.g.
  blend factor) beyond the binary on/off branch was not found in the code read.
  The OR-with-0x00FFFFFF in `SetD3DRendBuff2` is the only observed effect;
  the float value is not used in that function's body.

- **`smSetRendLightVect` call sites**: The function is defined at
  `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`). Its call sites were not systematically
  searched; it is known to be called in character/stage drawing to update
  `pLight` between render passes.

- **Multiple `SetD3DRendState` overloads**: There are at least three call sites
  for blend-state setup: the main path (lines 3885–3927), the Item2Pass path
  (around line 3700), and the OutLine path (around line 4317). The
  SHADOW/INVSHADOW handling in the Item2Pass and OutLine paths was not read in
  detail. The equations documented in Section 7 are from the main path only.
