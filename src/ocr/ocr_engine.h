#ifndef SNAPRAIL_OCR_ENGINE_H
#define SNAPRAIL_OCR_ENGINE_H

#include <stddef.h>

#define SNAPRAIL_OCR_MAX_DIM 32768
#define SNAPRAIL_OCR_MAX_PIXELS (64u * 1024u * 1024u)

#if defined(_WIN32) && defined(SNAPRAIL_OCR_BUILD)
#define SNAPRAIL_OCR_API __declspec(dllexport)
#else
#define SNAPRAIL_OCR_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SnapRailOcrResult {
    float x, y, w, h, confidence;
    const char *text;
    int text_len;
    int orientation_corrected;
    int orientation_angle;
    float orientation_confidence;
} SnapRailOcrResult;

typedef void *(*SnapRailOcrInit)(const char *det, const char *rec, int threads);
typedef void (*SnapRailOcrFree)(void *context);
typedef const SnapRailOcrResult *(*SnapRailOcrRun)(void *context, const char *bitmap_path, int *count);
typedef const SnapRailOcrResult *(*SnapRailOcrRunBgra)(void *context, const unsigned char *pixels,
    int width, int height, size_t stride_bytes, size_t data_bytes, int *count);

/* UTF-8 model paths. Returns NULL on initialization failure. */
SNAPRAIL_OCR_API void *SnapRail_ocr_init(const char *det, const char *rec, int threads);
SNAPRAIL_OCR_API void SnapRail_ocr_free(void *context);
/* Calls on one context must be serialized, including free. Input is the
   uncompressed, bottom-up 32-bit BMP written by the application. Results and
   text remain valid until the next run or free. NULL with count=0 means blank;
   count=-1 means failure. count must be non-NULL. */
SNAPRAIL_OCR_API const SnapRailOcrResult *SnapRail_ocr_run(void *context, const char *bitmap_path, int *count);
/* Top-down BGRA, alpha ignored. stride_bytes >= width*4; data_bytes must
   include the last visible row (its trailing padding is optional). Pixels
   are borrowed only during this call. Dimensions must be 1..32768, with at
   most 64 Mi pixels. Result lifetime/error contract matches run. */
SNAPRAIL_OCR_API const SnapRailOcrResult *SnapRail_ocr_run_bgra(void *context,
    const unsigned char *pixels, int width, int height,
    size_t stride_bytes, size_t data_bytes, int *count);

#ifdef __cplusplus
}
#endif

#endif
