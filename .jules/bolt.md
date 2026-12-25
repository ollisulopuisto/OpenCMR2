# Bolt's Performance Journal

## 2026-12-21 - Reuse the image decoded for tree classification

Pass the decoded image through adaptive tree generation and the no-stem retry.
A synthetic four-tree crossed pack went from 707.2 to 322.8 ms median over
eight alternating pairs, with all 28 generated files identical. This measures
optional offline pack generation, not original assets or native frame rate.

## 2026-12-21 - Decode crossed-tree textures once

Share decoded RGBA between trunk preparation and crossed-plane textures; the
crossed-plane alpha edits still happen on a separate array. Two-tree conversion
with synthetic 128x128 and 128x256 DDS inputs took 91.9 to 53.4 ms and 178.5 to
101.8 ms respectively, with identical output files. Native FPS is unchanged by
this offline conversion change.

## 2026-12-19 - Scan BFL archives without copying the decompressed body

Use a view over the original bounded buffer and copy selected texture payloads
into independent bytes. A synthetic 96 MiB archive body with one pinned DDS
went from 245.5 to 192.8 ms and 238,702 to 140,358 KiB peak RSS, with identical
returned texture data. Original game archives were not measured.


## 2026-12-18 - Resize only the center periodic road tile

For the France1 recipe's doubly repeating square power-of-two textures, retain
the seven-tile source halo and generate only the central output. Other shapes
keep the original full resize and crop so Pillow 13 does not reorder the passes
and round RGB differently. On Pillow 13, synthetic 64 and 128 px 2x export plus
all mips took 48.987 to 3.758 ms and 219.945 to 16.223 ms respectively, with
identical RGBA bytes. The original pinned game assets were not available.

## 2026-12-17 - Copy spectator sway in row spans

Generic spectator sway and bob offset every pixel in a row identically. Build
one-dimensional offsets and copy runs of rows with the same shift and lift,
instead of making per-pixel coordinate grids. Authored animations are unchanged.
On synthetic inputs at the sizes recorded in the source index (32, 64 and 128
px), the 12-frame export took 26–53% less time and every TGA matched byte for
byte. The red test detects the old grid allocation; a scalar oracle checks
clipping, transparency, and frame bytes at several gains.


## 2026-12-16 - Hash release archives in bounded chunks

Reading the completed ZIP all at once for its SHA-256 added an archive-sized
allocation. With a 64 MiB synthetic executable, median peak packaging RSS
fell from 81,976 to 18,340 KiB across three process pairs. The ZIP and checksum
sidecar matched byte for byte. Both archive formats have a red-first test;
this changes no release contents or workflow and does not publish a release.

## 2026-12-16 - Skip discarded shell meshes for crossed trees

Crossed trees keep the same validation and trunk construction, but skip the
shell and cap faces that would be discarded before writing the final mesh.
Synthetic broadleaf/conifer pairs took 97.58/192.73/237.25 to 7.33/12.84/38.86
ms at 64/128/256 px, comparing with the texture-only improvement in #411.
Files, no-stem fallback and the generated preview matched byte for byte.

## 2026-12-16 - Skip discarded shell textures in crossed-tree conversion

Crossed trees still use the same canopy validation and stem mesh, but no longer
bake three textures that the crossed output discards. Synthetic broadleaf and
conifer pairs at 64/128/256 px took 134.96/267.98/370.56 ms before and
92.43/186.73/206.82 ms after. All files and the synthetic preview matched.

## 2026-12-15 - Skip filtering constant opaque alpha

When every source alpha is 255, filter the three premultiplied color channels
with unchanged rounding and restore constant alpha at output. Opaque mip-chain
medians at 64/128/256/512 px went from 1.412/4.813/18.027/65.887 ms to
0.737/2.321/8.920/33.730 ms. All bytes matched; a fixture with one alpha 254
pixel guards against applying the fast path to nearly opaque images.


## 2026-12-15 - Downsample mips with strided taps

