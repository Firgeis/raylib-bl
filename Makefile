RLB_MAKEFILE := $(lastword $(MAKEFILE_LIST))
NATIVE_DIR := $(dir $(RLB_MAKEFILE))native
RAYLIB_REPO ?= ../raylib
RAYLIB_COMMIT := 02566453880e06bec97f5b8160fa6fe1e98397ca
PRISTINE := .native/upstream/$(RAYLIB_COMMIT)
COMPAT := $(NATIVE_DIR)/compat/6.2
FIXES_all := audio-buffer audio-device audio-playback audio-start defer-upload gif glyph-atlas half-float \
             image-blit image-lines interpolation mesh-export mesh-vbo miniaudio-u8 mixer music-position \
             music-refill music-seek music-stream n-patch par-thread par-weld pcm-padding resize-nearest \
             screen-readback stbi-thread text-raster wave-memory
FIXES_desktop := window-scale
FIXES_glfw := cursor-allocation gamepad gestures glfw-gamepad instances monitor-modes samplers shader-stages \
              texture-readback title window-scale
FIXES_memory := polygon renderer-init rlsw-gradient rlsw-log rlsw-pool rlsw-scissor rlsw-textures
FIXES_wayland := clipboard drop-transfer fullscreen glfw-window monitor-output placement pointer-lock \
                 window-scale
FIXES_win32 := drop-transfer
FIXES_x11 := clipboard-close drop-transfer window-allocation window-scale
SCOPES_memory := all memory
SCOPES_win32 := all glfw win32
SCOPES_x11 := all glfw x11
SCOPES_wayland := all glfw wayland
SCOPES_desktop := all desktop glfw wayland x11
patches = $(foreach scope,$(SCOPES_$(1)),$(addprefix $(COMPAT)/patches/$(scope)/,$(addsuffix .patch,$(FIXES_$(scope)))))
ifeq ($(OS),Windows_NT)
BACKEND ?= win32
BACKENDS := win32 memory
WINDOWS_TARGET ?= x86_64-pc-windows-msvc
ifneq ($(origin CC),command line)
CC := clang --target=$(WINDOWS_TARGET)
# Clang adds static libcmt at link time even with -fms-runtime-lib=dll.
test-windows test-windows-clipboard: private CFLAGS += -Wl,-nodefaultlib:libcmt
endif
ifneq ($(origin AR),command line)
AR := llvm-ar
endif
BENCH_CC ?= $(CC)
NM ?= llvm-nm
UNSUPPORTED := $(filter check-api update-api stress bench bench-diff bench-inlining release-preview,$(MAKECMDGOALS))
ifneq ($(UNSUPPORTED),)
$(error Not supported on Windows: $(UNSUPPORTED). Run it on Linux)
endif
EXE := .exe
LIBRARY := raylib_bl.lib
else
BACKEND ?= x11
BACKENDS := x11 wayland desktop memory
EXE :=
LIBRARY := libraylib_bl.a
endif
ifneq ($(and $(filter $(BACKENDS),$(BACKEND)),$(words $(BACKEND))),1)
$(error Set BACKEND to one of: $(BACKENDS))
endif
PATCHES := $(call patches,$(BACKEND))
EFFECTIVE := .native/effective/$(BACKEND)
SRC := $(EFFECTIVE)/src
BUILD := .native/build/$(BACKEND)
OPENGL_DEBUG ?= 0
ifneq ($(OPENGL_DEBUG),0)
ifneq ($(OPENGL_DEBUG),1)
$(error Set OPENGL_DEBUG to 0 or 1)
endif
ifneq ($(OPENGL),4.3)
$(error OPENGL_DEBUG=1 requires OPENGL=4.3)
endif
endif
ifeq ($(BACKEND),memory)
ifneq ($(origin OPENGL),undefined)
$(error OPENGL requires a GLFW backend; BACKEND=memory uses software rendering)
endif
GRAPHICS_API := -DGRAPHICS_API_OPENGL_SOFTWARE
else
OPENGL ?= 3.3
ifeq ($(OPENGL),3.3)
GRAPHICS_API := -DGRAPHICS_API_OPENGL_33
else ifeq ($(OPENGL),4.3)
GRAPHICS_API := -DGRAPHICS_API_OPENGL_43
else
$(error Set OPENGL to 3.3 or 4.3)
endif
BUILD := $(BUILD)/gl$(OPENGL)
ifeq ($(OPENGL_DEBUG),1)
BUILD := $(BUILD)-debug
CPPFLAGS += -DRLGL_ENABLE_OPENGL_DEBUG_CONTEXT=1
endif
endif
MODULES := bridge.o shapes.o views.o color.o pixels.o images.o image_draw.o textures.o rshapes.o rtextures.o rtext.o raudio.o rmodels.o spatial.o
CPPFLAGS += $(GRAPHICS_API) -I$(abspath $(SRC)) -DSUPPORT_MODULE_RAUDIO=1 -DSUPPORT_MODULE_RMODELS=1 -DSUPPORT_CLIPBOARD_IMAGE=0
CFLAGS ?= -O2
CFLAGS += -std=gnu11 -fno-strict-aliasing
ifeq ($(OS),Windows_NT)
# Blood links the dynamic UCRT.
CFLAGS += -fms-runtime-lib=dll
CPPFLAGS += -D_CRT_SECURE_NO_WARNINGS -D_CRT_NONSTDC_NO_WARNINGS
else
CFLAGS += -fPIC
endif

