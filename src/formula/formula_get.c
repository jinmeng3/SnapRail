#include "formula.h"
#include "ocr.h"
#include "resource.h"

/* Source assets are selected by the user in the formula settings page. */
#define FORMULA_RUNTIME_MAX_BYTES (64u * 1024u * 1024u)

typedef struct { const WCHAR *name; DWORD size; int resource; } FormulaFile;
static const FormulaFile files[] = {
    {L"texo-distill-q8_0.gguf", FORMULA_MODEL_BYTES},
    /* CrispEmbed and GGML DLL sizes vary by build. */
    {L"crispembed.dll", 0},
    {L"ggml.dll", 0},
    {L"ggml-base.dll", 0},
    {L"ggml-cpu.dll", 0},
    {L"ggml-vulkan.dll", 0},
    {L"vcruntime140.dll", 0},
    {L"vcruntime140_1.dll", 0},
    {L"msvcp140_1.dll", 0},
    {L"msvcp140.dll", 0},
    {L"Apache-2.0.txt", 11560u},
    {L"LICENSE", 4850u},
    {L"NOTICE.marker", 4252u},
    {L"NOTICE.sheenbidi", 433u},
    {L"NOTICE.teleocr", 3276u},
    {L"SnapRail_formula.dll", 0, IDR_FORMULA_ENGINE},
    {L"LICENSE-FormulaEngine.txt", 0, IDR_FORMULA_ENGINE_LICENSE},
};

static bool paths(const WCHAR *name, WCHAR *dir, WCHAR *path, WCHAR *tmp, int cap);
static bool formula_delete_if_present(const WCHAR *path);
static bool formula_remove_empty_dir(const WCHAR *path);
static bool app_dir(WCHAR *dir, int cap)
{
    DWORD n = GetModuleFileNameW(NULL, dir, cap - 16);
    if (!n || n >= (DWORD)(cap - 16)) return false;
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    if (n && (dir[n - 1] == L'\\' || dir[n - 1] == L'/')) n--;
    dir[n] = 0;
    return true;
}

static bool shared_runtime_file(const WCHAR *name)
{
    static const WCHAR *const names[] = {
        L"crispembed.dll", L"ggml.dll", L"ggml-base.dll", L"ggml-cpu.dll", L"ggml-vulkan.dll",
        L"vcruntime140.dll", L"vcruntime140_1.dll", L"msvcp140_1.dll", L"msvcp140.dll",
        L"Apache-2.0.txt", L"LICENSE", L"NOTICE.marker", L"NOTICE.sheenbidi", L"NOTICE.teleocr"
    };
    for (int i = 0; i < COUNTOF(names); ++i)
        if (!lstrcmpiW(name, names[i])) return true;
    return false;
}

static bool shared_target_paths(const WCHAR *name, WCHAR *dir, WCHAR *path, WCHAR *tmp, int cap)
{
    if (shared_runtime_file(name)) {
        if (!app_dir(dir, cap) || lstrlenW(dir) + 27 >= cap) return false;
        lstrcatW(dir, L"\\shared-runtime\\vulkan");
    } else {
        DWORD n = GetModuleFileNameW(NULL, dir, cap - 16);
        if (!n || n >= (DWORD)(cap - 16)) return false;
        while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
        lstrcpyW(dir + n, L"formula");
    }
    if (lstrlenW(dir) + lstrlenW(name) + 8 >= cap) return false;
    wsprintfW(path, L"%s\\%s", dir, name);
    wsprintfW(tmp, L"%s.part", path);
    return true;
}

static bool paths(const WCHAR *name, WCHAR *dir, WCHAR *path, WCHAR *tmp, int cap)
{
    DWORD n = GetModuleFileNameW(NULL, dir, cap - 16);
    if (!n || n >= (DWORD)(cap - 16)) return false;
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    lstrcpyW(dir + n, L"formula");
    if (shared_runtime_file(name)) {
        WCHAR app[MAX_PATH * 2], candidate[MAX_PATH * 2], shared[MAX_PATH * 2];
        const WCHAR *backend = !lstrcmpiW(name, L"ggml-vulkan.dll") ? L"vulkan" : L"cpu-generic";
        if (!app_dir(app, COUNTOF(app)) || lstrlenW(app) + lstrlenW(backend) + 18 >= COUNTOF(shared)) return false;
        wsprintfW(shared, L"%s\\shared-runtime\\%s", app, backend);
        if (lstrlenW(shared) + lstrlenW(name) + 2 >= COUNTOF(candidate)) return false;
        wsprintfW(candidate, L"%s\\%s", shared, name);
        if (GetFileAttributesW(candidate) == INVALID_FILE_ATTRIBUTES && lstrcmpW(backend, L"vulkan")) {
            wsprintfW(shared, L"%s\\shared-runtime\\vulkan", app);
            wsprintfW(candidate, L"%s\\%s", shared, name);
        }
        if (GetFileAttributesW(candidate) != INVALID_FILE_ATTRIBUTES)
            lstrcpynW(dir, shared, cap);
    }
    if (lstrlenW(dir) + lstrlenW(name) + 8 >= cap) return false;
    wsprintfW(path, L"%s\\%s", dir, name);
    wsprintfW(tmp, L"%s.part", path);
    return true;
}


