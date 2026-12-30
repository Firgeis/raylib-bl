# v1 API review after RC5

**Recommendation: freeze features, decide the headless callback contract, then cut RC6.** No correctness blocker surfaced on the pinned toolchain. This review compares [RC5](https://github.com/Firgeis/raylib-bl/tree/v1.0.0-rc.5) with [b4dee02](https://github.com/Firgeis/raylib-bl/tree/b4dee02038af5d1a3853754c797a4afb8fcf9ded) (through PR #15). It does not approve a stable tag.

## Decisions before the freeze

1. **Let `Framebuffer.draw` return the callback result.** The eight `Frame.with_*` scopes can now return a linear value, but `buffer.draw { frame => frame.capture()? }?` still fails with `expected (), found raylib.Image`. In a disposable copy, changing only [the signature](../src/framebuffer.blood) to `Framebuffer.draw<T: ?Discard>(mut buffer: Framebuffer, draw: |Frame| -> T fails E) -> T from { draw }` worked with the existing effects, failure propagation and cleanup. Both profiles returned `()`, an integer and an owned image. Drawing before a callback failure remained visible, the next frame worked and the compiler rejected a frame escaping the callback. If adopted, keep those regression cases, check callback inference in existing consumers, and update the API baseline and migration notes. This proposal is **not** in the reviewed API.
2. **Keep `InputReplay.next` distinct.** Its `bool` distinguishes consuming a sample from reaching the end. A failing callback still consumes the sample and restores live input. A result-bearing alternative could return `Option<T>` later without breaking that contract.
3. **Keep the named gradient and cylinder arguments; avoid a broad rename.** The strongest remaining candidates are `Scene3D.draw_billboard_pro` (adjacent size and origin, both `Vector2`) and `draw_capsule` / `draw_capsule_wires` (adjacent rings and slices, both `i32`). Consider named geometry if real callers confuse them. They are not correctness blockers. Do not rename the low-level positional calls after 1.0 without a major release.
4. **Freeze effects and exhaustive matches deliberately.** Adding `GpuCompute` to the two graphics bundles already affects helpers with hand-written service lists. Prefer narrow `needs` on reusable helpers. Future services can ship in a separate bundle. Treat new required effects, additional failure cases, incompatible enum variants and stricter limits as compatibility changes even when a function's name is unchanged.

## Public surface

`blood --json map --sig --docs 'raylib.*'` reported 1,026 declarations, none skipped. All 752 public functions had summaries. The inventory includes 86 structs (26 linear), 57 enums, 19 services and three bundles. Counts below group functions by source file, not receiver.

| Area | Functions | Contract to preserve |
|---|---:|---|
| Math and spatial helpers | 153 | 146 effect-free raymath mappings; distinguish radians from checked `Matrix.rotation` in degrees, and `normalized_or_zero` from optional `normalized`. |
| Images, fonts, text, pixels and colors | 138 | Separate CPU and device ownership. File read failures precede decode failures. Use `==` for service-free `Color` equality. |
| Drawing, frame lifecycle, cameras and collision | 126 | Restore targets, clips and views on failure. Empty clips skip the callback. The frame slot, not textures, excludes window mutations. |
| Window, diagnostics, input and replay | 113 | Missing data is not a transfer error. Preserve raw Linux paths, Win32 conversion errors, and the distinction between controller presence and mapping. |
| Meshes, materials, models and animation | 78 | Uploads that consume CPU owners clean up on failure. Materials borrow resources. Bounds and picking follow the applied pose. |
| Audio | 78 | CPU wave work requires no playback device. Voices borrow the device; aliases prevent source updates and closure. |
| Textures, targets, shaders and compute | 66 | Context version and compiled compute support are separate capabilities. Uniforms borrow programs. Binding scope cleanup does not roll back GPU writes. |

Compared with RC5, the [baseline](../api/raylib.txt) adds 23 functions, removes none and changes 16 signatures: eight scopes, four gradient calls and four cylinder calls. Both `Desktop` and `Headless` gain `GpuCompute`. The [migration guide](../README.md#upgrading-from-100-rc5-unreleased-changes) also covers the software gradient correction. The package version still identifies RC5; use a commit ID to identify this development snapshot.

## Verification and remaining work

- On Linux x86-64 with Blood 0.0.25 and raylib 6.2, the memory build passed development and release tests (826 each), strict lint, the renderer checks, 78 isolated math tests per profile, compiler rejections and 1,024 stress cycles. The API check matched 476 native imports. The patch check verified 60 patches and 150 hunks across the backend selections; this does not retest each upstream workaround.
- The [consumer check](../tools/consumers.blood) reproduced the reference postcard from the workspace archive and a locked local Git dependency in both profiles. A separate locked Git application used the fetched Makefile, a private X11 display, Mesa software OpenGL 4.3 and silent audio. It loaded a PNG, queried pointer input, drew a cube and a shader into a target, checked compute results and captured pixels, recovered from a failed drawing scope and reopened the window. Both profiles passed. Offline fetch preserved the lockfile and package cache.
- **Check the compiler in the application directory.** A local default of Blood 0.0.19 gave different borrow and visibility diagnostics. With 0.0.25 pinned in the application, direct target and font sampling compiled without wrapper changes and all 112 expected compiler rejections matched for the Git dependency as well as the workspace. The README window program built and the other 19 Blood fragments type-checked with their surrounding setup. These were review probes, not new CI jobs.
- Before tagging, rerun the [release checklist](releasing.md) on the actual versioned commit, including the archive preview and both platforms' CI. Keep Windows experimental. Mesa checks are not evidence of physical GPU driver coverage; exercise the drawing and compute paths on available hardware before widening support claims. This was a public contract review, not a line-by-line audit of every native dependency.