ifeq ($(BACKEND),memory)
CPPFLAGS += -DPLATFORM_MEMORY -DRLSW_FRAMEBUFFER_OUTPUT_BGRA=0 \
            -DSUPPORT_CUSTOM_FRAME_CONTROL=1 -DSUPPORT_SCREEN_CAPTURE=0
ifeq ($(OS),Windows_NT)
# The memory platform never calls timeEndPeriod, so don't let raylib call timeBeginPeriod.
CPPFLAGS += -DSUPPORT_WINMM_HIGHRES_TIMER=0
endif
else
MODULES += rglfw.o
CPPFLAGS += -I$(SRC)/external/glfw/include -DPLATFORM_DESKTOP
ifeq ($(BACKEND),win32)
# Empty, to match the definition in rglfw.c.
CPPFLAGS += -D_GLFW_WIN32=
endif
ifneq ($(filter x11 desktop,$(BACKEND)),)
CPPFLAGS += -D_GLFW_X11
endif
ifneq ($(filter wayland desktop,$(BACKEND)),)
WAYLAND_SCANNER ?= wayland-scanner
WAYLAND_CFLAGS ?= $(shell pkg-config --cflags wayland-client xkbcommon 2>/dev/null)
PROTOCOLS := $(BUILD)/wayland
CPPFLAGS += -D_GLFW_WAYLAND -I$(PROTOCOLS) $(WAYLAND_CFLAGS)
endif
endif
OBJECTS := $(addprefix $(BUILD)/,$(MODULES))

BENCH_DIR := .native/benchmarks
BENCH_CC ?= clang
ifneq ($(word 2,$(filter 1,$(DRAWING) $(SPLINES) $(COLORS) $(RAYMATH) $(ARCS))),)
$(error Select only one of DRAWING=1, SPLINES=1, COLORS=1, RAYMATH=1 or ARCS=1)
endif
ifeq ($(DRAWING),1)
ifeq ($(BACKEND),memory)
$(error DRAWING=1 requires a GLFW backend with an OpenGL render batch)
endif
BENCH_DIR := .native/benchmarks/drawing
BENCH_SOURCE := benchmarks/drawing/main.c
BENCH_ENTRY := drawbench.main
BENCH_EXTRA := .native/librlb_batch.a
BENCH_FLAGS := --drawing
else ifeq ($(SPLINES),1)
BENCH_DIR := .native/benchmarks/splines
BENCH_SOURCE := benchmarks/splines.c
BENCH_ENTRY := benchmarks.splines.main
BENCH_FLAGS := --splines
else ifeq ($(COLORS),1)
BENCH_DIR := .native/benchmarks/colors
BENCH_SOURCE := benchmarks/colors.c
BENCH_ENTRY := benchmarks.colors.main
BENCH_FLAGS := --colors
else ifneq ($(filter 1,$(RAYMATH) $(ARCS)),)
BENCH_SOURCE := benchmarks/raymath.c
BENCH_CFLAGS := -march=x86-64-v3 -ffp-contract=off -fno-math-errno
ifeq ($(ARCS),1)
BENCH_DIR := .native/benchmarks/arcs
BENCH_ENTRY := benchmarks.arcs.main
BENCH_FLAGS := --arcs
BENCH_CFLAGS += -DBENCH_ARCS
else
BENCH_DIR := .native/benchmarks/raymath
BENCH_ENTRY := benchmarks.raymath.main
BENCH_FLAGS := --raymath
endif
bench-programs bench-inlining: private export BLOOD_CPU := x86-64-v3
else
BENCH_SOURCE := benchmarks/collision.c
BENCH_ENTRY := benchmarks.main
endif
BENCH_LIBS := $(BENCH_EXTRA) $(BUILD)/libraylib_bl.a -lm -ldl -lpthread
export PATH := $(PATH):$(HOME)/.blood/bin