static bool file_size(const WCHAR *path, DWORD size)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    return GetFileAttributesExW(path, GetFileExInfoStandard, &d) &&
           !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !d.nFileSizeHigh &&
           (size ? d.nFileSizeLow == size : d.nFileSizeLow != 0);
}

bool formula_installed(void)
{
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2], tmp[MAX_PATH * 2];
    if (!paths(L"SnapRail_formula_vulkan.dll", dir, path, tmp, COUNTOF(dir))) return false;
    bool vulkan_engine = file_size(path, 0);
    for (int i = 0; i < COUNTOF(files); i++) {
        if (!vulkan_engine && lstrcmpW(files[i].name, L"ggml-vulkan.dll") == 0) continue;
        if (!paths(files[i].name, dir, path, tmp, COUNTOF(dir)) || !file_size(path, files[i].size))
            return false;
    }
    return true;
}

static bool remove_legacy(void)
{
    static const WCHAR *const names[] = {
        L"config.json", L"generation_config.json", L"tokenizer.json", L"tokenizer_config.json",
        L"onnxruntime.dll", L"LICENSE.txt", L"LICENSE-AGPL-3.0.txt",
        L"LICENSE-onnxruntime.txt", L"ThirdPartyNotices-onnxruntime.txt",
        L"onnx\\encoder_model.onnx", L"onnx\\decoder_model_merged.onnx",
    };
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2], tmp[MAX_PATH * 2];
    bool good = true;
    for (int i = 0; i < COUNTOF(names); i++) {
        if (!paths(names[i], dir, path, tmp, COUNTOF(dir))) return false;
        if (!formula_delete_if_present(path)) good = false;
        if (!formula_delete_if_present(tmp)) good = false;
    }
    wsprintfW(path, L"%s\\onnx", dir);
    if (!formula_remove_empty_dir(path)) good = false;
    return good;
}

static bool cancelled(volatile LONG *c)
{
    return c && InterlockedCompareExchange(c, 0, 0);
}

static int copy_file(HANDLE in, const WCHAR *target, const WCHAR *tmp, DWORD expected, volatile LONG *cancel)
{
    HANDLE existing = CreateFileW(target, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (existing != INVALID_HANDLE_VALUE) {
        BY_HANDLE_FILE_INFORMATION source_info, target_info;
        bool same = GetFileInformationByHandle(in, &source_info) &&
                    GetFileInformationByHandle(existing, &target_info) &&
                    source_info.dwVolumeSerialNumber == target_info.dwVolumeSerialNumber &&
                    source_info.nFileIndexHigh == target_info.nFileIndexHigh &&
                    source_info.nFileIndexLow == target_info.nFileIndexLow;
        CloseHandle(existing);
        if (same) return FORMULA_GET_OK;
    }
    HANDLE out = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) return FORMULA_GET_WRITE;
    uint8_t buffer[65536];
    DWORD left = expected;
    bool ok = true;
    while (left) {
        if (cancelled(cancel)) { ok = false; break; }
        DWORD ask = left < sizeof buffer ? left : (DWORD)sizeof buffer, got = 0, wrote = 0;
        if (!ReadFile(in, buffer, ask, &got, NULL) || got != ask ||
            !WriteFile(out, buffer, got, &wrote, NULL) || wrote != got) {
            ok = false;
            break;
        }
        left -= got;
    }
    if (!CloseHandle(out)) ok = false;
    if (cancelled(cancel)) { DeleteFileW(tmp); return FORMULA_GET_CANCEL; }
    if (!ok || left) { DeleteFileW(tmp); return FORMULA_GET_WRITE; }
    if (!MoveFileExW(tmp, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp);
        return FORMULA_GET_WRITE;
    }
    return FORMULA_GET_OK;
}

static int copy_resource(int id, const WCHAR *target, const WCHAR *tmp, volatile LONG *cancel)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    const void *data = g ? LockResource(g) : NULL;
    DWORD size = r ? SizeofResource(NULL, r) : 0, wrote = 0;
    if (!data || !size) return FORMULA_GET_CHECK;
    HANDLE out = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) return FORMULA_GET_WRITE;
    bool ok = WriteFile(out, data, size, &wrote, NULL) && wrote == size;
    CloseHandle(out);
    if (cancelled(cancel)) { DeleteFileW(tmp); return FORMULA_GET_CANCEL; }
    if (!ok || !MoveFileExW(tmp, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp);
        return FORMULA_GET_WRITE;
    }
    return FORMULA_GET_OK;
}

