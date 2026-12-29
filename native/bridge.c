#define _DEFAULT_SOURCE
#if defined(PLATFORM_DESKTOP)
#include <stdbool.h>
static bool rlb_mapped[4];
static bool rlb_keep_samplers;
#endif
#include "rcore.c"
#if defined(PLATFORM_DESKTOP_GLFW)
#include "compat/6.2/cursor.inc"
#endif
#include "textures.h"
#include "fonts.h"
#include "window.h"
#include <errno.h>
#include <stddef.h>
#include "platform.h"

_Static_assert(RAYLIB_VERSION_MAJOR == 6 && RAYLIB_VERSION_MINOR == 2 &&
               RAYLIB_VERSION_PATCH == 0, "requires raylib 6.2");
_Static_assert(sizeof(int) == 4 && sizeof(float) == 4 && sizeof(bool) == 1, "unexpected ABI");
_Static_assert(sizeof(Color) == 4 && _Alignof(Color) == 1 &&
               offsetof(Color, r) == 0 && offsetof(Color, g) == 1 &&
               offsetof(Color, b) == 2 && offsetof(Color, a) == 3, "unexpected Color");
_Static_assert(sizeof(Vector2) == 8 && _Alignof(Vector2) == 4 &&
               offsetof(Vector2, x) == 0 && offsetof(Vector2, y) == 4, "unexpected Vector2");
#if defined(PLATFORM_DESKTOP_GLFW)
_Static_assert(GLFW_PLATFORM_WIN32 == 0x00060001 && GLFW_PLATFORM_WAYLAND == 0x00060003 &&
               GLFW_PLATFORM_X11 == 0x00060004, "check window_backend");
_Static_assert(MOUSE_CURSOR_DEFAULT == 0 && MOUSE_CURSOR_ARROW == 1 && MOUSE_CURSOR_IBEAM == 2 &&
               MOUSE_CURSOR_CROSSHAIR == 3 && MOUSE_CURSOR_POINTING_HAND == 4 &&
               MOUSE_CURSOR_RESIZE_EW == 5 && MOUSE_CURSOR_RESIZE_NS == 6 && MOUSE_CURSOR_RESIZE_NWSE == 7 &&
               MOUSE_CURSOR_RESIZE_NESW == 8 && MOUSE_CURSOR_RESIZE_ALL == 9 && MOUSE_CURSOR_NOT_ALLOWED == 10,
               "check mouse_cursor_code");
#endif
_Static_assert(MAX_GAMEPADS == 4 && MAX_GAMEPAD_NAME_LENGTH == 128 &&
               GAMEPAD_BUTTON_RIGHT_THUMB == 17 && GAMEPAD_AXIS_RIGHT_TRIGGER == 5, "check gamepad codes");
_Static_assert(SUPPORT_GESTURES_SYSTEM && SUPPORT_MOUSE_GESTURES && GESTURE_PINCH_OUT == 512,
               "check gesture support and mask");
_Static_assert(KEY_RIGHT == 262 && KEY_LEFT == 263 && KEY_DOWN == 264 && KEY_UP == 265,
               "check key_code");
_Static_assert(KEY_KB_MENU == 348 && KEY_KB_MENU < MAX_KEYBOARD_KEYS, "check desktop keys");
_Static_assert(MOUSE_BUTTON_BACK == 6 && MOUSE_BUTTON_BACK < MAX_MOUSE_BUTTONS &&
               MOUSE_BUTTON_BACK < MAX_TOUCH_POINTS, "check mouse buttons");

enum { LOG_CAPACITY = 64, MESSAGE_SIZE = 512 };
typedef struct { int level, glfw_code, length, truncated; } LogInfo;
typedef struct { LogInfo info; char text[MESSAGE_SIZE]; } LogEntry;
static LogEntry messages[LOG_CAPACITY];
static unsigned head, count, dropped;

