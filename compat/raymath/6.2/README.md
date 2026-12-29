# Raymath compatibility: raylib 6.2

This directory describes the upstream contract, not a second implementation. The [pure Blood math code](../../../src/math) and [tests](../../../tests/math) follow the [wrapper version](../../../README.md#compatibility). They remain in place when the raylib pin changes. The public namespace is `raylib`.

The implementation is an altered port of [raymath v2.0 from raylib 6.2](https://github.com/raysan5/raylib/blob/02566453880e06bec97f5b8160fa6fe1e98397ca/src/raymath.h), not the upstream source. Copyright (c) 2015-2026 Ramon Santamaria (@raysan5). See the [zlib/libpng notice](../../../THIRD-PARTY-NOTICES.md#raymath--zliblibpng).

Reviewed `src/raymath.h` SHA-256: `553b0709a3256c33fe3508035b8e9dac77546bea6a2afdca1ec3dc0fd68f4a79`

## Function index

[functions.txt](functions.txt) lists the 146 scalar `RMAPI` functions in header order. Each line contains the C name and the public Blood name without the `raylib.` prefix, separated by whitespace. The API checker and benchmark runner both read this file. Do not add Blood-only operations such as [QuaternionArc](../../../src/math/quaternion_arc.blood) or the optional C++ operators and SIMD API.

- `Vector3.to_floats` and `Matrix.to_floats` also cover the two array macros. Multi-output functions return a pair, `AxisAngle` or `Transform` rather than writing through pointers.
- The [shared types](../../../src/math/types.blood) are also used by native camera, mesh and shader APIs. Blood distinguishes `Vector4` and `Quaternion`. The checked `Vector3.normalized()` and degree-based `Matrix.rotation()` remain in [spatial.blood](../../../src/spatial.blood).
- Numerical compatibility does not require bit-identical arithmetic. The [SIMD polynomials](../../../src/math/internal/polynomial.blood) and [SLERP plan](../../../src/math/internal/interpolation.blood) implement the same rotation conventions. See the [accuracy measurements](../../../benchmarks/raymath-investigation.md#quaternion-optimization).

## Upgrading

1. Compare `git -C ../raylib diff OLD NEW -- src/raymath.h src/raylib.h`, not just the function list. Review constants, data layouts, formulas, precision, special cases and optional branches. Follow the [wrapper upgrade policy](../../../AGENTS.md#versioning).
2. Review affected callers and regression cases. Check matrix row and multiplication order, far-plane unprojection, XYZW order, shortest-arc correction, the strict `> 0.95` fallback and extrapolation. Change the implementation only where required by the reviewed behavior. Keep the independent math tests and extensions in their existing paths.
3. Move **only this compatibility directory** to the new release number. Update the source link, fingerprint (`git -C ../raylib show NEW:src/raymath.h | sha256sum`), mapping and third-party notice after review. Adjust the benchmark workloads for added or removed functions. Update links to this review.
4. Run `make test-raymath` without a native archive, then `make native BACKEND=memory`, `blood check`, `blood test`, `blood test --release` and `make check-api BACKEND=memory`. The API check verifies the pristine header and the public, effect-free mappings even when updating the declaration baseline. Compare numerical results separately with the pinned C implementation, including `make bench RAYMATH=1 BACKEND=memory` and `make bench ARCS=1 BACKEND=memory`.
