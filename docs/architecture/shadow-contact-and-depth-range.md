# Shadow contacts and comparison range (2026-09-18)

The user reported moving bands on city stonework and small lit patches on NPCs,
monsters and the player, including with camera and character stationary. Two
receiver defects were reproduced independently. Visual acceptance in the reported
scene is still pending; these fixtures do not establish that every reported
artifact has the same cause.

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
