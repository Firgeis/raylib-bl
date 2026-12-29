#include "window.h"

_Static_assert(FLAG_VSYNC_HINT == 64 && FLAG_WINDOW_RESIZABLE == 4 && FLAG_WINDOW_UNDECORATED == 8 &&
               FLAG_WINDOW_HIDDEN == 128 && FLAG_WINDOW_TOPMOST == 4096 && FLAG_WINDOW_ALWAYS_RUN == 256 &&
               FLAG_WINDOW_MOUSE_PASSTHROUGH == 16384 && FLAG_WINDOW_TRANSPARENT == 16 &&
               FLAG_WINDOW_HIGHDPI == 8192 && FLAG_MSAA_4X_HINT == 32, "check Window.Options and Window.Flag");

typedef struct {
    Vector2 position;
    int width, height, mm_width, mm_height, refresh, length;
} MonitorInfo;

_Static_assert(sizeof(MonitorInfo) == 32 && sizeof(Selection) == 16, "check NativeMonitor and ClipboardData");

#if defined(PLATFORM_DESKTOP_GLFW)
static bool is_x11(void) { return glfwGetPlatform() == GLFW_PLATFORM_X11; }
static bool is_wayland(void) { return glfwGetPlatform() == GLFW_PLATFORM_WAYLAND; }
static bool is_win32(void) { return glfwGetPlatform() == GLFW_PLATFORM_WIN32; }
static bool monitor_mode(void) { return IsWindowFullscreen() || IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE); }

static int check_monitor(int index)
{
    if (index < 0 || index >= GetMonitorCount()) return WIN_MONITOR;
    if (GetMonitorWidth(index) <= 0 || GetMonitorHeight(index) <= 0)
        return glfw_code ? glfw_code : WIN_MODE;
    return glfw_code;
}
#endif

int rlb_window_title(const char *title)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    char *next = strdup(title);
    if (!next) return WIN_ALLOCATION;
    glfw_code = 0;
    SetWindowTitle(next);
    if (glfw_code) {
        CORE.Window.title = owned_title;
        free(next);
    } else {
        free(owned_title);
        owned_title = next;
    }
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_icons(Image *icons, size_t length)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (is_wayland()) return WIN_UNSUPPORTED;
    glfw_code = 0;
    if (!length) SetWindowIcon((Image){0});
    else if (length == 1) SetWindowIcon(icons[0]);
    else SetWindowIcons(icons, (int)length);
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_flag(unsigned int flag, bool enabled)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (flag == FLAG_WINDOW_TOPMOST && is_wayland()) return WIN_UNSUPPORTED;
    if (IsWindowState(flag) == enabled) return 0;
    if (monitor_mode() && flag != FLAG_VSYNC_HINT && flag != FLAG_WINDOW_ALWAYS_RUN) return WIN_STATE;
    if (flag == FLAG_WINDOW_MOUSE_PASSTHROUGH && enabled && !IsWindowState(FLAG_WINDOW_UNDECORATED)) return WIN_STATE;
    if (flag == FLAG_WINDOW_UNDECORATED && !enabled && IsWindowState(FLAG_WINDOW_MOUSE_PASSTHROUGH)) return WIN_STATE;
    if (flag == FLAG_WINDOW_RESIZABLE && !enabled && IsWindowMaximized()) return WIN_STATE;
    glfw_code = 0;
    if (enabled) SetWindowState(flag);
    else ClearWindowState(flag);
    if (glfw_code) CORE.Window.flags ^= flag;
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

enum WindowMode { WINDOWED, FULLSCREEN, BORDERLESS };

int rlb_window_mode(void)
{
    if (IsWindowFullscreen()) return FULLSCREEN;
    return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? BORDERLESS : WINDOWED;
}

int rlb_window_set_mode(int mode)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    int old = rlb_window_mode();
    if (old == mode) return 0;
    if (IsWindowHidden() || IsWindowMinimized() || IsWindowMaximized()) return WIN_STATE;
    glfw_code = 0;
    if (mode != WINDOWED || old == BORDERLESS) {
        int status = check_monitor(GetCurrentMonitor());
        if (status) return status;
    }
    if (old == FULLSCREEN) ToggleFullscreen();
    if (old == BORDERLESS) ToggleBorderlessWindowed();
    if (old != WINDOWED && was_undecorated) SetWindowState(FLAG_WINDOW_UNDECORATED);
    if (glfw_code) return glfw_code;
    if (mode != WINDOWED) {
        was_undecorated = IsWindowState(FLAG_WINDOW_UNDECORATED);
        if (mode == FULLSCREEN) ToggleFullscreen();
        else ToggleBorderlessWindowed();
    }
    if (glfw_code) return glfw_code;
    return rlb_window_mode() == mode ? 0 : WIN_MODE;
#else
    return WIN_UNSUPPORTED;
#endif
}

enum WindowAction { MAXIMIZE, MINIMIZE, RESTORE, FOCUS };

