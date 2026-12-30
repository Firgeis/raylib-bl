# Raymath 6.2: five throughput gaps

The original comparisons below used diagnostic builds. See [adopted optimizations](#adopted-optimizations) and the [quaternion follow-up](#quaternion-optimization) for the changes adopted. The baseline is the [146-operation benchmark](../README.md#raymath-benchmarks). This investigation reran the same inputs, not just the five slow operations, so the Blood compiler saw the same call sites. On this machine the scratch workspace produced a byte-identical unmodified Blood binary.

## Results

Median ns per output, lower is better. Each row is a separate build. The main comparison used six rounds, reversing the first three program orders for the last three rounds. The processes were pinned to logical CPU 0 on a Ryzen 7 7800X3D. Blood 0.0.25 and Clang 22.1.8 targeted x86-64-v3 at `-O3`, floating-point contraction off. Each sample had 262,144 warmup and 4,194,304 measured operations. The C controls use direct calls, not the benchmark-only adapter.

| Build | From Euler | Inverse | Look-at | Unproject | Slerp |
|---|---:|---:|---:|---:|---:|
| Direct C | 7.97 | 4.63 | 11.90 | 17.89 | 14.44 |
| C without loop vectorization | 8.02 | 9.76 | 11.95 | 17.85 | 14.43 |
| C without trig pairing | 13.11 | 4.52 | 11.98 | 17.86 | 14.43 |
| Public Blood | 25.47 | 11.31 | 28.12 | 38.97 | 28.68 |
| Blood IR, full LTO | 14.00 | 10.45 | 25.23 | 33.08 | 26.05 |
| Blood, first eight inline hints | 25.48 | 4.24 | 3.83 | 20.65 | 26.63 |
| Blood, all ten hints | 25.46 | 4.25 | 3.84 | 4.88 | 26.53 |
| All ten hints without loop vectorization | 25.50 | 10.89 | 12.23 | 18.55 | 26.66 |

These are batch throughputs, not latencies. For example, the unprojection workload uses a fixed projection and varying rigid view matrices. A single pick, an animated camera or a different calling context may not benefit from vectorization across independent inputs. Do not extrapolate these ratios to a whole frame.

## What the code generator did

- **[Matrix.inverse](../src/math/matrix.blood)**: the baseline caller passed a stack destination, then copied the result to the output array with two 32-byte loads and stores. The inverse body itself did not spill its intermediates. It used scalar `vdivss` for the reciprocal determinant. Optimized direct C and hinted Blood both used `vdivps` across matrices. Turning off the loop vectorizer while keeping inlining made both paths much slower. The original gap is not evidence that the inverse formula needs replacing.
- **[Matrix.look_at](../src/math/matrix.blood)**: the baseline still called `Vector3.normalized_or_zero` twice and `Vector3.cross` twice per view. The hints removed those calls and exposed independent views to packed `vsqrtps` and `vdivps`. Even without loop vectorization, the hinted version approached C. The extra speedup over C in the table comes from the batched loop.
- **[Vector3.unproject](../src/math/vector3.blood)**: the baseline called `Matrix.then`, `transposed`, `inverse`, `transposed` with four distinct 64-byte stack destinations. The first hint set removed those boundaries but left `Matrix.multiply_value` inside the inverse. The second set exposed the whole chain. Packed execution got substantially faster **despite** stack traffic in the vectorized code. Keep the 6.2 cofactor order: deleting the two transposes changes far-plane rounding; see the [regression](../tests/math/vector3_tests.blood).

A separate six-round check inlined **only** `Matrix.transposed`. It removed the two transpose calls but left `then` and `inverse`. Unprojection went from 38.81 to 33.60 ns. Removing those call boundaries alone did not account for most of the gap.

## Trigonometry controls

For diagnosis only, the second comparison substituted system math calls in a disposable copy of the emitted LLVM IR, **not** in the port. The control was rebuilt from the same unmodified IR. This changes both the implementation and the calling convention. It does not establish bitwise equivalence or justify an FFI dependency.

| Follow-up build | `Quaternion.from_euler` | `Quaternion.slerp` |
|---|---:|---:|
| Unmodified Blood IR | 25.45 | 28.63 |
| Separate `sinf` and `cosf` instead of Blood sine/cosine | 12.83 | 14.50 |
| Double `acos` instead of Blood inverse cosine | 25.46 | 25.67 |
| Both substitutions | 12.85 | 13.25 |

- **[Euler conversion](../src/math/quaternion.blood)** calls Blood's sine and cosine separately for three half-angles. The helpers promote to double for internal arithmetic. Clang paired the original C calls into three `sincosf` calls. Compiling C with `-fno-builtin-sinf -fno-builtin-cosf` yielded six separate calls and increased time from 7.97 to 13.11 ns. Pairing explains part, but not all, of the difference. The pure Blood full-LTO build also improved this case, to 14.00 ns.
- **[Slerp](../src/math/quaternion.blood)** took the spherical branch for all 256 input pairs, flipping the target sign for 56. None used the close-rotation `nlerp` fallback. The timed path used one double-precision inverse cosine and two single-precision sine calls with **different** arguments. Replacing the two sines had the largest measured effect; combining sine and cosine would not apply here. The separate improvements are not additive.

## Repeating the investigation

1. Run `make bench RAYMATH=1 BACKEND=memory` for the normal twelve-round baseline. Keep the full program intact when profiling: a reduced benchmark can change how Blood partitions the code into LLVM modules.
2. In a scratch copy, add `@inline(always)` above `Vector3.cross`, `Vector3.normalized_or_zero`, `Vector4.dot`, `Vector4.length`, `Vector4.lerp`, `Matrix.then`, `Matrix.transposed` and `Matrix.inverse`. For the second set also annotate `Matrix.multiply_value` and `Vector4.length_squared`. Rebuild with `BLOOD_CPU=x86-64-v3 blood build benchmarks.raymath.main --release --opt 3 -o OUT`. The ten-hint build passed the 68 isolated release tests. These are groups of hints, not proof that each one is necessary.
3. For inspection, `blood build benchmarks.raymath.main --emit ir -o DIR` emits shards with a `MANIFEST.txt`. Compile with the listed flags, retaining symbol names; inspect the caller loops as well as helpers with `objdump -d`. For the full-LTO control, link the shards with `clang-22 -O3 -march=x86-64-v3 -ffp-contract=off -flto=full -fuse-ld=bfd -Wl,--gc-sections DIR/*.ll -lm -o OUT` (requires the LLVM linker plugin). For the vectorization controls use `-fno-vectorize` on direct C or on the hinted program's application shards, keeping SLP enabled.
4. In the trig control, replace only the calls in the shard containing the two quaternion methods. Leave the input generator, loops and timers alone. Compare the warmup and measured signatures with the baseline on **all** workloads before interpreting differences. All 146 signatures matched in every build in both six-round comparisons. The five measured Blood workloads reported zero allocations, heap bytes and buffer copies. This does not count stack memory traffic.

**Recommendation at the time:** first narrow the inline hints for the three matrix paths and retest both independent batches and dependent single calls. Check code size and other callers before adopting them. Treat the trig work separately: investigate pure Blood paired evaluation for Euler conversion, and the scalar sine path for slerp. Preserve the existing error tolerances and edge cases; these results are not a reason to enable fast math.

## Follow-up on matrix composition

The original five workloads did not include `Matrix.compose`. Its call to `Vector3.rotated_by_quaternion` survived optimization. The [current implementation](../src/math/vector3.blood) forces that helper inline. This is separate from the ten-hint experiment below. `Vector4.transformed` and `Quaternion.nlerp` are not forced inline. Use the [whole-suite comparison and one-hint experiment](../README.md#investigating-performance-regressions) to check unrelated callers as well as the target operation. Do not treat the historical timings here as the current baseline.

## Adopted optimizations

The first optimization pass used all ten hints above. Quaternion Euler conversion shared the squared half-angle between degree-17 sine and degree-18 cosine Taylor polynomials in double precision. Slerp used the same sine polynomial. Both paths fell back to Blood's standard trig outside ±`std.f32.HALF_PI`; there is no native trig adapter. The regression sweep compares 32,769 points within one f32 step of the standard functions, not a claim of bitwise equivalence.

Six alternating paired rounds with the original public Blood binary on the same machine, in ns/output:

| Operation | Before | After |
|---|---:|---:|
| From Euler | 25.50 | 18.74 |
| Inverse | 11.31 | 4.23 |
| Look-at | 28.32 | 3.85 |
| Unproject | 39.43 | 4.94 |
| Slerp | 28.78 | 21.31 |

All 146 workload signatures matched. The stripped benchmark executable changed from 420,976 to 412,784 bytes. These results do not measure single-call latency.

## Quaternion optimization

Six rounds on the same machine and settings, reversing the order of the six binaries on alternate rounds. **Before** is the optimized Blood binary from the previous section, not the initial port. Times are median ns/output for the original 256-input batches.

| Operation | Direct C | Adapter | Before | After |
|---|---:|---:|---:|---:|
| `Quaternion.from_euler` | 7.72 | 8.72 | 18.91 | 8.04 |
| `Quaternion.from_axis_angle` | 6.61 | 6.84 | 10.34 | 9.33 |
| `Quaternion.from_vectors` | 5.16 | 5.21 | 15.37 | 2.21 |
| `Quaternion.nlerp` | 2.37 | 2.50 | 2.61 | 1.72 |
| `Quaternion.slerp` | 14.65 | 14.64 | 21.24 | 9.31 |

All 146 warmup and measurement signatures matched across all builds. No allocations, heap bytes or buffer copies were recorded on these five Blood paths. The stripped benchmark grew by 4,096 bytes. These are throughputs, not individual-call latency estimates.

- [Rotation construction](../src/math/internal/polynomial.blood) evaluates three half-angles in parallel with Blood SIMD. The existing degree-17 sine and degree-18 cosine series share powers. A large or nonfinite half-angle sends the whole triple through standard trig. Axis-angle reuses the same kernel with one live lane.
- The direction rotation chooses the ordinary or perpendicular quaternion **before** a single normalization. Using `Vector4.length` directly in normalization removes an extra method boundary. The optimized direction loop now has packed square roots and divisions across independent inputs (`vsqrtps`, `vdivps`) instead of calls to `Vector4.length_squared`.
- For interpolation the baseline with paired sines and a specialized inverse cosine took **12.08 ns**. A half-angle variant of Eberly’s recurrence took **12.58 ns**. The paired polynomial method below took **9.31 ns**. It needs neither square root nor division on the spherical interpolation path. It does **not** replace SLERP with normalized linear interpolation.

### Spherical weights and coefficient derivation

Keep raymath 6.2’s sign correction and `c = abs(dot(a,b))`: return `a` for `c >= 1` and use normalized linear interpolation for `c > 0.95`. For `0 <= c <= 0.95`, let `θ = acos(c)`. Both `t = amount` and `t = 1 - amount` need the same two parameters:

```text
A = θ²                      B = θ / sin θ
sin(tθ) / sin θ = t B sinc(tθ),   sinc(y) = sin(y)/y,   sinc(0) = 1
```

The sinc series uses only even powers, so it takes `-t² A` directly. Evaluate `A` and `B` together in two `f64` lanes, then evaluate the two weights together using the same sinc kernel as rotation construction. Outside `[0,1]` use the original single-precision angle, sine and division: multiplying an angle error by unbounded `t` is unsafe for extrapolation.

The two polynomials are derived here, not coefficients taken from a paper. To reproduce `arc_parameters`, set `x = 1 - 2c` and `u = (1+x)/4 = sin²(θ/2)`. Then `A = 4 asin²(√u)` and `B = dA/dx`. In `f64`, generate the coefficients of `uⁿ`:

```text
a₀ = 0, a₁ = 4, aₙ₊₁ = aₙ · 2n² / ((n+1)(2n+1))   for n >= 1
b₀ = 1,         bₙ₊₁ = bₙ · (2n+2)/(2n+3)            for n >= 0
```

Accumulate terms 0 through 63 in the Chebyshev basis, **then** keep degrees 0 through 11. Start with `u⁰ = T₀`; multiply by `u` using `u Tⱼ = Tⱼ/4 + (Tⱼ₊₁ + T|ⱼ₋₁|)/8`. Convert back to powers of `x` using `T₀ = 1`, `T₁ = x`, `Tⱼ₊₁ = 2x Tⱼ - Tⱼ₋₁`. The first discarded coefficients are about `9.50e-11` and `3.86e-10`, respectively; these are **not** bounds on final quaternion error.

[Polynomial tests](../tests/math/internal/polynomial_tests.blood) sweep 32,769 angles in each active lane. [Interpolation tests](../tests/math/internal/interpolation_tests.blood) compare 257 × 129 cosine/time combinations against double-precision sine ratios, allowing one `f32` step per weight. [Quaternion tests](../tests/math/quaternion_tests.blood) check the sign, strict cutoff, extrapolation and nonfinite inputs separately. A separate local comparison with the pinned scalar C header used 262,144 normalized pairs, including cases at and just above `0.95` with both signs. The largest absolute component differences were `2.98e-7` for SLERP (random `t`, `1-t`, 0 and 1), `1.19e-7` for both Euler and axis-angle construction, and zero for direction rotations. These are observed differences, not a guarantee of exact rounding.

### Research and separate sampling experiments

- David Eberly, [A Fast and Accurate Algorithm for Computing SLERP](https://doi.org/10.1080/2151237X.2011.610255) (2011). Use the author’s [corrected analysis](https://www.geometrictools.com/Documentation/FastAndAccurateSlerp.pdf) (2018), especially equations 11 and 17, rather than the original error table. The experimental recurrence used `φ = θ/2`, `s = 2t` and ten terms after the constant in `sin(sφ)/sin(φ)`, divided by `2 cos(φ)`. This changes the parameter interval to `[0,2]`, so the paper’s balanced-error table for `[0,1]` does not apply to that experiment.
- Xin Li, [iSlerp: An Incremental Approach to Slerp](https://doi.org/10.1080/2151237X.2007.10129245) (2007), and Mark Leeney, [Fast quaternion slerp](https://doi.org/10.1080/00207160801923064) (2008). Their abstracts motivate a **fixed-step** experiment, not a replacement for random-access sampling. The recurrence below follows directly from the sine addition formula.
- Evandro Bernardes and Stéphane Viollet, [Quaternion to Euler angles conversion](https://doi.org/10.1371/journal.pone.0276302) (2022). This addresses the **opposite direction** to `from_euler`. Its general algorithm handles twelve sequences and chooses a convention at singularities. Raymath already converts directly for one sequence; the paper’s matrix-based baseline is not our baseline.
- Arseny Kapoulkine’s engineering articles [Approximating slerp](https://zeux.io/2015/07/23/approximating-slerp/) and [Optimizing slerp](https://zeux.io/2016/05/05/optimizing-slerp/) describe reparameterized NLERP and SIMD. The reported angular errors are useful for animation tradeoffs, not a reason to substitute an approximation with different accuracy requirements here.

In a separate disposable Blood package, use the same 256 quaternion pairs as `QuaternionSlerp`, with `t = j/256` for `j = 0..255`. Six pinned rounds, same warmup and call counts. These are **prototypes**, not public APIs or additional entries in the 146-function comparison.

| Access pattern | Direct loop | Alternative | ns/output |
|---|---:|---|---:|
| 256 pairs at one time | 10.06 | Wrap the loop in a borrowed-slice batch | 10.04 |
| 256 pairs at one time | 10.06 | Cache corrected endpoints, cosine, A and B before timing | 2.78 |
| 256 times on one pair | 10.13 | Prepare one arc per batch, including setup | 4.45 |
| 256 times on one pair | 10.13 | Fixed-step recurrence including setup | 1.44 |

For the last row, initialize the first two samples in double precision and use `q[j+1] = 2 cos(θ/256) q[j] - q[j-1]` in four `f64` lanes, rounding only outputs to `f32`. Cached results matched the scalar method exactly on this grid; the recurrence differed by up to `1.19e-7` per component. All pairs used the spherical branch. This does not establish a drift bound for longer runs. A batch wrapper alone did not improve throughput. Cached arcs are promising when endpoints repeat; fixed steps cannot handle arbitrary seeks or uneven key times.

### Public QuaternionArc

The [public extension](../src/math/quaternion_arc.blood) now shares the [private SLERP plan](../src/math/internal/interpolation.blood). It handles the constant and normalized-linear cases as well as the spherical branch, extrapolation and arbitrary seeks. The fixed-step recurrence and batch wrapper remain experiments. Inlining the sampler and ordinary `slerp` while keeping the extrapolation trig out of line improved both paths, so compare against the **new** direct loop rather than the earlier prototype baseline.

`make bench ARCS=1 BACKEND=memory` measures the public calls in a [separate suite](quaternion_arc.blood). Median ns/output over twelve rounds on the same machine:

| Workload | Direct C | Adapter | Blood |
|---|---:|---:|---:|
| 256 pairs at one time, ordinary SLERP | 14.58 | 14.79 | 8.42 |
| Same, cached before warmup | 14.56 | 14.71 | 2.55 |
| One pair at 256 times, ordinary SLERP | 6.39 | 15.09 | 3.89 |
| Same, including one preparation per batch | 6.39 | 15.15 | 3.81 |

Both C controls repeat the ordinary pinned `QuaternionSlerp` workload on each row. The Blood methods use the same pairs and times as their controls. Every pair takes the spherical branch, and output sampling rotates relative to the inputs. The runner verified all signatures and observed no Blood heap allocations or buffer copies. Caching helped most when revisiting many different pairs (3.30×). In a tight loop over one pair the compiler can already reuse invariant work; the two Blood paths were nearly tied.