enum OpenStatus {
    OPEN_OK, ALREADY_OPEN, WRONG_THREAD, NO_TITLE_MEMORY, GLFW_INIT, PRIMARY_MONITOR,
    CREATE_WINDOW, WINDOW_MONITOR, GRAPHICS_CONTEXT, PLATFORM_INIT, WORKING_DIRECTORY,
    DEFAULT_TEXTURE, DEFAULT_SHADER, BACKEND_UNAVAILABLE, FRAMEBUFFER_ALLOCATION
};
static int open_failure, glfw_code;
static int failed_stage;
static char *owned_title;
static bool was_undecorated;

static void capture_log(int level, const char *format, va_list args)
{
    int code = 0;
    if (!failed_stage && strcmp(format, "SHADER: [ID %i] Failed to compile vertex shader code") == 0) failed_stage = 1;
    if (!failed_stage && strcmp(format, "SHADER: [ID %i] Failed to compile fragment shader code") == 0) failed_stage = 2;
    if (strcmp(format, "GLFW: Error: %i Description: %s") == 0) {
        va_list copy;
        va_copy(copy, args);
        glfw_code = code = va_arg(copy, int);
        va_end(copy);
    } else if (strcmp(format, "GLFW: Failed to initialize GLFW") == 0) open_failure = GLFW_INIT;
    else if (strcmp(format, "GLFW: Failed to get primary monitor") == 0) open_failure = PRIMARY_MONITOR;
    else if (strcmp(format, "GLFW: Failed to initialize Window") == 0) open_failure = CREATE_WINDOW;
    else if (strcmp(format, "GLFW: Failed to determine Monitor to center Window") == 0) open_failure = WINDOW_MONITOR;
    else if (level == LOG_FATAL && strcmp(format, "PLATFORM: Failed to initialize graphics device") == 0)
        open_failure = GRAPHICS_CONTEXT;

    if (count == LOG_CAPACITY) {
        head = (head + 1) % LOG_CAPACITY;
        count--;
        dropped++;
    }
    LogEntry *entry = &messages[(head + count++) % LOG_CAPACITY];
    int n = vsnprintf(entry->text, MESSAGE_SIZE, format, args);
    int length = n < 0 ? 0 : n;
    if (length >= MESSAGE_SIZE) length = MESSAGE_SIZE - 1;
    entry->info = (LogInfo){ level, code, length, n != length };
}

bool rlb_next_log(LogInfo *info, unsigned char *out, size_t capacity, unsigned *lost)
{
    if (!count) return false;
    LogEntry *entry = &messages[head];
    *info = entry->info;
    if ((size_t)info->length > capacity) {
        info->length = (int)capacity;
        info->truncated = 1;
    }
    memcpy(out, entry->text, info->length);
    *lost = dropped;
    dropped = 0;
    head = (head + 1) % LOG_CAPACITY;
    count--;
    return true;
}

#if defined(PLATFORM_DESKTOP_GLFW)
enum SaveStatus { NO_SAVE, SAVED, OPEN_FAILED, WRITE_FAILED, SHORT_WRITE, CLOSE_FAILED, EXPORT_FAILED };
static int save_status, save_errno;

// raylib 6.2 reports success for an existing path even when the write failed.
static bool save_screenshot(const char *path, const void *data, int size)
{
    if (!data || size <= 0) {
        save_status = EXPORT_FAILED;
        return false;
    }
    FILE *file = fopen(path, "wb");
    if (!file) {
        save_errno = errno;
        save_status = OPEN_FAILED;
        return false;
    }
    errno = 0;
    size_t written = fwrite(data, 1, (size_t)size, file);
    if (written != (size_t)size) {
        save_errno = errno;
        save_status = written ? SHORT_WRITE : WRITE_FAILED;
    } else save_status = SAVED;
    if (fclose(file) != 0 && save_status == SAVED) {
        save_errno = errno;
        save_status = CLOSE_FAILED;
    }
    return save_status == SAVED;
}
#endif

static Selection pending_drop;
static int drop_status;

void rlb_store_drop(Selection data, int status)
{
    free(pending_drop.data);
    pending_drop = data;
    drop_status = status;
}

#if defined(_GLFW_WIN32)
#include "drops_win32.inc"
#endif

bool rlb_is_windows(void)
{
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}

