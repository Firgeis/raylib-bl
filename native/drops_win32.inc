enum { DROP_BYTES = 16 * 1024 * 1024, DROP_PATHS = 16384 };

/// Stores a drop as NUL-terminated UTF-8 paths, checking both limits before copying any of them.
// Replaces raylib's callback, which truncates every path to 260 bytes on Windows.
static void drop_callback(GLFWwindow *window, int count, const char **paths)
{
    if (count <= 0) return;
    Selection data = {0};
    int status = count > DROP_PATHS ? WIN_LARGE : 0;
    for (int i = 0; !status && i < count; i++) {
        size_t length = strnlen(paths[i], DROP_BYTES) + 1;
        if (length > DROP_BYTES - data.length) status = WIN_LARGE;
        else data.length += length;
    }
    if (!status && !(data.data = malloc(data.length))) status = WIN_ALLOCATION;
    if (status) data.length = 0;
    else {
        size_t at = 0;
        for (int i = 0; i < count; i++) {
            size_t length = strlen(paths[i]) + 1;
            memcpy(data.data + at, paths[i], length);
            at += length;
        }
    }
    rlb_store_drop(data, status);
}
