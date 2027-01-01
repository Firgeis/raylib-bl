# raylib 6.2 compatibility

Pin: `02566453880e06bec97f5b8160fa6fe1e98397ca` ([source](https://github.com/raysan5/raylib/tree/02566453880e06bec97f5b8160fa6fe1e98397ca/src)). The [build](../../../Makefile) verifies the [pristine sources and license](../../../vendor/raylib/UPSTREAM.md) before reusing any cached build. It copies `vendor/raylib/src` into a staging directory, applies the selected patches there and replaces `.native/effective/<backend>` only after success. Generated Wayland headers and objects live under `.native/build/<backend>` with separate `gl3.3`, `gl4.3` and `gl4.3-debug` directories for GLFW. The last `make native` selects the shared link target; build backends sequentially.

Prefer a direct upstream call. Validate or compose public operations before writing a replacement. Keep a private helper here if the defect is avoidable at the adapter boundary. Patch a private build copy only when the failure occurs inside raylib, a callback needs a hook, or avoiding a small fix would require copying a larger implementation. No performance-only changes to raylib. This is **not** a switchable safety profile or a build against an arbitrary system raylib.

### Selection and review

- `all` is common. `memory` adds software-only fixes. Window builds add `glfw` and their protocol directory (`x11`, `wayland` or `win32`); combined Linux builds include X11 and Wayland, plus `desktop` for dual-protocol fixes. `FIXES_*` in the Makefile lists the files explicitly. The `.series` stamp records the pin, vendor digest and ordered names and full hashes. Changing, adding or removing a selected patch regenerates the copy from scratch. Never edit a generated tree.
- Both GLFW targets use the same patches. In 6.2, `GRAPHICS_API_OPENGL_43` also enables the 3.3 code in `rlgl.h`, but `rlGetVersion()` selects a 4.3 core context in `rcore_desktop_glfw.c`. Recheck both targets, the GLAD `GL_VERSION_4_3` flag and default GLSL 330 stages on upgrade. Exercise `make test-renderer` on isolated displays.
- The 4.3 build uses `rlLoadShaderProgramCompute`, `rlComputeShaderDispatch`, shader buffers and `rlBindImageTexture`. On upgrade recheck stage ownership, clearing a NULL upload, indexed and generic binding side effects, the absence of automatic barriers, level-zero image access and the sized R8, RG8, RGBA8, R16F, R32F, RGBA16F and RGBA32F mappings in [compute.inc](../../compute.inc). Verify the distinction between binding indices and per-stage limits, uniform uploads without graphics location tables and regeneration of mipmaps only for writable images. Recheck the 3.3 stubs even on newer contexts. The optional 4.3 debug build must still use synchronous messages.
- Run `make check-patches` (Blood, Git and tar). It checks the pin, selection, ordering, fingerprints, helper inventory and hunk coverage. It checks each patch alone on a fresh archive and compares the touched files after forward and reverse application for each backend. This checks **application independence**, not whether it is safe to remove a patch without its callers. It does not use `.native` or run the retirement tests.
- Hunk keys are unique source basenames and comma-separated **pristine** starts from `@@ -…`. `fix` is a defect in the pinned code; `contract` is a wrapper requirement. `patch` corrects internal behavior, `hook` connects an internal path to wrapper policy or state. An ID such as RL-43 is a local reference, not a claim of an upstream ticket. Some defects are identified by inspection; retirement checks are acceptance criteria, not test results.
- On upgrade, compare the exact pin, flags, callees and bundled dependencies. Remove the workaround **and its hook or call site** in a disposable build. Run the named checks on the affected backends against the old wrapper and candidate. Keep the regression tests. Update the Makefile and this inventory only after review, including the first 12 hex digits of `sha256sum` for each changed patch. Use private displays, a virtual controller and silent audio. Isolate failure injection, bounds checking and timeout probes in separate processes.

### Private helpers

These are modified adaptations, not new raylib APIs. See [notices](../../../THIRD-PARTY-NOTICES.md). Removing one should not require changing the public Blood API. Keep ownership checks, format validation and device boundaries even when the upstream routine improves.

| Helper | Boundary and reason | Before removal |
|---|---|---|
| [ray_box.h](ray_box.h) | All, RL-43. A parallel miss can reach an invalid normal cast before the adapter sees the result. The C symbol is upstream. | Compare outside, face, edge, corner, inside and distance-zero rays under a cast checker. Use the same oblique inputs in all three benchmarks; never time undefined behavior. |
| [alpha.h](alpha.h) | All, RL-18. Encode 5551/4444 replacements once with `SetPixelColor`; use `ImageAlphaClear` for other formats. | Compare unequal channels, alpha 127/128 and threshold boundaries. |
| [bitmap.inc](bitmap.inc) | All, RL-28. Bound XNA glyph scanning under the CPU allocation guard. No window, fallback font or upload. | Test empty/truncated grids, edge cells, 256/257 glyphs, independent atlas ownership and deferred upload. |
| [text.inc](text.inc) | All, RL-01/RL-31. UTF-8 and codepoints share scaled per-line advances. CPU measurement never writes draw spacing; `image_module.c` redirects the two measurements inside `ImageTextEx`. | Compare multiline widths, line spacing, empty inputs and CPU pixels before and after upload. Remove the redirection together. |
| [skinning.inc](skinning.inc) | All. The upstream vertex updater reads materials, shares scratch and writes VBOs. Only stage validated meshes here, using raymath and one inverse transpose per joint. | Check CPU-only, concurrent and uploaded poses, nonuniform normals, rejected transforms, bounds/picking, reupload, allocations and cost. |
| [wave.inc](wave.inc) | All, AU-08. Use the same bundled WAV writer in memory, check full writes and finalization; the configured allocator matches `rlb_wave_take`. | Fail initialization, writing and finalization; compare RIFF payload and odd-sized padding. Keep AU-12's thread-local locale in [exports.h](../../exports.h) until float headers compile under both decimal separators. |
| [cursor.inc](cursor.inc) | GLFW, RL-08/RL-10. Cache standard cursors per GLFW lifetime; synchronize relative locks without unsupported warps. | Test cycling, create failure, close/reopen, focus loss and missing lock protocols; clear cached pointers on termination. |
| [cubemap.h](cubemap.h) | GLFW, RL-26. Pack the validated single-level tiles for `rlLoadTextureCubemap` without blending onto magenta. | Verify all six faces in each layout, transparent pixels, staging failure and device cleanup. |
| [instances.inc](instances.inc) | GLFW. `DrawMeshInstanced` is still the upstream draw; catch failures and clear divisors while its VAO is bound. | Remove with `glfw/instances.patch`. Inject CPU and VBO failures and alternate ordinary and instanced draws on the same mesh. |
| [readback.inc](readback.inc) | Memory, SW-09. `glGetTexImage` is a stub. Borrow checked level zero only until the guarded copy, never free the renderer's pixels. | Compare asymmetric rows, partial updates and target orientation. Check the returned image survives closing the texture. |

### Internal changes

The tables below cover every selected hunk. Each patch is authored against pristine source, not another workaround. Platform callbacks update the adapter's mapped flags, including replay snapshots; the sampler hook reads the adapter's scope flag. Wayland MIME state remains tied to each native offer, and valid audio frame counts to each native buffer under the mixer lock. Neither can safely be inferred from the public result.

## [all/audio-buffer.patch](patches/all/audio-buffer.patch) `2c51a47854ab`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:584,595,607 | all | fix | patch | AU-09: size the PCM allocation safely; release acquired storage and the converter in reverse order. | Fail each stage independently. No partial buffer in the mixer list; retry succeeds. |
| raudio.c:963,969 | all | fix | patch | AU-09: reject zero conversion counts, release failed buffers and use actual converted length. | Fail size query or conversion and test a shorter conversion. No ghost voice, padding or leak. |

## [all/audio-device.patch](patches/all/audio-device.patch) `63879b16b4b6`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:469 | all | contract | hook | Select only the null backend for `open_silent`, PulseAudio/ALSA for ordinary opens. Keep this policy out of general mixer fixes. | Verify no physical backend probe on silent open and no silent fallback when real output fails. |

## [all/audio-playback.patch](patches/all/audio-playback.patch) `a75cd18a0360`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:667,1883 | all | fix | patch | AU-03: reset residual samples and converter state on play and seek, including the ring cursor on seek. | Play, seek and replay a distinctive first frame after resampling; no samples from the old position. |
| raudio.c:2713 | all | fix | patch | AU-01: stopping a paused voice must also clear playback and rewind. | Pause, stop, resume and replay sounds, streams and music; verify position and playing state. |

## [all/audio-start.patch](patches/all/audio-start.patch) `10a7054c6ed0`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:514 | all | fix | patch | AU-09: release the initialized mutex on failed device start. | Inject startup failure and reopen with a null mixer; no leaked context or lock. |
| raudio.c:2273,2326 | all | fix | patch | AU-10: handle failed stream and mixer processor registration without holding the lock. | Fail mono and peak attachment separately. Report failure, then attach, detach and close. |

## [all/defer-upload.patch](patches/all/defer-upload.patch) `198e90d667f2`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rmodels.c:1277 | all | contract | hook | Suppress implicit `UploadMesh` inside guarded CPU generation only. Device work cannot run inside the allocation guard. | Generate all mesh kinds without a window, verify no renderer calls, then upload and detach on each renderer. |

## [all/gif.patch](patches/all/gif.patch) `1507f0bcfd8e`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| stb_image.h:6957 | all | fix | patch | STBI-02: null the freed GIF delay array on partial failure. | Fail frame growth after delays exist; reject once without double-free and decode again. |
| stb_image.h:7021 | all | fix | patch | STBI-01: GIF disposal 3 must reference a previous frame within the allocation. | Decode a multi-frame restore-previous GIF; compare restored pixels under a bounds checker. |

## [all/glyph-atlas.patch](patches/all/glyph-atlas.patch) `0a7b67be6dac`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtext.c:768,775 | all | fix | patch | RL-29: release replaced blank glyph pixels and threshold the replacement's actual dimensions. | Bake a space with a nonempty source bitmap and different advance in bitmap mode without leaks or overruns. |
| rtext.c:835,855,872 | all | fix | patch | RL-30: size basic atlas rows by actual glyphs and permit exact fits including padding. | Check tall accents, SDF padding, one wide glyph and exact-width rows; all glyph rectangles stay inside. |

## [all/half-float.patch](patches/all/half-float.patch) `ffe10f48e188`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:5786 | all | fix | patch | RL-14: invalid shifts in `HalfToFloat`. An adapter for `GetPixelColor` alone misses image conversion, extraction and alpha operations. | Exercise signed zero, powers of two and subnormals under a shift sanitizer through both pixels and images. |

## [all/image-blit.patch](patches/all/image-blit.patch) `6f93f5624a2c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:4328 | all | fix | patch | RL-21: reject empty clipped blits before pointer math and release temporary resized sources. Glyph blits also enter here. | Fully offscreen blits on every side with and without scaling; no writes or leaked temporary images. |
| rtextures.c:4334 | all | fix | patch | RL-22: opaque nonwhite tint must not take the untinted row-copy path for RGB sources. This decision follows internal clipping and resampling. | Compare a colored blit and white fast path for RGB, packed and gray sources, including indirect calls. |

## [all/image-lines.patch](patches/all/image-lines.patch) `ce8325267db5`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:3557,3564,3573 | all | fix | patch | RL-19: keep signed slopes and wide accumulators defined in `ImageDrawLine`, including thick lines and triangle outlines. | Draw steep negative slopes both ways and long lines under an arithmetic sanitizer. |
| rtextures.c:3765 | all | fix | patch | RL-20: skip zero-area gradients before dividing. Only the internal rasterizer knows the rounded, clipped barycentric denominator. | Collinear and coincident triangles leave pixels alone; thin valid triangles still draw. |

## [all/interpolation.patch](patches/all/interpolation.patch) `92073e5897ca`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| cgltf.h:6047 | all | contract | hook | Reject unknown interpolation while parsing. Once mapped to linear, the original value is lost. | Reject an invalid token; accept omitted interpolation, STEP, LINEAR and CUBICSPLINE in both JSON and GLB. |

## [all/mesh-export.patch](patches/all/mesh-export.patch) `c9a869229a09`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rmodels.c:1973 | all | fix | patch | Bound OBJ text allocation by worst-case finite coordinates and triangle indices rather than a typical mesh. | Export large signed finite coordinates and many faces. Check all records under a bounds checker and inject allocation failure. |
| rmodels.c:2067 | all | fix | patch | Size C header storage from optional vertex arrays and indices instead of a fixed 64 MiB. | Generate a header beyond the old limit including tangents and large values. Check array lengths, compile and verify no overrun. |

## [all/mesh-vbo.patch](patches/all/mesh-vbo.patch) `f6785d228ae1`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rmodels.c:1285 | all | fix | patch | Return on failed VBO table allocation before writing element zero. The adapter reads the null sentinel. | Fail allocation during explicit upload; no device writes or double release; retry with fresh geometry. |

## [all/miniaudio-u8.patch](patches/all/miniaudio-u8.patch) `49185a8449c1`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| miniaudio.h:45300,46408 | all | fix | patch | MA-01: align the reference u8 ↔ float conversions with the 128 midpoint used by raylib. | Verify zero maps to 128 both ways through wave conversion and the mixer, including endpoints and any enabled SIMD paths. |

## [all/mixer.patch](patches/all/mixer.patch) `72354c6b76d5`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:2396 | all | fix | patch | AU-02: static voices have no second half; odd final frames must not address a third slot. | Play one- and three-frame sounds and an alias under a bounds checker; verify final samples in the silent mix. |
| raudio.c:2503,2533,2595 | all | fix | patch | AU-05: stop converter loops with no input or output progress and break on zero mixed frames. | Stall both conversion paths and the mixer separately. Return before timeout; next voice still advances. |

## [all/music-position.patch](patches/all/music-position.patch) `48d03f5343cf`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:364,2047,2107,2750 | all | fix | hook | AU-07: account for valid frames per half, exclude padding and handle wrapped loop counters while locked. | Check a short final half, a loop shorter than the buffer and positions before and after a wrap or seek. |

## [all/music-refill.patch](patches/all/music-refill.patch) `a6a433831493`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:1893,1905 | all | fix | hook | AU-10: check playback under the mutex and retain old scratch on failed growth. Report failure before returning unlocked. | Race stop with update and force refill allocation failure. Close or retry without deadlock or lost storage. |
| raudio.c:1937,1948,1959,1973,1986,2016 | all | fix | hook | AU-05: bound zero-progress retries in both WAV paths, Vorbis, MP3 and FLAC. Propagate decode failure and unlock. | Force a stall across rewind in each path under a timeout; distinguish valid short looping input and verify recovery. |

## [all/music-seek.patch](patches/all/music-seek.patch) `4832fc1f7177`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:1858,1877 | all | fix | hook | AU-06: check each decoder seek and request sample-accurate Vorbis seeking. `rlb_stream_error` carries the result. | Fail WAV, Ogg, MP3 and FLAC seeks; no false success. Verify a non-page-aligned Vorbis sample. |

## [all/music-stream.patch](patches/all/music-stream.patch) `7136ec180094`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:1551,1603,1616 | all | fix | patch | Handle null WAV and MP3 contexts and avoid calling uninit on a failed MP3 decoder. | Fail both context allocations and MP3 initialization independently; no double cleanup. |
| raudio.c:1558,1654 | all | fix | patch | AU-04: WAV refill emits s16 or f32 and FLAC emits s16 regardless of source width. | Stream 8/16/24/32-bit fixtures and compare buffer bounds and decoded sample values. |

## [all/n-patch.patch](patches/all/n-patch.patch) `cb845a9acb20`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:4996,5042 | all | fix | patch | RL-27: keep horizontal three-patch height positive and reverse vertical borders on flipped sources. UV borders and destination borders are derived at different stages; changing the input alone changes both. | Compare asymmetric three- and nine-patches from ordinary textures and render targets on both renderers. |

## [all/par-thread.patch](patches/all/par-thread.patch) `6e353cb23f4d`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| par_shapes.h:223 | all | contract | hook | RL-44: isolate sphere epsilon per thread. The separate hemisphere reset in `mesh_module.c` addresses call order. | Generate dense hemispheres alone, after spheres and concurrently. Face count must be stable without shared writes. |
| par_shapes.h:1578 | all | contract | hook | Keep sort context private to concurrent CPU mesh generators. | Interleave different point grids under a race detector and compare serial topology. |

## [all/par-weld.patch](patches/all/par-weld.patch) `bf50c0d2dc5c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| par_shapes.h:322 | all | fix | patch | PS-02: allocate normals after welding so the clone never reads uninitialized values. | Check dense welded normals under a memory checker, including partial allocation cleanup. |
| par_shapes.h:1715 | all | fix | patch | PS-01: prevent forward references to compact indices not assigned yet. | Weld dense spheres near the supported index limit; verify every index and attribute under a bounds checker. |

## [all/pcm-padding.patch](patches/all/pcm-padding.patch) `4a1e63ace427`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:2467,2764 | all | fix | patch | MA-01: pad unsigned 8-bit silence with 128 during read and refill, other sample types with zero. | Compare silent tail and underrun PCM at 8, 16 and 32 bits. |

## [all/resize-nearest.patch](patches/all/resize-nearest.patch) `024dd6216590`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:1793 | all | fix | patch | RL-17: clamp biased fixed-point indices in `ImageResizeNN`, also called indirectly by text rendering. | Upscale narrow rows past the rounding boundary under a bounds checker; verify last texel and scaled text. |

## [all/screen-readback.patch](patches/all/screen-readback.patch) `5ee82adbc812`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlgl.h:3795 | all | fix | patch | RL-25: fail before screen readback writes through a null destination, including software `glReadPixels`. | Fail readback allocation, then capture a known frame on both renderers. |

## [all/stbi-thread.patch](patches/all/stbi-thread.patch) `10af03e5d198`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:138 | all | contract | hook | Allow stb_image thread-local decoder state for independent CPU image calls. | Concurrent successful and failed decodes must not share errors or race on decoder globals. |

## [all/text-raster.patch](patches/all/text-raster.patch) `052aff678cb9`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rtextures.c:1566 | all | fix | patch | RL-32: make CPU text line pitch match the measured base-size-plus-two layout. | Render multiple lines into an exactly sized image; last baseline and bottom pixels remain visible. |

## [all/wave-memory.patch](patches/all/wave-memory.patch) `3429384c3251`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| raudio.c:827,850 | all | fix | patch | AU-11: require full WAV and Vorbis sample reads before publishing an allocated wave. | Force short reads and null output allocation for both decoders; reject partial PCM without leaking. |
| raudio.c:1142 | all | fix | patch | AU-11: check the text buffer before `ExportWaveAsCode` formats output. Locale scoping is separate adapter policy. | Fail header allocation; check status, restored locale, cleanup and a compilable retry. |
| raudio.c:1261,1309,1325 | all | fix | patch | AU-11: handle allocation failures in `WaveFormat`, `WaveCrop` and `LoadWaveSamples`. | Fail each allocation; no dereference, original wave unchanged, subsequent export works. |

## [desktop/window-scale.patch](patches/desktop/window-scale.patch) `95a5f5b403c8`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:1543 | dual | fix | hook | RL-06: select `GLFW_SCALE_FRAMEBUFFER` by runtime protocol before creating a non-HiDPI window. | At scale 2 compare native Wayland and desktop logical/framebuffer sizes; X11 unchanged. |
| rcore_desktop_glfw.c:2029 | dual | fix | patch | Use runtime platform in `WindowPosCallback`; X11 mouse scaling must survive a change of monitor. | Move between different DPI outputs and check the logical pointer location in both protocol paths. |

## [glfw/cursor-allocation.patch](patches/glfw/cursor-allocation.patch) `feb1af530834`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| input.c:890 | GLFW | fix | patch | GLFW-03: `glfwCreateStandardCursor` dereferences a failed allocation. | Fail the cursor allocation, preserve the previous cursor and retry. |

## [glfw/gamepad.patch](patches/glfw/gamepad.patch) `fe1faf4a8f5d`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:1344 | GLFW | fix | hook | RL-38: handle a disconnect during `glfwGetGamepadState`; publish successful mapping only for live devices. | Disconnect mid-poll. No ready flag, stale axes or mapped state on the abandoned slot. |
| rcore_desktop_glfw.c:1871 | GLFW | contract | hook | Initialize trigger rest, mapping and nullable device name before the first poll. | Attach before open with a missing name, then check trigger rest and mapping before and after polling. |
| rcore_desktop_glfw.c:2234 | GLFW | fix | hook | RL-38: clear current and previous slot state on disconnect and handle missing names on reconnect. | Reuse a held controller's slot. No phantom release, inherited axis or mapping. |

## [glfw/gestures.patch](patches/glfw/gestures.patch) `e7100cc4644d`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:2149 | GLFW | fix | hook | RL-39: one contact across mouse buttons; use transition state, not the previous poll. | Same-poll down/up ends contact; releasing one of two buttons does not end a drag. |
| rcore_desktop_glfw.c:2162,2184 | GLFW | fix | hook | RL-40: use consistent pointer coordinates for gestures and ignore hover motion without contact. | Drag under nonidentity transforms, release and hover. Drag distance remains stable. |

## [glfw/glfw-gamepad.patch](patches/glfw/glfw-gamepad.patch) `dc00c8bd4b3c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| input.c:1298 | GLFW | fix | patch | GLFW-09: commit a new mapping and count only after the table grows. | Fail growth, query old mappings and retry successfully. |
| input.c:1466 | GLFW | fix | patch | GLFW-08: missing trigger bindings mean −1, not a half press. Raw zero is ambiguous after polling. | Compare a missing trigger, a bound half-pressed trigger and both rest positions. |

## [glfw/instances.patch](patches/glfw/instances.patch) `8571e3f04939`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rmodels.c:1933 | GLFW | contract | hook | Remove late buffer deletion; the release hook runs with the VAO bound. Software uses only ordinary draws. | Preserve public C symbol and private error path. No instancing call on memory; desktop accepts a valid matrix attribute. |
| rmodels.c:1756,1767 | GLFW | fix | hook | Fail instance staging or VBO creation with complete cleanup and explicit status. Read the status in `materials.inc`. | Fail CPU staging and device creation separately, then draw an ordinary mesh with the same material. |
| rmodels.c:1925 | GLFW | fix | hook | Clear four instance attribute divisors and detach transient storage while the mesh VAO is bound. | Alternate instanced and ordinary draws on one mesh. Compare colors, positions and buffer lifetimes. |

## [glfw/monitor-modes.patch](patches/glfw/monitor-modes.patch) `56630b33b10c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:195,690 | GLFW | fix | patch | RL-36: handle a missing mode inside `ToggleFullscreen` and `SetWindowMonitor`. Earlier checks cannot prevent disconnects. | Lose the requested mode after enumeration; return an error and remain usable. |
| rcore_desktop_glfw.c:1630,1699 | GLFW | fix | patch | RL-36: fail initialization before dereferencing a missing fullscreen or windowed mode. | Inject a missing mode at both lookups. No stale handle or crash on retry. |

## [glfw/samplers.patch](patches/glfw/samplers.patch) `6d9fe503de63`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlgl.h:3168 | GLFW | contract | hook | Preserve scoped sampler units through automatic batch flushes. `shaders.inc` sets and clears `rlb_keep_samplers`. | Overflow the batch inside nested sampler scopes, including duplicate textures. Compare pixels after success, failure and the next ordinary draw. |

## [glfw/shader-stages.patch](patches/glfw/shader-stages.patch) `70db7dfb81f5`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore.c:1243,1264 | GLFW | fix | patch | Check both `LoadShaderFromMemory` location allocations before filling the table. | Fail allocation on invalid and valid programs. Return failure, delete owned handles only and reuse the default shader. |
| rlgl.h:4224,4376,4426 | GLFW | fix | patch | Do not request compile, graphics link or compute link logs into unallocated buffers. | Fail each diagnostic allocation, including a compute link failure. No invalid GL destination; failed stages and programs still clean up. |
| rlgl.h:4328 | GLFW | fix | patch | Delete the successful custom stage when its partner failed. | Compile each valid/invalid stage pairing repeatedly. Track stage deletion and verify default stages remain usable. |

## [glfw/texture-readback.patch](patches/glfw/texture-readback.patch) `12f89b8df9aa`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlgl.h:3728 | GLFW | fix | patch | RL-25: never pass a failed readback allocation to `glGetTexImage`. | Fail texture readback allocation and verify the next read still works without GL errors. |

## [glfw/title.patch](patches/glfw/title.patch) `b40881f3cd12`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| window.c:539 | GLFW | fix | patch | RL-37: keep GLFW's previous title when string duplication fails. | Inject title allocation failure, retry and close with no lost or freed-twice string. |

## [glfw/window-scale.patch](patches/glfw/window-scale.patch) `25c75bb19c85`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:306 | GLFW | fix | patch | RL-33, RL-34: restore borderless decorations and scaled dimensions only on the appropriate protocol. | Round-trip borderless on each protocol, including fractional scale and initially undecorated windows. |
| rcore_desktop_glfw.c:1994 | GLFW | fix | patch | RL-33: round logical sizes to at least one pixel and rescale only physical X11 mouse coordinates. | Repeated resize including 1×1, fractional DPI and a dual-backend mouse hit test must not drift. |

## [memory/polygon.patch](patches/memory/polygon.patch) `15c9c5c8185c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rshapes.c:1483 | memory | fix | patch | SW-08: avoid the folded quad culled by RLSW in `DrawPoly`. The one-function conditional selects raylib’s existing triangles; a global flag would change unrelated shapes. | Compare filled rotated polygons and subsequent textured draws with and without clipping. |

## [memory/renderer-init.patch](patches/memory/renderer-init.patch) `c7e615e184b8`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlgl.h:2313 | memory | fix | patch | SW-04: `rlglInit` must not terminate the process after failed software initialization. Pair with `rcore.c:677`. | Force `swInit` failure; caller survives and sees a failed open. |
| rcore.c:677 | memory | contract | hook | Propagate the previous failure through `InitWindow` and release the platform once. | Same process opens and draws after a failed initialization, without stale ready state or leaks. |

## [memory/rlsw-gradient.patch](patches/memory/rlsw-gradient.patch) `e2ca041bb497`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlsw.h:3503 | memory | fix | patch | SW-12: RLSW extrapolates one corner of axis-aligned quads. Use its triangle path when opposite RGBA sums differ. | Compare all four corners of a non-affine rectangle gradient on memory and OpenGL, then horizontal and vertical gradients and the framebuffer digest. |

## [memory/rlsw-log.patch](patches/memory/rlsw-log.patch) `51cbb33b2459`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlsw.h:777 | memory | fix | hook | SW-03: send `SW_LOG` through diagnostics instead of binary stdout. | Pipe the framebuffer example; the first bytes must be `P6` and the whole file must match. |

## [memory/rlsw-pool.patch](patches/memory/rlsw-pool.patch) `974506abf756`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlsw.h:1476 | memory | fix | patch | SW-05: clear partial pool ownership before `swClose` retries cleanup. | Fail each pool allocation, close and reopen under a memory checker. |

## [memory/rlsw-scissor.patch](patches/memory/rlsw-scissor.patch) `8aada1b56fed`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlsw.h:2512,2551 | memory | fix | patch | SW-01: color and depth clears must share exclusive scissor limits. | Clear a 1×1 and an edge clip; check neighboring color and depth with an overlapping draw. |
| rlsw.h:5838,5870 | memory | fix | patch | SW-02: skip rounded line pixels outside the scissor without skipping the coordinate advance. | Cross every clip edge with thin lines in both directions; no changed pixel outside. |

## [memory/rlsw-textures.patch](patches/memory/rlsw-textures.patch) `a410c3b29e70`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rlsw.h:2386 | memory | fix | patch | SW-10: clamp nearest sampling after coordinate rounding. | Sample exactly 1 and the repeat seam on a small asymmetric texture under a bounds checker. |
| rlsw.h:2391,2397 | memory | fix | patch | SW-10: wrap or clamp before scaling; floor the near-edge negative half texel. | Compare bilinear corners and negative repeat coordinates against expected colors. |
| rlsw.h:5007 | memory | fix | patch | SW-11: invalidate the opaque path after same-format updates introduce alpha. | Replace one opaque texel with transparency and draw over a second color. |
| rlsw.h:5053 | memory | fix | patch | SW-10: translate GL clamp-to-edge to software clamp. Internal wrap setup bypasses the public setter. | Compare initial and reconfigured sampling beyond both edges; repeat must still wrap. |

## [wayland/clipboard.patch](patches/wayland/clipboard.patch) `cf5ef0a39306`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| wl_platform.h:354,464 | Wayland | contract | hook | RL-35: record MIME support per offer and active selection. `glfw.c` needs both flags. | Move with the offer handlers and reader; test PNG-only, text-only, combined and cleared selections. |
| wl_window.c:2133,2276,3483 | Wayland | contract | hook | RL-35: keep PNG offers and prevent a PNG-only offer from masquerading as a text selection. | Paste both formats from an external sender, replace the offer and check missing-format results. |
| wl_window.c:3407 | Wayland | fix | hook | GLFW-04: delegate clipboard writes to `rlb_send_selection` for bounded waiting and broken pipes. | Close a reader early and stall another; no SIGPIPE, stuck dispatch or descriptor leak. |

## [wayland/drop-transfer.patch](patches/wayland/drop-transfer.patch) `6ae9a7bb06a1`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| wl_window.c:2192 | Wayland | fix | hook | GLFW-11: accept URI offers on decorations in our single-window integration. Do not assume this policy generalizes to multiple windows. | Drop directly and across a libdecor border; verify leave, cancellation and a second drop. |
| wl_window.c:2243 | Wayland | contract | hook | RL-45, GLFW-10: give `rlb_wayland_drop` the original offer before URI conversion and fixed path copies. | Test raw non-UTF-8, long paths, remote authorities, invalid escapes and a stalled sender. Release the offer exactly once. |

## [wayland/fullscreen.patch](patches/wayland/fullscreen.patch) `4a7428654424`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:207,243,278 | Wayland | fix | patch | RL-34: leave decoration changes to the compositor on fullscreen entry/exit and borderless entry. Pair with the common borderless fix at 306. | Restore a decorated and undecorated 444×333 window after toggling both modes. |
| wl_window.c:2808 | Wayland | fix | patch | RL-34: change fullscreen output without passing through the windowed state. | Switch outputs twice; restored window must retain its original dimensions. |

## [wayland/glfw-window.patch](patches/wayland/glfw-window.patch) `28bb23770f4c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| wl_window.c:600 | Wayland | fix | patch | GLFW-07: publish output-scale storage and capacity only after successful growth. | Fail surface-entry growth then re-enter with old scale data intact. |
| wl_window.c:2762 | Wayland | fix | patch | GLFW-06: activation needs a seat and serial even if the protocol exists. | Request attention before receiving a serial, then after focus; no invalid protocol message. |

## [wayland/monitor-output.patch](patches/wayland/monitor-output.patch) `693bc235c338`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:819 | Wayland | contract | hook | Use `rlb_wayland_output` inside raylib, falling back to monitor zero only when needed. Public lookup can report no known output. | Check unmapped, entered, disconnected and fullscreen outputs on two monitors; no global position query. |

## [wayland/placement.patch](patches/wayland/placement.patch) `c34b51381953`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:1824 | Wayland | fix | hook | RL-07: skip automatic global positioning inside `InitPlatform`. | Open windowed with no position warning on Wayland; X11 still centers. |

## [wayland/pointer-lock.patch](patches/wayland/pointer-lock.patch) `56c25666134c`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| input.c:606 | Wayland | fix | patch | GLFW-01: reject unavailable relative-pointer protocols before changing GLFW mode. | Disable each protocol separately and request a lock before pointer entry. The mode must remain unchanged. |
| wl_window.c:2981 | Wayland | fix | patch | GLFW-02: guard key-name lookup before the keyboard state and keymap exist. | Query a key with no keyboard, then attach a keyboard and repeat. |
| wl_window.c:3231 | Wayland | fix | patch | GLFW-01: return from the internal lock path after reporting unavailable protocols. | Exercise delayed pointer entry with missing protocols; no protocol request or crash. |

## [wayland/window-scale.patch](patches/wayland/window-scale.patch) `fcb36c3ff335`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:1041,1970 | Wayland | fix | patch | Keep fullscreen DPI scaling on Wayland, including dual builds. Exclude zero window dimensions during callbacks. | Compare logical size, framebuffer and pointer coordinates when switching fullscreen outputs at scale 2. |

## [win32/drop-transfer.patch](patches/win32/drop-transfer.patch) `cef981f27ca7`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| win32_window.c:1234 | Win32 | contract | hook | Give `rlb_win32_drop` the borrowed `HDROP` before GLFW substitutes U+FFFD for unpaired surrogates and raylib truncates paths. GLFW still updates the cursor and calls `DragFinish`. | Send `WM_DROPFILES` on an isolated desktop. Reject a whole batch with either unpaired surrogate once. Preserve literal U+FFFD, valid pairs and long paths; check count and byte limits, cursor position and handle release. |

## [x11/clipboard-close.patch](patches/x11/clipboard-close.patch) `c1132eadf6d2`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| x11_window.c:1890,1919 | X11 | fix | hook | GLFW-05: bound clipboard-manager shutdown even with unrelated events queued. | Stall manager both idle and under event load; close within the deadline and reopen. |

## [x11/drop-transfer.patch](patches/x11/drop-transfer.patch) `c79235b31923`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| x11_window.c:1591 | X11 | fix | patch | Validate atom type, width and complete bounded Xdnd type list before indexing it. | Reject wrong-format and oversized lists, then accept a valid external drag. |
| x11_window.c:1696 | X11 | contract | hook | RL-45, GLFW-10: filter selection notifications and pass bounded bytes to `rlb_x11_drop` before lossy URI conversion. | Ignore unrelated selections; preserve raw names and reject malformed batches. Confirm ownership and a single successful take. |

## [x11/window-allocation.patch](patches/x11/window-allocation.patch) `ba6d265f0767`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:641 | X11 | fix | patch | RL-37: check icon array allocation in `SetWindowIcons` before populating it. Wayland rejects this request earlier. | Fail allocation with multiple icons; old icon remains usable and retry succeeds. |
| x11_window.c:2116,3089 | X11 | fix | patch | RL-37: check icon and clipboard-copy allocations inside X11 handlers. | Fail each allocation; previous state survives, retry and close succeed. |

## [x11/window-scale.patch](patches/x11/window-scale.patch) `7924bda9fa3f`

| Source:starts | Scope | Class | Route | Change | Retirement check |
|---|---|---|---|---|---|
| rcore_desktop_glfw.c:225 | X11 | fix | patch | RL-33: select manual fullscreen restoration at runtime in dual builds and round the scaled dimensions. | Restore an odd-sized HiDPI window at fractional scale on X11 and desktop. |
| rcore_desktop_glfw.c:1755 | X11 | fix | patch | RL-33: round the initial HiDPI render size; Wayland subsequently reads the actual framebuffer. | Verify first rendered size at fractional scale with both odd dimensions. |