.PHONY: all native check check-api update-api check-patches test test-renderer test-raymath test-compiler test-consumers release-preview stress examples bench bench-diff bench-inlining clean
all: check test examples
native: $(BUILD)/$(LIBRARY)
	@rm -f .native/$(LIBRARY) && cp $< .native/$(LIBRARY)

$(PRISTINE)/.extracted:
	@mkdir -p .native/upstream
	@set -eu; tmp=$$(mktemp -d .native/upstream/tmp.XXXXXXXX); \
	trap 'rm -rf "$$tmp"' EXIT; \
	git -c core.autocrlf=false -c core.eol=lf -C "$(RAYLIB_REPO)" archive $(RAYLIB_COMMIT) src > "$$tmp/source.tar"; \
	tar -xf "$$tmp/source.tar" -C "$$tmp"; rm "$$tmp/source.tar"; \
	touch "$$tmp/.extracted"; rm -rf $(PRISTINE); mv "$$tmp" $(PRISTINE)

.PHONY: FORCE
FORCE:

$(EFFECTIVE)/.series: $(PRISTINE)/.extracted $(PATCHES) FORCE
	@mkdir -p .native/effective
	@set -eu; tmp=$$(mktemp -d .native/effective/tmp.XXXXXXXX); \
	trap 'rm -rf "$$tmp"' EXIT; \
	{ echo $(RAYLIB_COMMIT); sha256sum $(PATCHES); } > "$$tmp/.series"; \
	if test $@ -nt $< && cmp -s "$$tmp/.series" $@; then exit 0; fi; \
	cp -R $(PRISTINE)/src "$$tmp/src"; \
	git apply --no-index --whitespace=error-all --directory="$$tmp" $(PATCHES); \
	rm -rf $(EFFECTIVE); mv "$$tmp" $(EFFECTIVE)

ifdef PROTOCOLS
$(PROTOCOLS)/.generated: $(EFFECTIVE)/.series $(RLB_MAKEFILE)
	@command -v $(WAYLAND_SCANNER) >/dev/null || { echo 'Install wayland-scanner and the Wayland and xkbcommon development headers.' >&2; exit 1; }
	@mkdir -p $(@D)
	@set -e; for xml in $(SRC)/external/glfw/deps/wayland/*.xml; do \
		name=$${xml##*/}; base=$(@D)/$${name%.xml}-client-protocol; \
		$(WAYLAND_SCANNER) client-header "$$xml" "$$base.h"; \
		$(WAYLAND_SCANNER) private-code "$$xml" "$$base-code.h"; \
	done
	@touch $@
endif

