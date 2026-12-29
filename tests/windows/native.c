// Native checks for the Windows-only C code. Run with `make test-windows`, once per backend.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "raylib.h"
typedef struct GLFWwindow GLFWwindow;
#include "window.h"

void rlb_close(void);

static int failures;
#define CHECK(condition) \
    ((condition) ? (void)0 : (void)(failures++, fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition)))

#if defined(PLATFORM_MEMORY)
int rlb_memory_open(int width, int height, int *code);

static void memory_opens_and_closes_twice(void)
{
    for (int i = 0; i < 2; i++) {
        int code = 0;
        CHECK(rlb_memory_open(64, 32, &code) == 0);
        CHECK(IsWindowReady() && GetScreenWidth() == 64 && GetScreenHeight() == 32);
        rlb_close();
        CHECK(!IsWindowReady());
    }
}
#else
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER_SHOW
// windows.h and raylib.h share a few names.
#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#undef CloseWindow
#undef ShowCursor

int rlb_open_config(int width, int height, const char *title, unsigned flags, int *code);
int rlb_window_resize(int kind, int width, int height);
int rlb_clipboard_read(bool png, Selection *out);
bool rlb_drop_pending(void);
int rlb_drop_size(void);
void rlb_drop_take(unsigned char *bytes, size_t length);

static HWND window;

static void send_drop(const wchar_t *const *paths, int count)
{
    size_t units = 1;
    for (int i = 0; i < count; i++) units += wcslen(paths[i]) + 1;
    HGLOBAL memory = GlobalAlloc(GHND, sizeof(DROPFILES) + units*sizeof(wchar_t));
    DROPFILES *drop = GlobalLock(memory);
    drop->pFiles = sizeof *drop;
    drop->fWide = TRUE;
    wchar_t *at = (wchar_t *)(drop + 1);
    for (int i = 0; i < count; i++) {
        wcscpy(at, paths[i]);
        at += wcslen(paths[i]) + 1;
    }
    GlobalUnlock(memory);
    SendMessageW(window, WM_DROPFILES, (WPARAM)memory, 0);
}

static void drops_keep_long_unicode_paths(void)
{
    static wchar_t longer[400] = L"C:\\";
    for (int i = 0; i < 300; i++) longer[3 + i] = L'\x00e9';
    const wchar_t *paths[] = { longer, L"\\\\server\\share\\b" };
    send_drop(paths, 2);
    CHECK(rlb_drop_pending());
    static const char second[] = "\\\\server\\share\\b";
    int size = rlb_drop_size();
    CHECK(size == 3 + 600 + 1 + (int)sizeof second);
    if (size <= 0) return;
    unsigned char *bytes = malloc(size);
    rlb_drop_take(bytes, size);
    CHECK(strlen((char *)bytes) == 603 && !memcmp(bytes + 604, second, sizeof second));
    CHECK(!rlb_drop_pending() && rlb_drop_size() == 0);
    free(bytes);
}

static void drops_reject_unpaired_surrogates(void)
{
    const wchar_t *paths[] = { L"C:\\good", L"C:\\file-\xd800.txt" };
    send_drop(paths, 1);
    send_drop(paths, 2);
    CHECK(rlb_drop_pending());
    CHECK(rlb_drop_size() == WIN_TRANSFER);
    CHECK(!rlb_drop_pending());

    const wchar_t *low[] = { L"C:\\file-\xdc00.txt" };
    send_drop(low, 1);
    CHECK(rlb_drop_size() == WIN_TRANSFER);
    CHECK(rlb_drop_size() == 0);
}

static void drops_keep_replacement_characters_and_surrogate_pairs(void)
{
    const wchar_t *paths[] = { L"C:\\file-\xfffd.txt", L"D:\\\xd83d\xde00" };
    static const char expected[] = "C:\\file-\xef\xbf\xbd.txt\0D:\\\xf0\x9f\x98\x80";
    send_drop(paths, 2);
    CHECK(rlb_drop_size() == sizeof expected);
    unsigned char bytes[sizeof expected] = {0};
    rlb_drop_take(bytes, sizeof bytes);
    CHECK(!memcmp(bytes, expected, sizeof expected));
    CHECK(!rlb_drop_pending());
}

