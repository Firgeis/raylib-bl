This is a Blood package (`package.blood` + `.blood` files).
Run `blood guide` for syntax/laws, `blood guide std` for typed stdlib signatures, and `blood guide list` for all topics.
Run `blood check` and `blood test` after edits (both auto-sync disk).

## Versioning

- Version the wrapper independently according to the compatibility policy in `README.md`. Keep `raylib.VERSION` in sync with `package.blood`.
- Target one stable raylib release at a time. When upgrading, compare the pinned source against the new release, including transitive calls, backends and build flags. Re-audit affected types, effects, failures and ownership before updating the wrapper and its unit tests.
- Update the [pristine vendor snapshot](vendor/raylib/UPSTREAM.md), Makefile commit and digest, native version assertion, `raylib.UPSTREAM_VERSION` and compatibility documentation together. Leave the local upstream checkout untouched.
- Run `make check-api BACKEND=...` for release reviews (requires `nm`). Check the diff against `api/raylib.txt`, including public fields, defaults, enum variants, borrows, effects and failures. Only after reviewing compatibility, refresh intentional changes with `make update-api BACKEND=...`. Keep this check separate from unit tests.
- Run `make test-consumers` against a committed checkout to rehearse the memory backend from a source archive and a locked local Git dependency. It tests `HEAD`, not the working tree. Review the rendered postcard before any intentional change to `.github/framebuffer.sha256`; never regenerate it in CI.
- Verify both workspace and locked Git consumers before publishing. The latter must build with the fetched Makefile from outside the package cache. Do not commit native archives.
- Follow `docs/releasing.md`. Rehearse `make release-preview BACKEND=memory` on committed source. Keep source packaging and installation checks read-only. Only the isolated draft job may have `contents: write`; it must never check out or execute project code, overwrite a release or publish automatically.

## Backends

- On Linux use `BACKEND=x11` (default), `wayland`, `desktop` (both protocols) or `memory`. On experimental Windows use `win32` (default) or `memory`. The last `make native` selects the archive for direct Blood commands. Build configurations sequentially in a workspace.
- Windowed builds default to `OPENGL=3.3`. Use `OPENGL=4.3` for compute and `OPENGL_DEBUG=1` only with 4.3. Do not pass `OPENGL` to `memory`. Check both GLFW targets on isolated displays; a 3.3 build running on a newer context still lacks compute.
- Prefer an unmodified upstream call, then a checked adapter or isolated compatibility helper. Keep necessary internal fixes minimal, independent and scoped to the pinned version. Keep private helpers and grouped patches in `native/compat/6.2`. Apply patches only to disposable effective trees, never the checkout or `vendor/raylib`. List each patch under its narrowest applicable `FIXES_*` scope and use pristine hunk coordinates. No patch may require another to apply. Avoid upstream changes for wrapper policy or performance alone.
- Review affected callers and the retirement checks in `native/compat/6.2/README.md` before changing a patch or upgrading raylib. Keep its hunk inventory and fingerprints current, run `make check-patches` explicitly and retain the regression tests after removing a workaround.
- Keep headless rendering independent of GLFW, terminal input and screenshots. Check the framebuffer example's output with both display variables unset. Run drawing benchmarks only with a GLFW backend.
- Test clipboard, focus, monitor changes and fullscreen transitions on isolated displays only. Use a private runtime directory and session bus for a test compositor and an authenticated nested X server. Never replace the user’s clipboard or change their desktop settings in probes.
- Test hot-plugging, controller mappings and gesture timing with a process-local virtual controller and private display. Never inject events into the user’s session. Keep joystick presence distinct from mapping status, and don’t claim native touchscreen input or vibration for GLFW.

## Desktop input

- Keep drops byte-preserving and separate from opening files. Check the complete local URI list before delivering any paths. Exercise direct drops and border crossings on isolated displays only. Recheck `native/compat/6.2/patches/{wayland,win32,x11}/drop-transfer.patch` on upgrades, including libdecor crossings and strict Win32 UTF-16 conversion.
- Bind raylib’s recorder only during a synchronous capture. Unbind it and restore the frame counter before returning. Validate counts, event kinds, indices and spare parameters before replay. Keep window actions out of recordings and restore live input before `EndDrawing` checks F12, including on callback failure.

## Native adapters

- Keep geometry types, ownership, effects and failures in the public Blood API. Adapt the calling convention privately and call the pinned raylib implementation rather than duplicating its logic.
- For hot calls where raylib takes small records by value, benchmark scalar fields against borrowed records before choosing. Keep slices borrowed with checked counts. Use caller-owned storage for output buffers. For small `@repr(C)` results such as `Vector2`, also benchmark returning the record by value. Check the optimized caller and adapter for stores and reloads even when Blood reports zero copies. For a hot enum dispatch, measure inlining separately from ABI changes.
- For an incompatible private ABI change, use a new C symbol (for example, `_f32`) so a stale archive fails to link. Update `package.blood`, `src/services.blood`, the Blood call site, C implementation and any benchmark declarations and calls together. Test field order with distinct, asymmetric inputs.

## 3D scenes