$(OBJECTS): SOURCE = $(filter %.c,$^)
$(BUILD)/rshapes.o: SOURCE = $(SRC)/rshapes.c
ifeq ($(BACKEND),memory)
$(BUILD)/bridge.o: $(COMPAT)/readback.inc
else
$(BUILD)/bridge.o: $(COMPAT)/cursor.inc
$(BUILD)/textures.o: $(COMPAT)/cubemap.h
$(BUILD)/rmodels.o: $(COMPAT)/instances.inc
endif
$(BUILD)/bridge.o: $(addprefix $(NATIVE_DIR)/,bridge.c textures.h fonts.h window.h window.inc shaders.inc compute.inc replay.inc platform.h)
$(BUILD)/textures.o: $(addprefix $(NATIVE_DIR)/,textures.c textures.h images.h)
$(BUILD)/shapes.o: $(addprefix $(NATIVE_DIR)/,shapes.c shapes.h)
$(BUILD)/views.o: $(addprefix $(NATIVE_DIR)/,views.c views.h)
$(BUILD)/spatial.o: $(COMPAT)/ray_box.h $(addprefix $(NATIVE_DIR)/,spatial.c spatial.h)
$(BUILD)/rmodels.o: $(COMPAT)/skinning.inc $(addprefix $(NATIVE_DIR)/,mesh_module.c gltf.inc animation.inc materials.inc images.h textures.h spatial.h exports.h)
$(BUILD)/rmodels.o: CPPFLAGS += -DSUPPORT_FILEFORMAT_OBJ=0 -DSUPPORT_FILEFORMAT_MTL=0 -DSUPPORT_FILEFORMAT_IQM=0 \
                               -DSUPPORT_FILEFORMAT_GLTF=0 -DSUPPORT_FILEFORMAT_VOX=0 -DSUPPORT_FILEFORMAT_M3D=0
$(BUILD)/color.o: $(addprefix $(NATIVE_DIR)/,color.c color.h)
$(BUILD)/pixels.o: $(NATIVE_DIR)/pixels.c
$(BUILD)/rglfw.o: $(addprefix $(NATIVE_DIR)/,glfw.c glfw_win32.inc drops_win32.inc window.h)
ifdef PROTOCOLS
$(BUILD)/rglfw.o: $(PROTOCOLS)/.generated
endif
$(BUILD)/raudio.o: $(COMPAT)/wave.inc $(addprefix $(NATIVE_DIR)/,audio.c exports.h platform.h)
$(BUILD)/rtext.o: $(COMPAT)/bitmap.inc $(COMPAT)/text.inc $(addprefix $(NATIVE_DIR)/,font_module.c images.h fonts.h)
$(BUILD)/rtextures.o: $(addprefix $(NATIVE_DIR)/,image_module.c fonts.h images.h spatial.h exports.h)
$(BUILD)/images.o: $(COMPAT)/alpha.h $(addprefix $(NATIVE_DIR)/,images.c images.h)
$(BUILD)/image_draw.o: $(addprefix $(NATIVE_DIR)/,image_draw.c fonts.h images.h)
$(OBJECTS): $(EFFECTIVE)/.series $(RLB_MAKEFILE)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $(SOURCE) -o $@

$(BUILD)/$(LIBRARY): $(OBJECTS)
	$(AR) rcs $@ $^

check: native
	blood check
	blood lint
check-api: native
	blood run tools.main -- api
update-api: native
	blood run tools.main -- api --update
check-patches:
	blood run tools.main -- patches "$(RAYLIB_REPO)" $(RAYLIB_COMMIT) $(foreach b,memory x11 wayland desktop win32,$(b) $(call patches,$(b)))
test: native
	blood test
test-renderer: native
	blood build renderercheck.main -o .native/renderer-check$(EXE)
	./.native/renderer-check$(EXE) $(if $(OPENGL),$(OPENGL),memory)
test-raymath test-compiler test-consumers release-preview: private export BLOOD_TOOLCHAIN ?= $(shell sed -n 's/^    toolchain: "\([0-9.]*\)"$$/\1/p' workspace.blood)
test-raymath:
	@set -eu; tmp=$$(mktemp -d); \
	trap 'rm -rf "$$tmp"' EXIT; \
	mkdir "$$tmp/src" "$$tmp/tests"; \
	printf '%s\n' 'Package { name: "raylib" }' > "$$tmp/package.blood"; \
	cp -R src/math "$$tmp/src/"; \
	cp -R tests/math "$$tmp/tests/"; \
	(cd "$$tmp" && blood test && blood test --release)