Use four strided views instead of allocating advanced-index gathers. Keep the
trailing odd pixel drop, singleton-axis duplication, and exact rounding.
The isolated 1024 px downsample chain took 11.984 to 5.619 ms; paired full
opaque and cutout chains saw smaller gains. Output bytes matched, and the
scalar reference covers every 1–9 px width and height with 3 and 4 channels.


## 2026-12-14 - Use 32-bit scratch for mip filtering

Weighted premultiplied pixel sums are bounded by 260102, so use signed
32-bit scratch arrays without changing rounding or coverage counts. Paired
opaque/cutout mip generation took 4.64/12.26/44.63/169.31 ms before and
3.69/9.30/32.54/117.21 ms after at 64/128/256/512 px. All bytes matched.


## 2026-12-14 - Score mip alpha thresholds with cumulative counts

A rounded cutoff candidate covers its bucket and all larger alphas, so
one suffix sum replaces a histogram scan per candidate. Keep the exact
rational rounding and tie rules. Synthetic binary-alpha cutout chains at
64/128/256 px took 11.352/21.586/43.095 ms before and
2.812/7.297/22.579 ms after, with identical bytes. The separate parity
test covers mixed alpha, odd dimensions and all four address modes.

## 2026-12-14 - Reuse horizontal crown atlas projections

Walk the ordered silhouette rows once and redo the horizontal texture
indices only when the nearest row changes. Four synthetic card sizes
converted in 4.2–8.4% less time and all 64 generated files matched byte for
byte. The midpoint reference checks require the earlier row on ties. This
speeds fresh conversion, not the game; the script hash changes the cache key.

## 2026-12-14 - Batch triangle setup in the offline tree preview

Batch the per-face screen bounds, UV flip and edge setup, but rasterize in
original face order. Full preview generation on two synthetic trees at four
angles took 411.4 to 353.5 ms median (10/10 paired wins). The sheets matched
byte for byte; the parity test checks alpha 127/128 and equal-depth face order.
This changes preview generation only, not gameplay or FPS.

## 2026-12-13 - Replay damage-reset properties (regression coverage)

The description of OpenCMR2 #392 records the replay opening with the race's
end-state windshield damage. The fixed regression stays in place; four
repeatable seeds add 512 end-of-race states and check reset idempotence and
preservation of all performance scale and wheel-drag slots. The old and new
tests both reject clearing flags without damage values. Only the new test
rejects clipping a nonzero scale or wheel-drag slot during reset. No game code
changed; this measures added test coverage, not runtime performance.

## 2026-12-12 - Batch crown-shell face normals

One NumPy batch replaces a cross product and norm dispatch per triangle in
`tools/scenery-patch/convert.py`. On Linux with NumPy 2.2.6, median elapsed
conversion time for pairs of 32, 64, 128 and 256 px synthetic tree cards fell
from 80/162/313/439 ms to 60/117/234/351 ms (20–28% less time over eight paired
samples per size). All 64 generated files matched byte for byte. The test
checks inner and outer normals against each face's winding in both shell modes.
This measures fresh generation only, not game FPS; the converter source hash
changes the preparation cache key, so the first prepare rebuilds the pack.

## 2026-11-11 - Single-pass sweep and direct row pointers in Measure
**Learning:** In `Measure` (`src/render/outline_font.cpp`), characterizing glyph cell metrics across font fitting and texture generation was executing two separate passes over cell pixels: a row-major sweep for ink mass, centre, and row bounds, followed by a column-major sweep across columns and rows to find column maximum coverages for `ink.width`. Each cell pixel visit invoked `bm.At` with 2D bounds checking and address multiplication `(size_t)y * width + x`. Consolidating both passes into a single row-major sweep by maintaining column maximums in a stack-allocated buffer (`float stack_cols[256]` with heap fallback for larger cells) and accessing rows directly via pointer arithmetic for interior cells eliminates the second column-major sweep and per-pixel address arithmetic. This yields an observed ~60-65% speedup (244 ms → 97 ms per 10k passes of 8 glyph cells) with 100% bit-exact equivalence across all ink metrics.
**Action:** When gathering row-wise and column-wise statistics over a 2D raster cell, merge the passes into a single row-major traversal using a small stack-allocated column buffer, and use direct row pointers for interior cells to eliminate redundant bounds checks and memory passes.