bool rlb_drop_pending(void)
{
    return drop_status || pending_drop.length;
}

int rlb_drop_size(void)
{
    if (!drop_status) return (int)pending_drop.length;
    int status = drop_status;
    rlb_store_drop((Selection){0}, 0);
    return status;
}

void rlb_drop_take(unsigned char *bytes, size_t length)
{
    if (pending_drop.length && length == pending_drop.length) memcpy(bytes, pending_drop.data, length);
    rlb_store_drop((Selection){0}, 0);
}

void rlb_close(void)
{
    // raylib 6.2's CloseWindow unloads uninitialized resources after a failed open.
    if (IsWindowReady()) {
        if (IsFileDropped()) UnloadDroppedFiles(LoadDroppedFiles());
        CloseWindow();
    }
#if defined(PLATFORM_DESKTOP_GLFW)
    else glfwTerminate();
    memset(rlb_cursors, 0, sizeof rlb_cursors);
    memset(rlb_mapped, 0, sizeof rlb_mapped);
    rlb_keep_samplers = false;
#endif
    // raylib 6.2 leaves stale timing and window state behind on close.
    CORE = (CoreData){0};
    rlb_store_drop((Selection){0}, 0);
    // rgestures keeps its own filter, timestamps and contact state outside CORE.
    GESTURES = (GesturesData){ .Touch.firstId = -1, .enabledFlags = 2*GESTURE_PINCH_OUT - 1 };
    platform = (PlatformData){0};
    free(owned_title);
    owned_title = NULL;
    was_undecorated = false;
    SetSaveFileDataCallback(NULL);
    SetTraceLogCallback(NULL);
}

static int open_target(int width, int height, const char *title, unsigned flags, int *code)
{
    if (!rlb_main_thread()) return WRONG_THREAD;
    if (IsWindowReady()) return ALREADY_OPEN;
    // raylib 6.2 passes a null path to printf if getcwd fails.
    if (!GetWorkingDirectory()) {
        *code = errno;
        return WORKING_DIRECTORY;
    }
#if defined(PLATFORM_DESKTOP_GLFW)
    owned_title = strdup(title);
    if (!owned_title) return NO_TITLE_MEMORY;
    SetSaveFileDataCallback(save_screenshot);
#endif
    open_failure = OPEN_OK;
    glfw_code = 0;
    SetTraceLogCallback(capture_log);
    SetConfigFlags(flags);
    InitWindow(width, height, owned_title);
    *code = glfw_code;
    if (!IsWindowReady()) {
#if defined(PLATFORM_MEMORY)
        open_failure = FRAMEBUFFER_ALLOCATION;
#else
        if (!open_failure) open_failure = PLATFORM_INIT;
#endif
    } else if (!CORE.Storage.basePath) {
        *code = 0;
        open_failure = WORKING_DIRECTORY;
    }
#if defined(GRAPHICS_API_OPENGL_33)
    else if (!rlGetTextureIdDefault()) open_failure = DEFAULT_TEXTURE;
    else if (!rlGetShaderIdDefault()) open_failure = DEFAULT_SHADER;
#elif defined(PLATFORM_MEMORY)
    else if (!platform.pixels) open_failure = FRAMEBUFFER_ALLOCATION;
#endif
    if (open_failure) rlb_close();
#if defined(PLATFORM_DESKTOP_GLFW)
    // raylib 6.2 only resets GetFPS's static history when called before the first frame.
    else {
        (void)GetFPS();
#if defined(_GLFW_WIN32)
        glfwSetDropCallback(platform.handle, drop_callback);
#endif
    }
#endif
    return open_failure;
}

int rlb_open_config(int width, int height, const char *title, unsigned flags, int *code)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    return open_target(width, height, title, flags, code);
#else
    return BACKEND_UNAVAILABLE;
#endif
}

bool rlb_window_ready(void)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    return IsWindowReady();
#else
    return false;
#endif
}

int rlb_window_backend(void)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    return glfwGetPlatform();
#else
    return 0;
#endif
}

