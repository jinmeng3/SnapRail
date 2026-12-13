/* Encode beside the destination so the final move never exposes a partial image. */
#include "image.h"

bool image_encode_file(const WCHAR *temporary, const uint32_t *px, int stride, int w, int h, const WCHAR *path);

static bool publish(const WCHAR *path, WCHAR *numbered, const uint32_t *px, int stride, int w, int h)
{
    if (!path || !*path || !px || w <= 0 || h <= 0 || stride < w || (int64_t)w * h > (1 << 28))
        return false;

    DWORD capacity = GetFullPathNameW(path, 0, NULL, NULL);
    if (!capacity || capacity > 32768)
        return false;
    WCHAR *storage = mem_alloc(((size_t)capacity * 2 + 48) * sizeof *storage);
    if (!storage)
        return false;
    WCHAR *absolute = storage + 8, *name = NULL;
    WCHAR *temporary = absolute + capacity + 4;
    DWORD length = GetFullPathNameW(path, capacity, absolute, &name);
    bool ok = false;
    if (!length || length >= capacity || !name || !*name)
        goto done;

    WCHAR *destination = absolute;
    bool unc = absolute[0] == L'\\' && absolute[1] == L'\\';
    if ((length + 3 >= MAX_PATH || name - absolute > MAX_PATH - 32) &&
        (!unc || (absolute[2] != L'?' && absolute[2] != L'.'))) {
        if (unc) {
            destination -= 6;
            memcpy(destination, L"\\\\?\\UNC\\", 8 * sizeof *destination);
        } else {
            destination -= 4;
            memcpy(destination, L"\\\\?\\", 4 * sizeof *destination);
        }
    }
    size_t directory = name - destination;
    memcpy(temporary, destination, directory * sizeof *temporary);
    WCHAR marker = *name == L'~' ? L'.' : L'~';
    static volatile LONG serial;
    HANDLE file;
    for (;;) {
        DWORD number = (DWORD)InterlockedIncrement(&serial);
        wsprintfW(temporary + directory, L"%csnaprail-%08lx-%08lx.tmp", marker, GetCurrentProcessId(), number);
        file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE)
            break;
        DWORD error = GetLastError();
        if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS)
            goto done;
    }
    CloseHandle(file);

    if (image_encode_file(temporary, px, stride, w, h, path)) {
        if (!numbered) {
            ok = MoveFileExW(temporary, destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        } else {
            WCHAR *extension = absolute + length - 4;
            for (int i = 1; i <= 99; ++i) {
                if (i > 1)
                    wsprintfW(extension, L"_%d.png", i);
                if (MoveFileExW(temporary, destination, MOVEFILE_WRITE_THROUGH)) {
                    if (i > 1)
                        lstrcpyW(numbered + lstrlenW(numbered) - 4, extension);
                    ok = true;
                    break;
                }
                DWORD error = GetLastError();
                if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS)
                    break;
            }
        }
    }
    if (!ok)
        DeleteFileW(temporary);
done:
    mem_free(storage);
    return ok;
}

bool image_save(const WCHAR *path, const uint32_t *px, int stride, int w, int h)
{
    return publish(path, NULL, px, stride, w, h);
}

bool image_save_next_png(WCHAR *path, int cap, const uint32_t *px, int stride, int w, int h)
{
    int length = lstrlenW(path);
    if (length < 4 || length + 3 >= cap || !arg_eq(path + length - 4, L".png"))
        return false;
    return publish(path, path, px, stride, w, h);
}