static int open_source(int i, const WCHAR *model_dir, const WCHAR *runtime_dir, HANDLE *file, DWORD *bytes)
{
    WCHAR source[MAX_PATH * 2];
    const WCHAR *name = files[i].name;
    if (i >= 6 && i <= 9) {
        DWORD n = GetSystemDirectoryW(source, COUNTOF(source));
        if (!n || n + lstrlenW(name) + 2 >= COUNTOF(source)) return FORMULA_GET_SOURCE;
        lstrcatW(source, L"\\");
        lstrcatW(source, name);
    } else {
        const WCHAR *base = i == 0 ? model_dir : runtime_dir;
        if (lstrlenW(base) + lstrlenW(name) + 2 >= COUNTOF(source)) return FORMULA_GET_SOURCE;
        wsprintfW(source, L"%s\\%s", base, name);
    }
    HANDLE in = CreateFileW(source, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (in == INVALID_HANDLE_VALUE) return FORMULA_GET_SOURCE;
    *file = in;
    LARGE_INTEGER size;
    if (GetFileType(in) != FILE_TYPE_DISK || !GetFileSizeEx(in, &size) || size.QuadPart <= 0 ||
        (files[i].size ? size.QuadPart != files[i].size : size.QuadPart > FORMULA_RUNTIME_MAX_BYTES))
        return FORMULA_GET_CHECK;
    if (i == 0) {
        char magic[4];
        DWORD got;
        LARGE_INTEGER start = {0};
        if (!ReadFile(in, magic, sizeof magic, &got, NULL) || got != sizeof magic ||
            memcmp(magic, "GGUF", sizeof magic) || !SetFilePointerEx(in, start, NULL, FILE_BEGIN))
            return FORMULA_GET_CHECK;
    }
    *bytes = (DWORD)size.QuadPart;
    return FORMULA_GET_OK;
}

int formula_get(const WCHAR *model_dir, const WCHAR *runtime_dir, volatile LONG *cancel, void (*progress)(int, void *), void *ctx)
{
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2], tmp[MAX_PATH * 2];
    if (!model_dir || !*model_dir || !runtime_dir || !*runtime_dir) return FORMULA_GET_SOURCE;
    if (!paths(files[0].name, dir, path, tmp, COUNTOF(dir)) ||
        (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS))
        return FORMULA_GET_WRITE;

    WCHAR install_runtime_dir[MAX_PATH * 2];
    if (!app_dir(install_runtime_dir, COUNTOF(install_runtime_dir)) ||
        lstrlenW(install_runtime_dir) + 25 >= COUNTOF(install_runtime_dir))
        return FORMULA_GET_WRITE;
    lstrcatW(install_runtime_dir, L"\\shared-runtime");
    if (!CreateDirectoryW(install_runtime_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return FORMULA_GET_WRITE;
    if (lstrlenW(install_runtime_dir) + 8 >= COUNTOF(install_runtime_dir)) return FORMULA_GET_WRITE;
    lstrcatW(install_runtime_dir, L"\\vulkan");
    if (!CreateDirectoryW(install_runtime_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return FORMULA_GET_WRITE;
    HANDLE sources[COUNTOF(files)] = {0};
    DWORD sizes[COUNTOF(files)] = {0};
    uint64_t total = 0, done = 0;
    int result = FORMULA_GET_OK;
    for (int i = 0; i < COUNTOF(files); i++) {
        if (cancelled(cancel)) { result = FORMULA_GET_CANCEL; goto done; }
        if (files[i].resource) {
            HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(files[i].resource), RT_RCDATA);
            sizes[i] = r ? SizeofResource(NULL, r) : 0;
            if (!sizes[i]) { result = FORMULA_GET_CHECK; goto done; }
        } else {
            result = open_source(i, model_dir, runtime_dir, &sources[i], &sizes[i]);
            if (result != FORMULA_GET_OK) goto done;
        }
        total += sizes[i];
    }
    /* Publish the model last, once all of its dependencies are installed. */
    for (int step = 1; step <= COUNTOF(files); step++) {
        int i = step == COUNTOF(files) ? 0 : step;
        if (cancelled(cancel)) { result = FORMULA_GET_CANCEL; goto done; }
        if (!shared_target_paths(files[i].name, dir, path, tmp, COUNTOF(dir))) {
            result = FORMULA_GET_WRITE;
            goto done;
        }
        result = files[i].resource ? copy_resource(files[i].resource, path, tmp, cancel) :
                                     copy_file(sources[i], path, tmp, sizes[i], cancel);
        if (result != FORMULA_GET_OK) goto done;
        done += sizes[i];
        if (progress) progress((int)(done * 100 / total), ctx);
    }
    result = formula_installed() ? (remove_legacy() ? FORMULA_GET_OK : FORMULA_GET_WRITE) : FORMULA_GET_CHECK;

done:
    for (int i = 0; i < COUNTOF(files); i++) if (sources[i]) CloseHandle(sources[i]);
    return result;
}

int formula_size_mb(void)
{
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2], tmp[MAX_PATH * 2];
    uint64_t bytes = 0;
    for (int i = 0; i < COUNTOF(files); i++) {
        if (!paths(files[i].name, dir, path, tmp, COUNTOF(dir))) return 0;
        WIN32_FILE_ATTRIBUTE_DATA d;
        if (!GetFileAttributesExW(path, GetFileExInfoStandard, &d)) {
            if (!lstrcmpW(files[i].name, L"ggml-vulkan.dll")) continue;
            return 0;
        }
        bytes += ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
    }
    return (int)((bytes + 512 * 1024) >> 20);
}

static bool formula_delete_if_present(const WCHAR *path)
{
    if (DeleteFileW(path)) return true;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

static bool formula_remove_empty_dir(const WCHAR *path)
{
    if (RemoveDirectoryW(path)) return true;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND || error == ERROR_DIR_NOT_EMPTY;
}

static bool remove_known_dir_files(const WCHAR *root, const WCHAR *subdir, bool remove_runtime, bool remove_engine, bool *good)
{
    static const WCHAR *const runtime_names[] = {
        L"crispembed.dll", L"ggml.dll", L"ggml-base.dll", L"ggml-cpu.dll", L"ggml-vulkan.dll",
        L"vcruntime140.dll", L"vcruntime140_1.dll", L"msvcp140_1.dll", L"msvcp140.dll",
        L"Apache-2.0.txt", L"LICENSE", L"NOTICE.marker", L"NOTICE.sheenbidi", L"NOTICE.teleocr"
    };
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2];
    if (lstrlenW(root) + lstrlenW(subdir) + 2 >= COUNTOF(dir)) return false;
    wsprintfW(dir, L"%s\\%s", root, subdir);
    if (remove_runtime) for (int i = 0; i < COUNTOF(runtime_names); ++i) {
        wsprintfW(path, L"%s\\%s", dir, runtime_names[i]);
        if (!DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
            *good = false;
    }
    if (remove_engine) {
        static const WCHAR *const engine_names[] = {L"SnapRail_formula.dll", L"LICENSE-FormulaEngine.txt"};
        for (int i = 0; i < COUNTOF(engine_names); ++i) {
            wsprintfW(path, L"%s\\%s", dir, engine_names[i]);
            if (!DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
                *good = false;
        }
    }
    if (!formula_remove_empty_dir(dir)) *good = false;
    return true;
}

bool formula_remove(void)
{
    WCHAR dir[MAX_PATH * 2], path[MAX_PATH * 2], tmp[MAX_PATH * 2], app[MAX_PATH * 2];
    bool good = true, keep_runtime = ocr_installed();
    if (!paths(L"SnapRail_formula_vulkan.dll", dir, path, tmp, COUNTOF(dir)) ||
        !app_dir(app, COUNTOF(app))) return false;
    if (!formula_delete_if_present(path) || !formula_delete_if_present(tmp)) good = false;
    for (int i = 0; i < COUNTOF(files); i++) {
        const WCHAR *name = files[i].name;
        if (keep_runtime && shared_runtime_file(name)) continue;
        if (lstrlenW(dir) + lstrlenW(name) + 8 >= COUNTOF(path)) return false;
        wsprintfW(path, L"%s\\%s", dir, name);
        wsprintfW(tmp, L"%s.part", path);
        if (!formula_delete_if_present(path)) good = false;
        if (!formula_delete_if_present(tmp)) good = false;
    }
    if (!remove_legacy()) good = false;
    if (!keep_runtime) {
        remove_known_dir_files(app, L"shared-runtime\\cpu-generic", true, false, &good);
        remove_known_dir_files(app, L"shared-runtime\\cpu-avx2", true, false, &good);
        remove_known_dir_files(app, L"shared-runtime\\vulkan", true, false, &good);
        wsprintfW(path, L"%s\\shared-runtime", app);
        if (!formula_remove_empty_dir(path)) good = false;
    }
    remove_known_dir_files(dir, L"cpu-generic", !keep_runtime, true, &good);
    remove_known_dir_files(dir, L"cpu-avx2", !keep_runtime, true, &good);
    if (!formula_remove_empty_dir(dir)) good = false;
    return good;
}