test-compiler:
	sh tests/compiler/run.sh
test-consumers:
	blood run tools.main -- consumers "$(RAYLIB_REPO)"
release-preview: check-api
	blood run tools.main -- release "$(RAYLIB_REPO)"

.PHONY: test-windows test-windows-clipboard
ifneq ($(OS),Windows_NT)
test-windows test-windows-clipboard:
	@echo '$@ runs on Windows only.' >&2; exit 1
else
WINDOWS_TEST_LIBS := $(BUILD)/$(LIBRARY) -lopengl32 -lgdi32 -luser32 -lshell32 -lwinmm
test-windows: native
	$(CC) $(CPPFLAGS) -I$(NATIVE_DIR) $(CFLAGS) tests/windows/native.c $(WINDOWS_TEST_LIBS) -o .native/windows-tests$(EXE)
	./.native/windows-tests$(EXE)
ifeq ($(BACKEND),memory)
	@symbols=$$($(NM) -u $(BUILD)/bridge.o) || exit 1; \
	case "$$symbols" in *timeBeginPeriod*) echo 'The memory backend raises the timer resolution.' >&2; exit 1;; esac
test-windows-clipboard:
	@echo 'test-windows-clipboard requires BACKEND=win32.' >&2; exit 1
else ifneq ($(origin ISOLATED_CLIPBOARD):$(ISOLATED_CLIPBOARD),command line:1)
test-windows-clipboard:
	@echo 'Only in an isolated Windows session with an empty clipboard, pass ISOLATED_CLIPBOARD=1 on the command line.' >&2; exit 1
else
test-windows-clipboard: native
	$(CC) $(CPPFLAGS) -I$(NATIVE_DIR) $(CFLAGS) tests/windows/clipboard.c $(WINDOWS_TEST_LIBS) -o .native/windows-clipboard-tests$(EXE)
	./.native/windows-clipboard-tests$(EXE) --isolated-clipboard
endif
endif

.native/stress-limits: stress/limits.c
	@mkdir -p $(@D)
	$(CC) -std=c11 $< -o $@
stress: native .native/stress-limits
	blood build stress.main --release -o .native/asset-stress
	blood run stress.runner.main

.PHONY: rlgl-lab
ifeq ($(OPENGL),4.3)
examples: rlgl-lab
rlgl-lab: native
	blood build examples.rlgl_lab.main -o .native/rlgl-lab$(EXE)
else
rlgl-lab:
	$(error rlgl-lab requires a GLFW backend with OPENGL=4.3)
endif

examples: native
	blood build examples.image_lab.main -o .native/image-lab$(EXE)
ifeq ($(BACKEND),memory)
	blood build examples.framebuffer.main -o .native/framebuffer$(EXE)
else
	blood build examples.basic_window.main -o .native/basic-window$(EXE)
	blood build examples.input_keys.main -o .native/input-keys$(EXE)
	blood build examples.collision_lab.main -o .native/collision-lab$(EXE)
	blood build examples.camera_lab.main -o .native/camera-lab$(EXE)
	blood build examples.pointer_lab.main -o .native/pointer-lab$(EXE)
	blood build examples.spline_lab.main -o .native/spline-lab$(EXE)
	blood build examples.color_lab.main -o .native/color-lab$(EXE)
	blood build examples.sprite_lab.main -o .native/sprite-lab$(EXE)
	blood build examples.font_lab.main -o .native/font-lab$(EXE)
	blood build examples.window_lab.main -o .native/window-lab$(EXE)
	blood build examples.gamepad_lab.main -o .native/gamepad-lab$(EXE)
	blood build examples.audio_lab.main -o .native/audio-lab$(EXE)
	blood build examples.shader_lab.main -o .native/shader-lab$(EXE)
	blood build examples.picking_lab.main -o .native/picking-lab$(EXE)
	blood build examples.mesh_lab.main -o .native/mesh-lab$(EXE)
	blood build examples.material_lab.main -o .native/material-lab$(EXE)
	blood build examples.model_lab.main -o .native/model-lab$(EXE)
	blood build examples.animation_lab.main -o .native/animation-lab$(EXE)
	blood build examples.replay_lab.main -o .native/replay-lab$(EXE)
	blood build examples.text_input.main -o .native/text-input$(EXE)