int rlb_memory_open(int width, int height, int *code)
{
#if defined(PLATFORM_MEMORY)
    return open_target(width, height, NULL, 0, code);
#else
    return BACKEND_UNAVAILABLE;
#endif
}

void rlb_memory_finish(void)
{
#if defined(PLATFORM_MEMORY)
    // With custom frame control, skip raylib 6.2's terminal poll and present explicitly.
    EndDrawing();
    SwapScreenBuffer();
#endif
}

bool rlb_memory_pixels(Color *out, size_t length)
{
#if defined(PLATFORM_MEMORY)
    size_t pixels = (size_t)CORE.Window.render.width*CORE.Window.render.height;
    if (!platform.pixels || length < pixels) return false;
    memcpy(out, platform.pixels, pixels*sizeof(Color));
    return true;
#else
    return false;
#endif
}

int rlb_finish(int *error)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    int before = screenshotCounter;
    save_status = NO_SAVE;
    save_errno = 0;
    EndDrawing();
    *error = save_errno;
    if (screenshotCounter != before && save_status == NO_SAVE) return EXPORT_FAILED;
    return save_status;
#else
    return 0;
#endif
}

size_t rlb_key_name(int key, unsigned char *out, size_t capacity, int *error)
{
    glfw_code = 0;
    const char *name = GetKeyName(key);
    *error = glfw_code;
    if (!name) return 0;
    size_t length = strlen(name);
    if (length <= capacity) memcpy(out, name, length);
    return length;
}

bool rlb_gamepad_mapped(int slot)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    return IsGamepadAvailable(slot) && rlb_mapped[slot];
#else
    return false;
#endif
}

size_t rlb_gamepad_name(int slot, unsigned char *out, size_t capacity)
{
    if (!IsGamepadAvailable(slot)) return 0;
    const char *name = GetGamepadName(slot);
    size_t length = strnlen(name, MAX_GAMEPAD_NAME_LENGTH);
    if (length <= capacity) memcpy(out, name, length);
    return length;
}

int rlb_gamepad_mapping(const char *mapping)
{
    glfw_code = 0;
    int applied = SetGamepadMappings(mapping);
    return glfw_code? glfw_code : applied? 0 : -1;
}

// raylib 6.2 casts the transformed float to int even when it is out of range.
static bool fits_mouse_coordinate(float value)
{
    return value >= -2147483648.0f && value < 2147483648.0f;
}

bool rlb_touch_x(int *x)
{
    if (!fits_mouse_coordinate(GetTouchPosition(0).x)) return false;
    *x = GetTouchX();
    return true;
}

bool rlb_touch_y(int *y)
{
    if (!fits_mouse_coordinate(GetTouchPosition(0).y)) return false;
    *y = GetTouchY();
    return true;
}

bool rlb_mouse_x(int *x)
{
    if (!fits_mouse_coordinate(GetMousePosition().x)) return false;
    *x = GetMouseX();
    return true;
}

bool rlb_mouse_y(int *y)
{
    if (!fits_mouse_coordinate(GetMousePosition().y)) return false;
    *y = GetMouseY();
    return true;
}

int rlb_set_mouse_position(int x, int y)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    // GLFW ignores unfocused warps and Wayland rejects physical ones, but raylib updates its cache first.
    if (!CORE.Input.Mouse.cursorLocked) {
        if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) return -1;
        if (x < INT16_MIN || x > INT16_MAX || y < INT16_MIN || y > INT16_MAX) return -2;
    }
    if (!glfwGetWindowAttrib(platform.handle, GLFW_FOCUSED)) return -3;
    Vector2 before = CORE.Input.Mouse.currentPosition;
    glfw_code = 0;
    SetMousePosition(x, y);
    if (glfw_code) CORE.Input.Mouse.currentPosition = before;
    return glfw_code;
#else
    return -1;
#endif
}

enum CursorMode { CURSOR_SHOW, CURSOR_HIDE, CURSOR_ENABLE, CURSOR_DISABLE };

