# v1 API freeze: RC6

**RC6 is the proposed v1 API.** The [RC5](https://github.com/Firgeis/raylib-bl/tree/v1.0.0-rc.5) review began at [b4dee02](https://github.com/Firgeis/raylib-bl/tree/b4dee02038af5d1a3853754c797a4afb8fcf9ded) and led to the changes below. No correctness blocker surfaced on the pinned toolchain. Keep further changes to fixes and release blockers; this review does not approve a stable tag.

## Freeze decisions

1. **Return callback results from [`Framebuffer.draw`](../src/framebuffer.blood).** As with the eight `Frame.with_*` scopes, a callback can return an owned image but not a borrow of the frame. Existing `()` callbacks need no changes. The [renderer checks](../tests/renderer/scopes.blood) cover scalar results, publication on failure and an owned capture on the next frame. The [compiler checks](../tests/compiler/rejected.blood.fail) reject an escaping frame.
2. **Keep `InputReplay.next` distinct.** Its `bool` distinguishes consuming a sample from reaching the end. A failing callback still consumes the sample and restores live input. A result-bearing alternative could return `Option<T>` later without breaking that contract.
3. **Name adjacent geometry arguments.** In addition to gradients and cylinders, RC6 groups the size, origin, up vector and rotation of `draw_billboard_pro` in `Billboard.Transform`. Both capsule draws take `Capsule.Dimensions` to distinguish rings from slices. [Pixel checks](../tests/renderer/geometry.blood) exercise off-center rotation and asymmetric tessellation on software and OpenGL.
4. **Freeze effects and exhaustive matches deliberately.** Adding `GpuCompute` to the two graphics bundles already affects helpers with hand-written service lists. Prefer narrow `needs` on reusable helpers. Future services can ship in a separate bundle. Treat new required effects, additional failure cases, incompatible enum variants and stricter limits as compatibility changes even when a function's name is unchanged.

## Public surface

`blood --json map --sig --docs 'raylib.*'` reported 1,028 declarations, none skipped. All 752 public functions had summaries. The inventory includes 88 structs (26 linear), 57 enums, 19 services and three bundles. Counts below group functions by source file, not receiver.

| Area | Functions | Contract to preserve |
|---|---:|---|
| Math and spatial helpers | 153 | 146 effect-free raymath mappings; distinguish radians from checked `Matrix.rotation` in degrees, and `normalized_or_zero` from optional `normalized`. |
| Images, fonts, text, pixels and colors | 138 | Separate CPU and device ownership. File read failures precede decode failures. Use `==` for service-free `Color` equality. |
| Drawing, frame lifecycle, cameras and collision | 126 | Restore targets, clips and views on failure. Empty clips skip the callback. The frame slot, not textures, excludes window mutations. |
| Window, diagnostics, input and replay | 113 | Missing data is not a transfer error. Preserve raw Linux paths, Win32 conversion errors, and the distinction between controller presence and mapping. |
| Meshes, materials, models and animation | 78 | Uploads that consume CPU owners clean up on failure. Materials borrow resources. Bounds and picking follow the applied pose. |
| Audio | 78 | CPU wave work requires no playback device. Voices borrow the device; aliases prevent source updates and closure. |
| Textures, targets, shaders and compute | 66 | Context version and compiled compute support are separate capabilities. Uniforms borrow programs. Binding scope cleanup does not roll back GPU writes. |

Compared with RC5, the [baseline](../api/raylib.txt) adds 23 functions, removes none and changes 20 signatures: eight frame scopes, `Framebuffer.draw`, four gradient calls, four cylinder calls, two capsule calls and `draw_billboard_pro`. Both `Desktop` and `Headless` gain `GpuCompute`. The [migration guide](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.6/README.md#upgrading-from-100-rc5) also covers the software gradient correction.

## Verification and remaining work

- On Linux x86-64 with Blood 0.0.25 and raylib 6.2, the memory build passed development and release tests (826 each), strict lint, the renderer checks, 78 isolated math tests per profile, 113 compiler rejections and 1,024 stress cycles. The API check matched 476 native imports. The patch check verified 60 patches and 150 hunks across the backend selections; this does not retest each upstream workaround.
- The [consumer check](../tools/consumers.blood) reproduced the reference postcard from the workspace archive and a locked local Git dependency in both profiles. A separate locked Git application used the fetched Makefile, a private X11 display, Mesa software OpenGL 4.3 and silent audio. It loaded a PNG, queried pointer input, drew a cube and a shader into a target, checked compute results and captured pixels, recovered from a failed drawing scope and reopened the window. Both profiles passed. Offline fetch preserved the lockfile and package cache.
- **Check the compiler in the application directory.** A local default of Blood 0.0.19 gave different borrow and visibility diagnostics. With 0.0.25 pinned in the application, direct target and font sampling compiled without wrapper changes and the Git dependency matched the workspace’s expected compiler rejections. The README window program built and the other 20 Blood fragments type-checked with their surrounding setup. These were review probes, not new CI jobs.
- Before tagging, rerun the [release checklist](releasing.md) on the actual versioned commit, including the archive preview and both platforms' CI. Keep Windows experimental. Mesa checks are not evidence of physical GPU driver coverage; exercise the drawing and compute paths on available hardware before widening support claims. This was a public contract review, not a line-by-line audit of every native dependency.
