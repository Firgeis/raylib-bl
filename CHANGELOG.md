# Changelog

## Unreleased

- Added experimental [Windows support](README.md#windows-experimental) for `x86_64-pc-windows-msvc`, with `win32` and `memory` backends.
- Added `Window.Backend.Win32`. An exhaustive `match` on `Window.Backend` needs a new arm.
- Windows file drops now fail with `Window.DropError.Transfer` instead of silently replacing unpaired UTF-16 surrogates with U+FFFD.

## 1.0.0-rc.3 — release candidate

- Use [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) for both the bindings and your application. Run `blood toolchain use 0.0.25` in your application workspace. The [raylib 6.2 source and compatibility patches](native/compat/6.2/README.md) are unchanged.
- The compiler now checks which fields a `mut` call actually writes. Window and input changes still require finishing the current frame first, even when all the state changes happen in native code. Textures can still stay live across frames.
- RC2 applications need no wrapper API changes. The [declaration baseline](api/raylib.txt) records the private frame slot that replaces the unused counters.
RC3 upgrades the toolchain from Blood 0.0.23 to [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25). Applications using the RC2 public API need no source changes.

- Run `blood toolchain use 0.0.25` in your application workspace and [rebuild the native archive](README.md#use-in-your-project) from the RC3 sources.
- Finish the current frame before resizing the window, switching display modes or consuming input. A private frame slot preserves this rule under the new compiler without a runtime frame counter. Textures can still stay live across frames.
- Only `raylib.VERSION` changes in the public API. The [raylib 6.2 source and compatibility patches](native/compat/6.2/README.md) are unchanged. RC3 targets x86-64 Linux with the [X11, Wayland, desktop and memory backends](README.md#backends).

## 1.0.0-rc.2 — release candidate

Code using the public RC1 API needs no changes. Only `raylib.VERSION` changes in the public API. The [declaration baseline](api/raylib.txt) also reflects how the new compiler prints generated `Eq` implementations. Rebuild the native archive from the same revision as the Blood package.

- Use Blood 0.0.23. The workspace now pins the compiler, and development builds no longer need `BLOOD_CPU=generic`. Blood now rejects cross-package reads of private fields such as `Image.raw`. If upgrading a Git consumer, run `blood pkg fetch` once to populate the new external package cache.
- The build keeps a pristine copy of raylib 6.2 and applies independent fixes to separate backend trees. It uses `sha256sum` from GNU coreutils to track the selected patches. The checkout and Git dependency cache stay untouched.
- Ray–box intersection, CPU animation, bitmap fonts, text measurement and several image, audio and window workarounds now live in private helpers. The native library remains a **modified** build, not stock raylib. See the [compatibility inventory](native/compat/6.2/README.md) and run `make check-patches` to verify it.
- The API and patch checks, stress test and benchmarks now run with Blood and small C launchers. Their Make targets are unchanged.
- The [release workflow](.github/workflows/release.yml) verifies the tagged source archive and the Git installation before preparing a draft. The source archive includes the compatibility patches, not a copy of raylib or a compiled library.
- The ray–box benchmark uses oblique rays. Earlier parallel misses can trigger an invalid conversion in upstream 6.2, so do not compare those timings directly. Parallel and boundary cases remain covered by unit tests.

### Trying the candidate

- Target: **x86-64 Linux**, **Blood 0.0.23** and [raylib 6.2](https://github.com/raysan5/raylib/tree/02566453880e06bec97f5b8160fa6fe1e98397ca). The wrapper and raylib are versioned independently.
- Choose [X11, Wayland, both desktop protocols, or a software framebuffer](README.md#backends). X11 is the default. The desktop backends require OpenGL 3.3.
- Follow the [workspace or Git instructions](README.md#use-in-your-project). Git dependencies need an explicit native build.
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

- Renamed `Image.to_power_of_two` to `Image.pad_to_power_of_two` and `ModelAnimations.compatible` to `ModelAnimations.is_compatible`. [Migration guide](README.md#upgrading-from-0230).
- Preserved mipmaps when no padding is needed. Posing a static model now reports `NoSkeleton` with either embedded or external clips.
- Aligned identifier rules across image, mesh and wave header exports. Wave headers use a decimal point even under a decimal-comma locale.
- Added a separate resource-limited asset loading and recovery stress test.

## 0.23.0

- Bounded regular-file reads before decoding and changed raw image loading to read only the requested range. Oversized files may now fail with `std.sys.IoError`. [Migration guide](README.md#upgrading-from-0220).
- Added a public API baseline and support for building the native archive outside the Git dependency cache.

## 0.22.0

- Added input recording, checked automation files and frame-by-frame replay with scoped restoration of live input.

## 0.21.0

- Added file drops on X11 and Wayland with owned Linux paths, including non-UTF-8 names.
