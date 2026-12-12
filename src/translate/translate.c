#include "translate.h"
#include "../app/config.h"
#include "../ocr/ocr.h"
#include "../inference/inference_runtime.h"

#define TRANSLATE_MODEL L"translation\\opus-mt-en-zh-q8_0.gguf"
#define TRANSLATE_MODEL_MAX_BYTES (256u * 1024u * 1024u)
#define TRANSLATE_OUTPUT_CAP 65536
typedef void *(*TranslateInit)(const char *, const char *, int);
typedef int (*TranslateRun)(void *, const char *, char *, int);
typedef void (*TranslateFree)(void *);

static struct {
    HMODULE dll;
    void *ctx;
    TranslateRun run;
    TranslateFree free;
    int backend;
} T;

static bool module_path(const WCHAR *name, WCHAR *path, int cap)
{
    DWORD n = GetModuleFileNameW(NULL, path, cap - 32);
    if (!n || n >= (DWORD)(cap - 32))
        return false;
    while (n && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    if (!n || n + (DWORD)lstrlenW(name) >= (DWORD)cap)
        return false;
    path[n] = 0;
    lstrcpyW(path + n, name);
    return true;
}

static bool path_exists(const WCHAR *path)
{
    DWORD attr = GetFileAttributesW(path);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static bool translation_engine(int backend, WCHAR *dll, int cap)
{
    const WCHAR *rel = backend == INFER_VULKAN ? L"translation\\vulkan\\SnapRail_translate.dll" :
                       backend == INFER_AVX2 ? L"translation\\cpu-avx2\\SnapRail_translate.dll" :
                                               L"translation\\SnapRail_translate.dll";
    return module_path(rel, dll, cap) && path_exists(dll);
}

bool translate_installed(void)
{
    int backend = ocr_backend_selected();
    WCHAR dll[MAX_PATH * 2], model[MAX_PATH * 2];
    return backend != INFER_AUTO && module_path(TRANSLATE_MODEL, model, COUNTOF(model)) &&
           path_exists(model) && (translation_engine(backend, dll, COUNTOF(dll)) ||
           (backend != INFER_CPU && translation_engine(INFER_CPU, dll, COUNTOF(dll))));
}

static bool translate_load(void)
{
    int backend = ocr_backend_selected();
    if (T.ctx && T.backend == backend) return true;
    if (T.ctx) translate_unload();
    WCHAR dll[MAX_PATH * 2], model[MAX_PATH * 2], runtime[MAX_PATH * 2];
    char model_utf8[MAX_PATH * 2 * 3], runtime_utf8[MAX_PATH * 2 * 3];
    if (backend == INFER_AUTO || !ocr_runtime_dir(runtime, COUNTOF(runtime)) ||
        !module_path(TRANSLATE_MODEL, model, COUNTOF(model)) ||
        !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, model, -1, model_utf8, sizeof model_utf8, NULL, NULL) ||
        !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, runtime, -1, runtime_utf8, sizeof runtime_utf8, NULL, NULL))
        return false;

    HANDLE model_file = inference_open_model(model, 4, TRANSLATE_MODEL_MAX_BYTES);
    if (model_file == INVALID_HANDLE_VALUE) return false;
    DWORD processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    int threads = processors > 4 ? 4 : processors ? (int)processors : 1;
    const int candidates[] = {backend, INFER_CPU};
    int count = backend == INFER_CPU ? 1 : COUNTOF(candidates);
    for (int i = 0; i < count && !T.ctx; ++i) {
        if (!translation_engine(candidates[i], dll, COUNTOF(dll))) continue;
        /* The OCR loader already holds the matching GGML libraries. */
        HMODULE module = LoadLibraryExW(dll, NULL, INFERENCE_DLL_SEARCH);
        if (!module) continue;
        TranslateInit init = (TranslateInit)(void *)GetProcAddress(module, "SnapRail_opusmt_init");
        TranslateRun run = (TranslateRun)(void *)GetProcAddress(module, "SnapRail_opusmt_translate");
        TranslateFree free_ctx = (TranslateFree)(void *)GetProcAddress(module, "SnapRail_opusmt_free");
        void *ctx = init && run && free_ctx ? init(model_utf8, runtime_utf8, threads) : NULL;
        if (ctx) {
            T.dll = module;
            T.ctx = ctx;
            T.run = run;
            T.free = free_ctx;
            T.backend = backend;
        } else {
            FreeLibrary(module);
        }
    }
    CloseHandle(model_file);
    return T.ctx != NULL;
}

bool translate_text(const WCHAR *text, Str *translated)
{
    if (!text || !*text || !translated) return false;
    int input_bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, NULL, 0, NULL, NULL);
    if (input_bytes <= 1 || input_bytes > TRANSLATE_INPUT_CAP || !translate_load()) return false;
    char *input = mem_alloc((size_t)input_bytes);
    if (!input || !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, input,
                                       input_bytes, NULL, NULL)) {
        mem_free(input);
        return false;
    }

    char *output = mem_alloc(TRANSLATE_OUTPUT_CAP);
    int bytes = output ? T.run(T.ctx, input, output, TRANSLATE_OUTPUT_CAP) : 0;
    mem_free(input);
    if (bytes <= 0 || bytes >= TRANSLATE_OUTPUT_CAP) {
        mem_free(output);
        return false;
    }
    int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, output, bytes, NULL, 0);
    WCHAR *wide = chars > 0 ? mem_alloc(((size_t)chars + 1) * sizeof(WCHAR)) : NULL;
    if (!wide || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, output, bytes, wide, chars) != chars) {
        mem_free(wide);
        mem_free(output);
        return false;
    }
    wide[chars] = 0;
    str_free(translated);
    str_addn(translated, wide, chars);
    mem_free(wide);
    mem_free(output);
    return translated->n > 0;
}

void translate_unload(void)
{
    if (T.ctx && T.free) T.free(T.ctx);
    if (T.dll) FreeLibrary(T.dll);
    T.ctx = NULL;
    T.dll = NULL;
    T.run = NULL;
    T.free = NULL;
    T.backend = INFER_AUTO;
}