- Keep explicit-viewport projection and movement in `CameraMath`, ray tests in `Collision`, and automatic desktop controls behind `Input` and `Timing`. `Scene3D` borrows a frame. Suspend the previous camera before changing views or targets and restore it on every exit, including failures. Clear depth before drawing a new scene.
- Generate `Mesh` data under the CPU allocation guard only. Never upload, log or call the renderer from a guard. Check subdivision products before calling `par_shapes` (16-bit indices and one-based bins). Recheck `native/compat/6.2/patches/all/{par-weld,defer-upload}.patch` for dense sphere welding and implicit uploads on upgrades.
- Keep `GpuMesh` tied to its `TextureDevice`. Release device buffers separately from guarded CPU arrays. Only expose a read-only view of the mirror; synchronize edits, drop invalid tangents and check picking after reupload. Software reads CPU geometry directly.
- Keep `Material` non-owning. Never call `UnloadMaterial` on borrowed maps or shaders. Restore scoped sampler units, array bindings and instance divisors after draws; verify ordinary drawing with the same mesh afterward. Check the separate-draw fallback on software. Recheck `native/compat/6.2/patches/{glfw/instances,all/mesh-export}.patch` for instance allocation failures and worst-case OBJ/C text widths on upgrades.
- Recheck `native/compat/6.2/ray_box.h` for parallel rays and box normals on upgrades. Verify depth ordering, clip and projection restoration on software and OpenGL. Keep raylib’s native file loaders disabled. Use Blood’s filesystem for OBJ, MTL and glTF sidecars, never a process-wide directory change. Parse only trusted glTF/GLB through guarded `cgltf`. Validate strides, ranges and index limits before reading geometry. Never retain parser pointers in a model.
- Keep `Model` the sole owner of each mesh. Parts refer to geometry and materials by slot. On a partial `take_model` failure, release only successful uploads before CPU cleanup. Share the same composed transform between rendering, bounds and picking. Test mirrored, double-sided, wireframe and subsequent ordinary draws on both renderers.
- Preserve glTF key times, rest geometry and inverse bind matrices. Validate joint order, hierarchy and rest data before sharing clips. Stage CPU skinning before publishing a pose to the renderer, bounds and picking. Recheck `native/compat/6.2/skinning.inc` and `native/compat/6.2/patches/all/interpolation.patch` for CPU-only skinning and sampler validation on upgrades.

## Images and native assets

- Identify asset formats from file contents and validate their structure before accepting them. Never rely on a filename extension as proof of format.
- Read regular files through `std.sys.Fs.read_regular_bounded` with an explicit byte limit before decoding, including companion files. Reuse `read_asset` for the common 256 MiB limit. For raw data, validate the layout and read only the requested range on the same descriptor.
- Keep `Image` and `ImageAnimation` linear. Never expose their raw records, copy a handle as an owner, or release a guarded image with plain `free` or an unguarded `UnloadImage`. Borrow source images, mutate only exclusive destinations and invalidate dependent mipmaps.
- Keep image data processing independent of the display. Use `std.sys.Fs` for files and require a live frame for default-font access and screen capture. Never jump across Blood, renderer calls or callbacks with an image allocation guard. See `native/images.h` and `native/image_module.c` before adding resource types.
- Keep textures, render targets and cubemaps linear and tied to `view TextureDevice`. Borrow the device itself, not a numeric field shared with other views. Keep `FrameSlot` separate so the normal frame loop works with live textures. Renew the slot before native window and input mutations that require exclusive access. Check both `blood check` and an actual build of Sprite Lab.
- Flush pending draws before changing sampler settings, pixels or lifetimes. Never expose a render attachment as an independent owner. Preserve top-left coordinates across uploads, target sampling and readback, and restore the parent target, camera and clip on every exit.
- Tie `Shader` to its `TextureDevice` and `Uniform` to its shader. Reflect active types and array bounds, reserve automatic locations, and reject the default shader fallback on link failure. Keep extra sampler textures borrowed across batch flushes; restore previous bindings, programs and blend modes on all exits. Verify the six blends on software and OpenGL separately; software does not execute GLSL.
- Keep compute programs and storage buffers linear and device-bound. Borrow writable images and buffers exclusively for each scope. Keep image units separate from buffer slots and distinguish binding indices from active resource counts. Flush before dispatch, order writes with barriers and restore bindings on failure too. Check `tests/renderer/compute.blood` and build `make rlgl-lab OPENGL=4.3` after compute changes.
- Keep `FontAtlas` CPU-only. Its borrowed image is separate from the tracked glyph group. `take_font` consumes both even on failure; `Font` borrows its texture device. Flush before releasing custom textures. Never free or reconfigure the shared default font through a handle.
- Bake only trusted TTF/OTF assets. Keep renderer calls outside the glyph allocation guard. Use the same layout for UTF-8 and scalar slices, restore line spacing after each call and test both paths with variable-width multiline labels.
- Keep C header names consistent across image, mesh and wave exports with `native/exports.h`. Encode before opening the destination. For floating-point text, use the thread-local C numeric locale, restore the caller’s locale on failure too, and compile the output under a decimal-comma locale when reviewing the exporters.

