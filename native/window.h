#ifndef RLB_WINDOW_H
#define RLB_WINDOW_H
#include <stdbool.h>
#include <stddef.h>

enum WindowStatus {
    WIN_UNSUPPORTED = -1, WIN_MONITOR = -2, WIN_MODE = -3, WIN_STATE = -4,
    WIN_RESIZABLE = -5, WIN_LIMITS = -6, WIN_ALLOCATION = -7, WIN_RANGE = -8,
    WIN_FOCUS = -9, WIN_TIMEOUT = -10, WIN_TRANSFER = -11, WIN_LARGE = -12,
    WIN_MISSING = -13
};

typedef struct { unsigned char *data; size_t length; } Selection;

#if defined(_GLFW_WAYLAND) || defined(_GLFW_X11) || defined(_GLFW_WIN32)
int rlb_wayland_output(GLFWwindow *handle);
bool rlb_can_activate(void);
int rlb_can_copy(size_t length);
int rlb_selection(bool png, Selection *out);
void rlb_store_drop(Selection data, int status);
#endif
#endif