static void drops_reject_too_many_paths(void)
{
    enum { COUNT = 16385 };
    static const wchar_t *paths[COUNT];
    for (int i = 0; i < COUNT; i++) paths[i] = L"C:\\a";
    send_drop(paths, COUNT);
    CHECK(rlb_drop_size() == WIN_LARGE);
    CHECK(rlb_drop_size() == 0);
}

static void expect_size(int width, int height)
{
    PollInputEvents();
    CHECK(GetScreenWidth() == width && GetScreenHeight() == height);
}

static void resize_updates_the_cached_size(void)
{
    CHECK(rlb_window_resize(0, 500, 300) == 0);
    expect_size(500, 300);
    // No size message arrives for an unchanged size.
    CHECK(rlb_window_resize(0, 500, 300) == 0);
    expect_size(500, 300);
}

static void put_clipboard(const wchar_t *text)
{
    size_t size = (wcslen(text) + 1)*sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    memcpy(GlobalLock(memory), text, size);
    GlobalUnlock(memory);
    CHECK(OpenClipboard(window));
    EmptyClipboard();
    CHECK(SetClipboardData(CF_UNICODETEXT, memory) != NULL);
    CloseClipboard();
}

static void clipboard_converts_or_fails(void)
{
    Selection out;
    put_clipboard(L"caf\x00e9");
    CHECK(rlb_clipboard_read(false, &out) == 0 && out.length == 5 && !memcmp(out.data, "caf\xc3\xa9", 5));
    free(out.data);
    put_clipboard(L"");
    CHECK(rlb_clipboard_read(false, &out) == 0 && out.length == 0 && !out.data);
    put_clipboard(L"a\xd800z");
    CHECK(rlb_clipboard_read(false, &out) == WIN_TRANSFER && !out.data);
}

// An owner that takes longer than the read deadline to render its text.
static LRESULT CALLBACK slow_owner(HWND owner, UINT message, WPARAM wide, LPARAM value)
{
    if (message == WM_RENDERFORMAT) {
        Sleep(2000);
        HGLOBAL memory = GlobalAlloc(GHND, 2*sizeof(wchar_t));
        *(wchar_t *)GlobalLock(memory) = L'x';
        GlobalUnlock(memory);
        SetClipboardData(CF_UNICODETEXT, memory);
        return 0;
    }
    return DefWindowProcW(owner, message, wide, value);
}

static DWORD WINAPI run_slow_owner(void *ready)
{
    WNDCLASSW kind = { .lpfnWndProc = slow_owner, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"slow" };
    RegisterClassW(&kind);
    HWND owner = CreateWindowW(L"slow", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, kind.hInstance, NULL);
    OpenClipboard(owner);
    EmptyClipboard();
    SetClipboardData(CF_UNICODETEXT, NULL);
    CloseClipboard();
    SetEvent(ready);
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}

static void clipboard_read_times_out(void)
{
    // Give up ownership first. Emptying another window's clipboard would wait on this blocked thread.
    CHECK(OpenClipboard(NULL));
    EmptyClipboard();
    CloseClipboard();
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    DWORD id;
    HANDLE thread = CreateThread(NULL, 0, run_slow_owner, ready, 0, &id);
    CHECK(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    Selection out;
    ULONGLONG start = GetTickCount64();
    CHECK(rlb_clipboard_read(false, &out) == WIN_TIMEOUT && !out.data);
    CHECK(GetTickCount64() - start < 1800);
    Sleep(1500);
    PostThreadMessageW(id, WM_QUIT, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    CloseHandle(ready);
}
#endif

int main(void)
{
#if defined(PLATFORM_MEMORY)
    memory_opens_and_closes_twice();
#else
    int code = 0;
    CHECK(rlb_open_config(320, 200, "raylib-bl tests", 0, &code) == 0);
    if (!IsWindowReady()) return 1;
    window = GetWindowHandle();
    drops_keep_long_unicode_paths();
    drops_reject_unpaired_surrogates();
    drops_keep_replacement_characters_and_surrogate_pairs();
    drops_reject_too_many_paths();
    resize_updates_the_cached_size();
    clipboard_converts_or_fails();
    clipboard_read_times_out();
    rlb_close();
#endif
    fprintf(stderr, "%d failures\n", failures);
    return failures != 0;
}
