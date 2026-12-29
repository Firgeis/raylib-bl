#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef struct GLFWwindow GLFWwindow;
#include "window.h"

int rlb_clipboard_read(bool png, Selection *out);

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); exit(1); \
} } while (0)

static HWND owner;

static void publish_text(const wchar_t *text)
{
    size_t size = (wcslen(text) + 1)*sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    CHECK(memory);
    void *data = GlobalLock(memory);
    CHECK(data);
    memcpy(data, text, size);
    GlobalUnlock(memory);
    CHECK(SetClipboardData(CF_UNICODETEXT, memory));
}

static LRESULT CALLBACK slow_owner(HWND window, UINT message, WPARAM wide, LPARAM value)
{
    if (message == WM_RENDERFORMAT && wide == CF_UNICODETEXT) {
        Sleep(2000);
        publish_text(L"x");
        return 0;
    }
    return DefWindowProcW(window, message, wide, value);
}

static DWORD WINAPI run_owner(void *ready)
{
    WNDCLASSW kind = { .lpfnWndProc = slow_owner, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"slow" };
    CHECK(RegisterClassW(&kind));
    owner = CreateWindowW(L"slow", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, kind.hInstance, NULL);
    CHECK(owner);
    CHECK(SetEvent(ready));
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}

static void put_clipboard(const wchar_t *text)
{
    CHECK(OpenClipboard(owner));
    if (GetClipboardOwner() != owner) {
        SetLastError(ERROR_SUCCESS);
        if (EnumClipboardFormats(0) || GetLastError() != ERROR_SUCCESS) {
            CloseClipboard();
            fprintf(stderr, "Refusing to replace an existing clipboard. Use an isolated session with an empty clipboard.\n");
            exit(1);
        }
    }
    CHECK(EmptyClipboard());
    if (text) publish_text(text);
    else SetClipboardData(CF_UNICODETEXT, NULL);
    CHECK(CloseClipboard());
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

static void clipboard_read_times_out(void)
{
    put_clipboard(NULL);
    Selection out;
    ULONGLONG start = GetTickCount64();
    CHECK(rlb_clipboard_read(false, &out) == WIN_TIMEOUT && !out.data);
    CHECK(GetTickCount64() - start < 1800);
    // The timed-out reader still holds the clipboard until the owner finishes rendering.
    while (!OpenClipboard(NULL)) {
        CHECK(GetTickCount64() - start < 5000);
        Sleep(10);
    }
    CHECK(GetClipboardOwner() == owner);
    CHECK(EmptyClipboard());
    CHECK(CloseClipboard());
}

int main(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "--isolated-clipboard")) {
        fprintf(stderr, "Run only in an isolated session with --isolated-clipboard.\n");
        return 1;
    }
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(ready);
    DWORD id;
    HANDLE thread = CreateThread(NULL, 0, run_owner, ready, 0, &id);
    CHECK(thread && WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    CloseHandle(ready);
    clipboard_converts_or_fails();
    clipboard_read_times_out();
    CHECK(PostThreadMessageW(id, WM_QUIT, 0, 0));
    CHECK(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
    CloseHandle(thread);
    return 0;
}
