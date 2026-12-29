#include "rglfw.c"
#include "window.h"

enum { TRANSFER_LIMIT = 16 * 1024 * 1024 };

static int reserve_selection(Selection *out, size_t *capacity, size_t count)
{
    if (count > TRANSFER_LIMIT - out->length) return WIN_LARGE;
    if (*capacity < out->length + count) {
        size_t next = *capacity ? *capacity * 2 : 4096;
        while (next < out->length + count) next *= 2;
        unsigned char *bytes = realloc(out->data, next);
        if (!bytes) return WIN_ALLOCATION;
        *capacity = next;
        out->data = bytes;
    }
    return 0;
}

#if defined(_GLFW_WIN32)
#include "glfw_win32.inc"
#include "drops_win32.inc"
#else
#include <signal.h>
#include <poll.h>
#include <unistd.h>

int rlb_wayland_output(GLFWwindow *handle)
{
#if defined(_GLFW_WAYLAND)
    const _GLFWwindow *window = (const _GLFWwindow *)handle;
    if (!window || _glfw.platform.platformID != GLFW_PLATFORM_WAYLAND) return -1;
    for (int i = 0; i < _glfw.monitorCount; i++) {
        if (window->monitor == _glfw.monitors[i]) return i;
    }
    for (size_t j = 0; j < window->wl.outputScaleCount; j++) {
        for (int i = 0; i < _glfw.monitorCount; i++) {
            if (window->wl.outputScales[j].output == _glfw.monitors[i]->wl.output) return i;
        }
    }
#endif
    return -1;
}

bool rlb_can_activate(void)
{
#if defined(_GLFW_WAYLAND)
    if (_glfw.platform.platformID == GLFW_PLATFORM_WAYLAND)
        return _glfw.wl.activationManager && _glfw.wl.seat && _glfw.wl.serial;
#endif
    return true;
}

int rlb_can_copy(size_t length)
{
    if (length > TRANSFER_LIMIT) return WIN_LARGE;
#if defined(_GLFW_WAYLAND)
    if (_glfw.platform.platformID == GLFW_PLATFORM_WAYLAND) {
        if (!_glfw.wl.dataDeviceManager || !_glfw.wl.dataDevice) return WIN_UNSUPPORTED;
        if (!_glfw.wl.keyboardFocus || !_glfw.wl.serial) return WIN_FOCUS;
        return 0;
    }
#endif
    // GLFW serves X11 text in one ChangeProperty request without INCR.
    return length > 256*1024 - 64 ? WIN_LARGE : 0;
}

static double transfer_remaining(uint64_t start)
{
    return 1.0 - (double)(_glfwPlatformGetTimerValue() - start)/_glfwPlatformGetTimerFrequency();
}

int rlb_transfer_wait(int fd, short events, uint64_t start)
{
    struct pollfd p = { .fd = fd, .events = events };
    double seconds = transfer_remaining(start);
    return seconds > 0 && _glfwPollPOSIX(&p, 1, &seconds);
}

static int append_selection(Selection *out, size_t *capacity, const void *data, size_t count)
{
    if (!count) return 0;
    int status = reserve_selection(out, capacity, count);
    if (status) return status;
    memcpy(out->data + out->length, data, count);
    out->length += count;
    return 0;
}

#if defined(_GLFW_WAYLAND)
int rlb_send_selection(int fd, const char *text, size_t length)
{
    // A closed Wayland pipe sends SIGPIPE. Block only on the calling thread, preserving pending signals.
    sigset_t set, prev, pending;
    sigemptyset(&set);
    sigaddset(&set, SIGPIPE);
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 ||
        pthread_sigmask(SIG_BLOCK, &set, &prev) != 0) return 0;
    sigpending(&pending);
    uint64_t start = _glfwPlatformGetTimerValue();
    while (length && rlb_transfer_wait(fd, POLLOUT, start)) {
        ssize_t n = write(fd, text, length);
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n < 0 && errno == EPIPE && !sigismember(&pending, SIGPIPE)) {
            struct timespec zero = {0};
            while (sigtimedwait(&set, NULL, &zero) < 0 && errno == EINTR) {}
        }
        if (n <= 0) break;
        length -= n;
        text += n;
    }
    pthread_sigmask(SIG_SETMASK, &prev, NULL);
    return !length;
}

static int receive_offer(struct wl_data_offer *offer, const char *mime, Selection *out)
{
    size_t capacity = 0;
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) return WIN_TRANSFER;
    wl_data_offer_receive(offer, mime, fds[1]);
    close(fds[1]);
    uint64_t start = _glfwPlatformGetTimerValue();
    int status = 0;
    while (wl_display_flush(_glfw.wl.display) < 0) {
        if (errno != EAGAIN) { status = WIN_TRANSFER; break; }
        if (!rlb_transfer_wait(wl_display_get_fd(_glfw.wl.display), POLLOUT, start)) { status = WIN_TIMEOUT; break; }
    }
    while (!status) {
        if (!rlb_transfer_wait(fds[0], POLLIN, start)) { status = WIN_TIMEOUT; break; }
        unsigned char block[16384];
        ssize_t n = read(fds[0], block, sizeof block);
        if (n == 0) break;
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { status = WIN_TRANSFER; break; }
        status = append_selection(out, &capacity, block, n);
    }
    close(fds[0]);
    return status;
}

void rlb_wayland_drop(void)
{
    Selection data = {0};
    int status = receive_offer(_glfw.wl.dragOffer, "text/uri-list", &data);
    rlb_store_drop(data, status);
}