int rlb_cursor_mode(int mode)
{
    glfw_code = 0;
    switch (mode) {
        case CURSOR_SHOW: ShowCursor(); break;
        case CURSOR_HIDE: HideCursor(); break;
#if defined(PLATFORM_DESKTOP_GLFW)
        case CURSOR_ENABLE: rlb_compat_cursor_lock(false); break;
        case CURSOR_DISABLE: rlb_compat_cursor_lock(true); break;
#else
        case CURSOR_ENABLE: EnableCursor(); break;
        case CURSOR_DISABLE: DisableCursor(); break;
#endif
    }
#if defined(PLATFORM_DESKTOP_GLFW)
    // ShowCursor and HideCursor leave raylib's lock flag and raw motion stale after a lock.
    if ((mode == CURSOR_SHOW || mode == CURSOR_HIDE) && CORE.Input.Mouse.cursorLocked) {
        CORE.Input.Mouse.cursorLocked = false;
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(platform.handle, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
        double x, y;
        glfwGetCursorPos(platform.handle, &x, &y);
        CORE.Input.Mouse.currentPosition = (Vector2){ (float)x, (float)y };
    }
#endif
    return glfw_code;
}

int rlb_set_mouse_cursor(int shape)
{
    glfw_code = 0;
#if defined(PLATFORM_DESKTOP_GLFW)
    rlb_compat_cursor(shape);
#else
    SetMouseCursor(shape);
#endif
    return glfw_code;
}

void rlb_mouse_position(Vector2 *position) { *position = GetMousePosition(); }
void rlb_mouse_delta(Vector2 *delta) { *delta = GetMouseDelta(); }
void rlb_mouse_wheel(Vector2 *wheel) { *wheel = GetMouseWheelMoveV(); }

void rlb_clear(const Color *color) { ClearBackground(*color); }

bool rlb_text(const char *text, int x, int y, int size, const Color *color)
{
    if (!GetFontDefault().texture.id) return false;
    DrawText(text, x, y, size, *color);
    return true;
}

bool rlb_measure_text(const char *text, int size, Vector2 *dimensions)
{
    Font font = GetFontDefault();
    if (!font.texture.id) return false;
    if (size < 10) size = 10;
    *dimensions = rlb_compat_text_size(font, text, (float)size, (float)(size/10));
    return true;
}

int rlb_texture_status(void)
{
    int status = TEX_OK;
    for (unsigned int code; (code = glGetError()) != GL_NO_ERROR;) {
        if (code == GL_OUT_OF_MEMORY) status = TEX_ALLOCATION;
        else if (!status) status = TEX_DEVICE;
    }
    return status;
}

bool rlb_texture_option(bool filter, int mode)
{
#if defined(PLATFORM_MEMORY)
    return filter ? mode <= TEXTURE_FILTER_BILINEAR : mode <= TEXTURE_WRAP_CLAMP;
#else
    if (!filter) return mode != TEXTURE_WRAP_MIRROR_CLAMP || GLAD_GL_EXT_texture_mirror_clamp;
    if (mode < TEXTURE_FILTER_ANISOTROPIC_4X) return true;
    return GLAD_GL_EXT_texture_filter_anisotropic &&
           RLGL.ExtSupported.maxAnisotropyLevel >= (4 << (mode - TEXTURE_FILTER_ANISOTROPIC_4X));
#endif
}

void rlb_target_clear(unsigned int id)
{
#if !defined(PLATFORM_MEMORY)
    // Unlike RLSW, GL leaves new render attachments uninitialized. Do not inherit an outer clip.
    float previous[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, previous);
    bool clipped = glIsEnabled(GL_SCISSOR_TEST);
    if (clipped) glDisable(GL_SCISSOR_TEST);
    rlEnableFramebuffer(id);
    ClearBackground(BLANK);
    rlDisableFramebuffer();
    glClearColor(previous[0], previous[1], previous[2], previous[3]);
    if (clipped) glEnable(GL_SCISSOR_TEST);
#endif
}

#if defined(PLATFORM_MEMORY)
#include "compat/6.2/readback.inc"
#endif
#include "window.inc"
#include "replay.inc"

#include "shaders.inc"
