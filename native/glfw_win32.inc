// Win32 counterparts of the X11 and Wayland hooks in glfw.c.
enum { TRANSFER_LIMIT = 16 * 1024 * 1024, READ_TIMEOUT_MS = 1000 };

int rlb_wayland_output(GLFWwindow *handle) { return -1; }

bool rlb_can_activate(void) { return true; }

int rlb_can_copy(size_t length) { return length > TRANSFER_LIMIT ? WIN_LARGE : 0; }

/// Converts at most `capacity` UTF-16 units, stopping at a NUL. Unpaired surrogates fail.
static int utf8_selection(const WCHAR *text, size_t capacity, Selection *out)
{
    // One unit needs at least one byte, so there is no reason to scan past the limit.
    size_t units = wcsnlen(text, capacity > TRANSFER_LIMIT ? TRANSFER_LIMIT + 1 : capacity);
    if (!units) return 0;
    if (units > TRANSFER_LIMIT) return WIN_LARGE;
    int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)units, NULL, 0, NULL, NULL);
    if (length <= 0) return WIN_TRANSFER;
    if (length > TRANSFER_LIMIT) return WIN_LARGE;
    if (!(out->data = malloc(length))) return WIN_ALLOCATION;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)units, (char *)out->data, length,
                            NULL, NULL) != length) {
        free(out->data);
        out->data = NULL;
        return WIN_TRANSFER;
    }
    out->length = length;
    return 0;
}

static int copy_clipboard(UINT format, bool png, Selection *out)
{
    if (!OpenClipboard(NULL)) return WIN_TRANSFER;
    int status = WIN_TRANSFER;
    HANDLE handle = GetClipboardData(format);
    const void *data = handle ? GlobalLock(handle) : NULL;
    if (data) {
        size_t size = GlobalSize(handle);
        if (!png) status = utf8_selection(data, size/sizeof(WCHAR), out);
        else if (size > TRANSFER_LIMIT) status = WIN_LARGE;
        else if (!size) status = 0;
        else if (!(out->data = malloc(size))) status = WIN_ALLOCATION;
        else {
            memcpy(out->data, data, size);
            out->length = size;
            status = 0;
        }
        GlobalUnlock(handle);
    }
    CloseClipboard();
    return status;
}

typedef struct {
    UINT format;
    bool png;
    Selection result;
    int status;
    HANDLE done;
    volatile LONG owners;
} ClipboardRead;

static void release_read(ClipboardRead *read)
{
    if (InterlockedDecrement(&read->owners)) return;
    free(read->result.data);
    CloseHandle(read->done);
    free(read);
}

static DWORD WINAPI read_thread(void *argument)
{
    ClipboardRead *read = argument;
    read->status = copy_clipboard(read->format, read->png, &read->result);
    SetEvent(read->done);
    release_read(read);
    return 0;
}

// Text is converted to UTF-8. Images are read only from apps that publish the "PNG" format.
// GetClipboardData blocks while the owner renders and takes no timeout, so it runs on its own thread.
// A thread that misses the deadline frees its result when the owner eventually answers.
int rlb_selection(bool png, Selection *out)
{
    *out = (Selection){0};
    UINT format = png ? RegisterClipboardFormatW(L"PNG") : CF_UNICODETEXT;
    if (!format || !IsClipboardFormatAvailable(format)) return WIN_MISSING;

    ClipboardRead *read = calloc(1, sizeof *read);
    if (!read) return WIN_ALLOCATION;
    *read = (ClipboardRead){ .format = format, .png = png, .owners = 2 };
    read->done = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE thread = read->done ? CreateThread(NULL, 0, read_thread, read, 0, NULL) : NULL;
    if (!thread) {
        if (read->done) CloseHandle(read->done);
        free(read);
        return WIN_TRANSFER;
    }
    CloseHandle(thread);
    int status = WIN_TIMEOUT;
    if (WaitForSingleObject(read->done, READ_TIMEOUT_MS) == WAIT_OBJECT_0) {
        status = read->status;
        *out = read->result;
        read->result = (Selection){0};
    }
    release_read(read);
    return status;
}