## 2026-11-10 - Register caching of subpixel distance samples and loop inversion in FitError
**Learning:** In `FitError` (`src/render/outline_font.cpp`), fitting outline font glyphs across multiple candidate sizes, baselines, and weight offsets involves sampling a 4x4 subpixel box (`kFitOversample = 4`) over candidate weights `s` (`steps = 9`). The original loop was structured with weights `s` on the outside and pixels `(x, y)` on the inside, which forced the 16 subpixel distance field values to be reloaded from heap memory and address-calculated 9 separate times for each cell pixel. Inverting the loop nest to iterate over pixels `(x, y)` on the outside and loading the 16 subpixel values once into local registers, combined with precomputing threshold limits `-weight` outside the loops and unrolling the 4x4 inside check, eliminates redundant memory loads and address arithmetic. This yields an observed ~53.5% speedup (535 ms → 249 ms per 10k passes) with 100% bit-exact error and weight evaluations.
**Action:** When evaluating multiple parameter thresholds over a spatial patch of raster samples, invert the loop to visit each patch once, cache the patch samples into local registers, and evaluate parameter thresholds in the inner loop.

## 2026-11-09 - Direct row sampling for unit trace scales in Trace
**Learning:** In `Trace` (`src/render/vector_sprite.cpp`), Potrace bitmap masks are constructed from coverage grids. When `traceScale == 1` (icons and maps with `!curves || w <= 64`), the sampling evaluation `(x + 0.5f) / traceScale - 0.5f` simplifies algebraically to `x` with zero fractional subpixel offset. Invoking generalized bilinear filtering via `Sample()` incurred 2 `floorf` invocations and 4-point bilinear interpolation across 4 separate `At()` lookups for every cell pixel. Providing a dedicated fast-path that reads rows sequentially via row pointers eliminates interpolation overhead, yielding an observed ~92.4% speedup in bitmap mask rasterization (485 ms → 36.7 ms per 10k passes on 64x64 cells) with 100% bit-exact output equivalence.
**Action:** When a continuous bilinear or bicubic sampling function is invoked at identity scaling with half-pixel offset cancellations, branch on unit scaling to directly sample rows.

## 2026-11-08 - Precomputing RGB byte conversions and unrolling sample summation in WriteField
**Learning:** In `WriteField` (`src/render/outline_font.cpp`), generating outline font replacement textures involves writing downsampled distance fields for each glyph cell into the output font atlas. The per-texel loop was converting constant cell ink colors `rgb` to bytes by repeatedly evaluating `(uint8_t)lroundf(rgb[...] * 255.0f)` for every single output texel, computing destination offsets `&out[((size_t)oy * outWidth + ox) * 4]` via full 2D indexing, and executing a nested 4x4 loop over `kOversample`. Precomputing the RGB color bytes once per glyph cell, stepping a contiguous destination pointer `p += 4` along rows, and unrolling the fixed 4x4 sample accumulation reduces CPU time by an observed ~25% (19.3 ms → 14.5 ms per 64-glyph atlas) while producing 100% bit-exact textures.
**Action:** In texture downsampling and atlas packing loops, precompute constant per-cell channel conversions outside the inner texel loops, maintain row pointer increments, and unroll fixed oversampling kernels.

## 2026-11-07 - Caching parabola apex values and direct buffer indexing in DistanceTransform
**Learning:** In `DistanceField::DistanceTransform1D`, the distance assignment pass (`for (int q = 0; q < n; q++)`) evaluates `d[q] = std::min(dq * dq + f[vk], 1e20f)`. Even though `vk = v[k]` was cached, `f[vk]` was repeatedly loaded from memory on every step of `q`. Because `vk` only changes when advancing the envelope boundary `zk1 < q_f`, caching `f_vk = f[vk]` in a local variable and updating it strictly when `k` increments avoids redundant array dereferences on every inner iteration. In addition, passing raw pointers `float *grid` to `DistanceTransform` and caching row/column base pointers simplifies address arithmetic across the 2D sweep. Together with caching buffer pointers in `FromCoverage`, these optimizations yield an observed ~7.8% - 12.6% speedup across 32x32 to 256x256 rasters with 100% bit-identical results.
**Action:** When scanning piecewise envelopes or monotonic state where an index variable only advances conditionally, cache looked-up function values (`f[vk]`) alongside the index (`vk`) so that unchanging intervals do not perform redundant memory loads.

