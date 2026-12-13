#pragma once
#include "common.h"

enum { FORMULA_GET_OK, FORMULA_GET_CHECK, FORMULA_GET_WRITE, FORMULA_GET_CANCEL, FORMULA_GET_SOURCE };
#define FORMULA_MODEL_BYTES 22739744u
#define FORMULA_MAX_PIXELS 16000000u
#define FORMULA_MAX_DIM 32768u
#define FORMULA_OUTPUT_CAP 65536u
#define FORMULA_SERVICE_IDLE_MS 15000u
typedef struct { uint32_t w, h, backend; } FormulaRequest;
typedef struct { uint32_t code, bytes; } FormulaReply;

extern uint8_t formula_there;
bool formula_installed(void);
bool formula_remove(void);
int formula_get(const WCHAR *model_dir, const WCHAR *runtime_dir, volatile LONG *cancel, void (*progress)(int percent, void *ctx), void *ctx);
int formula_size_mb(void);
bool formula_run(const uint32_t *bgra, int w, int h, Str *latex);
void formula_set_backend(int backend); /* INFER_*; changes take effect on the next run */
const WCHAR *formula_error(void);
int formula_helper(int argc, WCHAR **argv);
bool formula_preview_host(HWND owner, const WCHAR *latex, HMONITOR monitor, bool refresh, WCHAR *detail, int cap);
