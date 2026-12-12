#ifndef SNIP_OCR_TRANSLATE_TEXT_H
#define SNIP_OCR_TRANSLATE_TEXT_H

#include <windows.h>

/* Join OCR rows into a separate buffer with room for twice the input length plus NUL. */
static inline void ocr_translate_join_lines(const WCHAR *read, WCHAR *text)
{
    WCHAR *write = text;
    while (*read) {
        if (*read != L'\r' && *read != L'\n') {
            *write++ = *read++;
            continue;
        }
        int breaks = 0;
        while (*read == L'\r' || *read == L'\n') {
            if (*read++ == L'\r' && *read == L'\n')
                read++;
            breaks++;
        }
        if (!*read)
            continue;
        if (breaks == 1) {
            if (write > text && write[-1] == L'-' && *read >= L'a' && *read <= L'z')
                write--;
            else if (write > text && write[-1] != L' ')
                *write++ = L' ';
        } else if (write > text) {
            *write++ = L'\r';
            *write++ = L'\n';
            *write++ = L'\r';
            *write++ = L'\n';
        }
    }
    *write = 0;
}

#endif