## 2026-11-05 - Stack scratch buffer and loop counter float caching in FromCoverage
**Learning:** In `DistanceField::FromCoverage`, 8 separate `std::vector` allocations (`qq`, `inv_denom`, `f`, `f_plus_qq`, `d`, `z`, `v`) were being instantiated on the heap for every glyph and vector sprite cell generated. In UI and vector icon generation, raster dimensions are almost always <= 512. Consolidating these temporary arrays into a contiguous stack-allocated buffer (requiring only ~14 KB on the stack) with heap fallback for larger dimensions eliminates heap allocation overhead entirely for standard UI assets. In addition, maintaining a float counter `q_f` in the distance assignment pass avoids repeated int-to-float conversions when checking `zk1 < q_f`. Together, these yield an observed ~11-12% speedup on 32x32 and 64x64 glyphs and ~8.5% on 128x128 with bit-exact identical output.
**Action:** When a recurring helper routine allocates several short-lived dynamic vectors with sizes bounded by a small threshold (e.g., standard UI/texture dimensions), consolidate them into a stack-allocated buffer with a heap fallback.

## 2026-11-04 - Precomputing denominator inverses and caching hull registers in DistanceTransform1D
**Learning:** In the lower envelope computation of `DistanceTransform1D`, the parabola intersection evaluates `0.5f / (float)(q - p)`. Because `q - p` is an integer index difference bounded strictly by `1..n`, precomputing an `inv_denom_table` of size `n + 1` where `inv_denom[diff] = 0.5f / (float)diff` completely eliminates int-to-float conversions and floating-point divisions inside the intersection search. Furthermore, in the second 1D pass (distance assignment), caching the current hull apex `vk = v[k]` and right boundary `zk1 = z[k + 1]` in local variables across the `q` loop eliminates repeated vector indexing `v[k]` and `z[k + 1]` on every step. Together, these produce an observed ~9-10% speedup in `FromCoverage` with 100% bit-exact equivalence.
**Action:** In lower-envelope or envelope-query algorithms where domain index differences are bounded integers, precompute inverse denominators into a flat array and cache monotonic envelope state variables across linear query loops.

## 2026-11-02 - Precomputing coordinate squares and caching parabola apex in DistanceTransform1D
**Learning:** In `DistanceTransform1D`, the parabola apex values `f[p] + p*p` were being recomputed for candidate hull predecessors `p = v[k]` repeatedly during the inner while loop. Because predecessors `p < q` have already had their apex calculated, recording `f_plus_qq[q] = f[q] + qq[q]` into a scratch array and looking up `f_plus_qq[p]` eliminates all integer multiplication and float conversions during backtracking. Combined with precomputing `qq[i] = (float)(i * i)` once per coverage pass, this accelerates the 1D transform by ~5.3% while maintaining bit-identical output.
**Action:** In 1D lower-envelope/convex-hull algorithms where predecessor evaluation backtracks over previously visited indices, cache candidate apex values in a sequential scratch buffer to avoid recomputing predecessor invariants.

## 2026-11-01 - Optimizing 1D Distance Transform inner loop
**Learning:** `DistanceTransform1D` is called millions of times across vector sprites and outline font generation (for every column and row of inside/outside grids). Inside the inner `q` loop, computing the parabola intersection `s = ((f[q] + q*q) - (f[p] + p*p)) / (2 * (q - p))` with double-precision math and divisions was consuming significant cycles. Precomputing `f[q] + q*q` outside the while loop, multiplying by `0.5f / (q - p)` instead of dividing, and using single-precision float for `z` reduced vector sprite generation time measurably with zero loss of accuracy (all 176 tests bit-matching/passing).
**Action:** In 1D/2D grid algorithms like distance transforms, eliminate loop-invariant arithmetic and redundant double conversions in the innermost loop.

