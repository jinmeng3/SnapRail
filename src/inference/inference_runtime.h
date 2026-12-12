#pragma once
#include <windows.h>

#define INFERENCE_DLL_SEARCH (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)

/* Hold the model open while the engine opens it by name and reads its weights. */
static inline HANDLE inference_open_model(const WCHAR *path, DWORD min_bytes, DWORD max_bytes)
{
    HANDLE model = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                               FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (model == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
    LARGE_INTEGER size;
    char magic[4];
    DWORD got = 0;
    if (GetFileType(model) != FILE_TYPE_DISK || !GetFileSizeEx(model, &size) ||
        size.QuadPart < min_bytes || size.QuadPart > max_bytes ||
        !ReadFile(model, magic, sizeof magic, &got, NULL) || got != sizeof magic ||
        magic[0] != 'G' || magic[1] != 'G' || magic[2] != 'U' || magic[3] != 'F') {
        CloseHandle(model);
        return INVALID_HANDLE_VALUE;
    }
    return model;
}

/* A loaded plugin DLL is not necessarily registered with GGML. */
static inline void inference_register_vulkan(HMODULE ggml, const WCHAR *path)
{
    typedef void *(*BackendByName)(const char *);
    typedef void *(*BackendLoad)(const char *);
    BackendByName by_name = (BackendByName)(void *)GetProcAddress(ggml, "ggml_backend_reg_by_name");
    BackendLoad load = (BackendLoad)(void *)GetProcAddress(ggml, "ggml_backend_load");
    if (!load || (by_name && by_name("Vulkan"))) return;
    char utf8[MAX_PATH * 2 * 3];
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, utf8, sizeof utf8, NULL, NULL))
        load(utf8);
}
