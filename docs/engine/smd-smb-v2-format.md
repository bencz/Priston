# SMD/SMB version 2.00 binary layout

The implementation is [Binary.cpp](../../src/smLib3d/src/Binary.cpp); the explicit record field order is [Schema.h](../../src/smLib3d/src/Schema.h).
This describes the portable codec schema. Actors, effects, companions, stage props and static terrain use native assets. `ImportVersion1.cpp` decodes the [original formats](smd-smb-format.md) at the import boundary; runtime scene and collision records are not serialized C++ object layouts. Codec availability alone does not establish visual or collision parity for every asset.
Each chunk has exactly one layout, named by its directory version. A file whose
chunks carry any other version was written by an earlier converter; it is never
decoded (see [Validation and migration](#validation-and-migration)). Changing a
layout requires a new chunk version; changing `sizeof` a runtime type must never
change the wire layout.

## Scalars and records

All numbers are little-endian. Scalar floating fields are IEEE-754 binary64; all must be finite.
Scalar indices, array counts, string byte lengths and file/chunk offsets are unsigned 64-bit values. `NoIndex` is `0xffffffffffffffff`.
Enums are unsigned 32-bit values; other scalar flags/integers follow their explicit widths in `Asset.h`. Booleans encode one byte, `0` or `1`.
Strings contain a 64-bit byte length followed by bytes, with no terminator. The current reader rejects embedded NULs but does not validate UTF-8 sequences.
Arrays contain a 64-bit element count followed by recursively encoded elements. There is no native alignment/padding inside a record.
Matrices contain 16 doubles in column-major order. Records never contain native addresses, STL layouts, compiler padding or process handles.

### Streams

Mesh and animation data are written as streams rather than records.

A **real stream** is `count:u64` (number of scalar components), `encoding:u8`
and `count` values. The writer picks the narrowest encoding whose decoded value
equals every source value bit for bit (signed zero included), so the decoded
asset is identical to the encoded one. For streams held as binary32 in memory
the decoded value only has to round to the same binary32 (bit for bit), so a
float stage color c/255 still takes one byte:

| Encoding | Bytes | Decoded value |
| --- | --- | --- |
| 1 | 1 | unsigned byte / 255 (byte colors, unit weights) |
| 2 | 2 | signed 16-bit / 255 (signed stage colors) |
| 3 | 2 | signed 16-bit / 256 (small Q8 values) |
| 4 | 2 | signed 16-bit / 32768 (Q15 collision planes) |
| 5 | 4 | binary32 |
| 6 | 4 | signed 32-bit / 256 (Q8 positions) |
| 7 | 4 | signed 32-bit / 4800 (key times on the 4800 Hz tick grid) |
| 8 | 8 | binary64 |

Division happens in binary64. Other encodings are rejected, as are non-finite
decoded values. A vector stream stores its components in order (x, y, z, w) and
must hold a whole number of vectors.

An **index stream** is `count:u64`, `width:u8` (1, 2, 4 or 8) and `count`
unsigned values of that width: the narrowest width that holds the largest value.

In memory, animation clips hold shared immutable `NodeTrack` objects. The writer
dereferences each track and writes it in place; the reader allocates a private
track, decodes and validates its fields, then publishes immutable ownership.
Null tracks are invalid. Track allocations and their channel arrays count
against the allocation budget. Shared ownership introduces no disk pointer.
Self-contained assets write their own tracks. An externally bound SMD writes
only mesh-local tracks and resolves the shared rig through the external SMB
binding described below.

### Affine rotation segments in memory

A Priston source rotation segment (FILE32 imports) ends on the float product of
a source quaternion and its start matrix, exactly as the original `smFMATRIX`
evaluation; `MatrixSegment::SourceRotation` keeps that start (3x3, column-major)
and quaternion as 13 floats inside the segment (96 bytes in all, half the
former size). `To()` evaluates `float(SourceQuaternion(q) * from)` when asked,
the same expression the importer used. The start and quaternion must be
single precision, finite, and bounded (|q| <= 1e3, |start| <= 1e6) so that the
end is finite without being evaluated; otherwise, and for every other segment
(ASE, composed brackets, API-built), both complete 4x4 matrices are kept bit for
bit (signed zero included) in an immutable shared array out of line
(`ExtraStorageBytes`, charged against `Limits::allocationBytes`). The default
constructor represents two identities. `From()` and `To()` return complete
matrices by value. Validation requires finite values, nonoverlapping segments
(`start >= previous end`), `end > start` within the clip duration, and a
supported interpolation mode; it does not evaluate the end of a source
rotation. The animation-track fingerprint identifies a source rotation by its
start and quaternion; `Pose` expands the selected interval and applies
component-wise interpolation and the `rotationEnd` rule.

## Header: 64 bytes

| Byte offset | Width | Value |
| --- | --- | --- |
| 0 | 24 | NUL-padded `SMD Model data Ver 2.00` or `SMD Stage data Ver 2.00` |
| 24 | 4 | Endian marker `0x01020304` |
| 28 | 4 | Header size, `64` |
| 32 | 8 | Total file size |
| 40 | 8 | Directory offset, currently `64` |
| 48 | 8 | Directory entry count, currently `9` |
| 56 | 4 | CRC-32 of the complete directory |
| 60 | 4 | CRC-32 of header bytes `[0, 60)` |

The extension is unchanged: `.smd` or `.smb`. Skeletons use the model signature, with nodes/animations and no mesh payload.
Asset kind comes from the signature; the metadata chunk does not duplicate it.

## Directory: nine 32-byte entries

Each entry stores `id:u32`, `version:u32`, `offset:u64`, `length:u64`, `crc:u32`, `flags:u32`.
`length` and `crc` describe the bytes stored in the file. Flag bit 0 marks a
zstd-compressed chunk: the stored bytes are one zstd frame with its content
size and content checksum, which decompresses to the chunk layout. Other flag
bits must be zero. The writer compresses chunks of at least 512 bytes (level 9)
when that saves more than 1/16 of their size; the reader rejects frames without
a content size, frames not exactly `length` bytes long, and content beyond the
allocation or file budget.
The layouts are: metadata (ID 1) version `6`, nodes (ID 2) `1`, meshes (ID 3) `6`, materials (ID 4) `4`,
textures (ID 5) `4`, animation (ID 6) `4`, instances (ID 7) `1`, lights (ID 8) `2` and cameras (ID 9) `1`.
No other version is decoded, except lights version `1`, which lacks the radius suffix below and decodes
point lights, and materials version `3`, which lacks the layers suffix below and decodes materials
without layers. IDs must occur in increasing order from 1 through 9.
Each chunk begins at a 16-byte aligned offset and must not overlap earlier data. Padding written between chunks is zero.
CRC-32 uses reflected polynomial `0xedb88320`, initial state `0xffffffff` and final complement, computed eight bytes per step. It detects corruption; it is not authentication.
The decoder rejects unknown IDs/versions, missing chunks, duplicate/reordered entries, invalid ranges, checksum failures and trailing chunk/file bytes.

| ID | Payload |
| --- | --- |
| 1 | Name, global origin, source light direction/contrast/brightness, source digest, skeleton dependency digest, source role, texture migration state, source motion ranges, authored bounds, authored reference point, skeleton composition references, external SMB path and bone-name palette |
| 2 | Node array: names, parent indices, local/inverse-bind transforms and joint markers |
| 3 | Mesh array: separate position/normal/tangent/color/UV streams, indices, material primitives, variable-length skin influences, authored Priston lighting vectors and collision-plane normals |
| 4 | Material array: model/blend/color/PBR values, Priston flags, texture bindings and animated-texture selection; then (version 4) an array of material layers, one per material (below) |
| 5 | Texture references, optional source opacity paths and color spaces |
| 6 | Animation clips, tracks, pre-roll keys, affine segments and events |
| 7 | External asset instances and their transforms |
| 8 | Lights: name, position, color, range and flags each; then (version 2) a real array of the emitting sphere radii, one per light, finite and not negative |
| 9 | Cameras |

The source/dependency digests use 64-bit FNV-1a for cache identity, not cryptographic integrity. Model identity must not depend on a pointer or an operating-system path handle.
After its fixed fields, the metadata chunk continues with `sourceMotionRanges`, an array of `Vec2` start/end
times in seconds, then `authoredBounds`: `empty:bool`, `minimum:Vec3`, `maximum:Vec3`,
exactly 49 bytes after the motion-range array. Within that suffix, empty is at offset
0, minimum's x/y/z at 1/9/17 and maximum's x/y/z at 25/33/41. All coordinates use
native Y-up world units. All six coordinates must be finite even when empty; nonempty
bounds additionally require minimum <= maximum on each axis. These optional
authoring dimensions are independent of posed geometry and are not culling bounds.

For version-1 Model imports, symmetric authored bounds preserve the maximum
nonnegative object radii from FILE32 offsets 60 (X), 52 (vertical Y) and 44 (Z),
divided by 256. Skeleton/Talk imports do not contribute dimensions to their mesh
consumer. ASE Model imports use every mesh vertex before inverse-bind rebasing,
swap source Y/Z, truncate each component to fixed units and accumulate symmetric
radii. Render geometry retains its source precision. GLB has no equivalent
Priston dimension record and leaves these bounds empty. The game loader uses
authored bounds when present and skinned rest-pose bounds otherwise.

For FILE32 Stage imports, authored bounds retain the minimap rectangle: minimum
X/Z come from signed I32 fields at stage-header offsets 262244/262248 and maximum
X/Z from 262252/262256, divided by 256. Minimum/maximum Y are taken from all source
vertices, including vertices with no face references. Nonempty source vertex
data marks these bounds present; an empty stage leaves them absent. ASE Stage
imports include all imported source positions after Y/Z exchange and Q8 truncation.
Rebuilding X/Z from expanded drawable triangles can change minimap mapping and is
not equivalent to preserving the authored rectangle.

Then `hasAuthoredPivot:bool`, `authoredPivot:Vec3` follow
authoredBounds: exactly 25 bytes, with the presence byte at suffix offset 0 and
binary64 X/Y/Z at offsets 1/9/17. Presence accepts only 0/1; all coordinates must
be finite even when absent. The pivot
is in native Y-up world units before asset.origin. It is a reference for instance
scaling/light anchoring, not an additional translation applied to mesh geometry.

FILE32 Model imports preserve the first object record's original Tm translation:
object offsets 288/296/292 for native X/Y/Z, each signed I32 divided by 256. This
includes zero-face nodes; external skeleton nodes do not replace this reference.
ASE Model imports retain the first GEOMOBJECT not beginning with literal `Bip`,
using its NODE_TM translation with Y/Z exchange and Q8 truncation. Skeleton/Talk
imports leave the field absent. GLB and native authors may omit it; the game prop
owner then uses the first non-joint bind-world node, or origin alone if none exists.

Then `skeletonReferences:array<SkeletonReference>` follows the pivot. A nonempty
array must have exactly one entry per node, in node-array order. The array begins
with a u64 count; each record contains the following fields without padding:

| Record offset | Field | Width / interpretation |
| --- | --- | --- |
| 0 | parent byte length | u64, followed by N raw name bytes at offset 8 |
| 8 + N | world | 16 binary64 values, native Y-up bind-world matrix |
| 136 + N | inverse | 16 binary64 values, authored Q8 inverse converted to native units |
| 264 + N | animation | 16 binary64 values, authored missing-channel rotation and translation |
| 392 + N | motionEnd | binary64 seconds, nonnegative |

Record size is `400 + N` bytes. Matrices use the common column-major matrix
field order. All numbers must be finite and world must be affine. The inverse
can be singular, including the original collapsed-node zero inverse; it is
distinct from the mathematical inverse used by runtime skinning. The animation
matrix preserves the source rotation record, including unused homogeneous
coefficients, with its translation replaced by the source default position.
The parent name survives an omitted parent in a partial source export, allowing
composition to resolve that name after all inputs have been collected.

ASE Skeleton/Talk imports populate these references from the reformed Q8 bind
and inverse matrices, TM_ROTAXIS/TM_ROTANGLE rotation, and Q8 TM_POS. FILE32
Skeleton/Talk imports use object offsets 240 (bind), 304 (inverse), 432 (rotation),
656/660/664 (default XYZ before axis exchange), and 204 (parent name). `motionEnd`
is the final position-key time when positions exist, otherwise the final
rotation-key time, otherwise zero. A static reference therefore contributes
zero duration even if its ASE scene declares a nonzero final frame. These
references support offline skeleton composition; Pose evaluation does not read
them.

### External SMB binding

The metadata chunk ends with the following suffix after `skeletonReferences`, without padding:

| Suffix offset | Field | Encoding |
| --- | --- | --- |
| 0 | SMB path byte length | u64, P |
| 8 | `skeletonPath` | P bytes; writer uses a generic relative path from the SMD directory |
| 8 + P | palette count | u64, B |
| 16 + P | bone-name palette | B strings, each u64 byte length followed by name bytes |

The suffix size is `16 + P + sum(8 + nameBytes)`. A self-contained model or SMB
writes an empty path and zero names. Names retain the source byte encoding and use the existing ASCII
case-insensitive node lookup. Every palette name must be nonempty, within the
string budget, NUL-free, present in the resolved SMB and resolve to a distinct
node. An empty path with a nonempty palette is invalid.

For an externally bound SMD, chunk 2 contains **only mesh-owned nodes**, and
chunk 6 contains **only mesh-owned animation clips/tracks/events**. Shared bone
transforms, inverse binds, animation keys and motion ranges belong exclusively
to the SMB. The SMD's `sourceMotionRanges` and `skeletonReferences` arrays must
be empty on disk. `sourceDigest` and `dependencyDigest` remain cache metadata,
not replacements for the SMB path or its contents.

Serialized node indices use the logical namespace `[B palette entries][N local
nodes]`. This applies to node parents, mesh node indices, skin influences and
animation-track node indices; `NoIndex` retains its ordinary meaning. Local
animation tracks must address local nodes. Before graph validation, the decoder
maps palette entries to resolved SMB indices by name and shifts local indices
by the actual SMB node count. Reordering SMB nodes therefore preserves bindings.
The runtime resolved namespace is `[SMB nodes][SMD nodes]`; missing bones and
out-of-range references fail instead of substituting another bone. This is name
binding, not retargeting incompatible bind poses.

`Decode(bytes, limits, resolveSkeleton)` validates container sizes, versions,
checksums and payload boundaries before invoking the resolver once for a bound
asset. A missing resolver, null result, nested dependency, non-Model consumer or
rig containing meshes is rejected. The resolver returns a validated immutable
`shared_ptr<const Model>`. `BindSkeleton` owns the index remapping and resolved
view construction; callers of `ImportVersion1` and `ImportAse` supply that same
shared Model rather than a borrowed Asset. Direct imports establish ownership
but have no filesystem destination: set `Asset::skeletonPath` before `Encode`
or `Save`. `Load` computes this path automatically. `BindSkeleton` mutates a
private input Asset; discard it if binding throws. No failed import or decode
publishes a partially resolved Model.

Joints bind by name, and a rig must name each bone once. Some original SMBs
repeat a bone name: `char\monster\MonWolverin\wolverin.smb` has two distinct
bones called `Bip mBs`. A version-1 SMD binds to every SMB node by name in node
order, so both resolved to the first bone and the load failed ("Skeleton binding
contains a duplicate node"); the Golden, Bronze and Silver Wolverine NPCs did not
spawn. `MakeRigNodeNamesUnique` (applied to rigs, i.e. models without meshes,
by `ImportVersion1` and by `Decode`) keeps the first node of a name and renames
later ones `name#2`, `name#3`, ... in node order, and `BindSkeleton` binds a
repeated joint name to the next unused such node, which also resolves a rig
published with the repeated names. Lookups of the plain name still find the
first bone, as the original engine did. `wolverine-assets` loads the original
files from the test fixture.

In memory, `Asset::skeleton` retains that shared Model, `localAnimations` retains
mesh-owned clips, and `nodes`/`animations` expose the resolved evaluator view.
Clip i starts with SMB clip i, then appends local clip i's tracks and events;
duration is their maximum, and the SMB name wins when that clip exists. Source
motion ranges come from the SMB. Shared tracks retain pointer identity, with
independent poses and gameplay clocks. The resolved view copies node metadata,
clip metadata, event records and track-pointer arrays, not shared channel arrays.
Validation checks that this view still matches its immutable owner; mutating a
bound bone or replacing an SMB track through an SMD is invalid.

The writer validates the resolved view, requires a nonempty dependency path,
skips the SMB node prefix and writes `localAnimations`. It emits a name palette
in the current SMB node order and zero source-range entries. Decoding and saving
a rebound model can update numeric palette indices while preserving their names
and meaning. `Save` preserves the supplied relative path; callers relocating an
asset must rebase that path. Shared channel storage is budgeted when the SMB is
validated; SMD-owned data and the resolved view's own allocations are budgeted
without revisiting the shared key arrays. Complete peak transient allocation
accounting remains subject to the validation limitation below.

## Mesh chunk (version 6)

Each mesh is written as follows, without padding:

| Field | Encoding |
| --- | --- |
| `name` | string |
| `node` | u64 (`NoIndex` for none) |
| `colorEffect`, `clipFlags` | u32, u32 |
| `vertexLighting` | u32: Color=0, PristonVector=1, PristonEndpoint=2 |
| `planarNormals` | bool, see below |
| positions, normals, tangents, colors | real streams of 3, 3, 4 and 4 components per vertex; empty when absent |
| UV sets | u64 set count, then one real stream of 2 components per vertex for each set |
| `lightingVectors` | real stream, 3 components per vertex |
| `indices` | index stream, three per triangle |
| primitive lengths | index stream: index count of each primitive |
| primitive materials | index stream: material index + 1, or 0 for none |
| influence counts | index stream: influences of each vertex (empty when the mesh is not skinned) |
| influence joints, weights | index stream and real stream, in vertex order |
| `collisionNormals` | real stream, 3 components per triangle |

In memory, positions, normals, tangents, colors, UVs and collision normals are
binary32 (`Vec3f`, `Vec4f`, `Vec2f`), the precision the renderer consumes;
lighting vectors and skin weights stay binary64.

Primitives partition the triangle stream in order, so each starts where the
previous one ends. Skin ranges are rebuilt the same way: each vertex's
influences follow the previous vertex's.

**Plane-derived normals.** A stage's rendering normal is its triangle's inward
collision plane reversed (`StageShadingNormal`: up for a zero plane, rounded to
binary32). Neighbouring terrain triangles have different planes, so their shared
corners are separate vertices in memory. When every corner of a mesh follows
that rule, `planarNormals` is `1`: the file stores the vertices with the normal
removed (normals stream empty), and the reader splits them again: each corner
becomes the first vertex seen with its stored vertex and its triangle's normal.
The writer reproduces that split before choosing it and stores the normals
explicitly (`planarNormals` `0`) unless it yields exactly the same vertices and
corners. Terrain therefore keeps V1's shared vertices on disk.

`vertexLighting` Color requires an empty lighting stream; the other modes
require exactly one finite vector per position, independently of the optional
unit normal/tangent streams. Vectors use native Y-up world units, preserving
source Q8 magnitude divided by 256. Endpoint mode stores a direction, not
position plus direction: FILE32 decoding subtracts the source vertex before
conversion and rebases skinned directions into bind space. Pose evaluation
applies weighted joint linear transforms, or the rigid node transform, without
translation or normalization. Vector mode applies only the instance root's
linear transform, independently of bone animation.

ASE Model import computes this stream independently of authored corner normals:
merge equal Q8 positions for lighting, normalize each source face to length 32767
with source float arithmetic, truncate contributions, average incident face vectors
with truncation, exchange Y/Z, then divide by 256 and apply rigid inverse-bind
rebasing. Zero-area faces contribute zero; non-finite intermediate values fail the
import. Stage and GLB imports retain Color mode. Rendering consumes this stream
only for Priston materials; PBR and unlit preserve authored vertex colors. See
[model lighting](lighting-and-shadows.md#native-model-base-lighting) for
presentation-scale handling and the signed output range.

`collisionNormals` is empty when no authored collision coefficients exist;
otherwise its length equals the triangle count, in triangle order. These inward
plane vectors use mesh coordinates and retain magnitude independently of the
outward rendering normals. FILE32 Stage 0.72/0.73 reads signed I16 XYZ at
face-record offsets 20/22/24 and divides each by 32768 exactly. The fourth I16 is
padding and is not interpreted. A zero vector remains present and zero. Decoding
does not replace it with a computed plane; plane-side tests depend on these values.
Vertex colors, winding and material/UV assignments remain independent.

### Importer preparation

Every importer (FILE32, ASE and GLB) ends with `detail::PrepareForStorage`
([MeshPreparation.cpp](../../src/smLib3d/src/MeshPreparation.cpp)):

- Materials no primitive uses are dropped, with the textures only they used.
  Material 0 always keeps its index: effect tables address "the first material".
- Tangents exist only on meshes whose material binds a normal or height map
  (on that binding's UV set). Missing ones are generated in MikkTSpace, the
  basis Blender bakes normal maps in, with the sign flipped for the stored
  V-down UVs; tangents a GLB supplies are kept. GLB generates them per
  primitive before the Z reflection, which carries them into the game space.
- Vertex streams are binary32 in memory, so every importer's values are
  rounded to the renderer's precision. Stage Q8 positions are exact in
  binary32 within ±65536 world units, which contains every Priston field
  (their centres lie within ±36000); Q15 collision planes are always exact.
  Lighting vectors are not touched.
- Corners equal in every attribute (position, normal, tangent, color, UVs,
  lighting vector, skin) share one vertex, numbered by first use. Triangle order
  and primitives are unchanged; unreferenced vertices stay, after the others.

FILE32 rotation segments are source rotations: their start matrix and the next
key's quaternion, ending on their product kept as a float `smFMATRIX`, as the
source evaluates it (see affine rotation segments above).

The material record carries sampler wrap/filter fields on each texture binding,
and `alphaMode`, `normalScale`, `occlusionStrength`, `heightScale` after the Priston fields.
`heightScale` (binary64, 0 to 0.5) is the parallax depth of the material's `Height` binding as a fraction of
that texture's UV tile; a positive value requires exactly one `Height` binding on a non-Priston material, and every
other binding on the height map's UV set except the lightmap must share its offset, scale and rotation. Binding
semantics are `BaseColor` 0, `Normal` 1, `Roughness` 2, `Metallic` 3, `Height` 4, `Occlusion` 5, `Emissive` 6,
`Lightmap` 7, `Layer` 8, `Clearcoat` 9, `ClearcoatRoughness` 10, `ClearcoatNormal` 11, `SheenColor` 12,
`SheenRoughness` 13, `DiffuseTransmission` 14 and `DiffuseTransmissionColor` 15; 9 to 15 only on
metallic/roughness materials.
A material layers record is `clearcoat`, `clearcoatRoughness`, `clearcoatNormalScale`, `sheenColor` (vector),
`sheenRoughness`, `diffuseTransmission`, `diffuseTransmissionColor` (vector) and `subsurface` (vector), binary64
each; every value but `clearcoatNormalScale` (finite) lies in [0, 1]. Version-3 files decode with the defaults
(no clearcoat, sheen, transmission or subsurface; white transmission colour; normal scale one).
Each texture record is `path:string`, `opacityPath:string`, `colorSpace:u32`,
`encodedImage:array<u8>`, `alphaCoverage:u8`, `sourcePath:string`,
`sourceOpacityPath:string`. GLB ReadOnly/import-without-migration retains
embedded PNG/JPEG in `encodedImage`; PNG publication clears those bytes.

`alphaCoverage` (0 or 1) describes authored image coverage independently of
material blending or whether the current pixels happen to be opaque. Priston
source imports set it for TGA references and separate opacity maps; PNG
publication and opacity merging retain it. The Priston renderer uses it to
alpha-test the selected base animation image and to split the first secondary
coverage layer into the existing alpha-composited pass. PBR/unlit materials
continue to use their material `alphaMode` and semantic opacity binding.

`sourcePath` and `sourceOpacityPath` preserve authored identity before PNG
publication changes `path`, clears `opacityPath` and releases embedded pixels.
Publication records them only when `sourcePath` is empty. They do not instruct
the loader to reopen a model or regenerate its images. Native GPU texture
loading also does not resolve these identities to probe old split mip files: it
generates a complete chain from the current full-resolution image. Identity
consumers use the current path when they are empty. The reader never guesses
identity from matching pixels.

`Model::FindMaterialByTexture(path)` returns the first enabled material index that
references the complete authored color path through a binding or animation frame,
or `NoIndex` if absent/empty. It uses the existing ASCII case/separator folding,
does not match only a basename, and performs no file access or image decode. Game
equipment glow selection uses this query before making its immutable material
variant; a missing match leaves the loaded model unchanged.

## Animation chunk (version 4)

Clips are `name:string`, `duration:f64`, a u64 track count with the tracks, and
the events (`time:f64`, `name:string`, `payload:string` each). A track is:

| Field | Encoding |
| --- | --- |
| `node` | u64 |
| `start`, `end` | f64, f64 |
| `rest` | translation (3 f64), rotation (4 f64), scale (3 f64) |
| `restRotation` | matrix, 16 f64 |
| flags | 6 bools: `affineRotation`, `quantizedScale`, `scaleBeforeRotation`, `endExclusive`, `constant`, `clampBeforeFirstKey` |
| interpolation | 3 u32: translation, rotation, scale |
| translations, rotations, scales | key channels, below |
| rotation segments | below |

A key channel is `count:u64`, a real stream of times, a real stream of values
(3 components per translation/scale key, 4 per rotation quaternion) and a
`tangents` bool. Only when it is `1` do two more real streams follow, incoming
and outgoing tangents in the value's width. In memory, keys hold only time and
value; a channel's tangents live in `NodeTrack::translationTangents`,
`rotationTangents` or `scaleTangents`, one entry per key, and exist only when
the channel carries them (glTF cubic-spline samplers). An empty list means zero
tangents, which only cubic-spline sampling reads. Cubic quaternion tangents are
four-component derivatives, not unit quaternions. Motion-list composition keeps
tangents aligned with the keys it splices.

Rotation segments are `count:u64`, real streams of starts and ends, index
streams of interpolation modes and kinds (1 for a source rotation, 0 for complete
matrices), then a matrix pool: `poolCount:u64`, a real stream of the 3x3 linear
part of each pool matrix (column-major, 9 per matrix), an `extras` bool and, when
it is `1`, a real stream of the 7 remaining coefficients of each matrix (indices
3, 7, 11, 12, 13, 14, 15; otherwise they are +0 and 1). Then an index stream of
each segment's start matrix in the pool, an index stream of the end matrix of
each complete segment, and a real stream of the quaternion (x, y, z, w) of each
source rotation, both in segment order. Bit-identical matrices are stored once.
GLB importer revision occupies `dependencyDigest` for self-contained GLB caches.
Revision 3 adds typed material/lamp extras and glTF winding conversion;
revision 4 converts lamp range from world units; revision 5 orients generated
tangents for glTF UVs, generates flat normals before the winding conversion and
takes a skinned mesh's winding from its first joint's bind. See the
[GLB authoring guide](glb-authoring.md).
ASE Model/Skeleton/Talk caches hash a nine-byte recipe with FNV-1a-64: revision
byte `4` followed by the external skeleton digest as U64 little-endian, or zero
when self-contained. Compiled-first runtime imports use zero in that dependency
slot, avoiding serialization of the shared SMB per mesh; authoring loads still
hash the encoded SMB. ASE Stage caches use the terrain recipe described below.
Source-role and source-byte digest are checked separately.
The texture migration flag is true only when all referenced images were migrated. Tolerant loads retain missing references and leave it false so later loads can retry.

## Validation and migration

The reader checks file/chunk ranges before reading and array/string budgets before allocating, then validates the resulting graph and parallel mesh streams.
`Limits` defaults to a 4 GiB input ceiling and 2 GiB decoded-data budget. These are configurable operating limits, not 32-bit format restrictions.
Parent cycles, invalid indices, invalid primitive ranges, inconsistent attribute counts, non-finite values and invalid skin weight sums are rejected.
The importer also applies budgets; complete transient codec/import allocation accounting remains a validation gap.

A version-2 file whose directory names another chunk version was written by an
earlier converter. `Decode` refuses it ("restore its original file"). `Load`
rebuilds it from a same-stem ASE, else a same-stem GLB that authors it, and
otherwise fails with that message: a migrated original must be restored from
the backup and loaded again. Generated caches of another layout are rebuilt
from their authoring source, never decoded.

Version-1 input is interpreted through explicit byte offsets in `ImportVersion1.cpp`. Its FILE32 addresses are only used to recover validated relative UV links; they are never dereferenced or copied to version 2.
`Load` optionally preserves an old binary as `.v1.bak`, converts textures if requested, validates the exact encoded bytes and publishes atomically.
ASE input remains available as source. The loading and publication contract is described below.

## Loading, publication and ownership

`FileIO.cpp` opens files through the project's `Platform::OpenFile` filesystem
boundary, preserving native Windows Unicode paths and the existing separator and
case resolution. It obtains the size from that open handle with 64-bit seeks,
checks `Limits::fileBytes` and native allocation bounds before allocating, and
reads binary bytes with a bulk `fread`. Failed seeks and short reads reject the
load; the file is closed by RAII on both success and failure.

`smLib3d::Load(path, options)` reads a V2 binary directly, or imports an old binary,
ASE or supported self-contained GLB in the calling process. `ImportRole` selects
Model, Skeleton, Talk or Stage; stage intent must be supplied by its caller.
Missing SMD/SMB input discovers same-stem ASE, then GLB. A missing ASE request
resolves to its binary, then to a same-stem GLB: game tables name every stage,
stage prop and skeleton as ASE, so content re-authored as GLB replaces the ASE
under the same name. An ASE or binary present in the directory takes precedence
over the GLB. Model and texture lookup resolve directory and filename
casing on case-sensitive filesystems, reject ambiguous non-exact matches, and do
not change the process working directory. Texture paths can be rebased from an
unavailable authoring drive using suffixes under `contentRoot`.

`LoadOptions::skeleton` supplies the separate skeleton for an old skinned model
or ASE. The resulting SMD retains a relative SMB dependency and mesh-local data.
For a bound V2 SMD, an explicit skeleton path (for example from INX) takes
precedence; otherwise the serialized path resolves relative to the SMD directory.
An explicit override also becomes the returned asset's publication path, rebased
relative to its SMD. Saving that asset therefore preserves the selected SMB.
`LoadOptions::loadSkeleton` can supply an existing caller-owned cache. Without
that callback, `Load` recursively loads the dependency in Skeleton role. The
dependency resolves before the SMD publication lock is acquired; publication
verification reuses that owner and rejects a changed dependency path.

The game cache canonicalizes skeleton ASE/GLB aliases to their compiled SMB path,
normalizes that path through the existing platform boundary and uses its ordinary
weak Model cache in Skeleton role. Every live bound model pins its SMB, so loading
another mesh does not reread, decode or rehash that SMB. This applies to players,
NPCs, monsters, effects and other users of the common model loader, without a
gameplay-role discriminator. The cache mutex serializes this load path; no
separate global skeleton cache or mutable shared animation pose is introduced.

GLB carries its own hierarchy and rejects an external skeleton during import.
When an ASE model's explicit skeleton resolves
to that same source file, Model import reads the self-contained hierarchy once,
including its mesh skin assignments and joint animation; it does not append a
second skeleton or publish a redundant SMB dependency. Binary self-dependencies
and self-dependencies in Skeleton/Talk roles are rejected during import. An
already native V2 file with no external binding remains self-contained and
bypasses dependency resolution, including obsolete authoring dependency paths.

In `ReadOnly` mode import returns CPU data without publishing models, textures
or backups. A newly imported result has `converted=true` and empty `output`;
the caller retains the source directory for texture resolution. Embedded GLB
image bytes remain in the asset. A directly decoded binary returns its path.

In `Upgrade` mode old binaries are replaced at the same path. ASE/GLB produce a
sibling SMD, or SMB for Skeleton/Talk, preserving the authoring source. Every
image is decoded, which validates it. A PNG without a separate opacity image is
then published byte for byte; other formats, and PNGs merged with an opacity
image, are encoded as PNG. Files are named by the FNV-1a-64 of the published
bytes; output texture paths are relative to the published model. Encoded bytes are decoded and validated before
atomic publication. Before this verification decode, the loader releases the
unpublished imported/texture-updated asset's geometry and channels, retaining
only the shared SMB owner and its expected path. The decoded asset becomes the
load result. This avoids overlapping two complete decoded representations and
retaining importer vector spare capacity after publication. Source and encoded
byte buffers still contribute to the conversion peak. A decode or dependency
check failure throws without publishing the replacement; no partially reset
asset is returned. Ordinary version-2 loads without texture migration decode
once and do not run the publication verification path.

`keepSourceBackup` controls `.v1.bak` creation. The library default is true,
so runtime callers must explicitly choose their policy.

Atomic replacement covers an individual file, not an entire dependency graph.
Failure may leave successfully published dependency files or unused PNGs. Locks
coordinate in-process paths; they do not provide cross-process transactions.
Malformed content, invalid images and publication failures throw `smLib3d::Error`
or filesystem exceptions. `MissingTexturePolicy::PreserveReference` retains
missing references with diagnostics and leaves `texturesMigrated=false`; it does
not turn malformed image data into a successful missing-texture result.

An incomplete V2 texture migration retries unresolved references on later loads.
Already published `smTextures/*.png` entries without a separate opacity path are
reused without decoding or encoding their pixels. If no texture reference,
embedded image payload or migration flag changes, the loader returns without
serializing or publishing the model. Under the output lock it reuses the decoded
asset when the source bytes are unchanged; changed source bytes must be decoded
and validated again. Successful texture changes still use the byte comparison,
validation and atomic replacement rules above. No persistent negative lookup
cache prevents an image installed later from being discovered.

`migrateTextures=false` disables image lookup, decoding and PNG publication while
retaining normal model decoding/import and binary publication. It does not
invalidate a matching ASE/GLB generated cache merely because that cache already
contains migrated texture paths. Geometry-only consumers can therefore reuse
the same validated native asset without requiring its images.

`keepEmbeddedImages=false` removes the PNG/JPEG bytes a GLB embeds before
publication; texture entries, their paths and all bindings remain. Under
`Upgrade`, a directly loaded V2 file or a matching generated cache that still
embeds images is rewritten without them once, with the same atomic
verification as texture migration. The game server loads with this option and
`migrateTextures=false`: it needs geometry and materials for collision, not
images. A server SMD therefore cannot be copied to a client, which converts the
GLB itself.

`LoadOptions::preferCompiled` selects the installed same-stem SMD/SMB before
an ASE/GLB source, including recursive skeleton requests. It defaults to false
for authoring callers. The game model cache and INI motion-list loader enable
it so runtime loading preserves compiled-asset priority over ASE sources. An
absent compiled file still imports the source; `forceReimport` takes precedence
and requires authoring input. Direct V2 loads retain their ordinary validation
and optional texture-migration policy.

A published GLB conversion carries the GLB's last write time, captured before
the source bytes are read. A compiled V2 file with a nonzero `sourceDigest`
whose same-stem GLB exists (and no same-stem ASE, unless the request names the
GLB) is used only while both write times are equal and its importer revision
and role match. Otherwise the load revalidates through the GLB as an explicit
load of the same role: unchanged bytes reuse the cache and restamp its time,
anything else rebuilds it. Authors re-export while the game runs from the
conversion, and a copied export may be dated before it, so time order is not
used. Rewrites that slim images or migrate textures restamp the time. Compiled
files from legacy or ASE sources are not probed for a GLB.

Explicit ASE/GLB loads may reuse generated V2 data when source and dependency
digests and import role match. Direct binary loads search only for the
authoring GLB of a GLB conversion, as above. Texture-only edits are not a complete cache-invalidation
signal; reimport must be requested outside the frame loop.

The internal codec separates bounded, checksum-validated storage decoding from
dependency resolution and semantic graph validation. Cache identity and the
nonzero authoring `sourceDigest` replacement guard use storage metadata without
resolving an obsolete bone palette. Thus a changed source/SMB can rebuild an old
SMD whose bones no longer exist. A cache selected for use must still resolve and
pass full validation; newly imported bytes undergo that same validation before
publication. Unresolved storage records never become a runtime `Model`.

`LoadOptions::forceReimport` is an explicit authoring operation. It bypasses a
matching generated cache; a binary request resolves its ASE sibling, then GLB,
even when the binary exists. A missing source fails instead of silently using
the binary. The flag also propagates to external skeleton loads. `ReadOnly`
still prohibits publication; `Upgrade` rebuilds the binary and content-addressed
textures under the ordinary atomic publication rules. It does not retarget an
already published runtime Model or mutate an existing Pose.

`Model` owns validated immutable CPU data and hierarchy/name indexes. Each
`Pose` owns mutable evaluation, world transforms and skinning scratch state.
Sharing a Model does not share a Pose. GPU buffers, collision indexes, game
motion events and INI/INX metadata are not serialized or owned by this package.

## ASE bind transforms and animation channel intervals

The Skeleton role retains only `GEOMOBJECT` nodes whose names begin with the
literal case-sensitive `Bip` prefix, matching Priston's motion-source selection.
When a Model ASE is supplied with an external skeleton, repeated Bip geometry
is skipped: the external nodes, animations and `sourceMotionRanges` own that
identity. Self-contained Model imports retain their authored hierarchy, including
helpers. Talk has the narrower selection described below.

For non-stage `GEOMOBJECT` nodes, the importer applies the source `ReformTM`
contract before constructing native bind transforms. `TM_ROW0..3` components
are truncated to Q8. The three authored `TM_SCALE` components are individually
truncated to Q8, then their integer sum is divided by three with truncation
toward zero. A root uses its own mean; a child uses its parent's authored mean.
When this mean is nonzero, each of the nine linear matrix components becomes
`trunc(componentQ8 * 256 / meanQ8)`. Translation is unchanged. Zero mean skips
division, and a negative mean retains its sign. Out-of-range source integers
are rejected. Missing scale defaults to one; it does not read uninitialized
source state. Helper, light and camera nodes retain their native authored bind
matrices; the original geometry-only reader did not normalize these objects.

The decoder reuses `core/GameMath` for the source fixed-point inverse, relative
matrix multiplication and rest quaternion conversion. These operations occur
only during import, not each animation frame. A static geometry child whose
parent is also source geometry evaluates the Q8 `Tm * parent.TmInvert` product.
It is stored as a constant source track; native node bind/inverse-bind matrices
remain the mathematical transforms used by skinning. This distinction preserves
static attachments without imposing Q8 arithmetic on native GLB animation.
An entirely static ASE model or skeleton therefore also has a source clip.

`ImportAse.cpp::ReadTracks` keeps nodes with no recognized position, rotation or
scale keys on their static source transform, even when `TM_ANIMATION` is present.
For animated nodes it emits a constant rest track, followed by active tracks
split at each channel's final time. Each interval includes its start and excludes
its end, matching the unmerged source evaluator's strict `lastFrame > frame`
condition independently for rotation, translation and scale. Finishing one
channel does not stop another channel on the same node. Once a channel ends,
translation uses Q8-truncated `TM_POS`, rotation uses the source Q8 quaternion
matrix fallback for geometry nodes, and
scale returns to one. These fallbacks are distinct from an unanimated node's
static local matrix. Before a channel's first key, translation is zero, rotation
is identity and scale is one; it does not clamp to the future key.

When a channel ends before `SCENE_LASTFRAME`, the reader appends the final
sample at the scene end, as the source ASE reader does. Position and scale repeat
their values. Rotation repeats the last incremental quaternion and accumulates
it using the original sine-squared affine segment convention. Scale values are
truncated to Q8 on import, and their interpolation coefficient and result retain
Q8 quantization. Runtime sampling snaps a coefficient to its nearest integer
only within the floating-point uncertainty of converting source ticks to seconds;
this prevents an exact source ratio such as `720/1920` from rounding one Q8 step
down. It does not change animation clocks or gameplay event frames.

ASE cache recipes include the importer revision so an explicit source request
reimports an older generated animation. Direct native loads use their persisted
tracks without reopening authoring sources. Constant tracks, independent
intervals, end exclusion and quantized scale belong to the animation layout.

ASE mesh import retains each authored corner's skin assignment, UV and normal.
It does not perform the old `SortVertex` position-only weld, which could replace
a coincident vertex's bone assignment with the first vertex's assignment even
when those bones animate differently. The shared importer preparation welds
only corners equal in every attribute, skin included. Native skinning also
retains every authored influence rather than the original reader's
first-influence selection.

## Priston motion-list composition

`MergeSkeletons(..., SkeletonMergePolicy::FirstSourceReference)` consumes
validated, unmerged Skeleton assets, or Talk assets throughout. Each input must
contain nodes and one authoring reference per node, no preexisting source range
table, and one `source` clip (or the imported parallel `source`/`talk` pair).
Bind matrices alone cannot reconstruct missing-channel defaults or the source's
Q8 inverse.

For each node name, the first input occurrence supplies its parent name, bind
world/inverse and rotation/translation defaults. Later inputs do not replace
those values. After collecting all nodes, parent names are resolved against the
complete name map; an absent parent remains a root and a resulting cycle fails
validation. This preserves partial source exports without accepting arbitrary
bind differences under the default `MatchingBind` policy.

Input duration is the maximum `SkeletonReference::motionEnd` across its nodes.
The importer computes each value from the last position key when any exist,
otherwise the last rotation key, otherwise zero. ASE scene-end key extension
happens before this calculation. A static base export contributes a zero-length
range even when `SCENE_LASTFRAME` is nonzero. Inputs are never deduplicated:
repeated files still occupy distinct source indices. Times, events and ranges
are shifted by the sum of preceding input durations.

Rotation/position channels activate a node over the complete source interval,
with an inclusive start and exclusive end. A scale-only channel activates only
after a previous source has supplied a scale stream for that node, preserving
the original `NumTmScale > 0` selection at array index zero. Missing active
translation/rotation channels use the first occurrence's animation defaults;
missing scale is identity. Outside active intervals, the ordinary clip uses the
first reference's static Q8 relative transform. The native node bind remains
the mathematical relative bind used for skinning. Talk instead has identity
fallback and shares the completed active channels.

Selected channels can end earlier than their source interval. The original
evaluator continues through the concatenated key array, so the native composition
retains the next source's bracketing keys through the interval end. Translation
and scale keep their interpolation modes. A rotation gap uses a sine-squared
segment from the previous cumulative rotation to that rotation composed with
the following source's first increment. Decreasing/overlapping cross-source key
times are rejected; missing future samples use the native channel tail behavior.
The final asset is validated before return and again before publication.

`ImportVersion1` independently preserves the same short-channel rule when
reading an already merged SMB. It validates each selected range's start/count,
then extends its decoded span through subsequent keys until a sample reaches
the declared range end or the bounded array ends. It never scans past the
serialized channel array. Unmerged channel intervals end at their own final key
and therefore need no additional bracket. Saving version 2 serializes these
explicit keys/segments and interval boundaries; playback does not consult raw
FILE32 range arrays or authoring files.
FILE32 conversion preserves the assignments already stored in the binary; it
cannot recover weights or assignments lost by an earlier ASE conversion.

## Collapsed source hierarchy nodes

Priston skeletons can contain zero-scale helper chains, including nodes that
have neither triangles nor skin influences. A singular parent bind matrix does
not invalidate that hierarchy. For FILE32 imports, `ReadModel` uses the original
relative `Tm * parent.TmInvert` calculation already decoded by
`SourceRelativeBind` when the parent cannot be inverted. This retains the stored
inverse and Q8 product/truncation rules. ASE imports retain the original
`smMatrixInvert` singular-affine result: all entries zero except the homogeneous
bottom-right entry, which is one in native units. This becomes the child's local
transform, and normal parent-to-child pose evaluation still applies.

The decoder retains these nodes and their parent indices. It does not detach
them, substitute an identity transform or remove another branch of the skeleton.
Version-2 node matrices preserve the resulting affine values without special
runtime types. This source hierarchy rule does not make arbitrary singular mesh
or joint rebasing invertible: the existing checks on ASE mesh transforms and
FILE32 joints referenced by skinning still reject unsupported rebasing. Runtime
world-space constraints also continue to require an invertible parent.

## ASE UV face streams

`ImportAse.cpp::ReadUv` reads each channel's `MESH_NUMTVERTEX` and
`MESH_NUMTVFACES` independently of geometric `MESH_NUMFACES`. Edited Priston
exports can retain surplus UV faces or declare fewer mappings than geometric
faces. All declared UV records must be present exactly once, and every UV
vertex reference must be within its declared stream, including unused surplus
UV faces. Surplus records do not create geometry. Geometric faces beyond the
declared UV count use TVERT zero at each corner, matching the original reader's
zero-initialized face mapping without its out-of-bounds writes on surplus data.
An omitted `MESH_NUMTVFACES` defaults to the geometric face count. The parser
budgets both counts before allocating and rejects duplicates, missing declared
records and out-of-range references. Each mapping channel has independent
counts and validation; material UV transforms and V orientation are applied
after face assignment. A zero UV vertex count retains the existing absent
channel behavior. For Stage imports, an absent or zero base `MESH_NUMTVERTEX`
selects global material slot zero and zero material UVs, regardless of
`MATERIAL_REF` and per-face `MESH_MTLID`. This is the source terrain reader's
fallback; collision flags and baked alpha use that same selected material.
Additional mapping channels do not override this base-channel condition.
An asset with no material table uses `NoIndex`. Model and GLB imports retain
their own material selection rules.

GLB materials start solid (`SurfaceSolid`). Material `extras` members
`priston_collision`, `priston_surface` and `priston_render` set the same
`surfaceFlags`/`renderFlags` bits that ASE `pass:`, `orgwater:`, `ice:`,
`render_latter:` and `wall:` scripts set; misspelled or misplaced `priston_*`
members are rejected. Stage GLBs import `KHR_lights_punctual` point lights as
`LightDynamic` lamps at their node's world position, with `color * intensity`,
the light's world-unit `range` divided by 256 (the classic Q16 range unit of
`Light::range`), and `LightNight`/`LightLens`/`LightObject` from node extras. A primitive whose placement determinant is positive (the node's world matrix, or for a skinned
mesh its first joint's world times inverse bind) has each
triangle's last two indices exchanged: glTF winds front faces
counter-clockwise there, while the game world, like ASE imports, is mirrored.
The authoring contract is the [GLB authoring guide](glb-authoring.md).

ASE quoted strings terminate at a closing quote or at CR/LF, matching the
original line-based `GetString`. A missing closing quote at the end of a physique
assignment therefore does not consume the next vertex assignment or append its
property name to a joint name. The opening delimiter and any closing delimiter
are removed; the original string bytes are retained. Reaching end-of-file inside
a quoted token still fails as a truncated string, and enclosing blocks must close.
This lexical rule does not relax joint lookup, skin weight or vertex index checks.

## ASE terrain decoding and baked lighting

`ImportAse(..., AssetKind::Stage, ..., stageLighting)` and `LoadOptions::stageLighting`
use `AseStageLighting`: three signed I32 Q8 direction components, signed I32
brightness, and signed I32 nonzero contrast. Defaults are `(256,-256,128)`, 160,
and 300. The metadata retains these original integer values in its binary64
source-light fields. These inputs apply to ASE conversion; direct native and
FILE32 loads retain their stored colors. They are not live shader parameters.

Terrain mesh vertices are ASE world positions with Y/Z exchanged and each
component truncated to Q8. Empty geometry is skipped; the model importer’s
`Bip` joint-name exclusion does not remove terrain geometry. Mesh `node` is
`NoIndex`: ASE field positions already contain placement, so node transforms
and animation tracks must not apply a second placement or animate collision.
Source vertices shared by multiple triangles retain one bake contribution and
alpha value before the renderer's UV/material splits. Authored bounds include
the original source vertices, including vertices unused by faces.

Collision coefficients are generated on whole-world coordinates obtained by
arithmetic-shifting Q8 positions right by eight. Each face cross product uses
the source float normalization to length 32767 and truncates its three
components; degenerate faces produce zero. Stored collision vectors divide
these components by 32768. Rendering uses the normalized negative face vector
unless authored corner normals are present; tangent generation uses the retained
UVs and rendering normals independently of collision and baked color.

Vertex-color averaging starts with white `(1,1,1)` and one contribution, adds
each assigned corner color using float arithmetic, divides by the count, then
converts each `color*255` to a source byte. Missing colors start at 255. Per-vertex
lighting averages face coefficients equally, truncating each averaged component.
Unless any decoded material binds a lightmap, the integer shade is
`((dot(averageNormal,direction) >> 8) / contrast) + brightness`; RGB becomes
`(RGB*shade)>>8`, retaining signed I16 values rather than clamping to display
range. A zero contrast is rejected. Transparency is assigned to shared source
vertices in face order: each face with positive material transparency writes
`255 - byte(float(transparency)*255)` to its corners. An opaque face does not
reset an earlier transparent assignment.

Stage light tags are case-sensitive and inspect only the first 31 name bytes:

| Tag | Retained flags |
| --- | --- |
| `dynamic:` | `LightDynamic` (`0x80000`) |
| `night:` | `LightDynamic | LightNight` (`0x80001`) |
| `lens:` | `LightDynamic | LightLens` (`0x80002`) |
| `obj:` | `LightDynamic | LightObject` (`0x80008`) |

Tags accumulate. `LightPulse` (`0x4`) is a native/source flag but has no ASE name
tag in this decoder. Position reads `TM_ROW3`/`TM_POS` in encounter order,
exchanges Y/Z, and truncates to Q8. Color first truncates `LIGHT_COLOR*255` to
I32. Intensity truncates `LIGHT_INTENS*256`; zero leaves the color unchanged.
Nonzero magnitudes below 64 become signed 64, then each channel becomes
`(channel*intensity)>>8`. Dynamic light colors retain source signed-I16 narrowing
and are stored divided by 255. Static bake inputs retain I32 channels.

`LIGHT_MAPRANGE` truncates `value*16384` to the source integer range;
`LIGHT_ATTNEND` truncates `value*256`. If both appear, the later token wins.
Native light range divides that source integer by 65536, matching FILE32 light
decoding. This deliberately retains the distinct historical token scales;
`LIGHT_ATTNEND` is not interchangeable with native GLB world-space attenuation.

Untagged lights bake into RGB in source order and are omitted from the retained
light array. For source range `R`, the squared influence threshold is
`D = (((R/256)*72)>>8)^2`. Nonpositive range or threshold contributes nothing.
Position differences are Q8 subtraction followed by `>>8`; points contribute
only when squared distance is strictly below `D`. With integer distance
`d = trunc(sqrt(squaredDistance))`, the intensity is
`E = 256 - (((R>>8)-d)*256)/D`. Each channel adds `(lightChannel*E)>>8`, retains
signed-I16 narrowing, then clamps only its upper bound to 360. Negative light
channels remain meaningful. Dynamic/object lights remain available to gameplay
and render consumers instead of entering this static bake.

Generated Stage cache `dependencyDigest` is FNV-1a-64 (offset
14695981039346656037, prime 1099511628211) over revision byte `3`, then the five
I32 bake values in little-endian order: direction X/Y/Z, brightness, contrast.
Changing these inputs invalidates an explicit ASE request's generated cache.
An older cache with no bake provenance is reimported when its ASE is requested;
opening its native binary directly cannot reconstruct missing source information.
Malformed counts/indices, nonfinite or out-of-I32 source values, allocation-limit
violations and invalid lighting settings throw before cache publication.

## Speech and portrait evaluation

Priston talk imports preserve two evaluations of the same timeline as ordinary
animation clips, without additional binary fields. Clip 0 is named `source` and
retains normal skeletal evaluation for portrait anchors and source-file merging.
Clip 1 is named `talk` and supplies local transforms for replacement speech
overlays. Both have the source timeline duration. This convention applies to
`ImportVersion1`/`ImportAse` with `ImportRole::Talk`; ordinary GLB clips keep their
authored names and semantics.

In the version-1 reader, `talk` has an identity constant fallback for every node.
Active range selection uses `TmFrameCnt` and the rotation/position/scale range
tables at object offsets 696/1208/1720. A range is active at its start and inactive
at its end. Rotation or position index zero is active; a scale-only range requires
a starting key index greater than zero, matching the source evaluator. Selected
rotation, position and scale channels retain their ordinary interpolation rules.
A node with `TmFrameCnt == 0` supplies identity throughout the talk clip even if
its ordinary clip has keys. The source clip instead uses its normal bind/fallback
transforms. Applying a talk pose replaces local transforms by mapped node name;
it must not multiply the speech local by the body's local transform.

ASE speech imports select `GEOMOBJECT` names beginning with the literal `Bip`
that contain position/rotation keys. Static Bip nodes whose name contains a
space-delimited `Head` are also retained and detached; the last such node is
renamed `Head` after hierarchy resolution. Other geometry, helper, light and
camera nodes are excluded. Direct ASE has no merged range table, so its speech
clip is identity while its source clip retains authored animation.

When every input to `MergeSkeletons` has the Talk role, the two generated clips
represent parallel evaluations, not consecutive motions. The merge concatenates
ordinary source channels, creates active speech ranges from their nonconstant
tracks, and keeps identity as the speech fallback for all nodes. The resulting
`sourceMotionRanges` still contains one interval per input file. The default
`MatchingBind` policy concatenates ordinary source clips in sequence. The
`FirstSourceReference` policy uses the authoring duration and completed channel
brackets described in the motion-list contract above for both parallel views.
Saving/reloading preserves these names, tracks, roles and ranges through the
existing metadata/animation chunks; native memory layout is irrelevant.