## Audio

- Keep `Waves` independent of `Playback`, `std.sys.Fs` and the graphics bundles. Load trusted assets through Blood's filesystem and retain a native copy of each streaming decoder's input until after decoder teardown.
- Keep `AudioDevice` and its dependent voices linear. `SoundAlias` must borrow the owning sound. Preserve the `mut` native write effect on `Sound.update` so an alias excludes sample changes even with deferred cleanup.
- Do not call Blood or the window diagnostic queue on the mixer thread. Keep processors native and allocation-free in the callback; detach before freeing any buffer. Check complete interleaved frames, numeric ranges and sub-buffer capacity before updating.
- Use `AudioDevice.open_silent()` for tests, never the user's sound device. Verify ordinary device opening only against an isolated audio server with a private null sink and no hardware monitors. No downloaded or bundled music is needed.

## Documentation

- Follow `blood guide naming`: reserve `to_*` for borrowed conversions returning owned values, `into_*` for consuming conversions and use action verbs for in-place edits. Keep migration notes for public renames and changes to accepted inputs or reported failures.
- Use Blood's `///` docstrings immediately above functions. Lead with a short summary, then document relevant behavior, ownership, effects and failure conditions.
- Reserve other code comments for bug workarounds and actionable `TODO` items.

## Testing

- Write development tools in Blood. Keep low-level OS calls in small C helpers and orchestration in Make. Avoid new interpreter dependencies; any shell fragments must be portable POSIX `sh`.
- Pin Blood in `workspace.blood`. On upgrades, update the Linux and Windows x86-64 archive checksums in `.github/actions/setup/action.yml`, check compiler diagnostics and API formatting, and verify fresh workspace and Git consumers with the same toolchain.
- Check `blood --version` from each consumer directory. A standalone Git consumer does not inherit the library workspace pin. Pin its manifest with `blood toolchain use` or export `BLOOD_TOOLCHAIN` for temporary checks.
- Keep CI read-only and separate from publication. Pin actions by commit and both Blood archives by SHA-256. Use one checkout per backend, keep the `CI passed` gate dependent on every required job and use `blood run tools.main -- lint` for strict linting.
- Skip builds only for changes confined to root Markdown files and `docs/`. Keep the push filter and PR diff in sync. PRs still need `CI passed`; manual runs and releases must always run the full suite. The compatibility inventory under `native/` is a checked input.
- Keep unit tests under `tests/`, mirroring paths under `src/`. For example, `src/input/keys.blood` maps to `tests/input/keys_tests.blood`.
- Keep each unit test small and focused on one runtime behavior the type and effect systems cannot guarantee.
- Run the release-mode asset stress test separately with `make stress BACKEND=memory` (or another backend). Keep it under `stress/`, outside the default build, unit tests, compiler checks and benchmarks. Use temporary sparse fixtures, a timeout and child-only resource limits.
- Keep compiler rejection checks separate in `tests/compiler/`. Run them explicitly with `make test-compiler`. Keep them out of `make`, `make test` and `blood test`.
- Run `make native` before the first direct Blood test.

## Benchmarking

- Keep performance measurements in `benchmarks/` and run them explicitly with `make bench` (headless collisions), `make bench SPLINES=1` (headless sampling), `make bench COLORS=1` (headless color operations) or `make bench DRAWING=1` (hidden desktop window). Keep them separate from the default build, unit tests and compiler checks.
- Compare optimized direct C, C adapter and public Blood calls against the same pinned archive with identical workloads. Validate results before interpreting timings and measure Blood allocations and buffer copies after warmup.
- Run `make bench RAYMATH=1 BACKEND=memory` for the complete math suite or `make bench ARCS=1 BACKEND=memory` for repeated interpolation. After any optimization compare **every** workload with `make bench-diff RAYMATH=1` (or the matching suite). Keep a known-good CSV outside the rolling `previous.csv`/`latest.csv` pair for longer investigations. Check signatures and counts before timings; investigate consistent regressions above both 10% and 0.25 ns/output. Keep timing advisory and out of CI.

### Inlining heuristic

- Optimize the caller–callee pair, not the shortest function. Look for repeated calls with shared inputs, constant or sparse arguments, temporary record results and pure arithmetic inside loops. Example: `Matrix.compose` rotates three sparse basis vectors by one quaternion. Exposing `Vector3.rotated_by_quaternion` lets LLVM share products and vectorize across matrices; forcing the already inlined caller did nothing.
- Inspect the full optimized caller. Blood can move definitions across LLVM shards after unrelated edits. Check for surviving calls, declarations without bodies, stack stores/reloads and lost packed arithmetic. A zero Blood copy count does not measure stack traffic. A static call site can be cold; do not infer its runtime frequency.
- Use `make bench-inlining RAYMATH=1 INLINE=list` to find candidates. Try one hint at a time in disposable source, measure all workloads in interleaved rounds and check code size and counters. Avoid forcing cold/error paths or duplicating large kernels without evidence. Separate batch throughput from latency; use a loop-vectorization control when attributing a gain. Adopt hints manually only after verification, and rerun the comparison after compiler or source layout changes.