## 2026-12-22 - Write integer texture interpolation in two phases

Write even and odd interpolation phases into output slices, without two
expanded input gathers per axis. A synthetic 512px mixed-alpha input used
111,018 to 98,460 KiB median peak RSS with byte-identical mips and similar
runtime. Clamp/repeat edges and singleton axes keep their original rounding.

## 2026-12-22 - Scan binary distance field columns in two passes

Font and sprite masks start with zero-cost seeds and missing sites. Find the
nearest seed above and below in two contiguous sweeps, then run the original
row transform. The synthetic mask batch fell from about 10.8 ms to 6.6 ms
median; a rendered glyph batch went from 18.3 ms to 12.5 ms. Compared fields
were bit-identical, and masks taller than 512 keep the original column path.

## 2026-12-23 - Precompute bitmap font sampling columns

The X-axis offsets and cubic weights in bitmap glyph reconstruction are
independent of output row. Compute them once per glyph while keeping the
original zero padding and summation order. Synthetic 64-glyph atlas builds
at 2x, 3x and 4x dropped about 35-37% in median time, with identical BGRA
output. This measures uncached bitmap font construction, not frame rate.

## 2026-12-23 - Reuse the replay HUD's packet prefix

The type-0 replay HUD used to count every packet before the current frame
on every draw. Keep one lane's running prefix and count only newly passed
packets. Rewinds recompute the prefix, lane changes rebuild the total, and
starting player 0 playback clears the cursor even when storage is reused.
On Linux (GCC 11.4, `-O3`, AMD EPYC 9655), the median packet-to-clock work
across a synthetic 10,000-packet playback with 29,141 HUD samples fell
from 33.91 ms to 0.074 ms over ten paired runs. Clock values matched. This
is the packet-counting cost, not replay simulation time or game FPS.

## 2026-12-23 - Build the windscreen dirt ridge in two axis passes

Find each row's nearest swept texel first. For each pixel, compare only
those horizontal distances from rows within seven texels. The radius,
128 threshold, and opacity math are unchanged. On a synthetic 384×256
two-wiper mask, median ridge generation took 5.14 to 0.53 ms; the two
sweeps, softening and ridge together took 27.90 to 23.42 ms (12 paired
runs, Linux x86-64, GCC 11.4). The ridge and full BGRA dirt texture matched
byte for byte. This helps initial cockpit dirt setup; it is not an FPS result.

## 2026-12-24 - Reuse the validated scores in road strip planning

The stage-load road rounding pass already triangulates each cut face to
validate it. Keep that cut's minimum-angle score for the optional strip merge
instead of triangulating the two original faces again. The stage loader still
triangulates and validates any proposed merged strip. Synthetic models with
2,016 to 12,096 input faces ran about 3 to 8% faster across ten alternating
pairs per model (GCC 11.4, Linux x86-64), with byte-identical model output.
This is model rounding at load, not full stage-load time or frame rate.

## 2026-12-24 - Skip duplicate weld-node allocation in bank rounding

Use `try_emplace` while welding the input mesh vertices for the visual bank
field. The weld key and first-position rule are unchanged. On three synthetic
14,000-triangle stage meshes with increasing vertex duplication, median bank
field construction took 4.055 → 3.963, 4.858 → 4.357 and 5.805 → 4.866 ms
(12 alternating pairs per fixture, GCC 11.4 on Linux x86-64). The displaced
models matched byte for byte. This measures bank field construction, not full
loading time or frame rate.

## 2026-12-25 - Reuse blur scratch when smoothing cutout textures

After the vertical pass, reuse the dead horizontal buffer to select the
coverage threshold. The blurred pixels stay in order for colour and alpha
reconstruction. This drops one full float buffer: 25% less scratch for the
smoothing pass. Three synthetic cutouts ran in 0.236 → 0.223, 3.879 → 3.414
and 31.286 → 28.118 ms (12 alternating pairs per size, GCC 11.4 Linux x86-64)
with identical RGBA output. This is texture preparation, not drawing or FPS.