int rlb_window_action(int action)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (IsWindowHidden()) return WIN_STATE;
    glfw_code = 0;
    switch (action) {
        case MAXIMIZE:
            if (monitor_mode()) return WIN_STATE;
            if (!IsWindowState(FLAG_WINDOW_RESIZABLE)) return WIN_RESIZABLE;
            MaximizeWindow();
            break;
        case MINIMIZE: MinimizeWindow(); break;
        case RESTORE:
            if (monitor_mode()) return WIN_STATE;
            // RestoreWindow skips fixed-size windows, including iconified X11 windows.
            if (IsWindowState(FLAG_WINDOW_RESIZABLE)) RestoreWindow();
            else if (is_x11() || is_win32()) glfwRestoreWindow(platform.handle);
            else return WIN_UNSUPPORTED;
            break;
        case FOCUS:
            if (IsWindowMinimized()) return WIN_STATE;
            if (!rlb_can_activate()) return WIN_UNSUPPORTED;
            SetWindowFocused();
            break;
    }
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_opacity(float opacity)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (is_wayland()) return WIN_UNSUPPORTED;
    if (IsWindowState(FLAG_WINDOW_TRANSPARENT)) return WIN_STATE;
    glfw_code = 0;
    SetWindowOpacity(opacity);
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_position(Vector2 *out)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (is_wayland()) return WIN_UNSUPPORTED;
    glfw_code = 0;
    *out = GetWindowPosition();
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_move(int x, int y)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (is_wayland()) return WIN_UNSUPPORTED;
    if (monitor_mode()) return WIN_STATE;
    glfw_code = 0;
    Point before = CORE.Window.position;
    SetWindowPosition(x, y);
    if (glfw_code) CORE.Window.position = before;
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_scale(Vector2 *out)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    glfw_code = 0;
    *out = GetWindowScaleDPI();
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

enum ResizeKind { SET_SIZE, MIN_SIZE, MAX_SIZE };

int rlb_window_resize(int kind, int width, int height)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    if (monitor_mode()) return WIN_STATE;
    if (kind != SET_SIZE && !IsWindowState(FLAG_WINDOW_RESIZABLE)) return WIN_RESIZABLE;
    if (kind == SET_SIZE && (IsWindowMaximized() || IsWindowMinimized())) return WIN_STATE;
    glfw_code = 0;
    Size before = CORE.Window.screen, min = CORE.Window.screenMin, max = CORE.Window.screenMax;
    if (width && height && IsWindowState(FLAG_WINDOW_HIGHDPI) && (is_x11() || is_win32())) {
        Vector2 scale = GetWindowScaleDPI();
        float w = roundf(width * scale.x), h = roundf(height * scale.y);
        if (!(w >= 1 && h >= 1 && w <= 65535 && h <= 65535)) return WIN_RANGE;
        width = (int)w;
        height = (int)h;
    }
    if (width && height &&
        ((kind != MAX_SIZE && max.width && (width > (int)max.width || height > (int)max.height)) ||
         (kind != MIN_SIZE && min.width && (width < (int)min.width || height < (int)min.height)))) return WIN_LIMITS;
    switch (kind) {
        case MIN_SIZE: SetWindowMinSize(width, height); break;
        case MAX_SIZE: SetWindowMaxSize(width, height); break;
        default:
            // SetWindowSize caches the requested pixels as the logical size. X11 reports a resize later and
            // Win32 reports nothing when the size is unchanged, so leave the cache to the size callback.
            if (is_x11() || is_win32()) glfwSetWindowSize(platform.handle, width, height);
            else SetWindowSize(width, height);
            break;
    }
    if (glfw_code) {
        CORE.Window.screen = before;
        CORE.Window.screenMin = min;
        CORE.Window.screenMax = max;
    }
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_current_monitor(int *index)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    glfw_code = 0;
    if (!GetMonitorCount()) *index = -1;
    else *index = is_wayland() ? rlb_wayland_output(platform.handle) : GetCurrentMonitor();
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_monitor_info(int index, MonitorInfo *out, unsigned char *name, size_t capacity)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    glfw_code = 0;
    if (index < 0 || index >= GetMonitorCount()) return WIN_MONITOR;
    out->width = GetMonitorWidth(index);
    out->height = GetMonitorHeight(index);
    out->position = GetMonitorPosition(index);
    out->mm_width = GetMonitorPhysicalWidth(index);
    out->mm_height = GetMonitorPhysicalHeight(index);
    out->refresh = GetMonitorRefreshRate(index);
    const char *text = GetMonitorName(index);
    if (glfw_code) return glfw_code;
    if (!text || out->width <= 0 || out->height <= 0) return WIN_MODE;
    size_t n = strlen(text);
    if (n > capacity) return WIN_RANGE;
    memcpy(name, text, n);
    out->length = (int)n;
    return 0;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_window_monitor(int index)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    glfw_code = 0;
    int status = check_monitor(index);
    if (status) return status;
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) return WIN_STATE;
    if (is_wayland() && !IsWindowFullscreen()) return WIN_UNSUPPORTED;
    SetWindowMonitor(index);
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_clipboard_write(const char *text)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    int status = rlb_can_copy(strlen(text));
    if (status) return status;
    glfw_code = 0;
    SetClipboardText(text);
    return glfw_code;
#else
    return WIN_UNSUPPORTED;
#endif
}

int rlb_clipboard_read(bool png, Selection *out)
{
#if defined(PLATFORM_DESKTOP_GLFW)
    return rlb_selection(png, out);
#else
    return WIN_UNSUPPORTED;
#endif
}

void rlb_clipboard_take(const Selection *in, unsigned char *bytes, size_t count)
{
    if (in->length && count >= in->length) memcpy(bytes, in->data, in->length);
    free(in->data);
}
