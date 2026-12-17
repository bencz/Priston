# Geometry, Models, and Skinning

## Purpose

The active renderer uses native GPU vertex/index buffers and skinning in
`src/render`, through the Vulkan backend. The object, loader, fixed-point and
normal-encoding details below remain relevant to its input. Descriptions of
software rasterization, `src/shared/smLib3d` paths and old line numbers in the
detailed reference are historical; current engine sources are `src/smLib3d`.
Use [render pipeline](../architecture/render-pipeline.md) for active submission
and immutable snapshot ownership, not an obsolete device API.

This document describes how 3D character and object models are represented in memory, how the
node hierarchy is built and animated, how physique (vertex skinning) transforms skinned meshes
at runtime, and how transformed geometry is submitted to the software rasterizer. The system
covers two runtime classes (`smOBJ3D` and `smPAT3D`) and the loader code that fills them from
binary `.smd`/`.smb` files or from raw `.ase` ASCII source.

## Active GPU normals, shading and model detail

### Portable asset evaluation

The portable `smLib3d::Model` owns validated immutable geometry, hierarchy,
materials and clips. Each `smLib3d::Pose` owns its local/world matrices and
skinning palettes; callers must keep one pose per independently animated instance.
`Pose::Evaluate(clip, seconds, loop, rotationEnd)` samples the clip without
advancing any gameplay clock. `NoIndex` selects the bind/rest pose. Imported
Priston animation ticks convert to seconds by division by 4800, independently
of the game's update rate. A non-looping sample clamps to the clip duration.

`Pose::Evaluate(clip, seconds, root, loop, rotationEnd)` also sets the instance
root. It samples local transforms before rebuilding the hierarchy and skin
matrices once; the inverse skin matrices are computed on first use after it
(`InverseSkinMatrices`, CPU `Skin`), since GPU skinning derives its normals
without them. Each matrix track keeps a cursor in the pose: while the time stays
in the segment it sampled last, the segment search and its end matrix (a product
for source segments, `MatrixSegment::To`) are reused. A 62-node rig evaluates in
6.4 microseconds instead of 13.4, with the same bits (the chain evaluation of
`EvaluateNodeWorld`, which keeps no cursor, is compared with it). A linear quaternion track's keys are normalized once
when its `Model` is built (`Model::NormalizedRotations`), and its slerps take them as they are (`SlerpNormalized`;
`Slerp` is that slerp of the two keys normalized, so the result is the same): a slerp costs 53 ns instead of 106, the
two normalizations' `std::hypot` having been half of it; `pose-rotation-keys` compares the pose with the raw keys'
slerp bit for bit. The rest of the sampling stays scalar on purpose: `std::hypot`, `std::acos` and `std::sin` have no
vector form that rounds as the C library does, and pose bits feed attack and launch points. On success its results are bit-identical to
`SetRootTransform(root)` followed by the ordinary `Evaluate` with the same
arguments. Both overloads use the same sampler, matrix arithmetic and singular
inverse fallback. The root must be finite and affine; mirrored, nonuniform and
singular scales are permitted. It may reference a matrix currently owned by the
pose. Neither overload advances clocks, dispatches events or applies talk tracks.
The actor animation helper uses the rooted overload for body/head poses,
retaining their distinct frame, scale and motion-window inputs.
`StageObject::Evaluate` also uses it for nonnegative `frameTicks`, preserving
the authored pivot and the non-looping `frameTicks / 4800.0` sample. A negative
explicit prop frame changes only the root through `SetRootTransform`, retaining
the last sampled local pose. Evaluation does not advance the prop's clock.

The ordinary evaluation and `SetRootTransform` remain eager: world and palette
accessors are current on return. Rooted evaluation validates the root before
sampling and assigns it only after sampling succeeds. Like ordinary evaluation,
a sampling failure can leave partial local state while world/palette matrices
retain their previous values (an out-of-range clip resets locals to bind before
throwing). After such a failure, evaluate a valid clip/rest pose before consuming
the pose. This is not a deferred-update API or a thread-safe mutation interface;
each concurrently evaluated instance requires its own pose.

`rotationEnd` is optional, finite, nonnegative and expressed on the same absolute
clip timeline as `seconds`. For imported affine rotation segments, when the next
key is strictly later than `rotationEnd`, evaluation uses the segment's starting
matrix. A key exactly at the boundary still interpolates. Translation and scale
continue sampling normally, and authored quaternion tracks are unaffected. This
preserves `smOBJ3D::GetRotFrame`'s end-frame rule; clamping the complete pose time
would incorrectly freeze translation and scale as well. The caller supplies
`SMotionStEndInfo::EndFrame / 4800.0` while the game motion controller remains the
owner of frame advancement and event dispatch.

`MergeSkeletons(sources, limits, policy)` remaps nodes by folded name in input
order. Duplicate node names within an input are rejected. It records one
`Asset::sourceMotionRanges` interval per **input asset**, including repeated
inputs and zero-length static sources. An INX `MotionFrame` selects this table
using a one-based index; its interval start becomes a game frame offset at 30
authored frames per second. Apply that offset once. Source-file selection must
not be replaced by track or clip indices.

The default `MatchingBind` policy requires matching parent identities and both
local and inverse-bind matrices. Each component must satisfy
`abs(a-b) <= 1e-6 + 1e-8 * max(abs(a), abs(b))`. It concatenates all ordinary
clips of an input; its range spans those clips. Different reference poses are
rejected rather than implicitly retargeted.

