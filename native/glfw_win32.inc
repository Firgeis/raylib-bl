// Win32 counterparts of the X11 and Wayland hooks in glfw.c.
enum { READ_TIMEOUT_MS = 1000 };

int rlb_wayland_output(GLFWwindow *handle) { return -1; }

bool rlb_can_activate(void) { return true; }

int rlb_can_copy(size_t length) { return length > TRANSFER_LIMIT ? WIN_LARGE : 0; }

/// Appends exactly `units` UTF-16 code units, including a terminator only for drop paths.
static int append_utf8(Selection *out, size_t *capacity, const WCHAR *text, size_t units)
{
    if (!units) return 0;
    if (units > TRANSFER_LIMIT - out->length) return WIN_LARGE;
    int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)units, NULL, 0, NULL, NULL);
    if (!length) return WIN_TRANSFER;
    int status = reserve_selection(out, capacity, length);
    if (status) return status;
    char *dest = (char *)out->data + out->length;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)units, dest, length, NULL, NULL) != length)
        return WIN_TRANSFER;
    out->length += length;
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
        if (!png) {
            size_t units = size/sizeof(WCHAR);
            if (units > TRANSFER_LIMIT) units = TRANSFER_LIMIT + 1;
            size_t capacity = 0;
            status = append_utf8(out, &capacity, data, wcsnlen(data, units));
        } else if (size > TRANSFER_LIMIT) status = WIN_LARGE;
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
        if (!status) {
            *out = read->result;
            read->result = (Selection){0};
        }
    }
    release_read(read);
    return status;
}
