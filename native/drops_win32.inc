enum { DROP_PATHS = 16384 };

static int append_drop_path(HDROP drop, UINT index, Selection *out, size_t *capacity)
{
    UINT units = DragQueryFileW(drop, index, NULL, 0);
    if (!units) return WIN_TRANSFER;
    if (units >= TRANSFER_LIMIT - out->length) return WIN_LARGE;
    WCHAR *path = malloc((units + 1)*sizeof(WCHAR));
    if (!path) return WIN_ALLOCATION;
    int status = WIN_TRANSFER;
    if (DragQueryFileW(drop, index, path, units + 1) == units)
        status = append_utf8(out, capacity, path, units + 1);
    free(path);
    return status;
}

/// Borrows GLFW's drop handle and publishes the entire NUL-separated batch or one error.
void rlb_win32_drop(HDROP drop)
{
    UINT count = DragQueryFileW(drop, 0xffffffff, NULL, 0);
    Selection data = {0};
    size_t capacity = 0;
    int status = count > DROP_PATHS ? WIN_LARGE : 0;
    for (UINT i = 0; !status && i < count; i++)
        status = append_drop_path(drop, i, &data, &capacity);
    if (status) {
        free(data.data);
        data = (Selection){0};
    }
    rlb_store_drop(data, status);
}
