# SIMD kernels

Vector code is chosen by the CPU that runs the program, never by the machine that built it.

## Detection

`Priston::GetCpuFeatures()` (`src/core/CpuFeatures.cpp`) reads the running processor once:
`Detail::DetectArchitecture` comes from the file of the build's target architecture (`CpuDetectX86.cpp`,
`CpuDetectArm64.cpp`, `CpuDetectNone.cpp`), and on x86 the CPUID leaves and XCR0 come from the toolchain's file
(`CpuIdMsvc.cpp`, `CpuIdGnu.cpp`). x86 reports SSE to SSE4.2, AVX, AVX2, FMA, BMI and AVX-512 (F, DQ, BW and VL with
XCR0 saving the opmask and the upper ZMM halves); ARMv8-A always has Advanced SIMD. `InitializeCpuFeatures`, called at
the start of `WinMain`, detects the CPU, chooses the kernels and logs both.

## Dispatch

`Priston::Simd::Kernels` (`src/core/simd/SimdKernels.h`) is a table of function pointers. Each instruction set is a
`Detail::Backend` (`SimdBackend.h`): whether a CPU supports it, and which table entries it replaces. The scalar
backend (`SimdScalar.cpp`) fills every entry; `CompiledBackends()` lists the backends this executable carries,
narrowest first, from the file of its architecture (`SimdBackendsX86.cpp`: SSE2, SSE4.1, AVX2, AVX-512;
`SimdBackendsArm64.cpp`: NEON; `SimdBackendsNone.cpp`: none). `Simd::Active()` applies the scalar table and then every
listed backend the CPU supports, so each entry is the widest one available; `KernelsFor(backend)` builds the table a
CPU whose widest backend that is would get. There is no preprocessor switch on the instruction set in the code: the
build only chooses which files to compile for its target (`src/core/CMakeLists.txt`); `PRISTON_ENABLE_X86_SIMD=OFF`
leaves the x86 vector files out.

Each vector file is compiled for its instruction set (MSVC `/arch:AVX2`, `/arch:AVX512`; GCC and Clang `-msse2`,
`-msse4.1`, `-mavx2`, `-mavx512f -mavx512dq -mavx512bw -mavx512vl`) with multiply-add contraction off (`/fp:precise`,
`-ffp-contract=off`). Its functions run only after the dispatch found the CPU able to.

## Kernels

Every kernel gives the scalar result bit for bit: the scalar order of sums and of operands, no fused multiply-add, a
sum started from zero where the scalar one is (so a negative zero product becomes positive alike). That start is
written as clearing the sign of a zero first product (a compare and a mask), not as an addition to a zero register:
MSVC drops `0 + x` on intrinsics, and the column-major double product and the float product from zero gave -0 where
the scalar code gives +0 until `simd-kernels` checked a matrix whose products are all -0. The one exception
is which NaN an operation on two NaNs keeps, which follows an operand order the compiler may swap in the scalar code
as well; a NaN result is a NaN in every backend. Every kernel but the pixel row ones reads all its inputs before
writing, so its output may be one of them; a pixel row's output must not overlap its input.