Priston INI motion lists explicitly use `FirstSourceReference`. Their exports
can have different reference poses and incomplete parent hierarchies. Each
joint's first occurrence owns its parent name, bind and missing-channel defaults;
later occurrences contribute channels. The importer retains these authoring
values as native `SkeletonReference` metadata. Parent names are resolved after
all sources are collected. This policy requires unmerged Skeleton inputs, or
unmerged Talk inputs throughout; absent authoring references require reimport.
It performs source composition, not retargeting between arbitrary rigs. See the
[format reference](smd-smb-v2-format.md#priston-motion-list-composition) for
duration, channel-boundary and failure rules.

Dropped world items, character bodies, heads, equipment, stage props and effect
models use the native evaluator and submission described below. The historical
pattern sections retain the source format and evaluation reference; their
runtime classes have been removed and are not the current ownership contract.

### Game model ownership and dropped items

`assets/models/PatternCache.cpp::LoadCharacterModel` is the game cache boundary.
Its shared `CharacterModel` contains the immutable native Model, optional talk Model,
texture base directory, decoded INX metadata, rest-pose bounds and game-unit
dimensions. Cache identity uses the normalized absolute path; geometry identity
also includes the external skeleton and import role. Full keys are compared,
not just the historical additive filename checksum. Cache records are weak;
items and actors hold shared ownership. A mutex serializes loading because the
existing metadata parser retains process-local scratch.

Game motion metadata remains shared mutable state, independently of native
geometry and clip data. `CharacterModel::metadata` is mutable so the existing
NPC `ActionPattern == 12` controller can persist its blocked-walk transition
from WALK to STAND in the selected motion record. Actors using that same cached
character metadata observe the changed state on subsequent selection, as in
the original game cache. `smMotionInfo`, `smMotionInfo2` and `MotionInfo` borrow
mutable records pinned by body/head ownership. The game thread owns these
updates; the loading mutex does not authorize concurrent gameplay mutations.
A local per-tick flag or actor-private metadata copy is not equivalent.

Explicit game removal calls `RetireCharacterModel`: actor `Close` retires its
head, body and equipment; item `Close` retires its model; equipment replacement
retires the previous hand model. Client retirement holds at most 32 pending
shared references and drains the entire batch on the thirty-third release.
Repeated references count as separate releases. Server retirement preserves
the last `CharacterModel` reference for subsequent spawns; an active actor,
preload or previously retained entry already supplies ownership otherwise.
These policies do not add models to startup preload lists. Direct body/head
replacement and conversion-only temporary loads release their old references
normally. Retirement holds shared character data, never actors or mutable poses.

`ClosePatterns` releases preloads and calls `ClearModelCache`, which clears weak
records, animation interning records and retirement pins. Changing the startup
reimport policy clears those same cache records. Existing consumers remain
valid through their independent shared ownership. Object destruction releases
members directly; it does not submit new retirements during static teardown.

Externally skinned SMDs retain a shared immutable SMB Model through
`Asset::skeleton`. The SMB owns bone transforms, animation channels and INX
source ranges; SMD publication contains only mesh-owned nodes and animation,
plus a relative dependency and bone-name palette. The common loader supplies
the same cached SMB to bodies, heads, NPCs, monsters and effects. A new mesh does
not reread its live SMB. `Model::Data()` exposes the resolved node/clip view for
existing evaluators and socket consumers; it does not duplicate shared channel
arrays. Node metadata and clip pointer tables are assembled per model. See the
[external binding layout](smd-smb-v2-format.md#external-smb-binding-metadata-version-6).

The same cache also owns `smLib3d::AnimationTrackCache`. Each native
`AnimationClip::tracks` element is a `shared_ptr<const NodeTrack>`, published
after import/composition finishes. Loading distinct SMD files interns identical
tracks by content, including node index, intervals, defaults, flags,
interpolation modes and all channel values/tangents. A fingerprint selects
candidates; a full field comparison is required before sharing. This supports
older self-contained SMDs that embed identical tracks. Bound SMDs skip this
fingerprinting because their immutable channels already come from the cached
SMB. Geometry stays mesh-owned; poses retain independent clocks and matrices.

The track cache holds only weak pointers, sweeps expired entries during loading
and is cleared with the model cache when the reimport policy changes. The last
model/pose owner releases channel storage; cache entries do not pin it. Importers
and skeleton composition edit private `NodeTrack` values and publish immutable
tracks. Editing an existing asset's track requires constructing a replacement,
so copies and render variants cannot mutate another model's animation.

`ModelPreload.cpp` retains frequently used models in `preloadedModels` until
`ClearPreloadedModels()`. `LoadFolder_Ini(..., OftSave=true)` participates in that
preload lifetime. Its conversion-only `OftSave=false` branch loads and publishes
one model at a time and releases its temporary shared pointer immediately; it
does not accumulate every decoded model in the directory. Existing consumers
and the explicit preload set retain their independent shared ownership.

When an INI lists motion sources and its target SMB is absent, `smModelDecode`
loads those sources in declaration order, composes the selected Skeleton/Talk
role and saves the native SMB before loading the body. An existing SMB of either
generation is left to the native loader for validation and conversion; its mere
presence does not imply validity. A corrupt existing binary fails loading.
Neither a native signature nor an absent INX triggers recomposition of an
existing SMB. INX stores source-local frames; only the loaded `CharacterModel`
copy receives range offsets. An external skeleton owns repeated Bip nodes in
the body ASE and supplies its animation and source range table.

`LoadModel(path, directory, skeleton, role)` exposes the same native cache for
consumers without INI/INX character metadata. Both entry points share the mutex,
weak model records, dependency/role key and conversion policy; there is no second
sky/effect file loader. The caller receives the resolved texture directory and
owns any presentation-specific variant and mutable Pose.

Runtime model loads set `preferCompiled=true`: an installed SMD/SMB wins over
a same-stem ASE/GLB source, including external skeleton resolution. Ordinary
loads do not revisit source/dependency digests for an existing native binary.
The INI motion-list loader uses the same preference when composing an absent
target SMB. Explicit reimport overrides this preference and requires sources.

The loader uses `MigrationPolicy::Upgrade`, `keepSourceBackup=false` and
`MissingTexturePolicy::PreserveReference`. The `_W_SERVER` compilation of
`PatternCache.cpp` additionally sets `migrateTextures=false`: both character and
terrain requests retain geometry, animation, ranges and game dimensions, but
perform no texture searches, image conversion or PNG publication. The client
retains image migration. This is a caller policy; the shared portable codec does
not infer application roles or compile out model data. Conversion diagnostics are logged;
missing geometry, invalid metadata, absent motion ranges and game integer
overflow reject the load. Missing texture references survive for the existing
texture cache to diagnose. INX paths retain their 64-byte contract; direct
ASE/SMD/GLB loads do not narrow filesystem paths to an INX field. Game dimensions
use the asset's authored bounds when present, preserving the original model's
stored radii even when inverse-bind quantization changes its rendered extent.
Width is max(abs(X), abs(Z)); height is max(abs(Y)), both converted with fONE=256
and checked before narrowing to game integers. An asset without authored bounds
(including GLB or older V2 metadata) falls back to skinned rest-pose vertices.
`CharacterModel::bounds` always describes rest-pose geometry; it is separate from
the gameplay dimensions. `portraitHalfWidthFixed` is computed in the same load-time
skinning pass, using meshes with at least `max(32, maximumMeshFaceCount / 4)`
triangles. It is the maximum absolute rest X/Z coordinate in Q8 units, rounded up,
or `widthFixed` when that selection has zero extent. Portrait camera fitting reads
this cached radius; it does not construct or skin a pose while drawing the UI.
The [metadata layout](smd-smb-v2-format.md#directory-nine-32-byte-entries)
documents the serialized authoring dimensions and importer units.

### Actor animation, attachments and retirement

`game/actors/ActorAnimation.cpp::smCHAR::SetModels` constructs body, optional head
and optional speech poses before replacing the published models. Body/head
metadata pointers refer into the pinned `CharacterModel` objects.
`ModelLoadMode::Replacement` preserves the queued loader's two STAND selections;
`Initial` preserves one STAND selection followed by motion index zero. The new
head and speech display flags are installed after these selections, so a head
with a separate skeleton cannot clear the speech bit during initialization.
Motion selection retains the previously bound head fallback until that point.
If that fallback head is removed, the selected record is reset to body motion
zero rather than retaining a pointer into released metadata. With no valid body
motion, the pointer remains null. The mode does not change animation stepping,
candidate filters or the random choices made by `SetMotionFromCode`.
`ChangeMotion` selects a metadata record; frame advancement and skill events
remain in the existing actor controllers. Invalid motion indices leave the
current record unchanged. The INX `MotionFrame` offset applies to body motion
files only; `TalkMotionInfo::MotionFrame` denotes the talk category, not a
one-based source-file index.

`EvaluateModels` samples body/head at game ticks divided by 4800. Character
instance scale (`wPlayClass[1]/256`, or one for zero) belongs to their root
transform. A head built on the body's skeleton (the same nodes, hierarchy, rest
and bind transforms and the same shared tracks, `Pose::SameEvaluation`, decided
once in `SetModels`) takes the body's evaluation at the same ticks
(`Pose::AdoptEvaluation`, 0.45 microseconds) instead of sampling it again (13);
its speech overlay applies after, as before.

`EvaluateModels` remembers what it last showed (`smCHAR::Shown`: the poses'
`Pose::Revision` after it, the ticks, root, motion window and speech frame);
the same inputs evaluate nothing. Its `interval` lets the shown sampling lag the
actor's frame while the same motion goes on: within it only the root follows
the actor (`SetRootTransform`, the bits a full evaluation of the held ticks at
that root gives, about half its cost), and nothing at all for an actor that does
not move. `ActorAnimationInterval` gives 30 samples a second beyond 512 world
units or off screen, 15 beyond 1024 units or off screen beyond 512, every frame
otherwise; speech always samples. Off screen is the actor's hit rectangle grown
four times each way missing the window, or a centre behind the camera farther
than twice the body's height. Gameplay queries never read these poses: sockets,
attack points and effects evaluate their own node chain at the actor's tick
(`GetNodeTransform`).

`DrawPat3D` calls `EvaluateShownActors` once the actor camera is set: the
player and every other actor with a model on display take their facing
(`smCHAR::ShownAngle`) and interval (`ShownAnimationInterval`, which projects on
the shared `projectedGeometry`) in series, then evaluate in a `ParallelFor`
across the job workers (an actor touches only its own poses and `Shown`). Each
`Draw` then finds its pose shown and evaluates nothing; drawing, `RendPoint`,
`RendRect2D` and the hand matrices stay in series. 300 actors on a 62-node rig
take 0.57 ms instead of 2.35. The frame metrics' `EvaluateModels` scope is the
parallel pass plus each draw's remainder.

Speech is a name-mapped **replacement of local transforms**;
unmatched body/head nodes retain their base animation. Imported speech has
ordinary `source` and replacement `talk` clips; see the
[speech import contract](smd-smb-v2-format.md#speech-and-portrait-evaluation).
`CharacterModel::talkClip` selects the replacement clip once at load time.
`DrawTalkZoom` samples `Head` from the speech model's ordinary clip at the actor
frame and `(0, ANGLE_180, 0)`, without character instance scale. Missing anchors
fall back to `(0, PatHeight - 10*fONE, 0)` before the existing monster offsets.

`GetNodeTransform(Index, ticks, rotation, world)` evaluates the node's chain
alone (`smLib3d::Pose::EvaluateNodeWorld`: the node and its ancestors, with the
same track samples and products as a whole pose, so the same bits) at the
actor's position and the given ticks and rotation; it does not touch a submitted
body pose or its speech overlay. A hand of the Ahin or Acero rigs takes 1.2 to
1.5 microseconds instead of 12 to 13 for the whole skeleton with its skin
matrices, which the weapon trail asked for at 16 to 32 ticks a frame. The overload taking an explicit `Pose&`
evaluates an effect-owned model, preserving a node binding established earlier
even if the character subsequently replaces its body model. Both return a
Y-up, unscaled world matrix in native world units, including actor translation;
callers must not add `pX/pY/pZ` again. Missing nodes return false without changing
the output. Names are resolved against the appropriate pinned Model.

`ActorRender.cpp` retains separate held/back policies. Held tools draw left then
right, with hiding and javelin-flight suppression on the right. Stowed tools
draw the action weapon first, followed by an off-hand shield; those held-only
conditions do not suppress the back weapon. Shield skill variants follow their
sequential precedence, including restoration of the original shield during a
matching skill's initial event. Shield Strike/Soul Sucker use the skill socket
for their immediate draw, while `HvLeftHand_Matrix` retains the normal hand
socket for other effects. Shield Strike's glow is emitted by the tick
(`smCHAR::EmitTickEffects`, after each actor's Main) at the skill socket's
node chain, once a tick while a shown user holds the shield in the skill's
motion; emitted per drawn frame, its 15 steps ran at the display's rate. These cached hand matrices include world translation.
Blink and Expansion scale the first mesh; Extreme Shield pulses the complete
attachment. The original deferred pass order and color restoration points
remain in the actor rendering owner.

The equipment pass captures each hand/back matrix before drawing that tool.
Until an ordinary tool has been submitted, this capture uses the displayed body
pose, including the rotation window and speech overlay. Character vertex scaling
is removed around the actor anchor because it never scaled the retained hand
matrices. An ordinary tool uses the raw animation clock and makes that pose the
source for subsequent captures. A deferred tool or a manually scaled blink mesh
does not advance this sampling state. Historical effect queries evaluate the
node's chain and do not modify the displayed body.

Actors and tools own independent optional poses and shared immutable models.
`Init`/`Close` release them explicitly; raw clearing/copying of `smCHAR` and
`smCHARTOOL` is invalid. Typed portrait copies retain their own pose storage.
The model loader preserves a valid primary body when an optional secondary model
fails, logs that failure and clears the secondary filename. A primary load failure
retains the previously published actor model and follows the existing client
disconnect policy. Cache lookup entries are weak; preload and retirement pins
are released by `ClosePatterns`, while render snapshots own their submitted
resources separately.

LOD names are matched by `assets/models/ModelIndex.cpp::MatchesGroupName` using
the bounded INX slot rules: an exact 16-byte name takes precedence; only the last
active name may extend into unused slots, and that extension must terminate
within the group. Zero names select all meshes; an explicit group with no matching
mesh submits nothing. The immutable cache resolves indices for all three groups.

`scITEM` in `game/items/WorldItem.cpp` holds a shared CharacterModel and an
independent optional Pose. `SetModel` constructs its pose before publishing a
replacement. `Init` and `Close` release ownership explicitly; byte clearing a
scITEM is invalid. The synchronous item loader reports its actual result and
retains the previously published model if loading fails. Rendering preserves
the six-world-unit height offset, weapon pitch, SOD scale and blink modulation.

`RenderDevice::DrawModel` takes Model/Pose directly. The existing render bridge
caches native topology and actor GPU resources by Model identity; the submitted
pose must belong to that exact Model. `BuildModelTransform` converts fixed-point
position and draw angles to a Y-up column-vector root. Rotation uses the existing
`core/GameMath` Q8 matrices: source-axis `Ry(roll) * Rx(pitch) * Rz(yaw)`,
including the right shift of each product before summation. Both axes are then
swapped from source Z-up to Y-up and the result is transposed for column vectors.
The resulting order corresponds to `Ry(-yaw) * Rx(-pitch) * Rz(-roll)`, but its
coefficients retain the game's lookup-table quantization and multiply rounding;
continuous trigonometry is not interchangeable for gameplay attachment positions.
Uniform instance scale multiplies this rotation; fixed-point position is divided
by `fONE` and remains unscaled. Angles are masked with `ANGLE_MASK` and the game
must have called `initSinCos()` during startup. An all-zero angle uses identity.
This boundary does not quantize the native animation hierarchy; conversion of a
sampled attachment position back to fixed units can still differ by rounding from
the former integer pose. It applies no character-facing correction to equipment
or dropped items.
Backdrop classification is explicit at the draw call, not inferred from default
mesh flags. The normal scene constants, lights and overlays are captured by the
shared actor submission path.

GPU cache entries unused for more than 120 presented frames are retired after
frame completion, or all at device shutdown. Captured mesh buffers and texture
pins retain their independent frame lifetime. Updating the same model for another
item uses the existing mesh copy-on-write behavior if a previous submission
still owns its buffers.

### Native model mesh submission

`ActorFrameMesh::InitializeAsset` in `render/scene/AssetMesh.cpp` accepts a shared
immutable Model, a texture base directory and optional mesh-index selection.
It builds topology transactionally; invalid selections, unsupported material
bindings, nonfinite float conversions and GPU index-capacity overflow throw
`smLib3d::Error` without replacing the previous mesh. Source indices remain
64-bit until validated and remapped into the renderer's 32-bit index buffers.
Vertices share storage within each primitive; differing material UV transforms
require separate vertices across primitives. UVs use
`offset + rotation * (scale * sourceUV)` for each binding's selected UV set.
Disabled/not-view primitives do not enter the rendered index buffer.

`UpdateAssetPose` requires the exact Model instance used at initialization.
It reuses deformation storage, calls Pose::Skin once per selected source mesh
and recomputes batch bounds. CPU skinning includes every influence and node.
`ActorResources::UpdateAsset` uses immutable GPU geometry when the selection
fits four positive influences per vertex and 256 palette entries. Otherwise it
uses this complete CPU deformation path; neither weights nor meshes are dropped.
An upload failure returns false rather than silently changing execution paths.
MeshBatch retains the Model and texture directory through captured frame
lifetimes. The existing native mesh resources own upload, snapshots and GPU
retirement; no second mesh or texture resource manager is involved.

`Pose::Skin(mesh, positions, normals, tangents)` permits either optional output
to be null. Tangents transform by the weighted linear transform, then undergo
Gram-Schmidt orthogonalization against the normalized transformed normal.
Handedness multiplies the authored tangent W by the sign of the weighted
linear determinant. Normal transformation remains weighted inverse-transpose;
translation never enters either direction. Rigid meshes follow the same rule.
Missing tangent streams remain empty, allowing a derivative-based shader frame.

### Native GPU deformation and frame ownership

`ActorFrameMesh::BuildSkinningSource` reuses the selected topology, material UV
transforms and colors. Its compact palette identifies `(node, skin)` pairs:
rigid geometry uses the evaluated node world matrix; a skin influence uses
world times inverse bind. Entry zero always represents the root transform,
also used by PristonVector lighting. Consequently a selection can use at most
255 additional rigid/skin bindings. Zero-weight influences consume no slots.
The immutable topology revision changes after successful initialization; it
does not depend on a reusable object address. Pose changes reuse the uploaded
geometry, while a new selection or reinitialization rebuilds it.

`BuildSkinningPalette` reads the Pose's cached skin matrices. Each bone takes
`kSkinningPaletteFloats` (12) floats: the first three rows of its affine matrix
(row r holds m[r][0..3]). The shaders take each influence's normal through its
bone's cofactor matrix (the three cross products of its linear columns) times the
sign of its determinant: the inverse transpose up to a positive scale, which the
normalization removes, so no normal matrices are built or uploaded.
Normalization occurs per influence before the weighted sum and again after
blending, matching the CPU evaluator; taking the inverse transpose of the blended
position matrix is not equivalent. Tangents
use the blended linear transform, Gram-Schmidt and its determinant sign.
Position is the weighted transformed position **plus Asset::origin once**;
origin is not folded into each palette matrix because validated weight sums
can differ from one by up to 1e-6. Lighting vectors retain their own magnitude
and mode independently of shading normals and tangents.

World frame capture pins geometry and textures and copies palettes, origin and
resolved lighting parameters. Shadow submissions
copy position palettes and origin into the existing shadow frame arena; both
directional and point passes call DrawShadowCasters with those captured values.
Resource shutdown or reuse cannot change an earlier submission. Pose revisions
invalidate shadow caches even when the actor anchor has not moved.

The same nonzero `ActorResources::PoseRevision()` accompanies the copied world
and shadow palettes. It identifies immutable palette contents, not an actor
pointer, animation frame number or GPU binding.

`UpdateAsset` rebuilds the deformation or palette only when the pose's
`Pose::Revision`, the light direction or the presentation scale differ from the
ones the resource last built from (an unchanged pose costs 0.2 microseconds
instead of 4.4). The instances of one model share its resource in the bridge, so
each instance keeps an `ActorInstancePalette`: the palette, skinning parameters,
batch bounds and render revision its pose last produced. A draw of an unchanged
instance after another instance's restores them instead of building the palette
and bounds again, and keeps its revision.

Before the world's passes record in parallel, `CompleteWorld` lists every pose
the world snapshots and the shadow submissions draw, and the previous frame's
pose of each instance the camera depth's motion reads (by that pose's revision),
and `VulkanStageRenderer::UploadFramePalettes` uploads each once, in one upload
allocation of the frame. Every pass of every context then binds the pose's range
from that table without a lock, and the frame uploads each pose's 48 bytes a bone
once, whatever the passes draw or cull. A pose drawn later (effects, portraits) or
without a revision uploads through its context, which keeps its uploads of the
upload epoch by revision so its other passes bind them again. The shaders read a
palette through a uniform block of 256 bones (12 KiB, `kPaletteWindowBytes`) at
its offset, so the constant cache serves the bone reads; every palette upload
leaves that window after its start. In Etervale's 600-actor crowd measure
(Ricarten at noon, GTX 1050 Ti) the frame's palette bytes fell from 6.43 MB to
2.77 MB and CPU submission from 46.0 and 46.2 ms to 22.5 and 22.3 ms a frame;
at 200% scale, where both are GPU-bound, the world pass takes the same time
(28.9 and 29.0 ms before, 28.9 and 28.9 after).

The frame's palette table does not hold game objects, replace CPU snapshot
ownership, select lights or change material order. The existing CPU palette copies remain valid
if their source actor is updated, destroyed or re-used before replay. A changed
pose must publish a new revision; raw backend callers that cannot guarantee that
identity leave the optional revision argument at zero.

SkinnedBounds builds one source AABB per positive joint influence and batch.
At each pose it unions the transformed boxes, expands that interval over the
batch's minimum/maximum weight sums, then adds model origin. Floating rounding
margins cover sequential/FMA arithmetic and cancellation. Invalid bounds remain
visible; they must not cause a false-negative cull. This is conservative and
can be looser than exact CPU-deformed bounds.

Each primitive records whether its mesh supplies a second UV stream.
`MeshBatch::hasSecondaryUv` lets an equipment overlay choose UV0 when UV1 is
absent. Priston geometry retains unbound authored UV streams for these overlays;
declared material bindings still apply their own UV set and transform.
The choice is draw-uniform in both vertex programs. See
[equipment material capture](materials-and-blend-modes.md#equipment-overlay-capture)
for material/texture ownership and scrolling.

WorldVertex is 112 bytes and SkinnedVertex is 160 bytes. These native GPU
records are independent of the 64-bit SMD disk layout:

| Offset | WorldVertex | SkinnedVertex |
|---:|---|---|
| 0 | float3 world position | float3 source position |
| 12 | float3 world shading normal | float3 source shading normal |
| 24 | four signed short RGBA light values (8 bytes) | float4 source tangent |
| 32 | eight float2 UV pairs (64 bytes) | continuation of tangent |
| 40 | continuation of UVs | four signed short RGBA light values (8 bytes) |
| 48 | continuation of UVs | eight float2 UV pairs (64 bytes) |
| 96 | float4 world tangent, W handedness | continuation of UVs |
| 112 | end | float4 palette indices |
| 128 | — | float4 influence weights |
| 144 | — | float3 authored lighting vector |
| 156 | — | float lighting mode: 0 color, 1 PristonEndpoint, 2 PristonVector |

WorldVertex attributes occupy locations position 0, light 1, eight UV pairs
2..9, normal 10 and tangent 11. Skinned input uses position 0, normal 1, light 2,
UVs 3..10, tangent 11, joints 12, weights 13, lighting vector 14 and lighting
mode 15. The locations are written in the shader sources and match the vertex
input layouts of `VulkanStageRenderer`. Vertex light is read as signed integers
(`ivec4`, `VK_FORMAT_R16G16B16A16_SINT`). The sixteen skinned attributes are the
minimum `maxVertexInputAttributes` Vulkan guarantees. BonePalette (binding 1)
and the camera depth's PreviousBonePalette (binding 3) are 12 KiB uniform windows
of 256 bones, within Vulkan's minimum `maxUniformBufferRange` (16 KiB). No legacy runtime object
pointer, normal endpoint or axis-swapped matrix crosses this boundary.
Absent/zero shading normals use the fragment program's geometric fallback.

Illumination interpolates these shading normals across triangles, then normalizes
and orients them to the camera-facing geometric hemisphere for two-sided content.
Incidence and the directional shadow's normal offset use the smooth normal.
Local (point) shadow receiver-plane depth slopes remain geometric derivatives. The complete formulas
and zero-length behavior are in [lighting and shadows](lighting-and-shadows.md#smooth-shading-normals-versus-geometric-shadow-planes).
Smoothing lighting cannot round a polygonal silhouette, change topology or add
texture/normal-map detail absent from the asset.

`presentation/actors/ActorRender.cpp` chooses model groups using squared 3D
camera-to-actor distance in integer world units (XYZ differences shifted by
FLOATNS before squaring): high when dDist <36864 (192 squared) and a HighModel
group exists; low when dDist >102400 (320 squared) and a LowModel exists;
otherwise default. Equality uses default. The body and secondary/head pattern
are checked independently against their own group availability. Group names
select up to four objects without mutating shared pattern geometry. This policy
is independent of `ptReg.rgx` Graphic/TextureQuality; that setting controls
texture-quality state and some weather/effect detail, not character topology.
World illumination and UI portraits have separate environment/shadow scopes, so
a brightness/shading difference alone is not proof that different LODs were used.
Generated levels then apply to the drawn group, per instance and batch, by
projected error with a dithered cross-fade; stage geometry uses them per
512-unit cell. See
[mesh level of detail](../architecture/render-pipeline.md#mesh-level-of-detail).

---

## Key Files

| Path | Role |
|---|---|
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Declarations for `smOBJ3D`, `smPAT3D`, `smFRAME_POS`, `smDFILE_HEADER`, `smDFILE_OBJINFO`, `SMotionStEndInfo`. |
| `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) | All `smOBJ3D` and `smPAT3D` method implementations: hierarchy linking, TM animation, skinned world-space transform, frustum cull, render submission. 3048 lines. |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Declarations for `smASE_Read`, `smASE_ReadBone`, `smASE_MergeBone`, `smASE_TalkReadBone`, `smFindFile`. |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) | ASE text parser (material list, geometry objects, physique assignments, TM keyframes). Binary cache writers/readers via `smPAT3D::SaveFile`/`LoadFile`. 3332 lines. |
| `src/core/GameMath.cpp` | Geometric utility functions: `GetMoveLocation`, `MakeTraceMatrix`, angle/distance helpers, alongside the game matrix algorithms. |
| `src/core/GameMath.h` | Declarations for geometry utilities. |
| `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) | Matrix and quaternion math: `smMatrixMult`, `smMatrixInvert`, `D3DMath_QuaternionSlerp`, `smFMatrixFromQuaternion`, conversion functions. 977 lines. |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Core data types: `smVERTEX`, `smFACE`, `smTEXLINK`, `smMATRIX`, `smFMATRIX`, `smTM_ROT`, `smTM_POS`, `smTM_SCALE`, `smRENDVERTEX`, `smRENDFACE`. 688 lines. |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) | `smMATERIAL_GROUP` class; `MATRIAL_MAX` (5000). |
| `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) | `RENDER_VERTEX_MAX` (20000), `smRENDER3D` class with `AddObjectVertex`/`AddObjectFace`. |
| `docs/engine/smd-smb-format.md` | Binary file layout for `.smd`/`.smb` (ground truth for on-disk representation). |
| `docs/engine/software-render-pipeline.md` | What happens after `BeginRender()` — clip, project, rasterize. |
| `docs/engine/math-matrix-fixedpoint.md` | Fixed-point constants, matrix types, quaternion math. |
| `docs/data/inx-and-model-index-format.md` | How `.inx` files reference model files. |

---

## Fixed-Point and Scale Conventions

All spatial coordinates throughout this subsystem use **8-bit fractional fixed-point**:

```
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define fONE    256     // 1.0 world unit = 256
#define FLOATNS 8       // right-shift to convert fixed-point product back to fONE scale
#define FLOATDS 8       // right-shift when reading from look-up tables (sin/cos)
```

A vertex stored as `x = 512` means 2.0 world units. Matrix rotation elements with value 256
represent 1.0. When two fixed-point numbers are multiplied the product must be shifted right by
`FLOATNS` (8) to return to the same scale. The `smMATRIX` identity has `256` on the diagonal
(`smmatrix.cpp` (removed; now `src/core/GameMath.cpp`)). The `smFMATRIX` identity uses native `float` `1.0f`
(`smmatrix.cpp:655-659`).

The animation keyframe position track (`smTM_POS`) stores float world coordinates in units
where `1.0f == 1 / fONE` world unit; when written into the matrix translation row they are
used directly as floats (`smObj3d.cpp:1217-1219`). Scale keyframes (`smTM_SCALE`) use the
`fONE`-scaled integer representation (`smRead3d.cpp:1334-1338`).

---

## Core Data Structures

### smVERTEX — Per-Vertex Geometry and Normal

```cpp
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smVERTEX {
    int x, y, z;      // object-space position, fONE-scaled fixed-point
    int nx, ny, nz;   // vertex normal (set by SetGNormals; after ReformTM/ReformPhysique these
                       // hold absolute world-pointing vectors, not pure direction vectors)
};
```

**Normal encoding detail (important):** After `smOBJ3D::SetGNormals` computes averaged face
normals, it immediately adds the vertex position to the normal:

```cpp
// `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)
Vertex[cnt].nx += Vertex[cnt].x;
Vertex[cnt].ny += Vertex[cnt].y;
Vertex[cnt].nz += Vertex[cnt].z;
```

The result is that `nx/ny/nz` is a world-space point offset from the origin along the normal
direction rather than a pure direction vector. This is a consequence of the flag
`OBJ_HEAD_TYPE_NEW_NORMAL (0x80000000)`: when that flag is set on the node `Head` field, the
`WorldForm` function applies the full `mWorld` matrix (including translation row) to the
normal. When the flag is clear it applies only the rotational `mLocal` part. Objects saved
from the ASE pipeline always set this flag (`smObj3d.cpp:2121`).

### smFACE — Triangle

```cpp
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smFACE {
    WORD v[4];            // v[0..2] = vertex indices into smOBJ3D::Vertex[]
                          // v[3]    = material index (registered smMATERIAL slot number)
    smFTPOINT t[3];       // unused in the ASE path; actual UV stored in lpTexLink
    smTEXLINK *lpTexLink; // singly-linked list of texture-layer UV records (one per material layer)
};
```

`v[3]` holds the resolved `smMATERIAL` index in the global or per-pattern `smMATERIAL_GROUP`
array, written by `smOBJ3D::SetFaceMaterial` after the ASE loader resolves each face's
material reference (`smRead3d.cpp:1505-1593`).

### smTEXLINK — Per-Face UV Coordinate Set

```cpp
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smTEXLINK {
    float u[3], v[3];     // UV coordinates for the three triangle vertices, one set per texture layer
    DWORD *hTexture;      // pointer to the smMATERIAL::smTexture[n] slot (pointer to pointer)
    smTEXLINK *NextTex;   // next texture layer for this face (multi-texture chain)
};
```

Each face may reference up to eight texture layers (one per material texture slot) via the
`NextTex` linked list. At most eight iterations are searched when appending a new layer
(`smObj3d.cpp:614`). The UV values are `float` in `[0, 1]` range after the ASE tiling and
rotation transforms are applied (`smRead3d.cpp:1530-1548`). The V axis is flipped:
`ftpoint[cnt2].v = 1 - fv` (`smRead3d.cpp:1548`).

### smTM_ROT, smTM_POS, smTM_SCALE — Animation Keyframes

```cpp
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smTM_ROT {
    int   frame;       // absolute timeline tick (SCENE_TICKSPERFRAME = 160 ticks per frame)
    float x, y, z, w; // quaternion axis components (incremental rotation quaternion)
};

struct smTM_POS {
    int   frame;       // absolute timeline tick
    float x, y, z;    // world position in float units (NOT fONE-scaled)
};

struct smTM_SCALE {
    int   frame;       // absolute timeline tick
    int   x, y, z;    // scale, fONE-scaled (256 = 1.0)
};
```

**Important rotation encoding:** The ASE exporter stores each keyframe as an **incremental
axis-angle** quaternion (delta from the previous keyframe), not an absolute orientation. The
loader converts this on import: it accumulates all deltas into `TmPrevRot`, a pre-built array
of absolute `smFMATRIX` rotation matrices (one per keyframe). `GetRotFrame` then SLERPs from
zero rotation toward the next keyframe's incremental delta, then multiplies by `TmPrevRot[cnt]`
to produce the absolute rotation (`smObj3d.cpp:1182-1183`):

```cpp
smFMatrixFromQuaternion( gmat , qx,qy,qz,qw );   // delta quaternion -> matrix
smFMatrixMult( gmat , PrevRot[cnt], gmat );        // compose: absolute = prev_absolute * delta
```

This two-step accumulation is done in double precision at load time (`smRead3d.cpp:1649-1671`)
to avoid cumulative fixed-point error, then converted to `smFMATRIX` (float).

### smFRAME_POS — Animation Segment Descriptor

```cpp
// `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)
struct smFRAME_POS {
    int StartFrame;  // first tick of this animation segment
    int EndFrame;    // last tick + 1 of this animation segment
    int PosNum;      // index into TmRot[]/TmPos[]/TmScale[] where this segment begins
    int PosCnt;      // number of keyframes in this segment (0 = no data for this segment)
};
```

Up to `OBJ_FRAME_SEARCH_MAX = 32` segments per track are supported
(`smObj3d.h:6`). When a merged bone file is built by `smASE_MergeBone`, each source animation
file becomes one segment (`smRead3d.cpp:2204-2206`).

### smOBJ3D — Single Mesh Node

The central runtime object for one named node in the scene hierarchy.

```cpp
// `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)
class smOBJ3D {
    DWORD Head;                  // magic 0x41424344 ('ABCD') | OBJ_HEAD_TYPE_NEW_NORMAL flag

public:
    smVERTEX  *Vertex;           // heap array of nVertex vertices
    smFACE    *Face;             // heap array of nFace triangles
    smTEXLINK *TexLink;          // flat pool for smTEXLINK records; Faces point into it

    smOBJ3D **Physique;          // [nVertex] array: for each vertex, the bone smOBJ3D* that owns it
                                 // NULL if not a skinned mesh

    smVERTEX   ZeroVertex;       // zero-position vertex used as origin for frustum tests

    int maxZ, minZ;              // object-space bounding box (y/z naming is swapped)
    int maxY, minY;
    int maxX, minX;

    int dBound;                  // squared bounding radius (object-space, >>FLOATNS units)
    int Bound;                   // bounding sphere radius (sqrt(dBound)), used for frustum cull

    int MaxVertex, MaxFace;      // allocated capacity
    int nVertex, nFace;          // actual counts
    int nTexLink;                // number of used smTEXLINK slots

    int ColorEffect;             // TRUE = pass vertex colors to renderer (default TRUE)
    DWORD ClipStates;            // bitmask of active clip planes (SMCLIP_* flags)

    POINT3D Posi;                // world position set by SetPosi (fONE-scaled)
    POINT3D CameraPosi;          // camera-relative position (computed during render)
    POINT3D Angle;               // world angle set by SetPosi

    int Trig[8];                 // cached sin/cos for current camera angle

    char NodeName[32];           // scene graph node name (e.g. "Bip01 R Thigh")
    char NodeParent[32];         // parent node name; empty string if root
    smOBJ3D *pParent;            // resolved pointer after LinkObject()

    smMATRIX  Tm;                // bind-pose world TM (fONE-scaled), read from *TM_ROW0..3
    smMATRIX  TmInvert;          // inverse of Tm, computed by ReformTM()/ReformPhysique()
    smFMATRIX TmResult;          // current animated transform (float), output of TmAnimation()
    smMATRIX  TmRotate;          // bind-pose rotation only (from TM_ROTAXIS/ROTANGLE)

    smMATRIX  mWorld;            // world matrix used by WorldForm() to transform vertices
    smMATRIX  mLocal;            // rotation-only part of TmResult (no translation)

    int lFrame;                  // (unused; was intended for frame caching)

    float qx, qy, qz, qw;       // bind-pose rotation quaternion (raw axis-angle before conversion)
    int   sx, sy, sz;            // bind-pose scale (fONE-scaled)
    int   px, py, pz;            // bind-pose translation (fONE-scaled)

    smTM_ROT   *TmRot;           // rotation keyframe array
    smTM_POS   *TmPos;           // position keyframe array
    smTM_SCALE *TmScale;         // scale keyframe array
    smFMATRIX  *TmPrevRot;       // pre-accumulated absolute rotation matrices (one per rot keyframe)

    int TmRotCnt;                // number of rotation keyframes
    int TmPosCnt;                // number of position keyframes
    int TmScaleCnt;              // number of scale keyframes

    smFRAME_POS TmRotFrame[OBJ_FRAME_SEARCH_MAX];   // segment tables for multi-motion rot
    smFRAME_POS TmPosFrame[OBJ_FRAME_SEARCH_MAX];   // segment tables for multi-motion pos
    smFRAME_POS TmScaleFrame[OBJ_FRAME_SEARCH_MAX]; // segment tables for multi-motion scale
    int TmFrameCnt;              // number of segments (0 = single contiguous motion)
};
```

### smPAT3D — Pattern Container (Multi-Node Scene)

A pattern holds up to 128 `smOBJ3D` nodes that form a complete character or prop model.

```cpp
// `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)
class smPAT3D {
    DWORD Head;
public:
    smOBJ3D *obj3d[128];          // node array; maximum 128 objects per pattern
    BYTE TmSort[128];             // topologically sorted node indices (roots first)

    smPAT3D *TmParent;            // skeleton smPAT3D driving a skinned mesh smPAT3D

    smMATERIAL_GROUP *smMaterialGroup; // per-pattern material table (owns materials)

    int MaxFrame;                 // total animation length in ticks
    int Frame;                    // current animation tick (set by caller before RenderD3D)

    int SizeWidth, SizeHeight;    // bounding box dimensions (x, y)
    int nObj3d;                   // number of active nodes
    DRZTEXTURE2 *hD3DTexture;     // (currently unused)

    POINT3D Posi;                 // world position of the pattern
    POINT3D Angle;                // world orientation
    POINT3D CameraPosi;           // camera position relative to pattern

    int dBound, Bound;            // bounding sphere (inherited from largest child object)

    smFRAME_POS TmFrame[OBJ_FRAME_SEARCH_MAX]; // segment descriptors (copy of merged keyframe ranges)
    int TmFrameCnt;               // number of segments

    int TmLastFrame;              // cached last frame to skip redundant TmAnimation calls
    POINT3D TmLastAngle;          // cached last angle to skip redundant TmAnimation calls
};
```

---

## ASE Loading Pipeline

### Entry Points

| Function | Source | Purpose |
|---|---|---|
| `smASE_ReadBone(char *file)` | `smRead3d.cpp:1913` | Load a bone skeleton (`.ase` → `.smb`). Accepts only nodes whose `NodeName` starts with `"Bip"`. |
| `smASE_TalkReadBone(char *file)` | `smRead3d.cpp:1992` | Load a facial/talk bone skeleton. Like `ReadBone` but additionally accepts the `"Head"` node even without animation data. |
| `smASE_Read(char *file, char *szModelName)` | `smRead3d.cpp:1803` | Load a skinned or rigid mesh (`.ase` → `.smd`). Skips any node starting with `"Bip"`. If `smPhysique` is set, links physique assignments. |
| `smASE_MergeBone(char *szMeshFile, char **FileList, int FileCnt, int ReadType)` | `smRead3d.cpp:2084` | Merge `FileCnt` separate bone animation files into one concatenated skeleton. |

### Caching Protocol

All loaders first check whether a binary cache file (`.smd` or `.smb`) exists and is newer
than the `.ase` source:

```cpp
// smRead3d.cpp:1818-1820
if ( smMeshReload && (szFile=smFindFile( file , szFileModel )) ) {
    pat = smReadModel( szFile , szName );
    if ( pat ) return pat;
}
```

`smFindFile` (`smRead3d.cpp:1713`) compares last-write timestamps: if the `.smd` is newer
than the `.ase` it returns the `.smd` path; otherwise it returns false. When the `.ase` is
loaded fresh, the binary cache is always written at the end (`smRead3d.cpp:1897-1898`).

### ASE Material Reading (`ReadASE_MATERIAL` / `ReadASE_LIGHTMAP_MATERIAL`)

The material reader (`smRead3d.cpp:258`) parses `*MATERIAL`, `*SUBMATERIAL`,
`*MATERIAL_NAME`, `*BITMAP`, `*MAP_OPACITY`, `*UVW_*`, `*MATERIAL_DIFFUSE`, etc. Key facts:

- **Blend type** is encoded in the material name string, detected by substring search against
  `MaterialFormBlend[]`: `BLEND_ALPHA:` → `SMMAT_BLEND_ALPHA`, `BLEND_ADDCOLOR:` →
  `SMMAT_BLEND_ADDCOLOR`, etc. (`smRead3d.cpp:241-246`, `348-353`).
- **Texture form scripts** (UV generation modes) are also embedded in the material name:
  `FS_FORMX:`, `FS_SCROLL:`, `FS_REFLEX:`, etc. (`smRead3d.cpp:156-181`).
- **Material deduplication** uses a byte-weighted checksum plus BITMAP[0] name comparison. Two
  materials with the same checksum and same first bitmap path share one `smMATERIAL` slot
  (`smRead3d.cpp:485-550`).
- The lightmap reader (`ReadASE_LIGHTMAP_MATERIAL`, `smRead3d.cpp:575`) additionally handles
  `*LM_` prefix materials (multi-channel lightmapping) by splicing the lightmap texture into
  the secondary texture slot of each sub-material.

### ASE Geometry Object Reading (`ReadASE_GEOMOBJECT`)

Called for each `*GEOMOBJECT` block. Key parsing steps (`smRead3d.cpp:1031-1693`):

1. `*NODE_NAME` → `obj->NodeName` (truncated to 31 chars)
2. `*NODE_PARENT` → `obj->NodeParent`
3. `*MESH_NUMVERTEX` / `*MESH_NUMFACES` → calls `obj->Init(nVertex, nFace, pFlag)` once both
   are known; `pFlag = 1` if `smPhysique` is set (allocates `Physique[]` array).
4. `*TM_ROW0..3` → `obj->Tm._11.._43` (bind-pose world matrix, fONE-scaled)
5. `*TM_POS` → `obj->px/py/pz` (bind-pose translation, fONE-scaled)
6. `*TM_ROTAXIS` + `*TM_ROTANGLE` → `obj->qx/qy/qz/qw`; immediately calls
   `smQuaternionFromAxis` (converts axis-angle to quaternion) and `smMatrixFromQuaternion`
   (fills `obj->TmRotate`).
7. `*TM_SCALE` → `obj->sx/sy/sz`
8. `*MESH_VERTEX` → `obj->AddVertex(x, y, z)` (fONE-scaled)
9. `*MESH_FACE` → `obj->AddFace(a, b, c)` plus `FaceMatrial[mCount++]` for material index
10. `*MESH_TVERT` / `*MESH_TFACE` → UV tables (or lightmap UV if channel 2 active)
11. `*CONTROL_ROT_SAMPLE` / `*CONTROL_TCB_ROT_KEY` → rot keyframes accumulated in local
    `TmDRot[]` (double precision)
12. `*CONTROL_POS_SAMPLE` / `*CONTROL_TCB_POS_KEY` / `*CONTROL_BEZIER_POS_KEY` → pos keyframes
13. `*CONTROL_SCALE_SAMPLE` / `*CONTROL_TCB_SCALE_KEY` / `*CONTROL_BEZIER_SCALE_KEY` → scale keyframes
14. **Physique assignments**: `*PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE` reads vertex
    index and bone name, resolves to `smPhysique->GetObjectFromName(name)`, stores in
    `obj->Physique[pNum]`. Blended-type uses the first-weight bone only (`smRead3d.cpp:1455-1468`).

**UV transform:** After face iteration, for each face-material combination, UVs are rotated,
offset, and tiled:

```cpp
// smRead3d.cpp:1532-1548
fU = tPoint[ tFace[cnt].t[cnt2] ].u - 0.5;
fV = tPoint[ tFace[cnt].t[cnt2] ].v - 0.5;
fu = (fU * fCos) + (fV * fSin);   // rotation
fv = (fV * fCos) - (fU * fSin);
fu -= fOffset_u;
fv -= fOffset_v;
fu *= fTiling_u;
fv *= fTiling_v;
fu += 0.5;
fv += 0.5;
ftpoint[cnt2].u = fu;
ftpoint[cnt2].v = 1 - fv;         // V-flip (DirectDraw convention)
```

**Rotation keyframe pre-accumulation:** After vertex/face parsing, if rotation keyframes are
present, each incremental delta quaternion is accumulated in double precision:

```cpp
// smRead3d.cpp:1662-1670
smDQuaternionFromAxis( tRot.x, tRot.y, tRot.z, tRot.w );   // axis-angle -> unit quat
smDMatrixFromQuaternion( dtmat, tRot.x, tRot.y, tRot.z, tRot.w );
smDMatrixMult( dPrevMat, dPrevMat, dtmat );                  // cumulate
smFMatrixFromDMatrix( obj->TmPrevRot[cnt], dPrevMat );       // store as float
```

Then all incremental quaternion components are converted to quaternions (not matrices) and
stored in `obj->TmRot[]` for use at runtime.

**Keyframe sentinel extension:** If the last keyframe's frame number is less than
`AseSceneLastFrame` (= `*SCENE_LASTFRAME * 160`), a duplicate sentinel keyframe is appended
at `AseSceneLastFrame` (`smRead3d.cpp:1617-1635`). This ensures the binary search loop in
`GetRotFrame`/`GetPosFrame`/`GetScaleFrame` always finds a valid bracket.

### smASE_MergeBone — Multi-Animation Concatenation

`smASE_MergeBone` (`smRead3d.cpp:2084`) loads `FileCnt` separate bone ASE files (using
either `smASE_ReadBone` or `smASE_TalkReadBone`), then concatenates their keyframe tracks
into one `smPAT3D`. Process:

1. For each file, load into `PatList[cnt]`.
2. For each node in each PatList, find or create the corresponding node in the merged `Pat3d`.
   Copy bind-pose data (Tm, TmRotate, px/py/pz, sx/sy/sz, qx..qw) from first encounter only.
3. Record the per-file keyframe block range in each node's `TmRotFrame[cnt]`,
   `TmPosFrame[cnt]`, `TmScaleFrame[cnt]` — `PosNum` = offset into the merged array,
   `PosCnt` = count from this file.
4. Set `TmFrame[cnt].StartFrame` = cumulative `NextFrame`; `NextFrame += PatList[cnt]->MaxFrame`.
5. After all files: allocate merged `TmRot[]`, `TmPos[]`, `TmScale[]`, `TmPrevRot[]` arrays.
6. Copy keyframe data from each PatList object into the merged arrays, adding
   `TmFrame[cnt].StartFrame` to each keyframe's `.frame` field to remap it to the merged
   timeline (`smRead3d.cpp:2258, 2269, 2279`).
7. Save merged skeleton as `.smb`.

The resulting `TmFrameCnt` equals `FileCnt`; segment lookup at runtime uses
`GetTmFrameRot/Pos/Scale(frame)` which searches `TmRotFrame[0..TmFrameCnt-1]` for the segment
containing `frame`.

---

## Bind-Pose Processing

After loading, before the binary cache is written, each node tree undergoes bind-pose
conversion:

### For Rigid (Non-Skinned) Models: `smPAT3D::ReformTM`

```cpp
// smObj3d.cpp:2313-2323
for (cnt = 0; cnt < nObj3d; cnt++) {
    obj3d[cnt]->SetGNormals();
    obj3d[cnt]->ReformTM();
}
```

`smOBJ3D::ReformTM` (`smObj3d.cpp:920`):
1. **Scale normalization:** divides the 3x3 rotation sub-block of `Tm` by the average scale
   `(sx+sy+sz)/3` — this removes the baked scale from the bind-pose matrix. If the node has a
   parent, the parent's scale is used instead.
2. **Invert:** calls `smMatrixInvert(TmInvert, Tm)` to produce the inverse bind-pose.
3. **Transform all vertices:** each vertex position and normal is transformed by `TmInvert`,
   bringing them from world-space bind pose into bone-local space.

The result is that after `ReformTM`, `Vertex[i].x/y/z` are in the bone's local coordinate
frame relative to its bind pose.

### For Skinned Models: `smPAT3D::ReformPhysique`

```cpp
// smObj3d.cpp:2326-2337
for (cnt = 0; cnt < nObj3d; cnt++) {
    obj3d[cnt]->SetGNormals();
    obj3d[cnt]->ReformPhysique();
}
```

`smOBJ3D::ReformPhysique` (`smObj3d.cpp:1009`):
- For each vertex, looks up `pBone = Physique[cnt]` (the assigned bone node).
- Computes `smMatrixInvert(q, pBone->Tm)` — the bone's world-to-local inverse.
- Transforms the vertex position and normal by `q`, placing them in that bone's local space.

**No scale normalization** is applied in `ReformPhysique`; scale is expected to be identity or
already normalized on the bone skeleton before skinning.

### Hierarchy Linking: `smPAT3D::LinkObject`

```cpp
// smObj3d.cpp:2340-2380
```

1. For each node, searches all other nodes for a match on `NodeParent` and sets `pParent`.
2. Builds `TmSort[]` — a topological ordering where roots come first, then their children.
   This is computed by breadth-first expansion: first pass collects all root nodes (where
   `pParent == 0`), then for each already-sorted node it appends nodes whose parent matches.
3. `TmSort` is used in all `TmAnimation` calls to guarantee parents are processed before
   children.

---

## Animation Playback

### TmAnimation — Per-Node Per-Frame

`smOBJ3D::TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:1634`):

**Step 1: Determine active keyframe segments**

```cpp
NumTmRot   = GetTmFrameRot(frame);    // returns segment index, or -1 if no data
NumTmPos   = GetTmFramePos(frame);
NumTmScale = GetTmFrameScale(frame);
```

`GetTmFrameRot/Pos/Scale` (`smObj3d.cpp:1251, 1272, 1291`) scan `TmRotFrame[0..TmFrameCnt-1]`
for the first entry where `StartFrame <= frame < EndFrame` and `PosCnt > 0`.

**Step 2: Compute local TM (qmat)**

If `TmFrameCnt > 0` (multi-motion merged skeleton):
  - Rotation: calls `GetRotFrame(qmat, &TmPrevRot[NumTmRot], &TmRot[NumTmRot], frame, lpFrameInfo)`.
    Falls back to `TmRotate` matrix if no rotation keyframes for this segment.
  - Scale: if present, builds identity matrix, calls `GetScaleFrame`, converts to float, multiplies into `qmat`.
  - Translation: calls `GetPosFrame` to fill `qmat._41/_42/_43`. Falls back to `float(px/py/pz) / fONE`.

If `TmFrameCnt == 0` (single motion, no segment table):
  - Same logic but reads from global `TmRot`/`TmPos`/`TmScale` arrays directly.
  - Only processes keyframes if the last keyframe's frame number is greater than `frame`
    (i.e., animation hasn't ended).

If no animation data at all:
  - If the node has a parent: `qmat = Tm * pParent->TmInvert` (relative bind pose).
  - If root: `qmat = Tm` (absolute bind pose as float).

**Step 3: Concatenate parent TmResult**

```cpp
// smObj3d.cpp:1796-1810
if (pParent)
    smFMatrixMult(TmResult, qmat, pParent->TmResult);
else
    TmResult = qmat;
```

`TmResult` accumulates the full world-space transform from root to this node.

**Step 4: Compute mWorld and mLocal**

If `ax == ay == az == 0` (no extra rotation):
```cpp
smIdentityMatrix(mLocal);
smMatrixFromFMatrix(mWorld, TmResult);  // float -> fONE-scaled int
```

If extra world rotation angles are provided:
```cpp
// Rotation order depends on smRender.m_dwRenderType:
if (m_dwRenderType)
    mLocal = rY * rX * rZ;   // "new" order (smObj3d.cpp:1616-1617)
else
    mLocal = rZ * rX * rY;   // "old" order (smObj3d.cpp:1620-1622)
mWorld = float_to_int(TmResult) * mLocal;
```

`mLocal` carries only the rotation component (no translation), `mWorld` is the full
world matrix used in `WorldForm()`.

### GetRotFrame — Quaternion Keyframe Interpolation

`smOBJ3D::GetRotFrame(smFMATRIX &gmat, smFMATRIX *PrevRot, smTM_ROT *tmRot, int frame, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:1130`):

1. Binary-linear scan for the bracketing keyframes `[s, e)` where `tmRot[cnt].frame <= frame < tmRot[cnt+1].frame`.
2. Compute `alpha = (frame - s) / (e - s)` as float.
3. If `lpFrameInfo` is non-null and the next keyframe `e` is past `lpFrameInfo->EndFrame`, returns the previous accumulated matrix `PrevRot[cnt]` unchanged (motion clamping).
4. Interpolate the **incremental** quaternion between zero `(0,0,0,0)` and `tmRot[cnt+1]` using SLERP:

```cpp
// smObj3d.cpp:1178
D3DMath_QuaternionSlerp(qx,qy,qz,qw, 0,0,0,0, bx,by,bz,bw, alpha);
```

5. Convert result to matrix and pre-multiply by `PrevRot[cnt]`:

```cpp
smFMatrixFromQuaternion(gmat, qx,qy,qz,qw);
smFMatrixMult(gmat, PrevRot[cnt], gmat);
```

**SLERP bug:** In `D3DMath_QuaternionSlerp` (`smmatrix.cpp:284`), the flip branch when
`fCosTheta < 0` has a typo: `Ax = -Az` instead of `Az = -Az`:

```cpp
// smmatrix.cpp:296
Ax = -Ax; Ay = -Ay; Ax = -Az; Aw = -Aw;  // second assignment overwrites Ax again; Az is not negated
```

This causes incorrect quaternion flipping when the dot product between two keyframe
quaternions is negative. The practical effect is that interpolation for such keyframes will
arc through the wrong hemisphere, producing a visible rotation artifact (the limb briefly
swings the wrong way and snaps back).

### GetPosFrame — Linear Position Interpolation

`smOBJ3D::GetPosFrame(float &x, float &y, float &z, smTM_POS *tmPos, int frame)`
(`smObj3d.cpp:1191`):

Finds the bracketing keyframes and linearly interpolates:

```cpp
alpha = float(sh) / float(ch);
x = tmPos[cnt].x + ((tmPos[cnt+1].x - tmPos[cnt].x) * alpha);
y = tmPos[cnt].y + ((tmPos[cnt+1].y - tmPos[cnt].y) * alpha);
z = tmPos[cnt].z + ((tmPos[cnt+1].z - tmPos[cnt].z) * alpha);
```

Position is stored and interpolated as native `float` (not fONE-scaled).

### GetScaleFrame — Fixed-Point Scale Interpolation

`smOBJ3D::GetScaleFrame(int &x, int &y, int &z, smTM_SCALE *tmScale, int frame)`
(`smObj3d.cpp:1226`):

Uses integer arithmetic with an 8-bit fraction for alpha:

```cpp
alpha = (sh << 8) / ch;
x = tmScale[cnt].x + (((tmScale[cnt+1].x - tmScale[cnt].x) * alpha) >> 8);
```

Scale values are fONE-scaled; `256` = 1.0.

### smPAT3D::TmAnimation — Pattern-Level Dispatch

```cpp
// smObj3d.cpp:2811-2831
for (cnt = 0; cnt < nObj3d; cnt++)
    obj3d[TmSort[cnt]]->TmAnimation(frame, ax, ay, az, lpFrameInfo);
```

Processes nodes in topological order (`TmSort`). Caches `(TmLastFrame, TmLastAngle)` and
returns immediately if the frame and angles are identical to the last call, avoiding
redundant recomputation (`smObj3d.cpp:2815-2816`).

### SetFrame — Skeleton + Pattern Frame Coordination

When a pattern has a `TmParent` (a separate skeleton driving it):

```cpp
// smObj3d.cpp:2796-2803
TmParent->TmAnimation(frame, Angle.x, Angle.y, Angle.z, lpFrameInfo);
for (cnt = 0; cnt < nObj3d; cnt++) {
    if (obj3d[cnt]->pParent)
        memcpy(&obj3d[cnt]->mWorld, &obj3d[cnt]->pParent->mWorld, sizeof(smMATRIX));
}
```

After the skeleton animates, skinned mesh nodes directly inherit their parent bone's `mWorld`
without calling `TmAnimation` on themselves (their transforms come purely from physique).

When `TalkPattern` is provided (face overlay), `TmAnimation` first checks if the node name
exists in `TalkPattern->obj3d[]`. If found, it copies `TalkPattern->obj3d[i]->TmResult`
directly as this node's local transform (`smObj3d.cpp:1431-1438, 1578`).

---

## Physique Skinning

### WorldForm — Skinned Vertex Transform

`smOBJ3D::WorldForm()` (`smObj3d.cpp:1849`):

When `Physique != NULL` (skinned mesh):

```cpp
// smObj3d.cpp:1858-1905
for (cnt = 0; cnt < nVertex; cnt++) {
    pV   = &Vertex[cnt];
    mMat = &Physique[cnt]->mWorld;   // bone's current world matrix

    // Position transform (fONE integer fixed-point)
    rx = pV->x * mMat->_11 + pV->y * mMat->_21 + pV->z * mMat->_31;
    ry = pV->x * mMat->_12 + pV->y * mMat->_22 + pV->z * mMat->_32;
    rz = pV->x * mMat->_13 + pV->y * mMat->_23 + pV->z * mMat->_33;

    smWorldVertex[cnt].x = (rx >> FLOATNS) + mMat->_41;
    smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42;   // NOTE: y/z axes swapped here
    smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43;

    // Normal transform: uses mWorld if OBJ_HEAD_TYPE_NEW_NORMAL is set, mLocal otherwise
    if (Head & OBJ_HEAD_TYPE_NEW_NORMAL)
        mMat = &Physique[cnt]->mWorld;
    else
        mMat = &Physique[cnt]->mLocal;

    rx = pV->nx * mMat->_11 + pV->ny * mMat->_21 + pV->nz * mMat->_31;
    ry = pV->nx * mMat->_12 + pV->ny * mMat->_22 + pV->nz * mMat->_32;
    rz = pV->nx * mMat->_13 + pV->ny * mMat->_23 + pV->nz * mMat->_33;

    smWorldVertex[cnt].nx = (rx >> FLOATNS) + mMat->_41;
    smWorldVertex[cnt].nz = (ry >> FLOATNS) + mMat->_42;
    smWorldVertex[cnt].ny = (rz >> FLOATNS) + mMat->_43;
}
```

**Axis swap:** The output writes `smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42` and
`smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43`, swapping the Y and Z components of the
world-space result. This swap is the same for both skinned and rigid paths. The engine's world
coordinate system places the Y axis vertically and Z horizontally (or vice versa depending on
viewpoint), and the swap reconciles the ASE exporter convention.

**Single-bone assignment only:** Each vertex is assigned to exactly one bone (`Physique[cnt]`
is a single pointer). The engine does not support weighted blending between multiple bones.
The `*PHYSIQUE_VERTEXASSIGNMENT_BLENDED_RIGIDTYPE` block is parsed to get the vertex index
(`pNum`) but only the first-listed bone (`x == 0` in `*PHYSIQUE_VERTEXASSIGNMENT_NODE`) is
used (`smRead3d.cpp:1460-1468`).

For rigid (non-skinned) meshes, `WorldForm` uses the single `mWorld` for all vertices:

```cpp
// smObj3d.cpp:1908-1953 (rigid path)
rx = pV->x * mWorld._11 + pV->y * mWorld._21 + pV->z * mWorld._31;
...
smWorldVertex[cnt].x = (rx >> FLOATNS) + mWorld._41;
```

### smWorldVertex — Shared Global Buffer

```cpp
// smObj3d.cpp:34
smVERTEX smWorldVertex[RENDER_VERTEX_MAX];   // RENDER_VERTEX_MAX = 20000 (smrend3d.h:45)
```

This is a single static global array shared by all objects rendered in one frame. `WorldForm()`
writes transformed vertices here; `BeginRender()` then submits them to the renderer.
`nVertex > RENDER_VERTEX_MAX` causes `BeginRender` to return FALSE (`smObj3d.cpp:1113`).

---

## Frustum Culling

### TestRotate / TestScreenView

`smOBJ3D::TestRotate(int x, int y, int z, POINT3D *LocalAngle, POINT3D *GlobalAngle)`
(`smObj3d.cpp:1065`):

1. Negates camera angles and creates fixed-point sin/cos table from `GetSin`/`GetCos`.
2. Creates a test vertex at `(x, y, z)` (camera-relative object origin, in integer world units).
3. Calls `GlobalRotate(Trig)` which applies Y-then-X-then-Z rotation in camera space,
   then calls `xform2d()` to project to 2D screen.
4. Tests depth: `(pz + Bound) > 0 && pz < ViewPointLen`.
5. Tests screen extents: `(x2d + bounds) > 0 && (x2d - bounds) < screen_width`, same for Y.

`bounds` is the screen-projected bounding radius: `(Bound * viewdistZ) / pz`.

The `smPAT3D::RenderD3D` path calls the free function `TestScreenView` (`smObj3d.cpp:268`)
which is an identical frustum test operating on a temporary `smPOINT3D` and `smVERTEX`.

**Consequence:** Culling is based on a bounding sphere that is the maximum of all child
objects' `Bound` values (`smPAT3D::AddObject`, `smobj3d.cpp:2300-2302`). All nodes in the
pattern are either all rendered or all culled together. If any individual node has unusual
extents (e.g., a weapon attachment at a large offset), the combined `Bound` may be very large,
making culling less effective.

---

## Geometry Submission to Renderer

### BeginRender

`smOBJ3D::BeginRender()` (`smObj3d.cpp:1109`):

```cpp
for (cnt = 0; cnt < nVertex; cnt++)
    smRender.AddObjectVertex(&smWorldVertex[cnt], Head);  // Head carries OBJ_HEAD_TYPE_NEW_NORMAL flag

for (cnt = 0; cnt < nFace; cnt++)
    smRender.AddObjectFace(&Face[cnt]);
```

This populates the `smRENDER3D` internal `RendVertex[]` and `RendFace[]` lists.

### ActionRenderD3D

`smOBJ3D::ActionRenderD3D()` (`smObj3d.cpp:2007`):

```cpp
smRender.Init();                         // reset internal face/vertex lists
BeginRender();                           // push vertices and faces
smRender.SetClipStates(ClipStates);      // set which clip planes are active
smRender.ClipRendFace();                 // clip triangles against active planes
smRender.GeomVertex2D(ColorEffect);      // project vertices to 2D + compute lighting
smRender.RenderD3D();                    // rasterize via D3D7 immediate mode
```

Default `ClipStates` for a freshly initialized node has all six planes active:
`SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM`
(`smObj3d.cpp:496`).

### Full Per-Object Render Path (RenderD3D)

`smOBJ3D::RenderD3D(POINT3D *camera, POINT3D *angle)` (`smObj3d.cpp:2021`):

1. Compute camera-relative offset: `x = (Posi.x - camera->x) >> FLOATNS`, etc.
2. Call `TestRotate` — returns FALSE if off-screen (culled).
3. Compute `CameraPosi`: either camera position (if `smObjFixPos != 0`) or camera-minus-object.
4. Call `WorldForm()` — transform all vertices to world space.
5. Call `smRender.SetCameraPosi(...)` — set camera position for the render pipeline.
6. Call `ActionRenderD3D()` — clip, project, rasterize.

`smObjFixPos` (`smObj3d.h:343`, set externally) controls whether the camera position is
absolute or relative to the object. When non-zero, the object is treated as fixed in world
space (used for scene objects anchored to a world location rather than carried with the character).

### Pattern-Level Render (smPAT3D::RenderD3D)

`smPAT3D::RenderD3D(POINT3D *camera, POINT3D *angle, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:2592`):

1. Compute pattern-level camera-relative offset.
2. Check for `smMaterialGroup->ReformTexture` — if any material uses procedural UV generation
   (scroll, world-projection), calls `obj3d[cnt]->ReformTexture(...)` for each object and
   material before rendering.
3. Call `TestScreenView` on the whole pattern using `Bound`.
4. If visible: call `SetFrame(Frame, lpFrameInfo)` to animate, then for each node:
   call `obj3d[cnt]->RenderD3D(camera, angle)`.

Degenerate case: `smPAT3D::RenderD3dOpening` (`smObj3d.cpp:2716`) skips the frustum test and
always renders (used for opening cinematic sequences).

---

## Binary Save and Load

### smPAT3D::SaveFile / LoadFile

`SaveFile` (`smObj3d.cpp:2856`):

1. Write `smDFILE_HEADER` (24-byte `"SMD Model data Ver 0.62"` magic + counts + file offsets).
2. Write `smDFILE_OBJINFO[nObj3d]` (node name + file offset per node).
3. Write `smMATERIAL_GROUP` data.
4. For each node: write `smOBJ3D` struct (header), then `Vertex`, `Face`, `TexLink`, `TmRot`,
   `TmPos`, `TmScale`, `TmPrevRot` arrays. If `Physique` is set, write bone name strings
   (32 bytes each) for each vertex.

`LoadFile` (`smObj3d.cpp:2937`):

1. Reads header, validates `szHeader` against `"SMD Model data Ver 0.62"`.
2. Optionally loads only one named node (`szNodeName` parameter).
3. Reads `smMATERIAL_GROUP` from the material file offset.
4. For each node: calls `smOBJ3D::LoadFile(hFile, BipPat)`. Immediately calls `LinkObject()`.
5. Sets `TmParent = BipPat` where `BipPat = smASE_GetPhysique()` (the previously-loaded skeleton).

### smOBJ3D::LoadFile — Pointer Fixup

`smOBJ3D::LoadFile` (`smObj3d.cpp:2146`):

1. Reads the smOBJ3D struct block into `this` (overwrites all member values).
2. Allocates new arrays and reads data.
3. Fixes up `TexLink[i].NextTex` pointers: the saved pointer values are addresses from when
   the file was originally written. The fixup computes the delta between the old base address
   and the new one:

```cpp
// smObj3d.cpp:2186-2199
SubTexLink = TexLink - lpOldTexLink;   // difference between new and old base
for (cnt = 0; cnt < nTexLink; cnt++) {
    if (TexLink[cnt].NextTex)
        TexLink[cnt].NextTex = TexLink + (TexLink[cnt].NextTex - lpOldTexLink);
}
for (cnt = 0; cnt < nFace; cnt++) {
    if (Face[cnt].lpTexLink)
        Face[cnt].lpTexLink = TexLink + (Face[cnt].lpTexLink - lpOldTexLink);
}
```

4. Resolves physique bone names: for each vertex, looks up the bone by name in `PatPhysique`:
   `Physique[cnt] = PatPhysique->GetObjectFromName(szBuff + cnt * 32)`.

---

## Bounding Volume Calculation

`smOBJ3D::AddVertex` (`smObj3d.cpp:531`):

```cpp
mx = x >> FLOATNS;
my = y >> FLOATNS;
mz = z >> FLOATNS;
bound = abs((mx * mx) + (my * my) + (mz * mz));
if (dBound < bound) dBound = bound;
// After last vertex:
Bound = (int)sqrt((long double)dBound);
```

`dBound` is the maximum squared distance from the origin in integer world units (after
dividing by fONE). `Bound` is its square root — the bounding sphere radius in integer world
units. This is used for frustum culling without scaling. Any vertex that is far from the
mesh's local origin inflates `Bound` even if that vertex is not visible from the front.

---

## Vertex Normal Generation: SetGNormals

`smOBJ3D::SetGNormals()` (`smObj3d.cpp:738`):

1. For each face, computes the face normal via cross product of two edge vectors.
2. Normalizes to magnitude `32767` (roughly fitting in a 16-bit range but stored as `int`).
3. Accumulates into each of the three vertices and counts contributions.
4. Averages normals by dividing by `VNormalCnt[i]`.
5. **Adds the vertex position to the normal** (as described in the smVERTEX section above).
6. Sets flag `OBJ_HEAD_TYPE_NEW_NORMAL` in `Head` to tell `WorldForm` to use the full `mWorld`
   matrix for normal transformation.

The final normal stored in `nx/ny/nz` is therefore `averaged_direction * 32767 + vertex_position`,
where `vertex_position` is in bind-pose fONE-scaled coordinates. This is unusual and means
the normal cannot be used as a pure direction vector without subtracting the vertex position.
The significance for lighting is that normals passed to the renderer carry both direction and
position information, which is only meaningful within the renderer's lighting equations.

---

## Material Sorting: SortMatrial

`smOBJ3D::SortMatrial()` (`smObj3d.cpp:816`):

A simple O(n²) insertion sort that reorders `Face[]` by `v[3]` (material index) ascending.
This groups faces by material so the renderer can issue consecutive draw calls with the same
material state without changing state per-face. No corresponding reordering of `TexLink[]`
is needed because each `smFACE::lpTexLink` is a pointer into the `TexLink` pool.

---

## Vertex Deduplication: SortVertex

`smOBJ3D::SortVertex()` (`smObj3d.cpp:836`):

Two passes:
1. Find and merge duplicate vertices (same integer x, y, z). Updates all face index references
   to point to the surviving vertex. Shifts `Physique[]` array alongside `Vertex[]`.
2. Remove unreferenced vertices (no face uses this index). Same update and shift.

This is called from `smASE_Read` after each `*GEOMOBJECT` is parsed (`smRead3d.cpp:1879`).
It is not called for bone objects or merged skeletons.

---

## Surprising Behaviors and Artifacts

**Y/Z axis swap in WorldForm:** `smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42` and
`smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43`. The matrix row 2 (`_12/_22/_32/_42`)
feeds the output Z channel, and row 3 (`_13/_23/_33/_43`) feeds Y. This is applied consistently
in both the skinned and rigid paths, and corresponds to a coordinate system where the scene
Y-up convention is handled by this swap at the world-form stage.

**Normal = direction + position:** After `SetGNormals`, vertex normals are not pure unit
direction vectors. Code that reads `smWorldVertex[cnt].nx/ny/nz` and interprets them as
directions without accounting for the embedded position offset will produce wrong results for
directional lighting or environment mapping. The renderer's lighting code in `smRend3d.cpp`
is aware of this convention.

**Single-weight skinning only:** The physique system assigns each vertex to exactly one bone.
Vertices near joint boundaries (shoulders, knees) will exhibit "candy-wrapper" twisting since
no blending occurs. This is a fundamental limitation of the engine's physique implementation.

**Degenerate SLERP quaternion flip:** The bug in `D3DMath_QuaternionSlerp` (`smmatrix.cpp:296`)
means the quaternion is not correctly flipped when `fCosTheta < 0`. Animations with keyframe
pairs that require hemisphere flipping will interpolate through the "long way around," causing
sudden rotation artifacts. This is most visible in fast rotations of limbs.

**Animation segment table limitation:** `OBJ_FRAME_SEARCH_MAX = 32` segments maximum per node.
If `smASE_MergeBone` is called with more than 32 animation files the segment tables overflow
silently (array bounds are not checked in the merge loop at `smRead3d.cpp:2190`).

**Motion clamping via SMotionStEndInfo:** The `lpFrameInfo` parameter allows callers to specify
`StartFrame`/`EndFrame` tick bounds for looping. Inside `GetRotFrame`, if the next keyframe's
tick exceeds `lpFrameInfo->EndFrame`, the current accumulated rotation matrix is returned and
no interpolation is performed (smObj3d.cpp:1169-1173). This means the animation freezes at the
last valid keyframe rather than clamping or looping. The position and scale tracks do not
implement this clamping (only rotation does).

---

## Cross-References

- Binary file layout and struct sizes: [smd-smb-format.md](smd-smb-format.md)
- How geometry is clipped, projected, lit, and rasterized after `BeginRender()`:
  [software-render-pipeline.md](software-render-pipeline.md)
- Fixed-point constants, matrix types, quaternion math in detail:
  [math-matrix-fixedpoint.md](math-matrix-fixedpoint.md)
- How model files are indexed and referenced by the game:
  [../data/inx-and-model-index-format.md](../data/inx-and-model-index-format.md)
