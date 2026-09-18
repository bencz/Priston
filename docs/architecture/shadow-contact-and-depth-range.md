# Shadow contacts and comparison range (2026-09-18)

The user reported moving bands on city stonework and small lit patches on NPCs,
monsters and the player, including with camera and character stationary. Two
receiver defects were reproduced independently. The user confirmed an improvement
in the reported scene, but still observed moving bands. These fixtures do not
establish that every reported artifact has the same cause.

## Reproductions and corrections

The constant receiver bias was 0.00022 in normalized light depth. The cascade
depth spans are 3600, 6400 and 14000 world units, so this alone moved the comparison
by 0.792, 1.408 and 3.08 world units. A parallel opaque blocker 0.25 world units
away disappeared from the shadow comparison in all three cascade configurations:
the expected shadowed white receiver had intensity 255 instead of 89 (strength
0.65). The former analytic receiver fixture tested a blocker separated by 0.15
normalized depth, equivalent to 540 world units in the near cascade, and missed
this contact case.

`kShadowReceiverDepthBias` now supplies 0.00001 through the shared shadow policy,
giving rounding allowances of 0.036, 0.064 and 0.14 world units. Caster slope bias
and the shader's receiver-plane compensation still handle sloped surfaces. The
new allowance preserves the tested 0.25-unit contact without introducing acne in
the tested slopes or town coordinates; it is not a guarantee for arbitrarily thin
geometry or arbitrary world coordinates.

Separately, at grazing incidence the PCF receiver-plane extrapolation can move a
comparison beyond depth 1. D3D11's R32_FLOAT comparison does not clamp it, so even
a cleared texel at depth 1 incorrectly failed the comparison. With light direction
(0.7, 0.5, 0.0001), the middle/far fixtures had intensity 218 on a plane which
should be fully lit. Lowering the constant bias alone left this failure unchanged.
Clamping each final comparison reference to [0,1] restores intensity 255. This
matches the floating-point comparison caveat in Microsoft's
[SampleCmp documentation](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-to-samplecmp).
The GLSL helper expresses the same range explicitly.

## Validation

`PristonD3D11ShadowReceiverTests` renders and reads back the production DX11
receiver and caster shaders. It covers analytic sloped planes, alpha discard,
subtexel motion, cascade handoff, separated blockers, and rasterized contact
shadows. Rasterized cases exercise static and GPU-skinned geometry, all three
production radius/depth pairs, five light inclinations, origin and town position
(-2592,327,-18566), at single-sample and supported MSAA 8x. Hardware here supports
8x and both sets ran. The `--legacy-bias` diagnostic reproduces the contact
failure using the former constant, even with the depth-range fix present.

OpenGL receiver tests now also check the nearby-blocker case using the shared
bias. Windows x64 and Linux x64 Release client/server builds pass. Full suites:
29 Windows tests and 48 Linux tests (OpenGL runs on software rendering).

Resolution, PCF taps, cascade cadence, sunlight progression, MSAA settings,
animation, simulation and game rules are unchanged. No CPU/FPS improvement is
claimed for this correction. Recheck the reported pillars and NPCs while still
and through changing sunlight; remaining bands require further scene evidence.

## Captured Ricarten scene: per-texel receiver comparisons

After that partial visual acceptance, RenderDoc 1.46 captured the actual Ricarten
stairs, pillars and Clever Daemon. The local evidence is retained under ignored
`build/city-shadow_frame*.rdc`; frame 21961 was used for shader replacement and
pixel history. Replacing the pixel shader with the same source and row-major
matrix packing reproduced the original output byte-for-byte. Disabling only
directional attenuation and displaying only visibility isolated bands in the
shadow calculation, rather than in the stone texture alone.

At screen pixel (720,490), the near-cascade receiver gradient was approximately
(4.88403,0.222229) per normalized UV. At 3072 texels and a 3600-unit depth span,
one horizontal texel corresponds to about 5.72 world units of receiver depth.
The former additional bias of one texel times the absolute gradient sum could
therefore erase nearby blockers despite the smaller constant rounding bias.
Furthermore, a bilinear comparison fetch uses one reference for four different
texel depths. Correcting that reference at the fetch's interpolated UV cannot
correct all four comparisons on an inclined receiver. Their changing weights
produce periodic visibility errors as the light projection moves.

Both backends now compare each texel against its own extrapolated receiver depth,
then apply the original continuous 5x5 tent weights. Between grid positions that
tent spans 6x6 texel centers. Nine raw-depth gathers retrieve those 36 values;
the reference is still clamped to [0,1], with the constant rounding allowance.
The extra slope-sized receiver bias is removed. Caster rasterizer bias, shadow
map resolution, cascade coverage/cadence, solar progression, MSAA and game rules
are unchanged.

DX11 uses Shader Model 4.1 gather on feature level 10.1 and above, and point reads
on feature level 10.0. OpenGL enables `GL_ARB_texture_gather` when supported;
OpenGL 3.3 without that extension uses the same point-read fallback. An owned
OpenGL sampler overrides comparison mode on units 8–10 without changing the
shadow texture objects. It is released with the renderer.

The new regression places a close blocker on a steep analytic receiver and
shifts the projection through three subtexel positions. Before the correction,
all three shadowed samples were 255; afterward they are 89, while unblocked
samples remain 255. The DX11 test also compiles and executes the SM4.0 fallback
and compares its full output against gather. OpenGL was additionally exercised
with Mesa restricted to GL/GLSL 3.3/330 and the gather extension disabled.

In the saved scene, the gather implementation agreed with a 36-independent-read
reference to within one 8-bit level: only 24 color channels differed in the
1920x1009 color target. This validates the filter, not complete visual acceptance
of every remaining rasterization artifact.

This is a correctness change, not a CPU optimization. A four-replay diagnostic
batch measured approximately 7.91–7.99 ms of summed GPU event durations for the
old shader and 8.57–8.76 ms for gather; an earlier gather batch was slower. These
instrumented replays are sensitive to GPU clock state and are not native frame
times. The independent-read reference was about 9.9 ms. Native FPS and the
remaining waves at the relevant game time still require user validation.

Final checks: 29/29 Windows tests and 48/48 Linux tests passed. Windows x64 client
and Linux x64 client/server Release builds passed. The active Windows server did
not need replacement for this client-side correction.
