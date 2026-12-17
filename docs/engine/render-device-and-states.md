# Render Device, Native Contracts and State

## Active device ownership and presentation

The active renderer is Vulkan, the only backend (`src/render/backends/vulkan`;
see [vulkan-backend.md](../architecture/vulkan-backend.md)). The global
`RenderDevice` interface is implemented by
`src/render/bridge/GameRenderDevice.cpp`. Its types and setters are engine-owned,
not aliases for DX7/8/9 or DirectDraw interfaces. Project-owned rendering code
neither includes nor links any DirectX SDK.
`ModernRenderSystem` owns scene capture/replay, backend resources, shadow
maps, post composition and pending UI. Typed material states are frozen before
replay. Preserve legacy blend/alpha/cull semantics when translating the tables
below, but do not call obsolete SDK creation functions to change the modern
renderer.

Vulkan requires a 1.3 device with dynamic rendering, synchronization2 and
`VK_KHR_push_descriptor`. The swap chain has at least three single-sample
BGRA8/RGBA8 UNORM images on the window surface (Win32 on Windows, SDL
elsewhere): FIFO with VSync, otherwise immediate (tearing) or mailbox when the
surface supports them. MSAA is offscreen, not in the swap chain. A VSync change,
resize, or an out-of-date/suboptimal present recreates the swap chain at the
next frame. Fullscreen is application window policy, not exclusive swap-chain
fullscreen.

The full capability checks, fallback/error contracts, synchronization settings,
barriers and lifetime rules are specified in
[Current Rendering Pipeline](../architecture/render-pipeline.md).
The original device/bootstrap appendix below preserves older technical tables
for interpreting content and previous implementations. Its DirectDraw interfaces,
state IDs, FVF masks, old paths and one-time initialization assumptions are
historical; they must not be used to implement a current caller.

## Native render contracts

### Ownership, threading and lifecycle

`render/bridge/GameRenderDevice.h` declares the game-facing `RenderDevice` and
CPU-side `UiImage` and text-only `UiTextCanvas`. `render/bridge/RenderTypes.h` contains independent scalar
and vertex types. `render/scene/ProjectedPrimitive.h` and
`render/materials/MaterialDescriptor.h` define shader-facing descriptors.
Neither runtime enums nor native structures are serialized SMD/SMB records.

The global `renderDevice` is the single active owner. Its implementation owns
`ModernRenderSystem`, an ordered UI list, eight borrowed texture bindings,
the current projected-draw descriptor and frame/scene bookkeeping. Calls require
the rendering thread or the application's drawing critical section: the bridge,
its descriptors and CPU surfaces are not independently thread-safe. Video decoding
publishes CPU frames under its own mutex; GPU upload occurs on the rendering side.

1. `Create()` marks the bridge available for initialization; it does not allocate
   a GPU device or enumerate historical hardware capabilities.
2. `SetDisplayMode(window, width, height, bitsPerPixel)` requires Create, a non-null
   native window and positive dimensions representable by int. The final argument
   is accepted from game configuration but does not select 16-bit rendering:
   `GetTextureBPP()` reports 32, and rendering uses the backend's RGBA8 contracts.
   Reinitialization shuts down the previous renderer. GPU initialization failure
   returns FALSE. Resolution is not silently halved.
3. Successful initialization connects mesh/texture callbacks, invalidates
   projection/light caches and advances the resource generation. There are no
   primary/back CPU surfaces or exported framebuffer-like image handles.
   Text workspace allocation is deferred until GetUiTextDC first needs it.
4. `InitRender()` clears texture bindings and resets the typed draw descriptor.
   It is not implicitly called for each frame or material.
5. `BeginScene()` starts a black-cleared frame if necessary and marks the scene
   active; `EndScene()` only clears that marker. Completion, depth clears,
   scissor and visibility barriers follow the pipeline reference.
6. `Flip()` invokes the optional overlay callback, submits ordered UI, ends and
   presents the frame and clears frame/scene activity. It returns FALSE on
   presentation failure; only a successful presentation advances the flip count.
   The count advances for either window policy, not only exclusive fullscreen.
7. `Resize()` validates dimensions, completes an active frame and resizes the
   modern renderer. The next text call resizes its workspace to the accepted
   dimensions, retaining reusable label texture IDs. On failure the bridge dimensions and
   workspace remain unchanged. Same-size requests are successful no-ops. A later
   CPU text-storage allocation failure returns E_FAIL from GetUiTextDC, leaving
   the previous CPU storage intact; it does not undo a successful device resize.
8. `Shutdown()` completes an active frame, disconnects callbacks, releases world
   caches, shuts down modern resources, clears bridge pointers, destroys the CPU
   text workspace. Do not retain its pixels,
   DCs, texture IDs or pointers across this boundary.

`IsDevice()` reports successful bridge initialization with no latched frame
failure, not a guarantee that a future GPU operation will succeed. BeginFrame
or presentation failure latches `ModernRenderSystem::RenderingFailed` until
shutdown/reinitialization. Later BeginFrame calls stop submitting work. Opening
already checks Flip; world presentation's existing unavailable-device path
requests normal disconnect/quit on its next iteration. Owned resources remain
initialized for ordered shutdown even after IsDevice becomes false.
There is no fabricated DirectDraw surface-loss/restoration state or implicit
full GPU-device recovery implemented by UiImage, and the Vulkan backend does
not recreate a lost device.

Backend and modern-system EndFrame return a success bool. A failed submission
or a `vkQueuePresentKHR` error other than out-of-date/suboptimal returns false
and is logged with the `VkResult` name; out-of-date and suboptimal only mark
the swap chain for recreation. Shutdown resets the failure latch.

### Screenshots

`Capture(HWND, fileFormatFlag)` (`app/WinMain.cpp`: Ctrl+Home passes
`CAPTURE_JPG` = 200, Ctrl+End `CAPTURE_BMP` = 100; other flags are ignored) is
implemented in
`render/bridge/GameRenderDevice.cpp` for every platform. It only calls
`RenderDevice::RequestCapture(jpeg)`. The next `Flip()` consumes the request:
after submitting the ordered UI it calls
`ModernRenderSystem::CaptureNextComposition(true)`, so the presented frame is
read back with the HUD, then ends and presents the frame. When
`CapturedComposition` returns the image, `SaveCapture` converts the top-down
RGBA rows to 4-byte-aligned BGR rows, stamps the timestamp text into JPEG
images only (`Capture::DrawTimestamp`), ensures the `Capture` directory
(relative to the working directory) and writes
`Capture/<timestamp>.jpg` or `Capture/<timestamp>.Bmp` through
`render/resources/CaptureImage` (`Capture::Timestamp(true)`,
`Capture::Save`). The next `Flip()` on a live device consumes the request
even if presentation then fails; a failed readback or directory creation skips
the file without affecting presentation. Screenshots are no longer
platform-specific sources (the former `platform/{sdl,windows}/Capture.cpp`
were removed).

### Native model submissions

`RenderDevice::DrawModel` receives an immutable shared `smLib3d::Model`, the
instance's evaluated `Pose`, its image directory, world/camera positions and
camera angles. Optional mesh node selection filters submitted geometry. The
backdrop flag retains the existing environment/shadow policy for sky models.
Positions use game fixed-point units; pose matrices use native Y-up world units.
The bridge builds/reuses `AssetMesh` geometry and submits evaluated instance
streams through the existing actor-resource capture path.

The final optional `Render::BlendMode` parameter overrides only the material
blend for this submission. World and shadow captures copy it into their own
batch descriptors. It does not rewrite the shared model, shared GPU resource,
alpha mode, depth policy or batch ordering. Omitting it uses the authored blend.
This permits simultaneous effects with different blend modes to share geometry
without later calls changing already queued commands. Captured resources pin
the model/texture data through replay; the mutable Pose is read during capture,
not retained for deferred evaluation.

### Procedural mesh submissions

`RenderDevice::DrawMesh` accepts an `ActorFrameMesh` with validated indexed
topology, a native column-vector transform, a fixed-point lighting anchor and
the game camera. The bridge owns reusable CPU scratch storage and one dynamic
`ModernActorResources` submission resource; effects retain only their source
geometry. No pattern/object cache or animation hierarchy is manufactured for
procedural geometry.

