# GLB Authoring Guide

This is the contract for glTF 2.0 binary (`.glb`) content made for the game:
field stages, stage objects (animated props) and models. It is written for the
people and tools that produce the files, including automated Blender export
pipelines. Every rule here is enforced or consumed by the current importer
(`src/smLib3d/src/ImportGlb.cpp`), cache (`src/smLib3d/src/Library.cpp`),
exporter (`src/smLib3d/src/ExportGlb.cpp`, the inverse of the importer),
collision (`src/game/world/Stage.cpp`) and renderer; a file that breaks a
"must" rule is rejected with an error naming the offending element.

Related references: [SMD / SMB Version 2](smd-smb-v2-format.md) for the
converted cache, [materials](materials-and-blend-modes.md#native-metallicroughness-and-unlit-materials)
for shading, [lighting](lighting-and-shadows.md) for time of day and lamps, and
[textures](textures-and-image-loading.md#block-compressed-physically-based-textures)
for GPU formats.

## 1. Files, names and placement

| Content | Name | Folder |
|---|---|---|
| Field stage | Same stem as the stage in the field table, e.g. `ricarten\village-2.ase` -> `village-2.glb` | `bin/Client/Field/<dir>/` **and** `bin/Server/Field/<dir>/` |
| Stage object (animated prop) | Same stem as its `AddStageObject` entry, e.g. `v-ani01.glb` | Same field folder, client and server |
| Model (NPC, monster, item) | Same stem as the model named by its `.ini` | Model folder, client and server |

- Game tables keep naming ASE files. A same-stem `.glb` replaces the missing
  `.ase`. The game loads an installed `<stem>.smd` first; it checks that SMD
  against a same-stem GLB only when the SMD is a GLB conversion and no
  same-stem `.ase` exists. Do not leave an `.ase` of the same stem.
- Keep the Client and Server copies byte-identical. The server converts the
  same GLB for collision and stores geometry and materials only; the client
  also publishes the textures.
- File names are matched case-insensitively. Two names that differ only in
  case are rejected as ambiguous.
- Delete a legacy `.smd` of the same stem before adding the GLB. The game keeps
  using a legacy SMD and silently ignores the GLB; an explicit authoring load
  refuses to overwrite it ("Refusing to replace a version-2 asset...").

## 2. Conversion and re-export

The first load converts the GLB into `<stem>.smd`; a self-contained GLB model
publishes no `.smb`. The client writes every embedded image once into
`smTextures/<hash>.png`, byte for byte when it is already a PNG. Large stages
take a while on this first load only.

The conversion carries the GLB's file write time. Replacing the GLB with any
other export is detected on the next load, even when the copied file is older
than the conversion, and the SMD is rebuilt. A GLB whose content did not change
is only revalidated. An importer revision change also rebuilds conversions.
Deleting `<stem>.smd` and `smTextures/` forces a full rebuild; it is never
required. Replace files while the game is closed, or before the field loads.

## 3. Container rules (must)

- Binary glTF 2.0 with exactly one embedded buffer. No `.gltf` + `.bin`, no
  external URIs.
- Images embedded in the buffer, 8-bit PNG (preferred) or JPEG. No WebP, KTX2
  or Basis. A 16-bit PNG makes the client conversion fail. At most 64 Mpixel
  per image (8192 x 8192). Height maps have no glTF slot; a material names
  one in its extras (section 6, parallax).
- Triangle primitives only (mode 4). No morph targets, no sparse indices, no
  Draco or meshopt compression.
- No cameras and no `EXT_mesh_gpu_instancing`; realize instances as meshes.
- Animated nodes use translation/rotation/scale, never `matrix`.
- Allowed extensions: `KHR_materials_unlit`, `KHR_texture_transform`,
  `KHR_materials_emissive_strength`, `KHR_materials_clearcoat`,
  `KHR_materials_sheen`, `KHR_materials_diffuse_transmission`,
  `KHR_mesh_quantization` and `KHR_lights_punctual` (stages only). Any other entry in `extensionsUsed`
  rejects the file; export without it.
- Every node is imported and its extras validated; only meshes and lamps of
  nodes reachable from the default scene are drawn.
- Vertex attributes other than those in section 5 (for example `COLOR_1`)
  reject the file.

## 4. Units, axes and winding

**Units.** One glTF unit is one game world unit, the same unit as the ASE
files. Do not rescale on export. Positions must stay within ±8,388,607 units
(the fixed-point range); game maps use a few tens of thousands.

**Axes.** The game world is left-handed; glTF is right-handed. The importer
reflects Z: glTF `(x, y, z)` after all node transforms is the game position
`(x, height, -z)`. A GLB therefore looks in the game exactly as it looks in
Blender or any glTF viewer, with the same layout and handedness. With the
Blender exporter's default **+Y Up**, Blender X is game X, Blender Y is game Z
and Blender Z is height, the layout of the original 3ds Max/ASE content. No
root object, mirror or axis trick is needed; do not add one.

**Winding.** Culling follows the glTF rule: under a positive determinant of
the transform that places the vertices, front faces are counter-clockwise;
under a mirrored (negative) one they are clockwise. For a skinned mesh that
transform is its first joint's bind (joint world × inverse bind), not the mesh
node. The importer converts either case to the game's winding, so export
normally and never flip faces by hand.

**Models (NPCs, monsters, characters).**
- +Y up, identity placement into game space.
- The model faces **glTF +Z**, the glTF front (Blender −Y, "front" view).
- Rest pose centred on x = z = 0 with the feet at y = 0. Collision radius and
  height come from the rest-pose bounds, not from an animation frame.
- Classic sizes: a player about 50 units tall, NPCs 45–50, large monsters 80+.
  The model `.ini` has no scale key; `*모델크기` in `.npc`/`.inf` scales only
  the drawing, not collision or attachments.
- Left and right are the same in Blender and in the game. Author over the
  original model converted by `PristonGlbExport` (section 11) to keep its
  proportions, joints and motion timing.
- Weapons attach to the classic joints (`Bip weapon01`, `Bip01 L Hand`,
  `Bip01 L Forearm`, `Bip-shield`, `Bip in01`, `Bip in-bow`, `Bip in-cro`,
  `Bip weapon05`, `Bip in07`, `Bip in08`, `Bip01 R Forearm`, `Bip01 L/R Foot`,
  `Bip01 Head`), along the joint's local +Y.

## 5. Vertex data

| Attribute | Rule |
|---|---|
| `POSITION` | Required. |
| `NORMAL` | Export smooth or custom split normals. Missing normals are replaced by flat per-face normals (faceted look). Normals drive PBR light, sun incidence on unlit world surfaces and pixel lamps. |
| `TANGENT` | Export (Blender: Include > Data > Tangents; MikkTSpace, W = handedness) whenever a normal or height map is used, so the game uses the basis the maps were baked in. When missing, MikkTSpace tangents are generated for those primitives, on the map's UV set, with glTF orientation (green toward decreasing V). Meshes without normal/height maps keep no tangents. |
| `TEXCOORD_n` | Any number of sets; each texture selects its set with `texCoord`. The exporter handles glTF's top-left UV origin; do not flip V manually. UVs outside [0,1] repeat unless the sampler clamps. |
| `COLOR_0` | Optional, `VEC3` or `VEC4`, float or normalized integer. **Linear** values in [0,1]; the shader clamps higher values. RGB multiplies base color in every material; on unlit world surfaces it is the baked light (section 7). **Alpha multiplies surface alpha, in the color and shadow passes: keep it 1.0** unless fading is intended, or `MASK` cutouts and `BLEND` surfaces vanish. |
| `JOINTS_n` / `WEIGHTS_n` | Skinned models. Weights are renormalized; a vertex with zero total weight is rejected. |

**Batches and LOD.** The renderer groups a stage by material and 512-unit XZ
cell; a material with fewer than 256 triangles in a cell is merged into a
2048-unit cell. Opaque batches that are not `late` get automatic levels of
detail when their 512-unit cell holds at least 256 such triangles across all
materials; levels are kept only while they remove 15% of the triangles within
16 units of error, with batch and cell borders locked. Opaque batches are drawn
nearest first; lamps are evaluated per pixel from a clustered list (no
eight-lamp limit per batch). The engine never welds vertices: keep smooth surfaces welded. Hard
edges and UV seams duplicate vertices and reduce, but do not disable, the
simplification. Many small materials mean many small batches (more draw calls,
no LOD): prefer fewer, shared materials and atlases. Nothing is streamed; the
whole stage and its textures stay resident.

## 6. Materials and textures

Two shading models are available per material:

- **Metallic/roughness (default):** lit by the time-of-day ambient (or the
  captured sky probe), the sun/moon with shadows and nearby lamps with shadows.
  Use it for surfaces with normal, roughness and metallic detail.
- **Unlit (`KHR_materials_unlit`):** authored light only, the classic look.
  Section 7 describes how time of day, night and lamps still affect it in the
  world.

| glTF input | Use | Color space / channels |
|---|---|---|
| `baseColorFactor`, `baseColorTexture` | Albedo and alpha | sRGB texture; alpha in A |
| `metallicRoughnessTexture` | Roughness and metallic | Linear; G = roughness, B = metallic (R may hold occlusion) |
| `normalTexture` (+`scale`) | Tangent-space normal map | Linear, glTF/OpenGL convention (+Y = green up). Only X/Y are read; Z is reconstructed |
| `occlusionTexture` (+`strength`) | Ambient occlusion | Linear; R |
| `emissiveFactor`, `emissiveTexture`, `KHR_materials_emissive_strength` | Glow that ignores light and night | sRGB texture |
| `KHR_texture_transform` | Per-texture offset/scale/rotation/`texCoord` | Baked into the vertex UVs |
| `priston_lightmap` (material extras, texture index) + `priston_lightmap_texcoord` (default 1) | Baked light (unlit) or baked sky visibility (lit) | sRGB; usually its own UV set |
| `priston_height` (material extras, texture index) + `priston_height_scale` + `priston_height_channel` (default 0) | Parallax relief | Linear; the selected channel, white at the surface |

- At most eight textures per material, each semantic once (layer maps below
  share the budget). Samplers (wrap
  repeat/clamp/mirror, all glTF filters) are honored; mipmaps are generated;
  trilinear textures get 16x anisotropic filtering.
- Textures are block-compressed on the GPU (BC7 color, BC5 normal, BC4 single
  channel). Use dimensions that are multiples of 4 (powers of two preferred);
  others stay uncompressed. Plan video memory: 2048² is about 5.3 MiB with
  mips in BC7; use 4096² only where it is seen up close.
- Do not bake lighting into metallic/roughness base color textures; use unlit
  plus `COLOR_0` for baked light.

**Reflections and roughness.** Only metallic/roughness materials show them.
An unlit material uses its base color, opacity, emission and **normal map**
(for sun incidence and pixel lamps, section 7); it ignores the
metallic/roughness and occlusion maps. For a
surface with relief and sheen (stone, wood, metal, wet ground, glass):

- Do not add `KHR_materials_unlit` to it.
- Export a normal map and `TANGENT`s, and an ORM image bound as
  `metallicRoughnessTexture` (G roughness, B metallic) and, when it has
  occlusion, also as `occlusionTexture` (R). Real roughness variation is what
  makes highlights and reflections visible; a constant roughness of 0.9
  without a map is almost fully diffuse.
- `roughnessFactor` and `metallicFactor` multiply the maps; keep them at 1
  when maps carry the values. Use metallic 1 only for bare metal.
- Reflections show the captured sky, the world around the player (the local
  probe), what the camera sees (screen-space reflections) and, with
  `RayTracing`, geometry off screen; there are no planar reflections.
- `COLOR_0` still multiplies albedo, so use it only for ambient occlusion or
  tint. The engine computes sun, moon, shadows and lamps itself; baking them
  in as well darkens the surface twice.
- Outdoors the night comes from the light itself (moonlight, the exposure);
  indoors these surfaces darken like classic stages (the night offset is
  applied in display terms before lighting). Lamps light them per pixel with
  shadows.

**Layers.** A metallic/roughness material may add the layers of physically
based shading (Blender's Principled BSDF exports them):

| Input | Use | Color space / channel |
|---|---|---|
| `KHR_materials_clearcoat`: `clearcoatFactor`, `clearcoatRoughnessFactor`, `clearcoatTexture`, `clearcoatRoughnessTexture`, `clearcoatNormalTexture` (+`scale`) | A clear varnish over the surface: lacquered wood, car paint, wet stone, polished leather. It reflects light and sky with its own roughness and normal (the surface's, unbumped, without its own map) and dims what lies below by its Fresnel | Linear; R intensity, G roughness |
| `KHR_materials_sheen`: `sheenColorFactor`, `sheenRoughnessFactor`, `sheenColorTexture`, `sheenRoughnessTexture` | The soft rim of fibres: velvet, cloth, felt, dust, peach skin; strongest at grazing light and view | sRGB colour; linear A roughness |
| `KHR_materials_diffuse_transmission`: `diffuseTransmissionFactor`, `diffuseTransmissionColorFactor`, `diffuseTransmissionTexture`, `diffuseTransmissionColorTexture` | Light through thin surfaces: leaves, paper, curtains, lampshades, ears. The share passes the surface from behind in its colour; the rest reflects | Linear A share; sRGB colour |
| `priston_subsurface` (material extras, `[r, g, b]` in 0..1) | Light scattered under the skin: each channel carries light past the shading terminator (skin about `[0.6, 0.25, 0.15]`, wax, marble, jade) | Linear |

- Layer maps take the texture stages a material's core maps leave free (the
  base colour's stage stays its own); a material with more layer maps than
  free stages is refused when it loads. Share images between channels (the
  clearcoat's R and G, the sheen's colour and roughness) and keep the count
  low: a character with base colour, normal, ORM and emission has three free
  stages.
- They are ignored on unlit materials (rejected on import); metallic surfaces
  transmit nothing.
- They follow the time of day, the sun, the moon, the lamps and their shadows
  like the rest of the material.

**Lightmaps.** glTF has no lightmap slot, so a material names one in its
extras: `priston_lightmap` is the index of a texture in the glTF `textures`
array, `priston_lightmap_texcoord` its UV set (default 1, a non-overlapping
unwrap). The image is sRGB, 8-bit, where white is full light.

- **Unlit:** the lightmap is the baked light per pixel. It multiplies
  `COLOR_0` (keep `COLOR_0` white, or use it as tint) and then follows
  section 7: night, time of day and lamps apply as for vertex light, without
  the banding and blur of vertex-baked shadows.
- **Metallic/roughness:** the lightmap is baked sky visibility and bounce,
  normalised so that white is open sky. It scales only the ambient (diffuse)
  light and the reflection's specular occlusion; the sun, moon, shadows and
  lamps stay dynamic and follow the time of day. Bake it without the sun.
- The Blender exporter does not write the extras object for a texture: add the
  lightmap image to `images`/`textures` and the two keys to the material in a
  post-export step.

Unlit and metallic/roughness materials can be mixed freely in one stage.

**Parallax (height maps).** glTF has no height slot either. A material names
the texture in its extras: `priston_height` is the index in the glTF
`textures` array, `priston_height_scale` the relief depth as a fraction of
the height texture's UV tile (above 0, at most 0.5; stone paving and walls
read well at 0.02-0.06), `priston_height_channel` the channel (0-3, default
0), so a height stored in the alpha of an ORM image needs no extra texture.
White is the surface and black the full depth.

- The height map is read through the base color's `texCoord` and
  `KHR_texture_transform` (identity without a base color texture). Every other
  map on that UV set must use the same transform; the lightmap is exempt and
  is never displaced.
- The engine marches the view ray through the height map (8 steps facing the
  surface, 32 at grazing angles) and shifts base color, normal,
  roughness/metallic, occlusion and emission together. It works on unlit and
  metallic/roughness materials and needs no tangents of its own, but export
  `TANGENT`s for the normal map as usual.
- Relief fades out where a pixel covers more than 1/64 of the height tile,
  so tile the height map with the material, not once across a building.
  Depth changes neither silhouettes, collision nor shadows.
- The Blender exporter does not write these extras for a texture: add the
  image to `images`/`textures` (or reuse the ORM texture with a channel) and
  the keys to the material in the same post-export step as lightmaps.

**Alpha modes.** `OPAQUE` ignores alpha. `MASK` cuts at `alphaCutoff` (foliage,
fences, grilles); cutouts also shape shadows. `BLEND` is drawn late without
depth writes and casts no shadow (glass, water, soft decals). Alpha is base
factor × texture alpha × `COLOR_0` alpha × opacity map. Only the alpha mode
decides blending; a base factor alpha below 1 has no other effect.

**Sides.** Set `doubleSided` only for thin surfaces seen from both sides
(foliage cards, cloth, fences). Everything else single-sided.

## 7. How unlit world surfaces are lit

Unlit materials on a stage, stage object or model in the world behave like a
classic baked stage: `COLOR_0` (times the lightmap) is the baked light. In
outdoor fields it is the tint of the base colour, lit in linear light by the
sky, the sun or moon and the lamps of the photometric light model; indoors it
is display light that the night offset reduces:

```text
outdoors: color = baseColor * (COLOR_0 * (sky(N) * ao + sun * max(dot(N, toSun), 0) * sunShadow)
                               + gameplayTint + lamps) + emission
indoors:  light = sRGB(COLOR_0) - nightOffset + lamps         # classic vertex light, may go negative
          display = sRGB(linear(sRGB(baseColor) * clamp(light)) + emission)
```

- `COLOR_0` is the baked light. Pure white is the brightest authored light.
  To reproduce a classic display light byte `L` (0..255), store
  `srgbToLinear(L / 255)`; a Blender *byte color* attribute holding `L`
  exports exactly that.
- Indoors the night offset is the sky's darkness plus its colour tint,
  subtracted from the display light (dungeons and rooms usually 110). The
  offset is not clamped before lamps are added, so a vertex darker than the
  offset absorbs lamp light first, as on classic stages. Outdoors it does not
  apply: the moonlight and the exposure make the night. Do not bake night into
  the file.
- The sky, the sun and the moon follow the time of day and weather outdoors,
  using the normal-mapped normal for sun incidence.
- Lamps (section 9) add light at night. In the default pixel-lamp mode their
  incidence uses the normal-mapped normal; the `PointLighting=vertex`
  graphics setting lights by distance only.
- Emission adds linear light on top of the lit colour and may exceed white
  (bloom): lamp cores and windows stay bright at night.

Consequently a stage should carry its daytime baked light (shadows, occlusion,
bounce) in `COLOR_0`; if it has none, omit `COLOR_0` and the surface is lit
only by the environment.

## 8. Surface semantics (collision, water, ice, draw order)

Material custom properties exported as glTF `extras` select game semantics.
In Blender: Material Properties > Custom Properties, then export with
**Include > Custom Properties** enabled. Values are strings.

| Property | Values (default first) | Effect |
|---|---|---|
| `priston_collision` | `"solid"`, `"none"` | `none`: characters walk through it and cannot stand on it. |
| `priston_surface` | `"ground"`, `"ice"`, `"water"` | `ice`: slippery solid floor. `water`: passable surface whose height movement reports as the water level, as classic water; implies no collision. |
| `priston_render` | `"normal"`, `"late"`, `"hidden"` | `late`: drawn after the other stage geometry (water planes, overlapping decals). `hidden`: invisible collision (walls, proxies); shown only by the collision debug view. |

Without properties a material is solid ground, drawn normally. Collision uses
the render triangles of solid materials (stage objects never collide): a
character stands on the highest solid face less than one step above its feet
(10 units on the client, 20 on the server) and is blocked by solid faces
crossing its path between 12 units and three quarters of its height. Floors
and walls may use triangles of any size. Therefore:

- Mark grass, flowers, foliage cards, canopies, hanging cloth, small debris,
  ground decals and light shafts `priston_collision = "none"`.
- Model simplified invisible walls or ramps with a `hidden` material where the
  visible mesh is too detailed or leaves gaps.
- Mark water planes `priston_surface = "water"` (usually with `late` and
  `BLEND`). Translucency alone does not make a GLB surface water.

Rejected combinations: `water` with `solid`, `ice` with `none`, `hidden` on a
non-solid surface. Any other `priston_*` name, a value outside the table, or a
`priston_*` property placed on an object or mesh instead of the material is an
error. Other custom properties are ignored.

| Classic ASE material tag | GLB equivalent |
|---|---|
| `pass:` | `priston_collision = "none"` |
| `notpass:` | default (solid) |
| `orgwater:` | `priston_surface = "water"` |
| `water:` | Passable; it was water for movement only through material transparency, so use `priston_surface = "water"` when the surface must report water (wave animation is not rendered for native stages) |
| `ice:` | `priston_surface = "ice"` |
| `render_latter:` | `priston_render = "late"` |
| `wall:` | `priston_render = "hidden"` |
| `wind*:` | No sway for native stages; these materials were passable, use `priston_collision = "none"` |
| `blend_*:`, `bs_*:`, `fs_*:` | Use glTF alpha modes, emission and `KHR_texture_transform` |

## 9. Lamps (stages only)

Point lights of `KHR_lights_punctual` become the stage's dynamic lamps, like the
classic `dynamic:` light objects. Export with **Include > Punctual Lights**.

- Type `point` only. The light's node must be in the scene and must not be
  animated (nor any ancestor).
- Position: the light node's world position (same axes as the stage).
- Color, classic lamps (the default): `color × intensity`, where 1.0 per
  channel is the classic full lamp byte 255. Values above 1 are stronger lamps.
  The engine reads `intensity` as a plain multiplier, so choose the exporter's
  lighting mode (or post-process) so that it is not converted to physical units.
  The lamp falls off as `1 - d²/r²`, like classic stage lamps; lamps converted
  from SMD/ASE stages are exported this way.
- Color, photometric lamps (`priston_lamp_photometric`): glTF's own unit,
  `color × intensity` in candela, as Blender writes it with the **Standard**
  lighting mode (watts converted at 683 lm/W over 4π). The lamp falls off with
  the inverse square of distance (one world unit is 3.5 cm), ends smoothly at
  its range and is shown through the time-of-day exposure (EV100 metered from
  daylight, about 15 at noon and 12 at dusk, 4 at night): an 800-lumen bulb
  (about 64 cd) lights its surroundings at night like a classic full lamp at
  about one metre, starts to show at dusk and is invisible by day. See
  [photometric lamps](lighting-and-shadows.md#photometric-lamps-exposure-and-sphere-lamps).
- Range: the lamp's reach in world units. A classic stage light whose stored
  range is `r` (`Light::range`, where 1.0 is 256 units) reaches `r × 256`.
  Blender lights have no range and its exporter drops `KHR_lights_punctual`
  `range`, so set the custom property `priston_lamp_range` (a number, world
  units) on the light object; it takes precedence over `range`. One of the two
  is required.
- Custom properties on the light object (booleans):

| Property | Effect |
|---|---|
| `priston_lamp_night` | Follows the night lamp curve: off by day, fading in at dusk. Without it the lamp scales with darkness. |
| `priston_lamp_flare` | Draws the lens flare sprite. |
| `priston_lamp_baked` | Its light is already in the stage's `COLOR_0`; it lights only props and characters. |
| `priston_lamp_pulse` | The classic pulsing lamp. |
| `priston_lamp_photometric` | Color and intensity are candela with physical falloff (above). |

- `priston_lamp_radius` (number, world units, from 0 to below the range):
  radius of the emitting sphere, Blender's light radius. Physically based
  surfaces show a sphere lamp's highlight with its size; every surface is lit
  as if no closer than the sphere. Zero or absent: a point.

Models and stage objects must not contain lights.

## 10. Stage objects and model animation

Only TRS node animation and skins are supported (no morph targets, no
`weights` channels). Clip times are seconds of a 4800-tick clock, the ASE
clock.

**Stage objects** use the stage's world axes and loop their **first** clip.
Like classic props they advance 2000 ticks per real second, so a clip plays
2.4 times slower than its seconds: scale key times by 2000/4800 to get real
time. The loop restarts at tick 160.

**Models** use only their **first** clip. The `.ini`/`.inx` motion table cuts
it into motions: INI frame N is clip time N/30 s (160 ticks), so every motion
(stand, walk, attack, die, skills) lives in clip 0 on one timeline, with
`EndFrame` below `duration × 30`. Never split motions into separate clips: other
clips are ignored. Set the Blender scene to **30 fps**, so Blender frame N is INI
frame N.

**Swappable meshes on an SMB rig.** Player armors and heads are meshes the game
binds to the class rig the model index names (`*동작파일`, or a `*파일연결` link
such as `M1Bip.in` → `m1.smb`), keeping the rig and swapping the mesh. A GLB can
take that place: a same-stem GLB of the mesh the index names (for example
`char/tmABCD/tmbA01.glb` for `tmbA01.ASE`), skinned to joints with the rig's
names. `smLib3d::Load` binds it by joint names (`BindSkeletonByName`): nodes that
the SMB names become the SMB's nodes and are animated by it; every skin joint
keeps the GLB's inverse bind; the GLB's own tracks on rig joints are ignored and
reported. A skin joint the SMB lacks rejects the file. The GLB needs no
animation; `PristonGlbExport` writes these meshes without it, with the rig in its
rest pose so Blender binds them (scene property `source_skeleton` names the SMB).
Remove the legacy same-stem `.smd`: the game loads a compiled SMD before a GLB.
The conversion is cached like any GLB; the binding is resolved against the
current SMB on every load, so replacing the SMB needs no reconversion. Verified
on the original Mechanician body: the GLB over `m1.smb` poses identically to the
SMD over `m1.smb` on every frame (`glb-export-original-armor-rig`).

Key times are float32 seconds; the importer moves a time within float rounding
of a whole tick onto that tick, so durations measured in ticks
(`ceil(duration × 4800)`) are exact.

When an `.inx` selects motions of merged motion files (`MotionFrame`), each
selector addresses an interval of the timeline. Store the intervals as the scene
custom property `priston_motion_ranges`: `[start, end, start, end, ...]` in
seconds, one pair per merged file, in order. `PristonGlbExport` writes them
from the SMB.

Each node with a mesh becomes one mesh named after the node, with one
primitive per material. INX LOD groups (`*정밀모양`, `*보통모양`, `*저질모양`)
select meshes by that name; omit them to draw every mesh.
See [character model files](../data/character-model-files.md).

**Scene custom properties** (Blender: Scene properties > Custom Properties;
export with **Include > Custom Properties**):

| Property | Value | Effect |
|---|---|---|
| `priston_motion_ranges` | array of numbers, pairs of seconds | INX `MotionFrame` intervals (above) |
| `priston_bounds` | `[min x, y, z, max x, y, z]` | Authored bounds: model collision radius and height, stage minimap rectangle. Without it they come from the rest pose. |
| `priston_pivot` | `[x, y, z]` | Stage-object anchor point. Without it the first non-joint node is the anchor. |

Other scene properties (for example `source_motions`, the INX motion list the
converter writes for timeline markers) are ignored by the game.

## 11. Converting original content (`PristonGlbExport`)

`PristonGlbExport` (target of the same name, `tools/GlbExport.cpp`, built with
the engine) converts original SMD/SMB (version 1 and 2), ASE and `.inx` model
indexes into GLB through the engine's own importers and `smLib3d::ExportGlb`.
Use it, not the older C# `ptgltf`, as the starting point of every remake.

```
PristonGlbExport <input.inx|.smd|.smb|.ase> --content-root <game dir>
                 [--stage | --stage-object | --talk] [--skeleton file.smb]
                 [--no-animation] [--index motions.inx] [--output file.glb]
                 [--compare edited.glb] [--check max-vertex-deviation] [--no-verify]
```

- Characters follow the game's split of mesh and rig:
  - a mesh with `--skeleton <smb> --no-animation`: skin bound to that rig, rig
    in its rest pose, no clips; scene property `source_skeleton` names the SMB
    and `source_mesh_groups` the index's LOD groups (with `--index`);
  - a rig `.smb` (with `--index` of the descriptor that owns its motion table):
    nodes and the single motion timeline, `priston_motion_ranges`, and for
    Blender timeline markers `source_motions` (motion name, state and absolute
    start/end frames);
  - a talk `.smb` with `--talk`: the face rig and its clips `source` and `talk`.
- `.inx`: the model with its SMB motion timeline as one clip (the self-contained
  form), resolving the link file when the index has one.
- `--stage`: a field stage: unlit materials, linear `COLOR_0` from the baked
  light, collision/water/ice/late/hidden semantics, dynamic lamps with their
  flags and range, minimap bounds. Non-dynamic source lights are not drawn by
  the game and are not exported.
- `--stage-object`: an animated field prop (`v-ani*`); only the materials it
  draws are exported.
- `--no-animation`: skeleton and skin without the timeline, for armor sets
  that share their class timeline; export that timeline once from the SMB.
- Classic materials become metallic/roughness (models) or unlit (stages) glTF
  materials with the original texture decoded to PNG (a separate opacity mask
  is merged into alpha). The classic blend mode and texture list are kept as
  `source_blend`, `source_textures` and `source_surface_flags` material
  properties for reference.
- Identical triangle corners are welded, so Blender edits connected surfaces.
  Names that are not UTF-8 (CP949) are converted.

After writing, the tool imports the GLB again and reports: posed vertex
deviation on every game frame (30/s) of the timeline, timeline length in ticks,
motion intervals, surface semantics per material and lamp position, range and
flags. `--compare edited.glb` runs the same checks on a GLB exported by another
tool (for example after a Blender round trip); `--check` makes the tool fail
when a semantic differs or the vertex deviation exceeds the limit; `--no-verify`
skips the checks for batch conversion; `--native file.smd` writes the game's
native SMD/SMB of the loaded source instead of a GLB (a bound mesh names its SMB
relative to that file). Pose sampling, simplification and the
checks run on all CPU cores: a 366 s player class timeline (18 merged motion
files) exports in 9.6 s, 12 s with the checks. CTest runs
it on the original content in `tests/assets_test/Client`
(`glb-export-original-*`). That folder is the only store of the originals: every
load from it uses `MigrationPolicy::ReadOnly` (a migrating load rewrites the
source in place), and tests copy a file out before loading it any other way. `tools/convert_original_assets.py` converts the whole
original client and writes a verification report: from every model descriptor
(`.inx`, or a text `.ini`/`.inf` without one) one `<mesh>.glb` per named mesh
(bound, no animation), one `<motion>_rig.glb` per motion SMB (following
`*파일연결` links, e.g. `char/tmABCD/m1_rig.glb` with the markers of
`M1Bip.inx`) and one `<talk>_rig.glb` per talk SMB; stages, props, items and
effects directly; SMB that no descriptor uses are skipped. Player content is
grouped per class (`char/tmABCD/<class>/{bodies,heads}`), drop items per item
family (`DropItens/<category>/<kind>`), character meshes no descriptor names go
to `_unreferenced/`, and sources in formats smLib3d does not read (stage
`Ver 1.01`, newer encrypted models) are skipped. Details:
`assets/AI-documentation/conversion.md`.

**What cannot be carried.** Bone transforms of the original animations are
affine and sometimes sheared (scale applied before rotation, non-orthonormal
rotations); glTF and Blender bones hold translation, rotation and scale only.
The converter fits the closest rotation and scale (polar decomposition) and
samples nonlinear source curves until linear keys reproduce them. Measured:
Acero (monster) 1.85 units at the worst vertex and frame, 0.015 mean; Ahin
(NPC) 0.23 / 0.006; the knight class timeline (366 s) 3.8 / 0.06. The source
shows the bind pose on the single last tick of tracks with an exclusive end;
the export ends on the pose the timeline reaches instead. Classic per-vertex
lighting vectors, authored collision plane coefficients, texture scrolling,
second texture layers and texture animation are not exported: remade assets use
the engine's lighting, their own geometry for collision and new materials.

**Blender round trip.** Import with default settings into a scene set to
30 fps; export GLB with **Include > Custom Properties** and **Punctual
Lights**, **Animation > Sampling** off (the keys are already exact) and the
default +Y Up. Verified: `village-2` stage geometry, all 267 drawn materials'
semantics and all 79 lamps identical after a Blender round trip; Acero's
animation identical to the direct export.

## 12. Export checklist

1. `.glb`, one buffer, 8-bit PNG/JPEG images, no compression extensions, no cameras.
2. +Y Up on export, no root mirror, no unit scaling; models face glTF +Z (Blender front).
3. Normals exported; tangents exported where normal maps are used.
4. Base color and emission sRGB, other maps linear; normal maps +Y.
5. `COLOR_0` linear with **alpha 1**: daytime baked light for unlit world
   materials, only occlusion/tint for metallic/roughness ones.
6. Surfaces meant to shine: no unlit extension, normal map + tangents, ORM;
   relief as `priston_height`/`priston_height_scale` on the base color's UVs.
7. Alpha mode per material; `doubleSided` only on thin surfaces.
8. `priston_*` material properties for everything passable, water, ice,
   hidden walls and late surfaces; custom properties included in the export.
9. Lamps: point lights with `priston_lamp_range` (or `range`), intended `intensity`, lamp flags.
10. Models: one timeline in clip 0 at 30 fps; scene properties `priston_motion_ranges`,
   `priston_bounds` and `priston_pivot` kept when present.
11. Same file in `bin/Client/...` and `bin/Server/...`, no same-stem `.ase`.

## 13. Import errors

| Message (prefix) | Cause |
|---|---|
| `Unsupported GLB extension (export without it)` | An extension outside section 3. |
| `GLB must contain a single embedded binary buffer` | `.gltf`/external buffers or several buffers. |
| `GLB texture must be embedded as PNG or JPEG`, `Unsupported GLB image encoding` | External or WebP/KTX2 images. |
| `GLB requires triangle primitives without morph targets or Draco compression` | Lines/points, shape keys or Draco. |
| `GLB importer accepts model nodes and stage lamps` | Cameras or GPU instancing. |
| `GLB lamp '...' belongs in a stage file` / `must be a point light` / `needs a finite range` / `is animated` | Section 9. |
| `GLB material '...': ... is not a material property`, `must be one of` | Misspelled property or value (section 8). |
| `GLB node '...'` / `GLB mesh '...': ... is not a node/mesh property` | A `priston_*` property on the object or mesh data instead of the material. |
| `GLB material '...': priston_height ...` / `priston_height_scale and priston_height_channel need priston_height` / `Invalid height map depth` | Height map extras incomplete, a missing texture, a channel above 3 or a depth outside (0, 0.5]. |
| `Maps sharing the height map's UV set must share its texture transform` | A normal/ORM/emission map on the base color's UV set with another `KHR_texture_transform`. |
| `Refusing to replace a version-2 asset...` | An authoring load met a legacy SMD of the same stem (the game itself silently keeps the SMD). |
| `RGBA8 migration refuses to truncate a 16-bit texture` | A 16-bit PNG (client conversion). |
| `Ambiguous asset filename` | Two files differing only in case. |