| Entry | Users | Backends |
|---|---|---|
| `multiplyColumnMajor4d` | `smLib3d::Multiply` (poses: world and palette per node, attack and launch points) | SSE2, AVX2, AVX-512, NEON |
| `multiplyRowMajor4d` | `smDMatrixMult` | SSE2, AVX2, AVX-512, NEON |
| `multiplyRowMajor4f` | effects `matrix4` products (`operator*`, `MatMult` when not aliased) | SSE2, AVX2, AVX-512, NEON |
| `multiplyRowMajor4fFromZero` | `smFMatrixMult` | SSE2, AVX2, AVX-512, NEON |
| `multiplyFixed4` | `smMatrixMult(2)`, `smEMatrixMult(2)` (32-bit product wrap, shift before the sum) | SSE4.1, AVX2, AVX-512, NEON |
| `floatToFixed16` | `smMatrixFromFMatrix` | SSE2, AVX2, AVX-512, NEON |
| `fixedToFloat16` | `smFMatrixFromMatrix` | SSE2, AVX2, AVX-512, NEON |
| `packAffineRows` | `BuildSkinningPalette` (each bone's three rows as floats, with the float range check) | SSE2, AVX2 (AVX-512 keeps it), NEON |
| `boneBoxBounds` | `SkinnedBounds::Update` (each bind box through its bone, three axes at once) | AVX2 (AVX-512 keeps it), NEON |
| `packAffineRowsMany` | `BuildSkinningPalette`: every bone of a pose in one call | AVX2 (one matrix after another), AVX-512 (two matrices per register, `permutex2var` across the halves), NEON |
| `boneBoxesBounds` | `SkinnedBounds::Update`: every box of a batch in one call, then reduced in box order (the boxes kept as arrays) | AVX2 and NEON (one box after another), AVX-512 (eight boxes per register in double, each lane gathering its bone's coefficients, the last group masked) |
| `convertTextRow` | `UiImage::ReleaseTextDC` for screen text: each row of the GDI bitmap's damage converted to RGBA with its first and last inked pixel | SSE2 (shifts, no byte shuffle), AVX2 (byte shuffle), AVX-512 (16 pixels, masked tail), NEON (table lookup) |
| `bgrToRgba` | `DecodeBmp` and `DecodeTga`: each 24-bit row as RGBA | SSE4.1 (16 pixels from three loads realigned with `alignr`, byte shuffle), AVX2 (two groups of four a shuffle), AVX-512 (16 pixels: one load, the dwords spread one group per lane, one shuffle; masked last step), NEON (`vld3`/`vst4`) |
| `bgraToRgba` | `DecodeBmp` (32-bit rows; the interface's coverage test reads the alphas ANDed and ORed it returns) and `DecodeTga` (32-bit rows) | SSE4.1, AVX2, AVX-512 (masked last step), NEON |
| `averageRgbaQuads` | `DownsampleRgba`: each row of a classic mip with even sides, the truncated mean of each 2x2 block | SSE2 (16-bit sums of both rows, then of each pixel pair), AVX2 and AVX-512 (the same, one permute ordering what the in-lane unpacks leave; AVX-512's last step masked), NEON (pairwise widening adds per channel) |
| `boxIntersectsPlanes6` | `ClipVolume::Intersects` for one box (shadow batch groups, actor casters, local shadow faces) | AVX2 (AVX-512 keeps it), NEON |
| `boxesIntersectPlanes6` | `ClipVolume::IntersectsAll`: every batch of a stage draw and of a shadow replay at once, one box per lane (the bounds gathered into six arrays) | SSE2, AVX2, AVX-512 (16 boxes, masked tail), NEON |

`smFMatrixMult` used a pairwise SSE sum that differed from its scalar code; it now follows the scalar order on every
backend.

## Tests and measurements

`simd-kernels` (`tests/SimdKernelTests.cpp`) compares every entry of every backend this CPU supports with the scalar
table over random and special values (signed zeros, denormals, infinities, NaN, the whole 32-bit range and every
shift for fixed point), including aliased outputs; it checks that an AVX-512 or AVX2 CPU gets those kernels and that
`smLib3d::Multiply` is the dispatched product. `--benchmark` times the double product: on the i9-11900K scalar
13.1 ns, SSE2 7.1, AVX2 4.6, AVX-512 3.4. The 300-actor crowd benchmark's actor preparation did not separate scalar
from AVX-512 runs (3.8-4.8 ms against 4.1-4.2 ms): the product is a small part of it. `effect-matrix` checks the
effects' product, its aliasing and unaligned storage against an independent reference. With the machine busy, the minimum of six runs
gives per palette entry scalar 13.3 ns, SSE2 6.1, AVX2 4.2, AVX-512 4.4, and per bone box scalar 18.2 ns, SSE2 18.7,
AVX2 11.9, AVX-512 11.1; a frame of 300 actors with about 50 bones makes tens of thousands of each. A backend keeps an entry only where it is
faster than the narrower one: SSE2 lost to scalar on one box against the planes (6.4 against 5.2 ns) and tied on a bone
box, so it has neither. One box against the six planes costs scalar 5.2 ns and AVX2 3.3 ns, where the eight planes
fill the register and AVX-512 has nothing to add; in a batch, one box per lane, scalar 5.2 ns, SSE2 2.4, AVX2 1.17,
AVX-512 0.73. The 300-actor crowd benchmark draws the same 2,741 batches and 3,539 shadow ranges as before. In a batch, per item:
a palette entry scalar 14.2 ns, AVX2 2.9, AVX-512 2.6; a bone box scalar 17.8 ns, AVX2 11.6, AVX-512 5.5. On AVX2 the
gathering bone box batch took 15.3 ns, more than its one-box entry, so AVX2 runs that entry box after box. A text pixel
costs scalar 0.79 ns, SSE2 0.44, AVX2 0.17, AVX-512 0.13 (a first version that searched each block's highest inked lane
from bit 31 made SSE2 and AVX2 slower than scalar). Per pixel of a 1,024-pixel row, minimum of five runs: BGR scalar
0.48 ns, SSE4.1 0.071, AVX2 0.055, AVX-512 0.042; BGRA scalar 0.63, SSE4.1 0.17, AVX2 0.069, AVX-512 0.056; per mip
texel scalar 1.60, SSE2 0.40, AVX2 0.25, AVX-512 0.22. AVX-512 loading every step through byte masks made BGR (0.084)
and the mip row (0.26) slower than AVX2; it loads plainly while a whole register remains and masks the last step only.
`texture-decode` gives the effect on the 1,883 test textures (64 million pixels): decoding, with the file reads, 613 to
449 ms; the classic mip chains 389 to 142 ms.