`ActorFrameMesh::UpdateTransformed` copies topology, material bindings and vertex
attributes into reusable vectors, transforms positions, uses inverse-transpose
normals, and orthogonalizes transformed tangents against those normals. Reflection
changes tangent handedness. Empty sources, self-assignment and noninvertible
transforms fail before copying; nonfinite output positions fail before submission.
A failed update must not be drawn. Native material descriptors remain authored;
borrowed game material descriptors are refreshed through the existing material
decoder. Game material storage must remain alive during submission. The source
geometry is not mutated, and GPU upload recomputes transformed batch bounds.

`ModernActorResources::UpdateDynamic` replaces vertices, indices and batches even
when their counts match the preceding submission. It reuses backend buffer
capacity when no captured frame shares those buffers. Otherwise the existing
copy-on-write buffer path preserves earlier submissions. Texture ownership is
replaced for each submission, while the ordered frame retains its own texture
pins. This differs from `UpdateDeformed`, whose topology and material batches must
stay fixed. Both paths feed the same scene, light, overlay, depth-write and shadow
capture logic. `DrawMesh` returns false if frame setup, transformation or GPU
upload fails; CPU inputs may be released after it returns. Device shutdown clears
the dynamic resource before shutting down the shared texture cache and backend.

### Typed projected input and validation

World lighting uses separate typed setters, not projected state IDs:
`SetDirectionalShadowFrame`, `SetPointShadowFocus` and
`SetEnvironmentLightingFrame`. Environment input is copied, contains no resource
handles and does not own the simulation clock/weather. A null environment frame
disables outdoor tint; CompleteWorld replays captured values before clearing
the active frame for effects/portraits. BeginFrame and Shutdown also reset it.
Backdrop actor draws opt out independently. Per-batch material policy excludes
additive glows and multiplicative shadow overlays from environmental base
lighting. The native 1440-byte stage/actor GPU block, normal streams and equations
are specified in [lighting and shadows](lighting-and-shadows.md); none changes
the projected CPU-vertex contract below.

```cpp
HRESULT SubmitVertices(PrimitiveTopology topology, const ScreenVertex* vertices,
    std::size_t vertexCount, std::size_t capacity);
HRESULT SubmitVertices(PrimitiveTopology topology, const ProjectedMeshVertex* vertices,
    std::size_t vertexCount, std::size_t capacity);
// Array overload deduces capacity; pointers require an explicit element count.
HRESULT SubmitVertices(PrimitiveTopology topology, const Vertex (&vertices)[N],
    std::size_t vertexCount);
```

ScreenVertex is the single-UV producer type used by UI, skill fans and screen
effects. ProjectedMeshVertex is the fixed eight-UV producer type used by the
CPU geometry pipeline. Both are native CPU values, not on-disk records or
runtime-selectable layouts. Their coordinates and colors have these meanings:

| Byte offset | Size | Field / units |
|---|---|---|
| 0 | 4 | sx, screen pixels, positive right |
| 4 | 4 | sy, screen pixels, positive down |
| 8 | 4 | sz, normalized scene depth |
| 12 | 4 | rhw, reciprocal homogeneous W |
| 16 | 4 | ARGB diffuse/color |
| 20 | 4 | ARGB overflow/specular |
| 24 | 8 or 64 | ScreenVertex tu/tv, or ProjectedMeshVertex uv[8][2] |

ScreenVertex is 32 bytes and ProjectedMeshVertex is 88 bytes. There is no raw
byte-stream parser, optional-color switch or stride argument. Mesh producers
initialize unused UVs and specular to zero; outline geometry uses this same
type rather than a separate packed layout. The color integer is
`A<<24 | R<<16 | G<<8 | B`; the bridge converts it to packed RGBA before backend
upload. Float3 and Color4
are respectively 12 and 16 bytes, with zero-initialized x/y/z and r/g/b/a.

Validation occurs before frame start, texture loading or reads: data must be
non-null, count at least three, and `vertexCount <= capacity` in elements.
A triangle list additionally requires a multiple of three. Strip/fan output
contains `(vertexCount-2)*3` vertices, with checked arithmetic/capacity.
Unknown topology, insufficient capacity or invalid counts return E_INVALIDARG.
An unavailable renderer or failure to begin a frame returns E_FAIL. Validation does not establish that
an arbitrary caller-supplied pointer is valid or that its positions are finite.

Each enabled stage's `TextureReference` is resolved to a presentation texture id
through `NormalizeAssetPath(Name)` and, when `NameA[0] > 1`, the combined
color/opacity key. The result, including a failed load (`-1`), is cached in the
slot's `uiTextureId` with the render system's `UiTextureGeneration()`. Later
submissions reuse it without path normalization, string keys, map lookups or a
new decode attempt; on POSIX this also removes the per-draw path existence check.
The cache becomes invalid when `TextureRegistry::Add` assigns the slot a name
(generation reset to 0) or when `ModernRenderSystem::Shutdown` discards the
registered ids (generation incremented, never 0). A missing file is therefore
retried once per assignment or renderer generation instead of every draw. A
resolved id still refreshes the slot's `Width`/`Height` from the texture on each
submission. The first stage whose texture is absent or unloadable ends the
enabled chain as before; texture coordinates are computed only for the enabled
prefix (stage 0 always), and the never-sampled remaining stages stay zero. The
expanded triangle and UI vertex lists reuse capacity owned by the device.

TriangleList consumes consecutive triples. TriangleStrip alternates the first
two vertices on odd triangles to preserve winding; TriangleFan uses vertex 0
with each adjacent pair. The output allocation reserves the expanded count,
not merely the input count. Submission copies geometry/state into the frame's
owned command storage; callers may reuse their typed input after return.
The common primitive expansion and UV selection live in
`render/shared/PrimitiveGeometry.h`. Missing UV sets on ScreenVertex map to
zero, as do coordinate selectors beyond the mesh type's eight UVs. Pass the
actual array, or a pointer with its capacity in elements, never sizeof(pointer).

