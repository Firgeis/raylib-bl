# Changelog

## 1.0.0-rc.7 — release candidate

RC7 bundles [raylib **6.2**](vendor/raylib/UPSTREAM.md) and uses [Blood **0.0.30**](https://github.com/anomalyco/blood/releases/tag/v0.0.30). RC6 applications need no changes to raylib calls.

- **Installation:** The source archive and Git package include the original raylib sources and license. Remove `RAYLIB_REPO` from build commands. The build verifies the bundled files and applies the same [backend-specific patches](native/compat/6.2/README.md) to private copies. See the updated [third-party notices](THIRD-PARTY-NOTICES.md).
- **Upgrading:** Run `blood toolchain use 0.0.30` in your application workspace, verify `blood --version` and [rebuild the native archive](README.md#use-in-your-project) from RC7. Git consumers still need to run Make from the application directory.
- **Compatibility:** Only `raylib.VERSION` changes in the public API. Blood now prints the `raylib.` prefix on functions, services and layers in the [declaration baseline](api/raylib.txt).

## 1.0.0-rc.6 — release candidate

RC6 targets raylib **6.2** and Blood **0.0.25**. [Rebuild the native archive](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.6/README.md#use-in-your-project) from the same revision as the Blood package.

- **Breaking changes:** [drawing scopes](README.md#returning-values-from-drawing-scopes) now return callback results. `Frame.with_clip` returns `Option<T>` and skips empty clips. [`Framebuffer.draw`](README.md#render-without-a-display) can return an owned image and still publishes the frame if the callback fails.
- **Named geometry:** gradients take `ClipRect` or `GradientCorners`, cylinders take `Cylinder.Dimensions` or `Cylinder.Profile`, and capsules take `Capsule.Dimensions`. `draw_billboard_pro` takes `Billboard.Transform` after the tint. See the [RC5 migration guide](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.6/README.md#upgrading-from-100-rc5) for call-site changes and the `GpuCompute` effect added to `Desktop` and `Headless`.
- The software renderer now interpolates all four corners of a rectangle gradient.
- Windowed builds can opt into [OpenGL 4.3](README.md#opengl-43) with `OPENGL=4.3`. OpenGL 3.3 remains the default. The new [compute API](README.md#compute-shaders-and-storage-buffers) supports scoped storage buffers, image bindings, numeric uniforms and device-limit queries. Try the [rlgl ripple tank](README.md#rlgl-lab) with `make rlgl-lab OPENGL=4.3`.
- `Vector3.rotated_by_quaternion` now inlines into `Matrix.compose`. The [benchmark tools](README.md#investigating-performance-regressions) compare complete runs and test individual inline hints without changing the working tree.

## 1.0.0-rc.5 — release candidate

RC5 adds a [pure Blood port of raymath](README.md#raymath) for raylib **6.2** and Blood **0.0.25**. The [function index](compat/raymath/6.2/functions.txt) maps all 146 C functions to their Blood counterparts.

- Use `Vector2`, `Vector3`, `Vector4`, `Matrix`, `Quaternion` and scalar math without providing a service. Raymath angles are radians. The checked `Matrix.rotation` still takes degrees and `Vector3.normalized` still returns an option.
- Cache repeated SLERP between unit orientations with [QuaternionArc.between](README.md#repeated-quaternion-interpolation). This wrapper extension is not part of the upstream function index.
- Existing callers need no changes. `CameraMath` is no longer required for vector and matrix operations, `Model.bounds`, `Ray.hit_model` or the three model draw methods. [Rebuild the native archive](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.5/README.md#use-in-your-project) with the wrapper.
- `make test-raymath` runs the port in isolation without native libraries. `make check-api` checks the reviewed raymath header and function index against the pinned release.

## 1.0.0-rc.4 — release candidate

RC4 adds experimental [Windows support](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.4/README.md#windows-experimental) for `x86_64-pc-windows-msvc`. Use `win32` for a window or `memory` for headless rendering. Blood **0.0.25** and raylib **6.2** are unchanged. [Rebuild the native archive](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.4/README.md#use-in-your-project) from the same revision as the Blood package.

- **Breaking change:** add a `Window.Backend.Win32` arm to exhaustive matches on `Window.Backend`, even on Linux. The other public declarations are unchanged apart from `raylib.VERSION`.
- Windows file drops return drive-qualified UTF-8 paths with forward slashes. UNC paths are rejected. An unpaired UTF-16 surrogate rejects the entire drop with `Window.DropError.Transfer` rather than substituting U+FFFD.
- Windows controller mappings use `platform:Windows`. [Clipboard reads](README.md#windows-monitors-and-the-clipboard) reject invalid UTF-16 text with `Clipboard.Error.Transfer` and accept images only in the `PNG` format. After a timeout, the clipboard can remain busy until the owner responds.
- `make test-consumers` checks workspace and locked Git installations on Linux and Windows. Ordinary native Windows tests leave the clipboard alone. Run `make test-windows-clipboard ISOLATED_CLIPBOARD=1` only in an isolated session with clipboard sharing disabled.

## 1.0.0-rc.3 — release candidate

RC3 upgrades the toolchain from Blood 0.0.23 to [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25). Applications using the RC2 public API need no source changes.

- Run `blood toolchain use 0.0.25` in your application workspace and [rebuild the native archive](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.3/README.md#use-in-your-project) from the RC3 sources.
- Finish the current frame before resizing the window, switching display modes or consuming input. A private frame slot preserves this rule under the new compiler without a runtime frame counter. Textures can still stay live across frames.
- Only `raylib.VERSION` changes in the public API. The [raylib 6.2 source and compatibility patches](native/compat/6.2/README.md) are unchanged. RC3 targets x86-64 Linux with the [X11, Wayland, desktop and memory backends](README.md#backends).

## 1.0.0-rc.2 — release candidate

Code using the public RC1 API needs no changes. Only `raylib.VERSION` changes in the public API. The [declaration baseline](api/raylib.txt) also reflects how the new compiler prints generated `Eq` implementations. Rebuild the native archive from the same revision as the Blood package.

- Use Blood 0.0.23. The workspace now pins the compiler, and development builds no longer need `BLOOD_CPU=generic`. Blood now rejects cross-package reads of private fields such as `Image.raw`. If upgrading a Git consumer, run `blood pkg fetch` once to populate the new external package cache.
- The build keeps a pristine copy of raylib 6.2 and applies independent fixes to separate backend trees. It uses `sha256sum` from GNU coreutils to track the selected patches. The checkout and Git dependency cache stay untouched.
- Ray–box intersection, CPU animation, bitmap fonts, text measurement and several image, audio and window workarounds now live in private helpers. The native library remains a **modified** build, not stock raylib. See the [compatibility inventory](native/compat/6.2/README.md) and run `make check-patches` to verify it.
- The API and patch checks, stress test and benchmarks now run with Blood and small C launchers. Their Make targets are unchanged.
- The [release workflow](.github/workflows/release.yml) verifies the tagged source archive and the Git installation before preparing a draft. The RC2 source archive included the compatibility patches, not a copy of raylib or a compiled library.
- The ray–box benchmark uses oblique rays. Earlier parallel misses can trigger an invalid conversion in upstream 6.2, so do not compare those timings directly. Parallel and boundary cases remain covered by unit tests.

### Trying the candidate

- Target: **x86-64 Linux**, **Blood 0.0.23** and [raylib 6.2](https://github.com/raysan5/raylib/tree/02566453880e06bec97f5b8160fa6fe1e98397ca). The wrapper and raylib are versioned independently.
- Choose [X11, Wayland, both desktop protocols, or a software framebuffer](README.md#backends). X11 is the default. The desktop backends require OpenGL 3.3.
- Follow the [workspace or Git instructions](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.2/README.md#use-in-your-project). Git dependencies need an explicit native build.
- To check a source checkout without a display, run `make test BACKEND=memory`, `make test-compiler`, `make check-api BACKEND=memory` and `make stress BACKEND=memory` separately. The API check also uses `nm`.
- See the [compatibility policy](README.md#compatibility) and [third-party notices](THIRD-PARTY-NOTICES.md) before distributing an application. This is not the stable 1.0 release.

### Known limits

- Use trusted files. Per-file read limits do not bound total decoded memory or sandbox native decoders. Receiving a file drop does not open it. Saving a file does not guarantee atomic replacement.
- The memory backend has no window, desktop input or GLSL execution. On Wayland, the compositor controls placement and some window properties. GLFW does not provide gamepad vibration.
- [Input replay](README.md#recording-and-replay) reproduces sampled input, not application timing or text entry. A track is limited to 16,384 events.
- [Model loading](README.md#models) supports OBJ and a subset of glTF 2.0 / GLB. Skinning runs on the CPU, with one skin per model, up to 256 joints and four influences per vertex. Morph targets and compressed mesh data are not supported.

## 1.0.0-rc.1

The first local release candidate froze the public Blood API at 0.24.0, updated third-party notices and rehearsed workspace and locked Git installations.

## 0.24.0

- Renamed `Image.to_power_of_two` to `Image.pad_to_power_of_two` and `ModelAnimations.compatible` to `ModelAnimations.is_compatible`. [Migration guide](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.6/README.md#upgrading-from-0230).
- Preserved mipmaps when no padding is needed. Posing a static model now reports `NoSkeleton` with either embedded or external clips.
- Aligned identifier rules across image, mesh and wave header exports. Wave headers use a decimal point even under a decimal-comma locale.
- Added a separate resource-limited asset loading and recovery stress test.

## 0.23.0

- Bounded regular-file reads before decoding and changed raw image loading to read only the requested range. Oversized files may now fail with `std.sys.IoError`. [Migration guide](https://github.com/Firgeis/raylib-bl/blob/v1.0.0-rc.6/README.md#upgrading-from-0220).
- Added a public API baseline and support for building the native archive outside the Git dependency cache.

## 0.22.0

- Added input recording, checked automation files and frame-by-frame replay with scoped restoration of live input.

## 0.21.0

- Added file drops on X11 and Wayland with owned Linux paths, including non-UTF-8 names.