endif

.native/librlb_batch.a: $(BUILD)/librlb_batch.a FORCE
	@cp $< $@

$(BUILD)/librlb_batch.a: benchmarks/drawing/batch.c benchmarks/drawing/batch.h $(EFFECTIVE)/.series $(RLB_MAKEFILE)
	@mkdir -p $(@D)
	$(BENCH_CC) -O3 -std=gnu11 -I$(SRC) $(GRAPHICS_API) -c $< -o $(@D)/batch.o
	$(AR) rcs $@ $(@D)/batch.o

.native/bench-pin: benchmarks/pin.c
	@mkdir -p $(@D)
	$(CC) -std=c11 $< -o $@

ifneq ($(filter bench-inlining,$(MAKECMDGOALS)),)
ifneq ($(RAYMATH),1)
$(error bench-inlining requires RAYMATH=1)
endif
endif

BASELINE ?= $(BENCH_DIR)/previous.csv
CURRENT ?= $(BENCH_DIR)/latest.csv
INLINE ?= auto

bench-diff:
	@mkdir -p .native
	blood build benchmarks.runner.main -o .native/bench-runner
	.native/bench-runner $(BENCH_DIR) $(RAYLIB_COMMIT) "$(BENCH_FLAGS)" diff "$(BASELINE)" "$(CURRENT)"

.PHONY: bench-programs
bench-programs: native $(BENCH_EXTRA) .native/bench-pin
	@mkdir -p $(BENCH_DIR)
	$(BENCH_CC) -O3 -std=gnu11 $(BENCH_CFLAGS) $(GRAPHICS_API) -I$(SRC) -I$(NATIVE_DIR) $(BENCH_SOURCE) $(BENCH_LIBS) -o $(BENCH_DIR)/direct
	$(BENCH_CC) -O3 -std=gnu11 $(BENCH_CFLAGS) $(GRAPHICS_API) -I$(SRC) -I$(NATIVE_DIR) -DUSE_ADAPTER $(BENCH_SOURCE) $(BENCH_LIBS) -o $(BENCH_DIR)/adapter
	blood build $(BENCH_ENTRY) --release --opt 3 -o $(BENCH_DIR)/blood
	blood build benchmarks.runner.main -o .native/bench-runner

bench: bench-programs
	.native/bench-pin .native/bench-runner $(BENCH_DIR) $(RAYLIB_COMMIT) $(BENCH_FLAGS)

bench-inlining: bench-programs
	@set -eu; tmp=$$(mktemp -d); \
	trap 'rm -rf "$$tmp"' EXIT; \
	mkdir "$$tmp/.native" "$$tmp/benchmarks"; \
	cp -R src package.blood "$$tmp/"; cp benchmarks/*.blood "$$tmp/benchmarks/"; \
	cp .native/$(LIBRARY) "$$tmp/.native/"; \
	sed 's/^    members:.*/    members: [".", "benchmarks"]/' workspace.blood > "$$tmp/workspace.blood"; \
	blood build $(BENCH_ENTRY) --emit ir -o "$$tmp/ir"; \
	blood build $(BENCH_ENTRY) --release --opt 3 --symbols -o "$$tmp/symbols"; \
	(cd "$$tmp" && blood build $(BENCH_ENTRY) --release --opt 3 -o blood); \
	cmp $(BENCH_DIR)/blood "$$tmp/blood"; \
	cp $(BENCH_DIR)/direct $(BENCH_DIR)/adapter "$$tmp/"; \
	objdump -d --no-show-raw-insn "$$tmp/symbols" > "$$tmp/assembly"; \
	.native/bench-pin .native/bench-runner $(BENCH_DIR) $(RAYLIB_COMMIT) $(BENCH_FLAGS) inline "$$tmp" "$(INLINE)"

clean:
	rm -rf .native