`render/scene/ProjectedGeometry` owns a reusable `ProjectedMeshVertex` vector per
instance. Its producer reserves three times the selected material's face count
and appends only visible corners. Counts must fit `int` after tripling and stay
within the larger of the initial 20000/40000 mode capacity and the current used
face count. Clipping grows private fixed-size pages without invalidating source
pointers, so it can exceed the initial capacity. The return count equals the vector size.
Capacity is retained between material draws; submission copies the result.
Invalid material indices, missing blink input, broken face chains or missing
visible corners clear output and return zero. The Surface/Unlit/Blink modes
preserve their distinct color/reflection rules; see
[procedural geometry](software-render-pipeline.md#typed-projected-geometry-buildprojectedvertices).
No model reader, writer or FILE32 layout uses this scratch type.

### Typed draw state

Setters directly update `ProjectedDrawState`; there is no raw state-ID map.
All enum arguments below are `Priston::Render` types. Invalid stage indices
are ignored by state setters; `SetTexture(stage, handle)` returns E_INVALIDARG
for stage >=8. The texture handle is borrowed and must remain valid through
submission/resource resolution.

| Setters | Initial state | Contract |
|---|---|---|
| SetDepthTestEnabled / SetDepthWriteEnabled | true / true | Projected scene depth uses less-or-equal; writing also requires testing enabled |
| SetAlphaTestEnabled / SetAlphaReference | false / 0 | Reference is clamped to 0..255 then divided by 255; active comparison is greater-or-equal |
| SetBlendEnabled | false | Disabled means opaque overwrite regardless of factors |
| SetSourceBlend / SetDestinationBlend | SourceAlpha / InverseSourceAlpha | Typed pair selects an authored blend mode; mapping below |
| SetCullMode | Back | Back or None; back culling keeps the authored counter-clockwise faces |
| SetSpecularEnabled | false | Controls whether the packed specular/overflow field contributes |
| SetFogEnabled | false | Linear shader fog, without a separate fixed-function fog-mode state |
| SetFogStart / SetFogEnd | no overrides | Native float distances; nonfinite values clear the corresponding override |
| SetFogColor | no override | Packed ARGB; absent override uses smRender.m_dwFogColor |
| SetProjectedOutline | disabled, white tint | Explicit selection-underlay program: diffuse RGB times captured tint, texture alpha mask |
| SetMaterialLayer | stage 0 enabled, 1..7 disabled; Modulate | Native TextureOperation plus enable flag; alpha always multiplies texture alpha |
| SetTextureCoordinate | coordinate i for stage i | Absent/out-of-range UV input gives zero UV for that stage |
| SetTextureMinFilter / SetTextureMagFilter | Point / Point | The projected backend uses Linear if either is Linear, otherwise Point |
| SetTextureAddressU / SetTextureAddressV | Wrap / Wrap | Independent Wrap, Mirror or Clamp |
| SetTextureAddress | Wrap / Wrap | Writes both axes of one stage |
| SetDefaultTextureAddress | Wrap / Wrap | Writes both axes of all eight stages; later stage setters override directly |

Fog overrides are shared by the world and projected paths. Without overrides,
distances come from `smRender.m_fFogStNum/m_fFogEndNum`. Projected fog obtains
view distance as `1/rhw` for positive rhw above float epsilon and clamps
`(viewDepth-start)/(end-start)` to 0..1. If end <= start it becomes a step at end;
otherwise invalid/nonpositive rhw contributes zero fog. World shader constants
carry enable/start/inverse interval and ARGB-derived color. These are distances,
not float bits reinterpreted through a DWORD render-state slot.

Supported active blend pairs map as follows (C is source, D destination, a
source alpha; RGB equations shown). Any other pair falls back to Alpha; this
is an authored-mode API, not a general arbitrary blend-equation facility.

| Source / destination | Mode | RGB result |
|---|---|---|
| SourceAlpha / InverseSourceAlpha | Alpha | C*a + D*(1-a) |
| SourceColor / InverseSourceColor | Color | C*C + D*(1-C) |
| Zero / SourceColor | Shadow | D*C |
| SourceAlpha / One | Lamp | C*a + D |
| SourceColor / One | AddColor | C*C + D |
| Zero / InverseSourceColor | InverseShadow | D*(1-C) |

There are no setters for inert historical dither, last-pixel, texture-handle,
W-buffer, perspective-enable, fixed-function texture-map blend, mipfilter or
comparison IDs. Depth and alpha comparisons are shader/backend policy.
Perspective interpolation and mip selection are owned by the corresponding
backend shader/sampler, not by ignored synthetic capability bits. Projection
comes from camera/RenderMath constants; no separately stored unused SDK matrix
or SetTransform contract exists.

### Material decoding and layer execution

`EffectMaterial::TextureStageState[8]` and FILE32 layouts retain their uint32 codes.
`materials/MaterialDescriptor.h::DecodeAssetTextureOperation()` is the explicit
boundary to runtime operations, shared by mesh building and CPU material preparation:

| Stored code | Runtime TextureOperation / preparation policy |
|---|---|
| 0, 4 or unknown | Modulate |
| 1 | CPU material preparation disables the layer; world mesh decoding retains Modulate fallback |
| 2 / 3 | SelectTexture / SelectCurrent |
| 5 / 6 | Modulate2X / Modulate4X |
| 7 | Add |
| 8 / 9 | AddSigned / AddSigned2X |
| 10 | Subtract |

There are no arbitrary argument sources, complement/alpha-replication flags or
independent alpha operations. The normal material starts with diffuse RGB and
executes each enabled texture layer in order. With texture RGB T and accumulated
RGB C, the operations are T*C, T, C, 2*T*C, 4*T*C, T+C, T+C-0.5,
2*(T+C-0.5), and T-C respectively; RGB clamps after every layer. Alpha multiplies
the sampled texture alpha regardless of the RGB operation. Overflow RGB is
added with saturation, then alpha test and fog execute. Existing asset codes,
alpha maps, animation, late-pass order and fixed-point lighting remain intact.

Selection underlays use an explicit outline flag and RGB tint instead of a
synthetic texture-factor operand. Their RGB is diffuse*tint, with the base
image used as an alpha mask; CPU material preparation disables higher layers.
ConfigureProjectedMaterial, ConfigureProjectedOpacity, ConfigureItemOverlayMaterial
and RestoreInterfaceTexture reset the outline flag before ordinary draws.
The CPU outline producer leaves overflow zero. Captured state is immutable.

For projected draws, the first disabled layer terminates the chain. Every
enabled layer uses a texture for alpha even when RGB selects current or tint.
An unbound texture terminates the chain, leaving diffuse at stage zero. A bound
stage-zero texture that fails loading skips the primitive and returns S_OK.
Successful texture resolution writes actual image dimensions back to the game
handle. Opacity-map paths and normalized asset paths are resolved before capture.

`render/shared/ProjectedMaterial.h` owns the API-independent packing.
ProjectedMaterialConstants contains outlineColor at byte 0 (16 bytes), eight
float4 layers at byte 16 (128 bytes: operation, hasTexture, enabled, reserved),
alphaRef at 144, outline at 148 and two padding floats at 152; total 160 bytes.
`ProjectedShaderConstants` prepends a 64-byte pixel-to-clip matrix ([0, 1]
depth) for the 224-byte `ProjectedConstants` block that the Vulkan backend
uploads unchanged (uniform block 0, copied into the frame's upload ring).
Native images and samplers are resolved by the backend. The material arithmetic itself is shared between world and
projected programs through `material.glsl`; serialized operation codes never
reach those functions.

Scene geometry (any generated vertex sz > 0.000001, with depth enabled) enters
the ordered scene queue, including material descriptors and all eight UV sets.
Otherwise it becomes an ordered HUD triangle command using stage-zero UVs,
sampling/address modes and blend mode. HUD submission is not an arbitrary
eight-stage material interpreter; do not route world materials through it.

### CPU images, text workspace and UI submission

`UiImageHandle` is `UiImage*`, not a COM pointer. UiImage owns CPU RGBA pixels,
with no device target kind or implicit presentation. `UiImage(width,height)`
allocates zeroed pixels; `LoadUiImage(path)` decodes an asset and returns an owning
pointer or nullptr on invalid/failed load. Delete exactly once, or use the
retained Release convenience method (which simply deletes; there is no reference
count). Image GetDC/ReleaseDC rasterize into that image and never enqueue it.

Loading selects the shared decoder's `BmpAlphaMode::UiCoverage`; meaningful
32-bit BMP coverage and embedded TGA alpha are retained. If `hasAlpha` is true,
no implicit black color key is installed: opaque black object detail must not
become transparent merely because DrawSprite requests keyed drawing. Otherwise
authored images default to the black key, including BMPs with all-zero reserved
fourth bytes or all-255 opacity. `SetColorKey` explicitly enables a key even on
an alpha-bearing image. These are API-independent CPU-image defaults;
world BMP decoding keeps its separate opacity-map policy. See
[texture decoding](textures-and-image-loading.md#decode-ownership-and-upload).

`RenderDevice::DrawImage(destination, image, sourceRect, useColorKey)` explicitly
uploads and queues an image in the existing UI list; DrawImageAt derives the
destination extent from the source crop. FillUiRectangle enqueues a solid RGB
rectangle with alpha 255. None copies a framebuffer or presents immediately.
The source CPU image remains independently owned. GPU upload IDs are invalidated
on renderer-generation changes, so surviving CPU images can be submitted again.

`GetUiTextDC` / `ReleaseUiTextDC` use the device's lazy UiTextCanvas. A null output
is E_INVALIDARG; an unavailable device is E_FAIL and writes a null DC. All text
contexts must be released before resize/shutdown. Windows rasterizes GDI into
a top-down DIB, detects damage including black glyphs, and uploads only the ink
crop; each outstanding deferred label has a separate reusable texture slot.
A release clears its damage right after the crop is copied, and the DC keeps
its bounds enabled (the release reads them with DCB_RESET), so the next
context starts clean without touching the bitmap; a context that draws nothing
flushes no GDI batch. An empty Get/Release pair costs 1.2 microseconds instead
of 2.8.
Portable screen text queues glyph-atlas geometry without uploading a transparent
screen bitmap. UiTextCanvas has no image-copy, map or framebuffer operations;
its ReadPixels exposes only the CPU text raster for inspection. See
[fonts and text](fonts-and-text.md) for encoding and platform differences.

Name plates, chat and shop balloons and clan names (`HoMessage` in `src/Park/HoMessageBox.cpp`) do not open screen
text sessions. They record their text in a `UiTextLabel` (runs at screen positions, each with the font and colour
selected when it was added; `dsTextLineOut` has an overload that applies the same draw offset), and
`DrawUiTextLabel` draws it from a cache keyed by the runs relative to the label's top-left run, their fonts, colours
and texts. A label not in the cache is rasterized once into a `UiImage` of its own (its extent from
`GetTextExtentPoint32` plus four pixels of overhang), on a transparent background as the screen canvas draws it, and
later frames draw that image (`DrawImageAt`), which uploads only when it is new. Labels not drawn for 300 presents
(`kUiTextLabelIdleFrames`) are released, and at most 512 (`kUiTextLabelLimit`) are kept, the least recently drawn
going first. At most 16 new labels are rasterized a frame (`kUiTextLabelsCreatedPerFrame`, about 28 microseconds
each): a crowd appearing at once shows the rest of its labels over the next frames, and `screen-text-submission` checks
forty new labels appear sixteen, sixteen and eight a frame. Their wrapping and frames measure text through `GetUiMeasureDC` / `ReleaseUiMeasureDC`, a 1x1 image's DC,
instead of a screen session, which clears and copies the last label's area. Each label was three screen sessions a
frame (wrapping, measuring, drawing) and one upload. Fifty two-line plates a frame took 1.44 and 1.33 ms of CPU through
the screen canvas and 0.47 and 0.50 ms through the cache (`PristonScreenTextSubmissionTests --benchmark`); the cached
plate shows the same pixels as the canvas text. The F9 overlay shows the labels held and rasterized
(`RenderDiagnostics::textLabelsCached`, `textLabelsRasterized`) and those deferred to a later frame
(`textLabelsDeferred`).

`UiImagePixels` is a native view: int width, int height, int32 pitchBytes,
then void* pixels (pointer alignment/size are native, not a disk ABI). Pixels
are RGBA8 in top-to-bottom rows. A full row uses `Width()*4` bytes. A mapped
subrectangle keeps the **parent** pitch, not subrectangleWidth*4.

- `ReadPixels(view*)`: publishes the full CPU image view, without changing
  text or presentation policy. Null output returns E_INVALIDARG. Reading does not
  increment the revision; use mapping when writes must invalidate uploads.
- `MapPixels(rect, view*)`: null rect means full image; rectangles are clipped
  to bounds. Null output, empty pixels, double-map or empty clipped rectangle
  returns E_INVALIDARG. The borrowed view remains valid only until unmap,
  destruction; never retain it across that operation. Images have fixed dimensions;
  video decoding replaces its owned image when the frame size changes.
- `UnmapPixels()`: requires an active map, clears it and increments the pixel
  revision. Unmapping twice returns E_FAIL. There are no wait/event flags.
- `SetColorKey(low, high)`: enables an inclusive packed RGB range, masked to
  24 bits (R low byte, G next, B next). Default range is black. Changing the
  range increments revision. It is used only when a copy/draw requests useColorKey.
- `FillRectangle(rect, rgb)`: clips destination; empty destination is a successful
  no-op. Image pixels receive RGB with alpha 255. The separate device method
  FillUiRectangle queues UI without modifying any image.
- `CopyRectangle(destination, source, sourceRect, useColorKey)` and `CopyAt`
  copy/scale source pixels; CopyAt derives extent from the source rectangle.
  Coordinates are signed, so negative screen placement clips normally. Empty
  destination is a successful no-op; missing/empty source or empty source crop
  returns E_INVALIDARG. `render/shared/ImageMapping.h::ClipUiImageAxis`
  intersects a shared [0,1] parameter
  interval with source and destination bounds on each axis. Both resulting
  rectangles retain the original scale/offset, including fractional screen
  endpoints when the source is clipped. CPU copies use nearest resampling
  (`floor(sourceBegin + (pixel - destinationBegin) * sourceSize/destinationSize)`)
  of the original mapping, visiting integer destination coordinates within the
  clipped interval. DrawImage uses its clipped positions and normalized source
  coordinates. Overlapping self-copies are not an established API guarantee.
- CPU image copies skip keyed RGB samples; DrawImage uploads a keyed variant with
  alpha zero for matches. Original source pixels are not modified. Keyed/opaque
  GPU variants are separate and update only when their revision changes.
  Keyed CPU conversion is also skipped when that GPU variant is already current;
  changing pixels or the key range invalidates it through the same revision.
  Missing renderer or failed upload returns E_FAIL. Image draws enqueue UI;
  they do not copy a GPU framebuffer or present immediately.

Image ownership is independent of `Priston::Render::TextureReference` ownership. Texture IDs and
pending commands are renderer-generation resources; CPU image ownership is not.
Mapped pointers and native DCs must not cross threads or outlive their owner.
Device resize does not resize any user image or invalidate its CPU pixel storage.

### Boundary checks

`native-render-contracts` exercises packed-layout bounds/topologies, asset code
decoding, typed fog/depth state and CPU surface mapping/keying. The
`render-api-boundary` CTest guard rejects old graphics SDK includes and old
state/FVF/surface declarations in src. Backend GPU fixtures separately cover
rendered lighting, shadows, scene ordering, text and presentation. None of
these checks substitutes for representative in-game visual/performance testing.

## Historical device and state reference

## Purpose

`smDsx` is the engine's thin wrapper around the DirectDraw 4 / Direct3D 3 (DX6-era "immediate-mode retained through IDirect3DDevice3") API.  It owns every low-level object: the DirectDraw4 interface, the primary and back-buffer surfaces, the Z-buffer surface, the D3D3 interface and device, the viewport, and the optional off-screen render-target surfaces used by `FilterEffect`.  All 3D geometry submission (`DrawPrimitive`), per-draw render state changes, texture binding, and page presentation flow through the single global `renderDevice` instance.

The module also records the canonical initial render-state table that the entire scene renderer assumes is in effect at draw-call time.  Any draw path that diverges from those defaults must restore them; the defaults are set exactly once by `InitRender()` and are **never reset globally** on a per-frame basis by `smDsx` itself.

---

## Key Files

| Path | Role |
|---|---|
| `smDsx.cpp` (removed) | Implementation: device creation, surface management, flip/blit, `InitRender`, thin wrappers |
| `smDsx.h` (removed) | Class declaration for `RenderDevice`, `DEVICEDESC` struct, typedef aliases |
| `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) | Declaration of `smRENDER3D` (holds `AlphaTestDepth`, `ZWriteAuto`, `DeviceRendMode`, etc.) |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) | `SetD3DRendState()`, `SetD3DRendStateOnlyAlpha()`, `RenderD3D()` — per-draw state switching |
| `FilterEffect.cpp` (removed; now `src/compat/render/GameFilterEffect.cpp`) | Optional off-screen render-target chain; uses `renderDevice.CreateSurface`, `SetRenderTarget` |
| `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) | `GetPixelFormatAlphaTexture()` — texture pixel-format enumeration via `renderDevice.EnumTextureFormats` |
| `smType.h` (removed; now `src/core/GameUnits.h`) | `smRENDVERTEX`, matrix types, clip-status flags, `fONE`, `FLOATNS` |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | `sMATS_SCRIPT_*` material script-state constants |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) | `smMATERIAL`, `smTEXTUREHANDLE`, `MATRIAL_MAX` (5000) |

---

## API Typedefs

Defined in `smDsx.h` (removed):

```
#define DIRECTDRAWSURFACE   LPDIRECTDRAWSURFACE4
#define DRZTEXTURE2         LPDIRECT3DTEXTURE2
#define WINMODE             01        // value 1 (window mode)
```

These two `#define` aliases are used everywhere in the engine instead of the raw DX types.

---

## `DEVICEDESC` Struct (`smDsx.h:16-27`)

```cpp
typedef struct _DEVICEDESC {
    GUID          guid;        // D3D device GUID (HAL / MMX / RGB)
    char          szName[256]; // short device name from EnumDevices
    char          szDesc[256]; // longer description
    BOOL          bIsHardware; // TRUE if dcmColorModel != 0 (HAL path)
    D3DDEVICEDESC Desc;        // full D3D caps from EnumDevices callback
    _DEVICEDESC  *lpNext;      // singly-linked list node
} DEVICEDESC, *LPDEVICEDESC;
```

The list is built inside `DeviceEnumCallback()` (`smDsx.cpp:45-78`).  After enumeration, `FindBestDevice()` (`smDsx.cpp:140-151`) selects the preferred device in priority order: `IID_IDirect3DHALDevice` → `IID_IDirect3DMMXDevice` → `IID_IDirect3DRGBDevice`.

---

## `RenderDevice` Class (`smDsx.h:48-161`)

### Private Members

| Field | Type | Meaning |
|---|---|---|
| `smFlipCount` | `int` | Page-flip counter; odd/even used to throttle video-player and windowed blits |
| `WindowMode` | `int` | 1 = windowed (WINMODE), 0 = fullscreen exclusive |
| `smTextureBPP` | `int` | Bits-per-pixel passed to `SetDisplayMode`; stored for texture-format selection (see `GetPixelFormatAlphaTexture`) |
| `smScreenWidth` | `int` | Framebuffer width in pixels (set from `SetDisplayMode` / `SetDisplayModeWin`) |
| `smScreenHeight` | `int` | Framebuffer height in pixels |
| `lpD3D` | `LPDIRECT3D3` | Root Direct3D 3 interface |
| `lpDDSZBuffer` | `DIRECTDRAWSURFACE` | Z-buffer attached to back buffer |
| `lpD3DViewport` | `LPDIRECT3DVIEWPORT3` | Active D3D viewport |
| `lpD3DDeviceDesc` | `LPDEVICEDESC` | Pointer into the enumerated device list; the selected device |
| `lpD3DDevice` | `LPDIRECT3DDEVICE3` | The rendering device (`IDirect3DDevice3`) |

### Public Members

| Field | Type | Meaning |
|---|---|---|
| `lpDD` | `LPDIRECTDRAW4` | Root DirectDraw 4 interface; accessed externally by `FilterEffect.cpp` |
| `lpDDSPrimary` | `DIRECTDRAWSURFACE` | Primary (front-buffer) surface |
| `lpDDSBack` | `DIRECTDRAWSURFACE` | Back-buffer surface; D3D renders into this |
| `lpDDClipper` | `LPDIRECTDRAWCLIPPER` | Clipper attached to primary (both modes) |
| `D3DRect` | `D3DRECT` | Viewport rectangle `{x1=0, y1=0, x2=Width, y2=Height}`; also used for `Clear2` |

---

## Initialization Lifecycle

### 1. `CreateD3D()` (`smDsx.cpp:185-231`)

1. Calls `DirectDrawCreate(NULL, ...)` to get a `LPDIRECTDRAW`.
2. Upgrades to `IID_IDirectDraw4` via `QueryInterface`.
3. Gets `IID_IDirect3D3` from the DD4 interface.
4. Calls `lpD3D->EnumDevices(DeviceEnumCallback, ...)` to populate a linked list of `DEVICEDESC` nodes.
5. `FindBestDevice()` picks the HAL device, falling back to MMX then RGB software.

### 2. `SetDisplayMode()` / `SetDisplayModeWin()` (`smDsx.cpp:326-550`)

These two code paths differ in cooperative level and surface topology:

**Fullscreen (`SetDisplayMode`, `smDsx.cpp:326-438`):**
- `SetCooperativeLevel(DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWMODEX)`
- `lpDD->SetDisplayMode(Width, Height, BPP, 0, 0)` — hard mode switch
- Creates a **flip chain** primary surface: `DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_VIDEOMEMORY | DDSCAPS_3DDEVICE`, `dwBackBufferCount = 1`
- Gets `lpDDSBack` via `GetAttachedSurface(DDSCAPS_BACKBUFFER)`
- Creates clipper and attaches to primary

**Windowed (`SetDisplayModeWin`, `smDsx.cpp:441-550`):**
- `SetCooperativeLevel(DDSCL_NORMAL)` — no exclusive access
- Creates `lpDDSPrimary` as a bare primary (`DDSCAPS_PRIMARYSURFACE`, no back buffer)
- Creates `lpDDSBack` as a separate **offscreen plain** surface (`DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY`)
- Before creating the back buffer, it checks available video memory and **halves the requested resolution** in a loop (`smDsx.cpp:479-487`) until the surface fits: `while (freeMemory < Width * Height * (BPP / 8)) { Width /= 2; Height /= 2; }`
- Creates clipper and attaches to primary (not to back buffer)

**Both paths then:**
- Enumerate Z-buffer pixel format: `lpD3D->EnumZBufferFormats(IID_IDirect3DHALDevice, EnumZBufferCallback, ...)` which selects the first format with `DDPF_ZBUFFER` (`smDsx.cpp:81-89`)
- The selected Z-buffer format is saved to `g_ddpfPixelFormatZ` (`FilterEffect.cpp:12`) for later reuse by `CreateNewRenderTarget`
- Z-buffer placement: `DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY` for hardware devices, `DDSCAPS_ZBUFFER | DDSCAPS_SYSTEMMEMORY` for software
- Attach Z-buffer: `lpDDSBack->AddAttachedSurface(lpDDSZBuffer)`
- Create the D3D device: `lpD3D->CreateDevice(lpD3DDeviceDesc->guid, lpDDSBack, &lpD3DDevice, NULL)`
- Set `D3DRect`, `smScreenWidth`, `smScreenHeight`
- Call `CreateViewport()`

### 3. `CreateViewport()` (`smDsx.cpp:553-612`)

Creates and configures a `D3DVIEWPORT2`:

```
Viewdata.dwX      = 0
Viewdata.dwY      = 0
Viewdata.dwWidth  = D3DRect.x2        (screen width)
Viewdata.dwHeight = D3DRect.y2        (screen height)
Viewdata.dvClipWidth  = 2.0f
Viewdata.dvClipHeight = (float)(D3DRect.y2 * 2.0 / D3DRect.x2)   // aspect-corrected
Viewdata.dvClipX      = -1.0f
Viewdata.dvClipY      = dvClipHeight / 2.0f
Viewdata.dvMinZ       = 0.0f
Viewdata.dvMaxZ       = 1.0f
```

The clip space is a standard `[-1,+1]` X range with Y range `[-(H/W), +(H/W)]` (i.e., 2:aspect in vertical clip space).  After calling `SetViewport2` and `SetCurrentViewport`, if `g_IsCreateFilterEffect` is nonzero, it immediately calls `CreateNewRenderTarget()` to allocate the off-screen render target textures.

### 4. `InitRender()` (`smDsx.cpp:615-650`)

Sets the global render state that the rest of the engine assumes as the persistent baseline.  Called once after device creation, never again by `smDsx`.

---

## Global Render States — Complete Table (`InitRender`, `smDsx.cpp:615-650`)

| State | Value | Meaning |
|---|---|---|
| `D3DRENDERSTATE_ZENABLE` | `TRUE` | Z-buffer enabled |
| `D3DRENDERSTATE_ZWRITEENABLE` | `TRUE` | Z-write enabled |
| `D3DRENDERSTATE_ZFUNC` | `D3DCMP_LESSEQUAL` | Pass if incoming Z ≤ stored Z |
| `D3DRENDERSTATE_TEXTUREHANDLE` | `0` | Null texture (legacy handle API) |
| `D3DRENDERSTATE_DITHERENABLE` | `TRUE` | Hardware dithering on |
| `D3DRENDERSTATE_TEXTUREADDRESS` | `D3DTADDRESS_WRAP` | UV wrapping in both axes |
| `D3DRENDERSTATE_TEXTUREPERSPECTIVE` | `TRUE` | Perspective-correct UV interpolation |
| `D3DRENDERSTATE_TEXTUREMAG` | `D3DFILTER_LINEAR` | Linear magnification filter |
| `D3DRENDERSTATE_TEXTUREMIN` | `D3DFILTER_LINEAR` | Linear minification filter |
| `D3DRENDERSTATE_SPECULARENABLE` | `TRUE` | Specular vertex color is added post-texture |
| `D3DRENDERSTATE_COLORKEYENABLE` | `FALSE` | D3D color-keyed transparency disabled; alpha-test is used instead |
| `D3DRENDERSTATE_TEXTUREMAPBLEND` | `D3DTBLEND_MODULATE` | Texture color × diffuse vertex color |
| `D3DRENDERSTATE_ALPHABLENDENABLE` | `TRUE` | Alpha blending enabled globally |
| `D3DRENDERSTATE_SRCBLEND` | `D3DBLEND_SRCALPHA` | Source factor = source alpha |
| `D3DRENDERSTATE_DESTBLEND` | `D3DBLEND_INVSRCALPHA` | Destination factor = 1 − source alpha |

Then, in `smRender` (the global `smRENDER3D`):

| Field | Value | Set at |
|---|---|---|
| `smRender.AlphaTestDepth` | `60` | `smDsx.cpp:646` |
| `smRender.dwMatDispMask` | `sMATS_SCRIPT_NOTVIEW` (= `0x0400`) | `smDsx.cpp:647` |
| `smRender.DeviceRendMode` | `TRUE` | `smDsx.cpp:648` |
| `smRender.ZWriteAuto` | `FALSE` | `smDsx.cpp:649` |

### Blend Equation (Default / `SMMAT_BLEND_ALPHA`)

```
output_rgb   = src_rgb  * src_alpha   +  dst_rgb  * (1 - src_alpha)
output_alpha = src_alpha * src_alpha  +  dst_alpha * (1 - src_alpha)
```

This is standard premultiplied-alpha-style blending except the source pixel is not pre-multiplied; the GPU multiplies by `src_alpha` at blend time.

### `COLORKEYENABLE = FALSE` and the Implication

DirectDraw color-keying (matching RGB(0,0,0) or a surface color-key and making those pixels transparent) is **disabled at the D3D level**.  Transparency for assets with a "color key" texture is instead handled by alpha-testing: the opacity-map channel (stored in the alpha bits of the 16-bit 1555 or 32-bit surface) is tested against `AlphaTestDepth = 60` at draw time (see *Alpha-Test Details* below).  This means any BMP/TGA asset with RGB(0,0,0) pixels that relies on color-key transparency must carry a separate opacity map (`smTEXTUREHANDLE::NameA`, loaded via `smTexture.Add(name, nameA)`) to be treated as transparent; pure color-key punch-through is not active during 3D scene rendering.

---

## `AlphaTestDepth = 60` — Detailed Behavior

`smRender.AlphaTestDepth` is set to `60` in `InitRender()` (`smDsx.cpp:646`).  It is the `D3DRENDERSTATE_ALPHAREF` value used whenever a material has an opacity map (`smMATERIAL::MapOpacity == TRUE`).

### Where It Is Used

`SetD3DRendState()` and `SetItem2PassD3DRendState()` both contain the same block (`smRend3d.cpp:3980-3987` and `smRend3d.cpp:3747-3754`):

```cpp
if (MapOpacity) {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);   // 60
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
}
else {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
}
```

**Test condition:** pixel passes if `pixel_alpha >= 60` (out of 255).  Pixels with alpha 0–59 are discarded; pixels with alpha 60–255 are written.

### Artifact Class

The threshold of 60/255 (≈ 23.5%) means that semi-transparent pixels near the edge of a cut-out sprite will either be fully opaque or fully discarded — there is no anti-aliased fringe.  On 16-bit 1555 surfaces (1 alpha bit = 0 or 255 after surface upload), this reduces to a binary transparency test.  On 32-bit or 16-bit 4444 surfaces, intermediate alpha values (1–59) are silently discarded rather than blended.  This can produce a staircase (jagged) edge on cut-out foliage and similar assets.

### `ZWriteAuto = FALSE`

Because `ZWriteAuto` is initialized to `FALSE`, the Z-write state is **never automatically disabled** for transparent materials — the conditional block in `SetD3DRendState()` (`smRend3d.cpp:3989-3994`) is dead for normal renders:

```cpp
if (ZWriteAuto) {
    if (lpMaterial->Transparency > 0.2f)
        renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
    else
        renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
}
```

Consequence: semi-transparent geometry (`BlendType != SMMAT_BLEND_NONE`) writes to the Z-buffer.  Later-drawn transparent geometry behind an already-drawn transparent surface may be Z-rejected, producing incorrect blending when draw order is wrong.

---

## Per-Draw State Changes (`SetD3DRendState`)

Called by `RenderD3D(int MatNum)` (`smRend3d.cpp:4084-4168`) before each `DrawPrimitive` call.  The function signature is:

```cpp
int smRENDER3D::SetD3DRendState(smMATERIAL *lpMaterial, int TexClip);
```

### Texture-Stage Setup

For `SMTEX_TYPE_MULTIMIX` materials (`smRend3d.cpp:3779-3833`): iterates stages 0..`TextureCounter-1`, setting per-stage:

- `D3DTSS_TEXCOORDINDEX` = stage index
- `D3DTSS_COLOROP` = `lpMaterial->TextureStageState[cnt]` if nonzero, else `D3DTOP_MODULATE`
- `D3DTSS_COLORARG1` = `D3DTA_TEXTURE`, `D3DTSS_COLORARG2` = `D3DTA_CURRENT`
- `D3DTSS_ALPHAOP` = `D3DTOP_MODULATE`; both alpha args = texture / current
- `D3DTSS_MINFILTER` / `D3DTSS_MAGFILTER` = `D3DTFN_LINEAR` / `D3DTFG_LINEAR`
- Sets texture via `renderDevice.SetTexture(cnt, ...)` — uses `lpD3DTextureLarge` (high-res swap) if `TexClip==TRUE` and available

Any remaining stages up to 7 are disabled: `D3DTOP_DISABLE`, point filters, null texture.

For `SMTEX_TYPE_ANIMATION` materials (`smRend3d.cpp:3835-3880`): only stage 0 is used.  The animation frame is computed as `(RendStatTime >> Shift_FrameSpeed) & FrameMask` for auto-animation, or read from `lpMaterial->AnimationFrame`.

### Blend Mode State Machine

After texture stages, `SetD3DRendState` sets `D3DRENDERSTATE_TEXTUREMAPBLEND = D3DTBLEND_MODULATE`, then dispatches on `lpMaterial->BlendType` (`smRend3d.cpp:3885-3927`):

| `BlendType` constant | Value | `ALPHABLENDENABLE` | `SRCBLEND` | `DESTBLEND` | Equation |
|---|---|---|---|---|---|
| `SMMAT_BLEND_NONE` | `0x00` | `FALSE` | `ONE` | `ONE` | No blend (additive without alpha, effectively opaque overwrite) |
| `SMMAT_BLEND_ALPHA` | `0x01` | `TRUE` | `SRCALPHA` | `INVSRCALPHA` | Standard alpha blend: `out = src*a + dst*(1-a)` |
| `SMMAT_BLEND_COLOR` | `0x02` | `TRUE` | `SRCCOLOR` | `INVSRCCOLOR` | Color-multiply blend: `out = src*src_rgb + dst*(1-src_rgb)` |
| `SMMAT_BLEND_SHADOW` | `0x03` | `TRUE` | `ZERO` | `SRCCOLOR` | Shadow: `out = dst * src_rgb` (darkens destination) |
| `SMMAT_BLEND_LAMP` | `0x04` | `TRUE` | `SRCALPHA` | `ONE` | Additive with alpha: `out = src*a + dst` (bloom / glow) |
| `SMMAT_BLEND_ADDCOLOR` | `0x05` | `TRUE` | `SRCCOLOR` | `ONE` | Additive color: `out = src_rgb + dst` |
| `SMMAT_BLEND_INVSHADOW` | `0x06` | `TRUE` | `ZERO` | `INVSRCCOLOR` | Inverse shadow: `out = dst * (1 - src_rgb)` |

Constants defined at `smType.h` (removed; now `src/core/GameUnits.h`).

### Cull Mode

```cpp
if (lpMaterial->TwoSide)
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
```
`smRend3d.cpp:3975-3978`.  Default (single-sided) is clockwise culling, consistent with the engine's left-handed coordinate convention.

### Alpha-Test

Applied if the material has an opacity map (see above).

### Z-Write (conditional)

Only modified if `smRender.ZWriteAuto == TRUE` (default `FALSE`; see above).

---

## `SetD3DRendStateOnlyAlpha()` (`smRend3d.cpp:4002-4081`)

A second-pass variant used when `RendAlphaFlag` is set (returned as `MapDualRend` by `SetD3DRendState`).  This happens when a multi-texture material has an opacity map on a sub-stage while also having other stages — the alpha channel needs to be rendered separately to avoid interaction.  It:

1. Finds the first sub-texture with `MapOpacity` and configures only that stage (stage 0 of the second pass).
2. Disables all other stages.
3. Forces `ALPHABLENDENABLE=TRUE`, `SRC=SRCALPHA`, `DEST=INVSRCALPHA` (always ALPHA blend, ignoring `BlendType`).
4. Sets cull mode from `TwoSide`.
5. Disables `ALPHATESTENABLE` unconditionally.

The second `DrawPrimitive` call reuses the same vertex buffer (`RendBuff`) from the first pass.

---

## `SetItem2PassD3DRendState()` (`smRend3d.cpp:3604-3765`)

Used when the global `s_lpItem2PassTexHandle` is set (item "glow/mix" second-pass texture, textures named `mixS_*.bmp` / `mixM_*.bmp`, `smRend3d.cpp:38-42`).  For `SMTEX_TYPE_MULTIMIX`:

- Stage 0: `D3DTOP_MODULATE` (base texture × diffuse)
- Stage 1: `D3DTOP_ADD` (the mix texture is added on top)

Then proceeds with the same blend-mode dispatch as `SetD3DRendState`.  This is the only place where a two-stage operation other than plain MODULATE is set up by default.

---

## Texture Format Selection (`smTexture.cpp:1496-1526`)

Called from `InitTexture()` (`smTexture.cpp:1528-1535`).  `GetPixelFormatAlphaTexture()` calls `renderDevice.EnumTextureFormats` twice:

1. **Alpha format** (`MinAlpha = 8`, stored in `ddTextureFormat`): selects a 16-bit (or 32-bit if `smTextureBPP==32`) format that has at least 8 alpha bits (`dwRGBAlphaBitMask` count ≥ 8).  On typical DX6-era hardware this resolves to **ARGB 4444** (16-bit, 4 alpha bits — but the code checks the bit count of the mask value which is the number of consecutive bits, so 8-bit alpha forces a 32-bit surface on hardware without 4444; on most hardware this lands on **ARGB 8888**).  Textures loaded with a `NameA` (opacity map) use this format.
2. **Default format** (`MinAlpha = 0`, stored in `ddDefaultTextureFormat`): selects the first 16-bit format **without** alpha pixels.  On typical hardware this is **RGB 565**.  Textures without an opacity map use this.

**Implication for 16-bit mode (`smTextureBPP == 16`):**
- Regular textures → RGB 565: no alpha channel, 5/6/5 bits per component.
- Alpha textures → driver-dependent 16-bit alpha format: on most DX6 hardware this is **ARGB 1555** (1 bit alpha).  With only 1 bit alpha, the `AlphaTestDepth` of 60 becomes irrelevant — any nonzero alpha passes and zero alpha fails.

When `smTextureBPP == 32`, both formats become 32-bit, giving full 8-bit alpha precision.

---

## Page Flipping / Present (`Flip()`, `smDsx.cpp:653-678`)

```cpp
int RenderDevice::Flip()
```

Three code paths, checked in order:

1. **Video playback path** (`ParkPlaying && (smFlipCount & 1) == 0`): calls `updateFrameWin_Video()` which blits 4 separate rectangles around the video player region, avoiding the area described by `ParkPlayRect`.
2. **Windowed or focus-lost path** (`WindowMode || (hFocusWnd && (smFlipCount & 1) == 0)`): calls `updateFrameWin()`, which blits the entire back-buffer rectangle to the primary surface using `Blt()`.
3. **Fullscreen flip path**: `lpDDSPrimary->Flip(NULL, DDFLIP_WAIT)`.  If `DDERR_SURFACELOST`, calls `lpDDSPrimary->Restore()` and returns `FALSE`.

`smFlipCount` is incremented only on the fullscreen path (`smDsx.cpp:675`).  The odd/even check on `smFlipCount` in paths 1 and 2 throttles those blits to every other flip, effectively halving the update rate for video frames and windowed focus-lost renders.

---

## `ClearViewport()` (`smDsx.cpp:814-817`)

```cpp
void RenderDevice::ClearViewport(DWORD flags)
{
    lpD3DViewport->Clear2(1UL, &renderDevice.D3DRect, flags, smBackColor, 1, 0L);
}
```

`smBackColor` is an external `DWORD` (ARGB packed color).  `flags` is passed directly — callers use `D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET` to clear both (seen at `HoLogin.cpp:2758` and `HoLogin.cpp:2764`).  The Z clear value is always `1` (far plane).

---

## Public Wrapper Methods (Thin Delegation to `lpD3DDevice`)

All defined in `smDsx.cpp:827-901`.  Each simply forwards to the raw D3D interface member:

| Method | Delegates to |
|---|---|
| `SetRenderState(_D3DRENDERSTATETYPE, DWORD)` | `lpD3DDevice->SetRenderState` |
| `SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE, DWORD)` | `lpD3DDevice->SetTextureStageState` |
| `SetTexture(DWORD sampler, DRZTEXTURE2)` | `lpD3DDevice->SetTexture` |
| `DrawPrimitive(D3DPRIMITIVETYPE, DWORD fvf, LPVOID, DWORD count, DWORD flags)` | `lpD3DDevice->DrawPrimitive` |
| `SetRenderTarget(DIRECTDRAWSURFACE, DWORD index)` | `lpD3DDevice->SetRenderTarget` |
| `GetRenderTarget(DIRECTDRAWSURFACE*)` | `lpD3DDevice->GetRenderTarget` |
| `EnumTextureFormats(LPD3DENUMPIXELFORMATSCALLBACK, LPVOID)` | `lpD3DDevice->EnumTextureFormats` |
| `SetTransform(D3DTRANSFORMSTATETYPE, LPD3DMATRIX)` | `lpD3DDevice->SetTransform` |
| `Blt(target, destRect, src, srcRect, flags, bltfx)` | `target->Blt(...)` |
| `BltFast(target, x, y, src, srcRect, flags)` | `target->BltFast(...)` |
| `CreateSurface(LPDDSURFACEDESC2, DIRECTDRAWSURFACE*, IUnknown*)` | `lpDD->CreateSurface` |
| `BeginScene()` | `lpD3DDevice->BeginScene` |
| `EndScene()` | `lpD3DDevice->EndScene` |

`Blt` logs an error on failure; `BltFast` has the error log **commented out** (`smDsx.cpp:883-885`).

### Accessor Methods

| Method | Returns |
|---|---|
| `GetWindowMode()` | `WindowMode` |
| `GetTextureBPP()` | `smTextureBPP` |
| `GetScreenWidth()` / `GetScreenHeight()` | Framebuffer dimensions |
| `GetFlipCount()` | `smFlipCount` |
| `GetDeviceDesc_IsHardware()` | `lpD3DDeviceDesc->bIsHardware` |
| `GetDeviceDesc_MaxTextureWidth()` / `…Height()` | Max texture dimension from caps |
| `GetDeviceDesc_TextureFilterCaps()` | `Desc.dpcTriCaps.dwTextureFilterCaps` |
| `GetDeviceDesc_TextureCaps()` | `Desc.dpcTriCaps.dwTextureCaps` |
| `GetDeviceDesc_RasterCaps()` | `Desc.dpcTriCaps.dwRasterCaps` |
| `IsDevice()` | `TRUE` if `lpD3DDevice != NULL` |

---

## Render-Device Teardown (`ReleaseD3D()`, `smDsx.cpp:234-307`)

Order of release is important — D3D requires the correct order:

1. `DestroyDevice(lpDeviceDesc)` — frees the `DEVICEDESC` linked list
2. `ReleaseNewRenderTarget()` — releases FilterEffect off-screen surfaces
3. `lpD3DDevice->DeleteViewport(lpD3DViewport)` then release `lpD3DViewport`
4. Release `lpD3DDevice`
5. `lpDDSBack->DeleteAttachedSurface(lpDDSZBuffer)` then release `lpDDSZBuffer`
6. Release `lpDDSBack`
7. Release `lpD3D`
8. Release `lpDDSPrimary`
9. `lpDD->RestoreDisplayMode()` then release `lpDD`

---

## FilterEffect Off-Screen Render Targets (`FilterEffect.cpp`)

If `g_IsCreateFilterEffect` is nonzero, `CreateViewport()` calls `CreateNewRenderTarget()` which allocates three off-screen texture surfaces at fixed sizes (Primary: 1024×1024; Back: 1024×1024; Rate/Back: 256×256), each with its own Z-buffer attachment.  The surfaces are created with `DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE` and are themselves `IDirect3DTexture2` objects (via `QueryInterface(IID_IDirect3DTexture2)`).  This enables render-to-texture for post-process effects (motion blur, ice effect).  The pixel format is inherited from the existing back-buffer surface via `GetSurfaceDesc`.

Guard conditions (`FilterEffect.cpp:64-68`): refuses to create if:
- Resolution > 1024 in either dimension
- Device max texture width/height < 1024

After creation, `renderDevice.SetRenderTarget(renderDevice.lpDDSBack, 0L)` restores the original render target, confirming the allocation did not change the active render target.

---

## `smRENDER3D` Fields Relevant to Device State

The global `smRender` object (`smRend3d.cpp:230`) contains state that controls how `SetD3DRendState` programs the device:

| Field | Type | Init value | Role |
|---|---|---|---|
| `AlphaTestDepth` | `DWORD` | 60 (set by `InitRender`) | `D3DRENDERSTATE_ALPHAREF` when alpha-testing is enabled |
| `dwMatDispMask` | `DWORD` | `sMATS_SCRIPT_NOTVIEW` (0x0400) | Material script-state bits that suppress rendering |
| `DeviceRendMode` | `DWORD` | `TRUE` | If true, `RenderD3D()` wraps the frame in `BeginScene`/`EndScene` |
| `ZWriteAuto` | `int` | `FALSE` | If true, enables auto Z-write disable for transparent materials |
| `RendStatTime` | `DWORD` | (runtime timer) | Used for animated texture frame selection |
| `isRenderOutLine` | `int` | 0 | If > 0, renders outline pass before main pass |

---

## Draw Call Flow (Summary)

```
[Game loop]
  renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET)
  renderDevice.BeginScene()            ← if DeviceRendMode==TRUE, called in RenderD3D()
    for each material in RendMatrialList:
      SetD3DRendState(material, TexClip)
        SetTextureStageState(...)      ← programs texture pipeline
        SetRenderState(ALPHABLENDENABLE, ...)  ← per BlendType
        SetRenderState(CULLMODE, ...)
        SetRenderState(ALPHATESTENABLE, ...)  ← if MapOpacity
        [conditionally] SetRenderState(ZWRITEENABLE, ...)  ← if ZWriteAuto
      SetD3DRendBuff(RendBuff, MatNum, TexClip)  ← packs DRZD3DTLVERTEX data
      DrawPrimitive(D3DPT_TRIANGLELIST, fvf, RendBuff, count, NULL)
      if (RendAlphaFlag):
        SetD3DRendStateOnlyAlpha(material, TexClip)
        DrawPrimitive(...)             ← second pass for alpha channel
  renderDevice.EndScene()
  renderDevice.Flip()
    fullscreen: lpDDSPrimary->Flip(NULL, DDFLIP_WAIT)
    windowed:   Blt(primary, destRect, back, srcRect, ...)
```

The `sMATS_SCRIPT_RENDLATTER` flag (`smRead3d.h:61`, value `0x2000`) defers a material's `RenderD3D(MatNum)` call to after all non-deferred materials have been drawn, implementing a basic back-to-front sorting bucket for transparent objects.

---

## Constants and Magic Numbers — Exact Values

| Constant | Value | Location | Meaning |
|---|---|---|---|
| `WINMODE` | `1` | `smDsx.h:4` | Default `WindowMode`; set in constructor |
| `smTextureBPP` (default) | `16` | `smDsx.cpp:94` | 16-bit textures unless overridden |
| `AlphaTestDepth` | `60` | `smDsx.cpp:646` | Alpha-ref threshold (0–255) |
| `sMATS_SCRIPT_NOTVIEW` | `0x0400` | `smRead3d.h:56` | dwMatDispMask: materials with this script bit are not submitted |
| `MATRIAL_MAX` | `5000` | `smTexture.h:167` | Maximum materials in a `smMATERIAL_GROUP` |
| `RENDER_FACE_MAX` | `20000` | `smrend3d.h:44` | Maximum render faces per frame |
| `RENDER_VERTEX_MAX` | `20000` | `smrend3d.h:45` | Maximum render vertices per frame |
| `REND_LIGHT_MAX` | `64` | `smrend3d.h:48` | Maximum dynamic lights |
| `dvClipWidth` | `2.0f` | `smDsx.cpp:580` | D3D viewport clip space width |
| `dvMinZ` | `0.0f` | `smDsx.cpp:585` | Near Z in normalized device coordinates |
| `dvMaxZ` | `1.0f` | `smDsx.cpp:586` | Far Z in normalized device coordinates |
| Z clear value | `1` | `smDsx.cpp:816` | Far plane, passed to `Clear2` |
| FilterEffect primary surface size | 1024×1024 | `FilterEffect.cpp:82-83` | Max render-target texture size |
| FilterEffect rate surface size | 256×256 | `FilterEffect.cpp:131-132` | Smaller surface for rate/zoom effects |

---

## Surprising / Implicit Behaviors

### No Per-Frame State Reset

The states set by `InitRender()` are the **assumed baseline** for every draw call.  `SetD3DRendState` changes states and does not restore them afterward.  Each subsequent call to `SetD3DRendState` overwrites the previous material's state.  If `RenderD3D()` is called multiple times (e.g., for deferred materials), the states from the last `SetD3DRendState` call remain active going into the next `SetD3DRendState` call.  The `SPECULARENABLE`, `DITHERENABLE`, `TEXTUREPERSPECTIVE`, `TEXTUREADDRESS`, and `TEXTUREMIN/MAG` states are never touched by `SetD3DRendState` — they remain at the `InitRender` defaults for the entire lifetime of the device.

### `SMMAT_BLEND_NONE` Does Not Disable Blend Correctly

`SMMAT_BLEND_NONE` sets `ALPHABLENDENABLE = FALSE` but also sets `SRCBLEND = ONE`, `DESTBLEND = ONE` (`smRend3d.cpp:3888-3891`).  With `ALPHABLENDENABLE = FALSE`, the blend factor settings are irrelevant and the pixel is written directly.  However, the redundant factor settings could be confusing when debugging state leaks.

### `COLORKEYENABLE = FALSE` Is Permanent

`D3DRENDERSTATE_COLORKEYENABLE` is set to `FALSE` in `InitRender` and **never toggled** anywhere in the engine.  Color-key transparency (the DirectDraw/D3D feature where a specific RGB value makes a pixel transparent) is completely unused.  All transparency is achieved through alpha-testing or alpha-blending.

### Windowed Mode Resolution Auto-Reduction

The windowed path (`SetDisplayModeWin`) silently reduces the rendering resolution if VRAM is insufficient (`smDsx.cpp:479-487`), halving both dimensions each iteration.  The `smScreenWidth` / `smScreenHeight` fields will reflect the actual (reduced) resolution, but the engine does not otherwise notify callers of the change.

### Z-Buffer Format Is Hardware-Selected

`EnumZBufferCallback` cancels on the very first `DDPF_ZBUFFER` format it encounters (`smDsx.cpp:83-88`), so it accepts whatever the driver presents first without specifying depth precision.  On many DX6-era drivers this is 16-bit Z (`D3DFMT_D16`).  16-bit Z with a 0–1 linear range causes significant Z-fighting artifacts on geometry that is not very close together in view space.

### `smFlipCount` Even/Odd Throttle

In fullscreen mode, `smFlipCount` is incremented every flip.  In windowed and focus-lost mode, the test `(smFlipCount & 1) == 0` means the blit only executes on even-numbered invocations of `Flip()`.  Since `smFlipCount` is not incremented on the windowed path, this condition is permanently true when running windowed (odd count never happens), so windowed mode blits every call.  The throttling only activates for the `hFocusWnd` case (window has focus but is not the exclusive fullscreen owner).

---

## Cross-References

- [engine/software-render-pipeline.md](software-render-pipeline.md) — Describes the software transform/clip/raster pipeline in `smRend3d.cpp` that produces the `RendBuff` vertex data consumed by `DrawPrimitive`.
- [engine/materials-and-blend-modes.md](materials-and-blend-modes.md) — Full description of `smMATERIAL`, `ASE_MATERIAL`, `smMATERIAL_GROUP`, `CreateTextureMaterial`, and how `BlendType` / `MapOpacity` / `SelfIllum` affect rendering.
- [engine/smd-smb-format.md](smd-smb-format.md) — On-disk model format; materials embedded in `.smd`/`.smb` files reference the same `BlendType` and texture-name fields.
- [engine/smlib3d-overview.md](smlib3d-overview.md) — Top-level engine overview with file sizes and module responsibilities.