static int receive_wayland(bool png, Selection *out)
{
    if (!_glfw.wl.dataDevice) return WIN_UNSUPPORTED;
    if (!_glfw.wl.keyboardFocus) return WIN_FOCUS;
    size_t capacity = 0;
    if (_glfw.wl.selectionSource) {
        if (png) return WIN_MISSING;
        const char *text = _glfw.wl.clipboardString;
        return append_selection(out, &capacity, text, strlen(text));
    }
    if (!_glfw.wl.selectionOffer || !(png ? _glfw.wl.selectionPng : _glfw.wl.selectionText))
        return WIN_MISSING;
    return receive_offer(_glfw.wl.selectionOffer, png ? "image/png" : "text/plain;charset=utf-8", out);
}
#endif

#if defined(_GLFW_X11)
int rlb_x11_drop(Window requestor, Atom property)
{
    int status = WIN_TRANSFER;
    Selection data = {0};
    if (property == _glfw.x11.XdndSelection) {
        Atom type;
        int format;
        unsigned long count, after;
        unsigned char *bytes = NULL;
        int result = XGetWindowProperty(_glfw.x11.display, requestor, property, 0, TRANSFER_LIMIT/4,
                                        True, AnyPropertyType, &type, &format, &count, &after, &bytes);
        if (result == Success && after) {
            XDeleteProperty(_glfw.x11.display, requestor, property);
            status = WIN_LARGE;
        } else if (result == Success && type == _glfw.x11.text_uri_list && format == 8 && count) {
            size_t capacity = 0;
            status = append_selection(&data, &capacity, bytes, count);
        }
        if (bytes) XFree(bytes);
    }
    rlb_store_drop(data, status);
    return status == 0;
}

static int receive_property(Window requestor, Atom target, Selection *out)
{
    Display *display = _glfw.x11.display;
    const Atom property = _glfw.x11.GLFW_SELECTION;
    const uint64_t start = _glfwPlatformGetTimerValue();
    XConvertSelection(display, _glfw.x11.CLIPBOARD, target, property, requestor, CurrentTime);
    XEvent response, event;
    while (!XCheckTypedWindowEvent(display, requestor, SelectionNotify, &response)) {
        if (!rlb_transfer_wait(ConnectionNumber(display), POLLIN, start)) return WIN_TIMEOUT;
    }
    if (response.xselection.property == None) return WIN_MISSING;
    if (response.xselection.target != target || response.xselection.property != property ||
        response.xselection.selection != _glfw.x11.CLIPBOARD) return WIN_TRANSFER;
    XCheckIfEvent(display, &event, isSelPropNewValueNotify, (XPointer)&response);
    size_t capacity = 0;
    bool incremental = false;
    for (;;) {
        if (transfer_remaining(start) <= 0) return WIN_TIMEOUT;
        Atom type;
        int format;
        unsigned long count, after;
        unsigned char *bytes = NULL;
        int result = XGetWindowProperty(display, requestor, property, 0, TRANSFER_LIMIT/4, True,
                                        AnyPropertyType, &type, &format, &count, &after, &bytes);
        int status = 0;
        if (result != Success) status = WIN_TRANSFER;
        else if (after) status = WIN_LARGE;
        else if (!incremental && type == _glfw.x11.INCR && format == 32) incremental = true;
        else if (type != target || format != 8) status = WIN_TRANSFER;
        else status = append_selection(out, &capacity, bytes, count);
        if (bytes) XFree(bytes);
        if (status || !incremental || (!count && type == target)) return status;
        while (!XCheckIfEvent(display, &event, isSelPropNewValueNotify, (XPointer)&response)) {
            if (!rlb_transfer_wait(ConnectionNumber(display), POLLIN, start)) return WIN_TIMEOUT;
        }
    }
}

static int receive_x11(bool png, Selection *out)
{
    Display *display = _glfw.x11.display;
    Window owner = XGetSelectionOwner(display, _glfw.x11.CLIPBOARD);
    if (owner == None) return WIN_MISSING;
    if (owner == _glfw.x11.helperWindowHandle) {
        if (png || !_glfw.x11.clipboardString) return WIN_MISSING;
        size_t capacity = 0;
        const char *text = _glfw.x11.clipboardString;
        return append_selection(out, &capacity, text, strlen(text));
    }
    // Use a private requestor so replies arriving after a timeout cannot satisfy the next read.
    XSetWindowAttributes attr = { .event_mask = PropertyChangeMask };
    Window requestor = XCreateWindow(display, _glfw.x11.root, 0, 0, 1, 1, 0, 0, InputOnly,
                                     CopyFromParent, CWEventMask, &attr);
    Atom target = png ? XInternAtom(display, "image/png", False) : _glfw.x11.UTF8_STRING;
    int status = receive_property(requestor, target, out);
    XDestroyWindow(display, requestor);
    XFlush(display);
    return status;
}
#endif

int rlb_selection(bool png, Selection *out)
{
    *out = (Selection){0};
    int status = WIN_UNSUPPORTED;
#if defined(_GLFW_WAYLAND)
    if (_glfw.platform.platformID == GLFW_PLATFORM_WAYLAND) status = receive_wayland(png, out);
#endif
#if defined(_GLFW_X11)
    if (_glfw.platform.platformID == GLFW_PLATFORM_X11) status = receive_x11(png, out);
#endif
    if (status) {
        free(out->data);
        *out = (Selection){0};
    }
    return status;
}
#endif
