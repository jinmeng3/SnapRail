/* Text recognition as the user meets it.
 *
 * Everything the user sees of it lives in a helper process (SnapRail.exe --ocr): the
 * module's 20 MB, the text panel with its edit control, the notice. The background
 * program only hands over pictures, so nothing of this is ever loaded into it, and
 * all of it is gone when the helper leaves.
 *
 * The background program's side (the first half of this file):
 *   ocr_warm()   start the helper while an OCR shortcut is choosing its region
 *   ocr_panel()  "recognize text": show the panel beside the selection, or hide it
 *   ocr_follow() called by the capture's refresh while the panel shows: a selection
 *                that changed is read again
 *   ocr_copy()   "copy text": the selection's text straight to the clipboard
 *   ocr_hide()   the capture ends, or does something else
 * Each is a small message down the pipe to the helper's standard input; a picture
 * travels as a file mapping.
 *
 * The helper's side (the second half): a thread reads the pipe, a thread reads the
 * text, the main thread owns the windows. The panel is owned by the capture window,
 * so it stays above it; it does not take the keyboard until it is clicked, so the
 * capture's own keys keep working. A helper with nothing on the screen and nothing
 * to do leaves after a while.
 *
 * SnapRail.exe --ocr-file <picture> [--tab] prints a picture's text instead (UTF-8,
 * on standard output): for scripts. */
#include "ocr.h"
#include "ocr_engine.h"
#include "ocr_translate_text.h"
#include "config.h"
#include "image.h"
#include "lang.h"
#include "overlay.h"
#include "ov_rot.h"
#include "settings.h"
#include "../translate/translate.h"
#include "shot.h"
#include "ov_layout.inc"
#include <commctrl.h>
#include <dwmapi.h>
#include <limits.h>
#include <math.h>

static bool qr_is_web_url(const WCHAR *text)
{
    static const WCHAR *prefixes[] = {L"http://", L"https://"};
    const WCHAR *authority = NULL;
    for (int p = 0; p < COUNTOF(prefixes); p++) {
        int i = 0;
        while (prefixes[p][i] && text[i]) {
            WCHAR a = prefixes[p][i], b = text[i];
            if (a >= L'A' && a <= L'Z') a += L'a' - L'A';
            if (b >= L'A' && b <= L'Z') b += L'a' - L'A';
            if (a != b) break;
            i++;
        }
        if (!prefixes[p][i]) {
            authority = text + i;
            break;
        }
    }
    if (!authority)
        return false;

    const WCHAR *end = authority;
    const WCHAR *host = authority;
    for (const WCHAR *p = authority; *p; p++) {
        if (*p <= 0x20 || *p == 0x7f || *p == L'\\')
            return false;
        if (*p == L'/' || *p == L'?' || *p == L'#') {
            end = p;
            break;
        }
        if (*p == L'@')
            host = p + 1;
        end = p + 1;
    }
    if (host >= end)
        return false;

    const WCHAR *host_end = host;
    if (*host == L'[') {
        while (host_end < end && *host_end != L']') host_end++;
        if (host_end == end || host_end == host + 1)
            return false;
        host_end++;
        return host_end == end || *host_end == L':';
    }
    while (host_end < end && *host_end != L':') host_end++;
    return host_end > host;
}

static bool qr_open_web_url(HWND owner, const WCHAR *url)
{
    typedef HINSTANCE(WINAPI *PFN_ShellExecuteW)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    HMODULE shell = LoadLibraryW(L"shell32.dll");
    if (!shell)
        return false;
    PFN_ShellExecuteW execute = (PFN_ShellExecuteW)(void *)GetProcAddress(shell, "ShellExecuteW");
    if (!execute) {
        FreeLibrary(shell);
        return false;
    }

    bool opened = (INT_PTR)execute(owner, L"open", url, NULL, NULL, SW_SHOWNORMAL) > 32;
    FreeLibrary(shell);
    return opened;
}

#define PANEL_CLASS L"SnapRail.text"
#define NOTICE_CLASS L"SnapRail.notice"
#define HUB_CLASS L"SnapRail.ocr"
#define HELPER_IDLE_MS 15000 /* how long a helper with nothing to do stays */
#define HELPER_RETIRED LONG_MIN /* high bit, preserving any already-reserved work on pipe EOF */

enum { OP_PANEL = 1, OP_COPY, OP_HIDE };

typedef struct {
    uint32_t op;
    int32_t w, h;   /* the picture */
    uint64_t map;   /* its file mapping, a handle of the helper's own */
    RECT at;        /* what it shows, on the screen: the panel goes beside it, a notice into its middle */
    uint64_t owner; /* OP_PANEL: the window the panel belongs to */
    uint64_t daemon, panel_token;
    uint32_t backend;
    XFORM image; /* OCR pixels to screen pixels, for a capture panel */
} Wire;

/* ---- the background program's side ------------------------------------------------- */

extern uint8_t O[]; /* the capture's state, laid out as ov_layout.inc says */
void enter_edit(const RECT *r);
void ov_cancel(void);
#define OV_I32(f) (*(int32_t *)(O + (f)))
#define OV_RC(f) ((RECT *)(O + (f)))

void finish(int act);
void refresh(void);
bool ov_begin(void);
bool ov_active(void);

uint8_t ocr_panel_on; /* read by refresh(): call ocr_follow() */
uint8_t ocr_there;
uint8_t qr_there;
void formula_refresh(void);

static struct {
    SRWLOCK lock;
    HANDLE proc, pipe; /* the helper and the pipe to its standard input */
    HWND panel_owner;
    uint64_t panel_token, panel_session;
    LONG *pending;     /* one shared view per helper, until the daemon forgets it */
    RECT sent;         /* the selection the panel was last given */
    uint32_t sent_rot; /* its rotation version */
    bool seen;         /* the panel has been on the screen */
    bool drag_hidden;  /* hidden while the capture rectangle is moving */
    int then;          /* a text capture waits for its selection: 1 show the text, 2 copy it */
} H;

/* Refresh the feature flags used by the toolbar and capture menu. */
void ocr_refresh(void)
{
    ocr_there = ocr_installed() || ocr_packed();
    qr_there = qr_installed();
    formula_refresh();
}

static void helper_drop(void)
{
    if (H.proc) {
        CloseHandle(H.proc);
        CloseHandle(H.pipe);
        UnmapViewOfFile(H.pending);
        H.proc = H.pipe = NULL;
        H.pending = NULL;
    }
}

/* A sender reserves a packet before writing; the helper retires only when no
 * reservation remains. Writing into the pipe does not, by itself, wake its UI
 * before the next timer decides to exit. */
static bool helper_reserve(LONG *pending)
{
    LONG count = InterlockedCompareExchange(pending, 0, 0);
    while (count >= 0 && count < LONG_MAX) {
        LONG previous = InterlockedCompareExchange(pending, count + 1, count);
        if (previous == count)
            return true;
        count = previous;
    }
    return false;
}

static void helper_delivered(LONG *pending)
{
    if (pending)
        InterlockedDecrement(pending);
}

static bool helper_start(void)
{
    if (H.proc && WaitForSingleObject(H.proc, 0) == WAIT_TIMEOUT &&
        InterlockedCompareExchange(H.pending, 0, 0) >= 0)
        return true;
    helper_drop();
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd = NULL, wr = NULL;
    WCHAR exe[MAX_PATH * 2], cmd[COUNTOF(exe) + 32];
    DWORD length = GetModuleFileNameW(NULL, exe, COUNTOF(exe));
    if (!length || length >= COUNTOF(exe) || !CreatePipe(&rd, &wr, &sa, 0))
        return false;
    HANDLE lifetime = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(LONG), NULL);
    LONG *pending = lifetime ? MapViewOfFile(lifetime, FILE_MAP_WRITE, 0, 0, sizeof *pending) : NULL;
    cmd[0] = L'"';
    memcpy(cmd + 1, exe, length * sizeof *exe);
    wsprintfW(cmd + length + 1, L"\" --ocr %lu", (DWORD)(UINT_PTR)lifetime);
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_FORCEOFFFEEDBACK;
    si.hStdInput = rd;
    PROCESS_INFORMATION pi;
    const HANDLE inherit[] = {rd, lifetime};
    if (pending)
        AllowSetForegroundWindow(ASFW_ANY);
    bool ok = pending && spawn_inheriting(exe, cmd, &si, inherit, COUNTOF(inherit), 0, &pi);
    CloseHandle(rd);
    if (lifetime)
        CloseHandle(lifetime);
    if (!ok) {
        if (pending)
            UnmapViewOfFile(pending);
        CloseHandle(wr);
        return false;
    }
    CloseHandle(pi.hThread);
    H.proc = pi.hProcess;
    H.pipe = wr;
    H.pending = pending;
    return true;
}

static DWORD WINAPI warm_thread(void *arg)
{
    (void)arg;
    AcquireSRWLockExclusive(&H.lock);
    if (ocr_there)
        helper_start();
    ReleaseSRWLockExclusive(&H.lock);
    return 0;
}

/* On a thread of its own: starting a process takes a few milliseconds, and the
 * caller is drawing a screenshot. */
void ocr_warm(void)
{
    HANDLE th = CreateThread(NULL, 0, warm_thread, NULL, 0, NULL);
    if (th)
        CloseHandle(th);
}

/* A picture for the helper: part of a screenshot, or pixels. */
typedef struct {
    const Shot *sh;
    RECT r; /* in the screenshot */
    const uint32_t *px;
    int w, h;
    bool rotated;
} Pic;

static bool ocr_size_valid(int w, int h)
{
    return w > 0 && h > 0 && w <= SNAPRAIL_OCR_MAX_DIM && h <= SNAPRAIL_OCR_MAX_DIM &&
           (uint64_t)w * h <= SNAPRAIL_OCR_MAX_PIXELS;
}

static void panel_token_text(uint64_t token, WCHAR *text)
{
    wsprintfW(text, L"%08lx%08lx", (unsigned long)(token >> 32), (unsigned long)(uint32_t)token);
}

bool ocr_panel_matches(const WCHAR *token)
{
    WCHAR expected[17];
    AcquireSRWLockExclusive(&H.lock);
    panel_token_text(H.panel_token, expected);
    bool match = token && !lstrcmpW(token, expected) && IsWindow(H.panel_owner) &&
                 (!H.panel_session || (ov_active() && ov_session_id() == H.panel_session &&
                  rect_eq(&H.sent, OV_RC(OV_SEL)) && H.sent_rot == ov_rot_ver()));
    if (match) H.panel_owner = NULL;
    ReleaseSRWLockExclusive(&H.lock);
    return match;
}

static bool job_send(uint32_t op, const Pic *pic, const RECT *at, HWND owner)
{
    Wire wire = {.op = op, .owner = (uint64_t)(UINT_PTR)owner};
    HANDLE map = NULL;
    if (op != OP_HIDE) {
        Config config;
        config_load(&config);
        wire.backend = (uint32_t)config.ocr_backend;
    }
    if (at)
        wire.at = *at;
    if (pic) {
        wire.w = pic->w;
        wire.h = pic->h;
        if (op == OP_PANEL && !pic->px) {
            wire.image = (XFORM){1, 0, 0, 1, (float)at->left, (float)at->top};
            if (pic->rotated) {
                ov_rot_image_transform(&wire.image, wire.w, wire.h);
                wire.image.eDx += pic->sh->vx;
                wire.image.eDy += pic->sh->vy;
            }
        }
        if (!ocr_size_valid(wire.w, wire.h))
            return false;
        if (!pic->px && !pic->rotated && pic->sh->gaps && !shot_region_ready(pic->sh, pic->r))
            return false;
        size_t bytes = (size_t)wire.w * wire.h * 4;
        map = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, (DWORD)((uint64_t)bytes >> 32), (DWORD)bytes, NULL);
        void *view = map ? MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, bytes) : NULL;
        if (!view) {
            if (map)
                CloseHandle(map);
            return false;
        }
        if (pic->px)
            memcpy(view, pic->px, bytes);
        else if (pic->rotated) {
            if (!ov_rot_copy_shot(pic->sh, view, wire.w, wire.h)) {
                UnmapViewOfFile(view);
                CloseHandle(map);
                return false;
            }
        } else
            shot_copy(pic->sh, pic->r, view, wire.w);
        UnmapViewOfFile(view);
    }
    bool ok = false;
    AcquireSRWLockExclusive(&H.lock);
    if (op == OP_HIDE || op == OP_PANEL) H.panel_owner = NULL;
    if (op == OP_PANEL) {
        wire.daemon = (uint64_t)(UINT_PTR)*(HWND *)(O + OV_DAEMON);
        wire.panel_token = ++H.panel_token;
    }
    for (int attempt = 0; attempt < 2 && !ok; attempt++) {
        if (op == OP_HIDE ? !H.proc : !helper_start())
            break; /* nobody to hide anything, or no helper to be had */
        if (!helper_reserve(H.pending)) {
            helper_drop();
            continue; /* retirement won the race with the reservation */
        }
        HANDLE theirs = NULL;
        DWORD wrote;
        if (map && !DuplicateHandle(GetCurrentProcess(), map, H.proc, &theirs, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            helper_delivered(H.pending);
            helper_drop();
            continue;
        }
        wire.map = (uint64_t)(UINT_PTR)theirs;
        ok = WriteFile(H.pipe, &wire, sizeof wire, &wrote, NULL) && wrote == sizeof wire;
        if (!ok) {
            if (theirs)
                DuplicateHandle(H.proc, theirs, NULL, NULL, 0, FALSE, DUPLICATE_CLOSE_SOURCE);
            helper_delivered(H.pending);
            helper_drop(); /* it had left: once more, with a new one */
        }
    }
    if (ok && op == OP_PANEL) {
        H.panel_owner = owner;
        H.panel_session = pic->px ? 0 : ov_session_id();
        if (H.panel_session) {
            H.sent = pic->r;
            H.sent_rot = ov_rot_ver();
        }
    }
    ReleaseSRWLockExclusive(&H.lock);
    if (map)
        CloseHandle(map);
    return ok;
}

/* false once the panel was closed from its own side (Esc, its copy button) */
static bool panel_alive(void)
{
    HWND p = FindWindowW(PANEL_CLASS, NULL);
    bool shown = p && IsWindowVisible(p);
    if (shown)
        H.seen = true;
    return shown || !H.seen;
}

void ocr_hide(void)
{
    H.drag_hidden = false;
    if (!ocr_panel_on)
        return;
    ocr_panel_on = 0;
    H.then = 0;
    job_send(OP_HIDE, NULL, NULL, NULL);
}

/* the selection: its pixels as they were on the screen (no annotations), and where */
static Pic selection(RECT *at)
{
    const Shot *sh = (const Shot *)(O + OV_SHOT);
    bool rot = ov_rot_active();
    RECT r = *OV_RC(OV_SEL);
    Pic pic = {sh, r, NULL, rot ? ov_rot_out_w() : r.right - r.left,
                           rot ? ov_rot_out_h() : r.bottom - r.top, rot};
    at->left = sh->vx + r.left, at->top = sh->vy + r.top;
    at->right = sh->vx + r.right, at->bottom = sh->vy + r.bottom;
    return pic;
}

static bool qr_write(HANDLE pipe, const uint32_t *pixels, DWORD bytes)
{
    const BYTE *data = (const BYTE *)pixels;
    while (bytes) {
        DWORD sent;
        if (!WriteFile(pipe, data, bytes, &sent, NULL) || !sent)
            return false;
        data += sent;
        bytes -= sent;
    }
    return true;
}

static bool qr_write_pixels(HANDLE pipe, const Pic *pic, int w, int h)
{
    if (pic->rotated) {
        DWORD bytes = (DWORD)((size_t)w * h * sizeof(uint32_t));
        uint32_t *pixels = VirtualAlloc(NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!pixels)
            return false;
        bool ok = ov_rot_copy_shot(pic->sh, pixels, w, h) && qr_write(pipe, pixels, bytes);
        VirtualFree(pixels, 0, MEM_RELEASE);
        return ok;
    }
    if (pic->sh->gaps && !shot_region_ready(pic->sh, pic->r))
        return false;
    uint32_t pixels[1 << 14];
    int cap = COUNTOF(pixels);
    for (int y = 0; y < h;) {
        int rows = w <= cap ? MINI(h - y, cap / w) : 1;
        for (int x = 0; x < w;) {
            int cols = w <= cap ? w : MINI(w - x, cap);
            RECT r = {pic->r.left + x, pic->r.top + y, pic->r.left + x + cols, pic->r.top + y + rows};
            shot_copy(pic->sh, r, pixels, cols);
            if (!qr_write(pipe, pixels, (DWORD)((size_t)cols * rows * sizeof *pixels)))
                return false;
            x += cols;
        }
        y += rows;
    }
    return true;
}

void qr_scan(void)
{
    if (!qr_there)
        return;
    if (OV_I32(OV_PHASE) == PH_SELECT) {
        if (*(uint8_t *)(O + OV_LDOWN))
            return;
        RECT r = *OV_RC(OV_SEL);
        if (r.right <= r.left || r.bottom <= r.top)
            return;
        enter_edit(&r);
    }
    if (OV_I32(OV_PHASE) != PH_EDIT || OV_I32(OV_DRAG) != DR_NONE)
        return;

    RECT screen_at;
    Pic pic = selection(&screen_at);
    int w = pic.w, h = pic.h;
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || (uint64_t)w * h > 16u * 1024u * 1024u) {
        MessageBoxW(*(HWND *)(O + OV_HWND), T(QR_ERROR), T(QR_TITLE), MB_OK | MB_ICONERROR);
        return;
    }

    WCHAR path[MAX_PATH], command[MAX_PATH + 64];
    DWORD n = GetModuleFileNameW(NULL, path, COUNTOF(path));
    if (!n || n >= COUNTOF(path))
        goto failed;
    int slash = -1;
    for (DWORD i = 0; i < n; i++)
        if (path[i] == L'\\' || path[i] == L'/')
            slash = (int)i;
    if (slash < 0 || slash + 1 + lstrlenW(L"SnapRail_qr.exe") >= COUNTOF(path))
        goto failed;
    lstrcpyW(path + slash + 1, L"SnapRail_qr.exe");
    wsprintfW(command, L"\"%s\" --raw %d %d", path, w, h);

    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE child_in = NULL, parent_in = NULL, parent_out = NULL, child_out = NULL;
    HANDLE errors = INVALID_HANDLE_VALUE;
    if (!CreatePipe(&child_in, &parent_in, &sa, 0) ||
            !CreatePipe(&parent_out, &child_out, &sa, 0))
        goto pipe_failed;
    if (!SetHandleInformation(parent_in, HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(parent_out, HANDLE_FLAG_INHERIT, 0)) goto pipe_failed;
    errors = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (errors == INVALID_HANDLE_VALUE) goto pipe_failed;
    STARTUPINFOW si = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = child_in;
    si.hStdOutput = child_out;
    si.hStdError = errors;
    PROCESS_INFORMATION pi = {0};
    const HANDLE inherited[] = {child_in, child_out, errors};
    if (!spawn_inheriting(path, command, &si, inherited, COUNTOF(inherited), CREATE_NO_WINDOW, &pi))
        goto pipe_failed;
    CloseHandle(errors);
    CloseHandle(child_in); child_in = NULL;
    CloseHandle(child_out); child_out = NULL;
    bool wrote = qr_write_pixels(parent_in, &pic, w, h);
    CloseHandle(parent_in); parent_in = NULL;
    if (!wrote)
        TerminateProcess(pi.hProcess, 1);

    char output[65536];
    DWORD used = 0, got = 0;
    bool too_long = false;
    while (ReadFile(parent_out, output + used, sizeof(output) - 1 - used, &got, NULL) && got) {
        used += got;
        if (used == sizeof(output) - 1) {
            too_long = true;
            char discard[4096];
            while (ReadFile(parent_out, discard, sizeof(discard), &got, NULL) && got) {}
            break;
        }
    }
    CloseHandle(parent_out); parent_out = NULL;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (!wrote || code != 0 || too_long) {
        MessageBoxW(*(HWND *)(O + OV_HWND), code == 4 ? T(QR_NO_CODE) : T(QR_ERROR),
                    T(QR_TITLE), MB_OK | (code == 4 ? MB_ICONINFORMATION : MB_ICONERROR));
        return;
    }
    output[used] = 0;
    WCHAR text[65536];
    int chars = MultiByteToWideChar(CP_UTF8, 0, output, (int)used, text, COUNTOF(text) - 1);
    if (chars <= 0) {
        MessageBoxW(*(HWND *)(O + OV_HWND), T(QR_ERROR), T(QR_TITLE), MB_OK | MB_ICONERROR);
        return;
    }
    text[chars] = 0;
    HWND owner = *(HWND *)(O + OV_HWND);
    if (qr_is_web_url(text)) {
        WCHAR prompt[65536];
        if (chars >= COUNTOF(prompt) - 128) {
            MessageBoxW(owner, text, T(QR_TITLE), MB_OK | MB_ICONINFORMATION);
            return;
        }
        wsprintfW(prompt, T(QR_OPEN_URL), text);
        if (MessageBoxW(owner, prompt, T(QR_TITLE), MB_YESNO | MB_ICONQUESTION) == IDYES) {
            if (qr_open_web_url(owner, text))
                ov_cancel();
            else
                MessageBoxW(owner, T(QR_OPEN_FAILED), T(QR_TITLE), MB_OK | MB_ICONWARNING);
        }
    } else {
        MessageBoxW(owner, text, T(QR_TITLE), MB_OK | MB_ICONINFORMATION);
    }
    return;

pipe_failed:
    if (errors != INVALID_HANDLE_VALUE) CloseHandle(errors);
    if (child_in) CloseHandle(child_in);
    if (parent_in) CloseHandle(parent_in);
    if (parent_out) CloseHandle(parent_out);
    if (child_out) CloseHandle(child_out);
failed:
    MessageBoxW(*(HWND *)(O + OV_HWND), T(QR_ERROR), T(QR_TITLE), MB_OK | MB_ICONERROR);
}

void ocr_follow(void)
{
    if (H.then) { /* a text capture: once the selection is made, from the message loop (this is inside a repaint) */
        if (OV_I32(OV_PHASE) != PH_EDIT || OV_I32(OV_DRAG) != DR_NONE)
            return;
        PostMessageW(*(HWND *)(O + OV_DAEMON), WM_APP_OCR_THEN, (WPARAM)H.then, (LPARAM)ov_session_id());
        H.then = 0;
        ocr_panel_on = 0;
        return;
    }
    if (OV_I32(OV_PHASE) != PH_EDIT) {
        ocr_hide(); /* back to choosing: there is no selection to read */
        return;
    }
    RECT sel = *OV_RC(OV_SEL);
    uint32_t rver = ov_rot_ver();
    if (OV_I32(OV_DRAG) != DR_NONE) {
        if (!H.drag_hidden) {
            ocr_picture_hide();
            H.seen = false;
            H.drag_hidden = true;
        }
        return;
    }
    H.drag_hidden = false;
    if (H.seen && rect_eq(&sel, &H.sent) && rver == H.sent_rot)
        return; /* the same selection is already visible */
    if (!panel_alive()) {
        ocr_panel_on = 0;
        return;
    }
    RECT at;
    Pic pic = selection(&at);
    if (!job_send(OP_PANEL, &pic, &at, *(HWND *)(O + OV_HWND)))
        ocr_hide();
}

static bool module_there(void)
{
    ocr_refresh();
    if (ocr_there)
        return true;
    settings_open(L"ocr"); /* where it can be downloaded */
    return false;
}

void ocr_panel(void)
{
    if (ocr_panel_on && panel_alive()) {
        ocr_hide();
        return;
    }
    if (OV_I32(OV_PHASE) == PH_SELECT) { /* choosing: take the highlighted window first */
        RECT hl = *OV_RC(OV_HL);
        if (O[OV_LDOWN] || rect_empty(&hl))
            return;
        enter_edit(&hl);
    }
    if (OV_I32(OV_PHASE) != PH_EDIT || OV_I32(OV_DRAG) != DR_NONE)
        return;
    if (!module_there()) {
        ov_cancel();
        return;
    }
    memset(&H.sent, 0, sizeof H.sent);
    H.sent_rot = 0;
    H.seen = false;
    ocr_panel_on = 1;
    ocr_follow();
    if (ocr_panel_on)
        capture_note(END_TEXT, NULL, true);
}

void ocr_copy(void)
{
    RECT at;
    Pic pic = selection(&at);
    if (module_there() && job_send(OP_COPY, &pic, &at, NULL))
        capture_note(END_TEXT, NULL, true);
}

void ocr_then(int mode)
{
    if (!ov_active() || OV_I32(OV_PHASE) != PH_EDIT)
        return;
    if (mode == 2) {
        finish(ACT_OCR);
    } else {
        ocr_panel();
        refresh();
    }
}

/* The text hotkeys and `SnapRail ocr`. While capturing they act on the selection
 * there is; otherwise a capture begins that reads its selection as soon as it is made. */
void ocr_capture(bool copy)
{
    if (ov_active()) {
        ocr_then(copy ? 2 : 1);
        return;
    }
    if (!module_there())
        return;
    H.then = copy ? 2 : 1;
    ocr_panel_on = 1;
    ocr_warm(); /* the module loads while the selection is being made */
    if (!ov_begin()) {
        H.then = 0;
        ocr_panel_on = 0;
    }
}

bool ocr_picture(const uint32_t *px, int w, int h, RECT beside, HWND owner)
{
    Pic pic = {NULL, {0, 0, 0, 0}, px, w, h, false};
    if (!module_there())
        return false;
    H.seen = false;
    return job_send(owner ? OP_PANEL : OP_COPY, &pic, &beside, owner);
}

bool ocr_picture_shown(void)
{
    if (!panel_alive())
        return false;
    if (H.seen)
        return true;
    AcquireSRWLockShared(&H.lock); /* not on the screen yet: only as long as the helper that was asked is there */
    bool lives = H.proc && WaitForSingleObject(H.proc, 0) == WAIT_TIMEOUT;
    ReleaseSRWLockShared(&H.lock);
    return lives;
}

bool ocr_result_visible(void)
{
    HWND panel = FindWindowW(PANEL_CLASS, NULL);
    RECT r;
    return panel && IsWindowVisible(panel) && GetWindowRect(panel, &r) && r.bottom - r.top > 100 &&
           (!H.panel_owner || GetWindow(panel, GW_OWNER) == H.panel_owner);
}

void ocr_picture_hide(void) { job_send(OP_HIDE, NULL, NULL, NULL); }

/* ---- the helper process ------------------------------------------------------------ */

#define WM_APP_JOB (WM_APP + 1)  /* lParam = Wire*, from the pipe */
#define WM_APP_DONE (WM_APP + 2) /* lParam = Result*, from the reading thread */
#define WM_APP_EOF (WM_APP + 3)  /* the background program closed the pipe, or is gone */
#define TIMER_IDLE 1
#define TIMER_SLOW 2 /* reading takes long enough to say so */
#define TIMER_STAY 3
#define TIMER_FADE 4
#define ID_COPY 10
#define ID_TABLE 11
#define ID_MD 13
#define ID_EDIT 12
#define ID_TRANSLATE 14
#define ID_PANEL_TOGGLE 15
#define ID_LIST 16
#define ID_SOURCE_LIST 17
#define ID_VIEW 18
#define ID_PANEL_CLOSE 19
#define ID_ROW_EDIT 20
#define ID_TABLE_LIST 21
#define WM_APP_TRANSLATED (WM_APP + 6)
#define WM_APP_ROW_COPY (WM_APP + 7)
#define WM_APP_ROW_EDIT (WM_APP + 8)
#define WM_APP_ROW_COMMIT (WM_APP + 9)
#define TIMER_ROW_TIP 5

typedef struct {
    Wire wire;
    uint64_t generation;
    bool good, table;
    Str plain, tab; /* the text line by line, and as a table when it is one */
    OcrOut image_text;
    WCHAR why[160];
} Result;
typedef struct {
    HWND hub;
    WCHAR *source;
    Str translated;
    uint64_t generation;
    bool good, table, changed;
} TranslateJob;

static bool text_is_mostly_han(const WCHAR *text);
static bool translate_table_text(const WCHAR *source, Str *translated, bool *changed);
static PVOID volatile unposted_translation;

static bool str_append_checked(Str *s, const WCHAR *text, int n)
{
    if (!s || !text || n < 0 || s->n < 0 || s->n > INT_MAX - n)
        return false;
    int old = s->n;
    str_addn(s, text, n);
    return s->n == old + n;
}

static DWORD WINAPI translate_thread(void *arg)
{
    TranslateJob *job = arg;
    if (job->table) {
        job->good = translate_table_text(job->source, &job->translated, &job->changed);
    } else {
        const WCHAR *p = job->source;
        while (*p && *p != L'\r' && *p != L'\n') p++;
        WCHAR *normalized = *p ? mem_alloc(((size_t)lstrlenW(job->source) * 2 + 1) * sizeof(WCHAR)) : NULL;
        if (normalized) ocr_translate_join_lines(job->source, normalized);
        if (!*p || normalized) {
            job->changed = translate_text(normalized ? normalized : job->source, &job->translated);
            job->good = job->changed;
            if (job->good) {
                WCHAR *joined = mem_alloc(((size_t)job->translated.n * 2 + 1) * sizeof(WCHAR));
                if (joined) {
                    ocr_translate_join_lines(job->translated.p, joined);
                    Str clean = {0};
                    if (str_append_checked(&clean, joined, lstrlenW(joined))) {
                        str_free(&job->translated);
                        job->translated = clean;
                    } else {
                        str_free(&clean);
                    }
                    mem_free(joined);
                }
            }
        }
        mem_free(normalized);
    }
    if (!PostMessageW(job->hub, WM_APP_TRANSLATED, 0, (LPARAM)job))
        InterlockedExchangePointer(&unposted_translation, job);
    return 0;
}

static void panel_translate(void);
static void panel_status(const WCHAR *t);
static void panel_set_collapsed(bool collapsed);
static void panel_move(void);
static void panel_caption(bool preview, int line);
static void panel_drag(bool hide);
static void panel_layout(void);
static void panel_fit_text(void);
static void panel_table_reflow(void);
static void panel_rows_load(const OcrOut *rows);
static void panel_update_copy(void);
static void row_edit_finish(bool commit);
static void job_pump(void);

static struct {
    HWND hub;
    HWND panel, edit, copy, table, translate, fold;
    HWND title, source_label, translated_label, close, view, list, source_list, table_list, row_edit, grip, tip;
    HWND active_list, hover_list, edit_list;
    WNDPROC list_original, source_list_original, row_edit_original, grip_original;
    HFONT font, fold_font;
    HBRUSH white;
    float s;
    HWND owner, daemon;
    uint64_t panel_token;
    RECT at;        /* the selection on the screen */
    RECT button_at; /* compact button placement, used to anchor its popover */
    HWND image_layer;
    RECT image_bounds;
    XFORM image_transform;
    OcrOut image_text;
    POINT anchor, caret; /* x = UTF-16 boundary, y = line index */
    bool selecting, button_hidden, image_tracking, fold_tracking, fold_hover, result_ready, has_confidence;
    bool list_tracking, show_bilingual, edited, user_sized, moving, resizing, edit_double;
    int hover_item, edit_index;
    POINT resize_start;
    RECT resize_rect;
    int confidence, line_count, low_confidence_lines;
    WNDPROC fold_original, edit_original;
    Str plain, tab, original; /* panel text, table form, and source text for a translation */
    bool as_table, translated, translate_running, collapsed;
    bool show_copy, show_table, show_mark, show_translate;
    bool as_md;   /* the table written as Markdown: chosen by its button, and kept for the next table */
    HWND mark;    /* that button */
    Str md;
    int pw, ph;   /* the user-sized panel, or its adaptive text/table size */
    int table_px, table_preferred_px; /* current and natural table widths */
    int table_col_width[64], table_col_preferred[64], table_col_count;
    int table_layout_width;
    Str tip_text; /* stays alive while the native tooltip is tracking it */
    int status_right; /* right edge of the footer status text */
    const WCHAR *status; /* a line at the bottom left, or NULL */
    Wire *next_panel, *next_copy; /* coalesce previews separately from explicit copies */
    PVOID volatile unposted_result; /* one worker, used only when its completion message could not be posted */
    uint64_t panel_generation;
    bool running; /* the reading thread is at work */
    bool eof;
    LONG input_ended; /* also visible if the pipe thread could not post EOF */
    LONG *pending;   /* this view lives for the helper process, including its reader thread */
    DWORD idle; /* tick of the last sign of work */
} U;

static bool pointer_over_capsule(void)
{
    POINT p;
    return U.collapsed && U.panel && GetCursorPos(&p) && PtInRect(&U.button_at, p);
}

static LRESULT CALLBACK fold_button_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_SETCURSOR) {
        SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    }
    if (m == WM_MOUSEMOVE) {
        if (!U.fold_tracking) {
            TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, h, HOVER_DEFAULT};
            U.fold_tracking = TrackMouseEvent(&track) != FALSE;
        }
        if (!U.fold_hover) {
            U.fold_hover = true;
            panel_caption(false, -1);
        }
    } else if (m == WM_MOUSELEAVE) {
        U.fold_tracking = false;
        U.fold_hover = pointer_over_capsule();
        panel_caption(false, -1);
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) {
        if (!U.collapsed)
            panel_set_collapsed(true);
        return 0;
    }
    if (m == WM_KEYUP && (w == VK_SPACE || w == VK_RETURN)) {
        SendMessageW(h, BM_CLICK, 0, 0);
        return 0;
    }
    return U.fold_original ? CallWindowProcW(U.fold_original, h, m, w, l) : DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK panel_edit_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_KEYDOWN && w == VK_ESCAPE) {
        panel_set_collapsed(true);
        return 0;
    }
    return U.edit_original ? CallWindowProcW(U.edit_original, h, m, w, l) : DefWindowProcW(h, m, w, l);
}

static void panel_caption(bool preview, int line)
{
    if (!U.fold)
        return;
    if (!U.collapsed) {
        if (U.title) {
            WCHAR title[128];
            if (U.has_confidence)
                wsprintfW(title, T(OCR_RESULT_HEADER), U.line_count, U.confidence);
            else
                lstrcpynW(title, T(OCR_RESULT_TITLE), COUNTOF(title));
            SetWindowTextW(U.title, title);
        }
        SetWindowTextW(U.fold, L"^");
        return;
    }
    WCHAR text[96];
    if (U.status)
        lstrcpynW(text, U.status, COUNTOF(text));
    else if (!U.result_ready)
        lstrcpynW(text, T(OCR_WORKING), COUNTOF(text));
    else if (U.fold_hover)
        lstrcpynW(text, T(OCR_SHOW_RESULT), COUNTOF(text));
    else if (preview && line >= 0 && line < U.image_text.n) {
        const OcrLine *l = &U.image_text.line[line];
        int n = MINI(l->len, 5);
        const WCHAR *s = U.image_text.chars.p + l->text;
        if (n && (unsigned short)s[n - 1] >= 0xd800 && (unsigned short)s[n - 1] <= 0xdbff)
            n--;
        lstrcpynW(text, s, n + 1);
        if (n < l->len)
            lstrcatW(text, L"…");
        WCHAR score[20];
        wsprintfW(score, L" · %d%%", CLAMPI((int)lroundf(l->score * 100), 0, 100));
        lstrcatW(text, score);
    } else if (U.has_confidence && U.low_confidence_lines)
        wsprintfW(text, T(OCR_LOW_LINES), U.low_confidence_lines, U.confidence);
    else if (U.has_confidence)
        wsprintfW(text, T(OCR_RESULT_SUMMARY), U.line_count, U.confidence);
    else
        lstrcpynW(text, T(OCR_SHOW_RESULT), COUNTOF(text));
    WCHAR old[96];
    GetWindowTextW(U.fold, old, COUNTOF(old));
    if (lstrcmpW(old, text))
        SetWindowTextW(U.fold, text);
}

static struct {
    HWND hwnd;
    POINT at;       /* its centre */
    WCHAR line[96];  /* what happened */
    WCHAR more[400]; /* the start of the text, why it failed, or a path */
    bool corner;     /* in the lower right corner of its monitor, and more is a path */
    int alpha;
} N;

static int px(float v) { return (int)lroundf(v * U.s); }

static bool image_before(POINT a, POINT b)
{
    return a.y < b.y || (a.y == b.y && a.x < b.x);
}

static void image_range(POINT *first, POINT *last)
{
    bool forward = image_before(U.anchor, U.caret);
    *first = forward ? U.anchor : U.caret;
    *last = forward ? U.caret : U.anchor;
}

/* Line boxes have no glyph advances. Estimate positions without splitting surrogate pairs. */
static int image_advance(const WCHAR *s, int n, int *i)
{
    WCHAR c = s[(*i)++];
    if (c >= 0xd800 && c <= 0xdbff && *i < n && s[*i] >= 0xdc00 && s[*i] <= 0xdfff)
        ++*i;
    if (c >= 0x2e80)
        return 10;
    if (c == L' ' || c == L'i' || c == L'l' || c == L'.' || c == L',')
        return 3;
    return c == L'W' || c == L'M' ? 9 : 6;
}

static int image_width(const WCHAR *s, int n)
{
    int width = 0;
    for (int i = 0; i < n;)
        width += image_advance(s, n, &i);
    return width;
}

static POINT image_project(float x, float y)
{
    const XFORM *f = &U.image_transform;
    return (POINT){lroundf(x * f->eM11 + y * f->eM21 + f->eDx - U.image_bounds.left),
                   lroundf(x * f->eM12 + y * f->eM22 + f->eDy - U.image_bounds.top)};
}

static void image_fill(HDC dc, float left, float right, const RECT *r)
{
    POINT corners[] = {image_project(left, r->top), image_project(right, r->top),
                       image_project(right, r->bottom), image_project(left, r->bottom)};
    Polygon(dc, corners, COUNTOF(corners));
}

static POINT image_hit(LPARAM lp, bool nearest, bool glyph)
{
    const XFORM *f = &U.image_transform;
    float sx = (short)LOWORD(lp) + U.image_bounds.left + 0.5f - f->eDx;
    float sy = (short)HIWORD(lp) + U.image_bounds.top + 0.5f - f->eDy;
    float det = f->eM11 * f->eM22 - f->eM12 * f->eM21;
    float x = (sx * f->eM22 - sy * f->eM21) / det;
    float y = (sy * f->eM11 - sx * f->eM12) / det;
    int line = -1;
    float best = 0;
    for (int i = 0; i < U.image_text.n; ++i) {
        const RECT *r = &U.image_text.line[i].rc;
        if (r->right <= r->left || r->bottom <= r->top)
            continue;
        if (x >= r->left && x < r->right && y >= r->top && y < r->bottom) {
            line = i;
            break;
        }
        if (nearest) {
            float dx = x - CLAMPI(x, r->left, r->right);
            float dy = y - CLAMPI(y, r->top, r->bottom);
            float distance = dx * dx + dy * dy;
            if (line < 0 || distance < best) {
                line = i;
                best = distance;
            }
        }
    }
    if (line < 0)
        return (POINT){0, -1};
    const OcrLine *l = &U.image_text.line[line];
    const WCHAR *text = U.image_text.chars.p + l->text;
    float target = (x - l->rc.left) * image_width(text, l->len) / (l->rc.right - l->rc.left);
    int offset = 0, width = 0;
    while (offset < l->len) {
        int next = offset;
        int advance = image_advance(text, l->len, &next);
        if (target < width + advance * (glyph ? 1.0f : 0.5f))
            break;
        width += advance;
        offset = next;
    }
    return (POINT){offset, line};
}

static bool image_word_char(WCHAR c)
{
    return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') ||
           (c >= L'a' && c <= L'z') || c == L'_' || (c >= 0xc0 && c <= 0x24f);
}

static void image_select_word(POINT hit)
{
    const OcrLine *l = &U.image_text.line[hit.y];
    const WCHAR *s = U.image_text.chars.p + l->text;
    if (hit.x >= l->len)
        return;
    U.anchor = U.caret = hit;
    int end = hit.x;
    image_advance(s, l->len, &end);
    U.caret.x = end;
    if (image_word_char(s[hit.x])) {
        while (U.anchor.x && image_word_char(s[U.anchor.x - 1]))
            --U.anchor.x;
        while (U.caret.x < l->len && image_word_char(s[U.caret.x]))
            ++U.caret.x;
    }
}

static void image_copy(HWND hwnd)
{
    POINT first, last;
    image_range(&first, &last);
    if (!image_before(first, last) || first.y < 0)
        return;
    Str text = {0};
    bool ok = true;
    for (int i = first.y; ok && i <= last.y; ++i) {
        const OcrLine *l = &U.image_text.line[i];
        int start = i == first.y ? first.x : 0;
        int end = i == last.y ? last.x : l->len;
        if (i > first.y) {
            const WCHAR *sep = l->row == U.image_text.line[i - 1].row ? L" " : L"\r\n";
            ok = ocr_text_append(&text, sep, lstrlenW(sep));
        }
        if (ok && end > start)
            ok = ocr_text_append(&text, U.image_text.chars.p + l->text + start, end - start);
    }
    if (!ok || (text.n && !clip_put_text(hwnd, text.p)))
        panel_status(T(COPY_FAILED));
    str_free(&text);
}

static LRESULT CALLBACK image_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SelectObject(dc, GetStockObject(NULL_PEN));
        SetDCBrushColor(dc, RGB(255, 0, 255));
        FillRect(dc, &paint.rcPaint, GetStockObject(DC_BRUSH));
        POINT first, last;
        image_range(&first, &last);
        SetDCBrushColor(dc, RGB(210, 225, 245));
        for (int i = 0; i < U.image_text.n; ++i) {
            const RECT *r = &U.image_text.line[i].rc;
            if (r->left < r->right && r->top < r->bottom)
                image_fill(dc, r->left, r->right, r);
        }
        SetDCBrushColor(dc, RGB(0, 124, 240));
        for (int i = MAXI(0, first.y); i <= last.y && i < U.image_text.n; ++i) {
            const OcrLine *l = &U.image_text.line[i];
            int start = i == first.y ? first.x : 0;
            int end = i == last.y ? last.x : l->len;
            if (start >= end)
                continue;
            const WCHAR *s = U.image_text.chars.p + l->text;
            float scale = (float)(l->rc.right - l->rc.left) / image_width(s, l->len);
            image_fill(dc, l->rc.left + scale * image_width(s, start),
                       l->rc.left + scale * image_width(s, end), &l->rc);
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        POINT hit = image_hit(lp, false, msg == WM_LBUTTONDBLCLK);
        if (hit.y < 0)
            return 0;
        panel_drag(true);
        SetFocus(hwnd);
        U.anchor = U.caret = hit;
        if (msg == WM_LBUTTONDBLCLK)
            image_select_word(hit);
        else {
            U.selecting = true;
            SetCapture(hwnd);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (U.selecting) {
            U.caret = image_hit(lp, true, false);
            InvalidateRect(hwnd, NULL, FALSE);
        } else {
            POINT screen = {(short)LOWORD(lp), (short)HIWORD(lp)};
            ClientToScreen(hwnd, &screen);
            bool over_button = U.collapsed && PtInRect(&U.button_at, screen);
            if (over_button) {
                if (!U.fold_hover) {
                    U.fold_hover = true;
                    panel_caption(false, -1);
                }
                return 0;
            }
            if (U.fold_hover) {
                U.fold_hover = false;
                panel_caption(false, -1);
            }
            if (!U.image_tracking) {
                TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, hwnd, HOVER_DEFAULT};
                U.image_tracking = TrackMouseEvent(&track) != FALSE;
            }
            POINT hit = image_hit(lp, false, false);
            if (hit.y >= 0)
                panel_caption(true, hit.y);
        }
        return 0;
    case WM_MOUSELEAVE:
        U.image_tracking = false;
        if (!U.selecting) {
            U.fold_tracking = false;
            U.fold_hover = pointer_over_capsule();
            panel_caption(false, -1);
        }
        return 0;
    case WM_LBUTTONUP:
        if (U.selecting) {
            U.caret = image_hit(lp, true, false);
            InvalidateRect(hwnd, NULL, FALSE);
            U.selecting = false;
            ReleaseCapture();
        }
        panel_drag(false);
        return 0;
    case WM_CAPTURECHANGED:
        U.selecting = false;
        panel_drag(false);
        return 0;
    case WM_KEYDOWN:
        if (wp == 'C' && GetKeyState(VK_CONTROL) < 0) {
            image_copy(hwnd);
            return 0;
        }
        if (wp == VK_ESCAPE) {
            U.anchor = U.caret;
            InvalidateRect(hwnd, NULL, FALSE);
            SetFocus(U.fold);
            return 0;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void image_clear(void)
{
    if (U.image_layer) {
        DestroyWindow(U.image_layer);
        U.image_layer = NULL;
    }
    U.selecting = false;
    U.button_hidden = U.image_tracking = false;
    U.anchor = U.caret = (POINT){0, -1};
    ocr_free(&U.image_text);
}

static void image_show(Result *r)
{
    if (!r->image_text.n || !IsWindow(U.owner) || !IsWindowVisible(U.owner))
        return;
    WNDCLASSW wc = {0};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = image_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_IBEAM);
    wc.lpszClassName = L"SnapRail.OcrImageText";
    RegisterClassW(&wc);
    U.image_bounds = r->wire.at;
    U.image_transform = r->wire.image;
    RECT b = U.image_bounds;
    U.image_layer = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                    wc.lpszClassName, NULL, WS_POPUP, b.left, b.top,
                                    b.right - b.left, b.bottom - b.top, U.owner, NULL, wc.hInstance, NULL);
    if (!U.image_layer)
        return;
    if (!SetLayeredWindowAttributes(U.image_layer, RGB(255, 0, 255), 68, LWA_COLORKEY | LWA_ALPHA)) {
        image_clear();
        return;
    }
    U.image_text = r->image_text;
    memset(&r->image_text, 0, sizeof r->image_text);
    ShowWindow(U.image_layer, SW_SHOWNOACTIVATE);
    SetWindowPos(U.panel, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---- the notice: one or two lines where the picture was ---- */

static HFONT ui_font(float s, float size)
{
    return CreateFontW(-(int)lroundf(size * s), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, T(FONT));
}

static void notice_paint(HWND h)
{
    PAINTSTRUCT ps;
    HDC win = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    /* drawn off screen, shown at once: the second line's font can take a moment the first time */
    HDC mem = CreateCompatibleDC(win);
    HBITMAP bmp = mem ? CreateCompatibleBitmap(win, rc.right, rc.bottom) : NULL;
    HGDIOBJ oldbmp = bmp ? SelectObject(mem, bmp) : NULL;
    HDC dc = bmp ? mem : win;
    float s = dpi_scale_at(N.at);
    HBRUSH br = CreateSolidBrush(RGB(32, 32, 32));
    FillRect(dc, &rc, br);
    DeleteObject(br);
    SetBkMode(dc, TRANSPARENT);
    int pad = (int)lroundf(10.f * s);
    HFONT f = ui_font(s, 13.f), f2 = ui_font(s, 11.f);
    HGDIOBJ old = SelectObject(dc, f);
    SIZE sz;
    GetTextExtentPoint32W(dc, N.line, lstrlenW(N.line), &sz);
    RECT r = {pad, pad - (int)lroundf(2.f * s), rc.right - pad, rc.bottom};
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, N.line, -1, &r, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (N.more[0]) {
        r.top += sz.cy + (int)lroundf(3.f * s);
        SelectObject(dc, f2);
        SetTextColor(dc, RGB(176, 176, 176));
        DrawTextW(dc, N.more, -1, &r, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX | (N.corner ? DT_PATH_ELLIPSIS : DT_END_ELLIPSIS));
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteObject(f2);
    if (bmp) {
        BitBlt(win, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldbmp);
        DeleteObject(bmp);
    }
    if (mem)
        DeleteDC(mem);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK notice_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_PAINT: notice_paint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return HTTRANSPARENT; /* never in the way of a click */
    case WM_DESTROY: N.hwnd = NULL; return 0; /* closed by a newer one in the corner */
    case WM_TIMER:
        if (wp == TIMER_STAY) {
            KillTimer(h, TIMER_STAY);
            SetTimer(h, TIMER_FADE, 16, NULL);
        } else if ((N.alpha -= 20) > 0) {
            SetLayeredWindowAttributes(h, 0, (BYTE)N.alpha, LWA_ALPHA);
        } else {
            KillTimer(h, TIMER_FADE);
            ShowWindow(h, SW_HIDE);
        }
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

/* Show (or change) the notice, sized for its text and kept on its monitor; it fades
 * away after stay_ms. */
static void notice_show(const WCHAR *line, const WCHAR *more, int stay_ms)
{
    lstrcpynW(N.line, line, COUNTOF(N.line));
    lstrcpynW(N.more, more ? more : L"", COUNTOF(N.more));
    for (WCHAR *c = N.more; *c; c++) /* one line: the text's line breaks become spaces */
        if (*c == L'\r' || *c == L'\n' || *c == L'\t')
            *c = L' ';
    if (!N.hwnd) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = notice_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = NOTICE_CLASS;
        RegisterClassW(&wc);
        N.hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                 NOTICE_CLASS, L"SnapRail", WS_POPUP, 0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
        if (!N.hwnd)
            return;
        int round = 2; /* DWMWCP_ROUND, Windows 11; ignored before */
        DwmSetWindowAttribute(N.hwnd, 33, &round, sizeof round);
    }
    float s = dpi_scale_at(N.at);
    HDC dc = GetDC(N.hwnd);
    HFONT f = ui_font(s, 13.f), f2 = ui_font(s, 11.f);
    HGDIOBJ old = SelectObject(dc, f);
    SIZE a, b = {0, 0};
    GetTextExtentPoint32W(dc, N.line, lstrlenW(N.line), &a);
    if (N.more[0]) {
        SelectObject(dc, f2);
        GetTextExtentPoint32W(dc, N.more, lstrlenW(N.more), &b);
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteObject(f2);
    ReleaseDC(N.hwnd, dc);
    int pad = (int)lroundf(10.f * s), widest = (int)lroundf(360.f * s);
    int w = MINI(MAXI(a.cx, b.cx), widest) + pad * 2 + (int)lroundf(12.f * s);
    int h = a.cy + (N.more[0] ? b.cy + (int)lroundf(3.f * s) : 0) + pad * 2 - (int)lroundf(4.f * s);
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(MonitorFromPoint(N.at, MONITOR_DEFAULTTONEAREST), &mi);
    int x = CLAMPI(N.at.x - w / 2, mi.rcWork.left, MAXI(mi.rcWork.left, mi.rcWork.right - w));
    int y = CLAMPI(N.at.y - h / 2, mi.rcWork.top, MAXI(mi.rcWork.top, mi.rcWork.bottom - h));
    if (N.corner) {
        x = mi.rcWork.right - w - (int)lroundf(16.f * s);
        y = mi.rcWork.bottom - h - (int)lroundf(16.f * s);
    }
    N.alpha = 235;
    KillTimer(N.hwnd, TIMER_FADE);
    SetLayeredWindowAttributes(N.hwnd, 0, (BYTE)N.alpha, LWA_ALPHA);
    /* Server 2022 needs an initialized layered surface before it can exclude it. */
    SetWindowDisplayAffinity(N.hwnd, 0x11);
    SetWindowPos(N.hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(N.hwnd, NULL, TRUE);
    UpdateWindow(N.hwnd);
    SetTimer(N.hwnd, TIMER_STAY, (UINT)stay_ms, NULL);
}

/* For the helper of a quick capture, and for "also save" when none started (main.c): saved or not, and where. */
void notice_corner(const WCHAR *line, const WCHAR *path, POINT on_monitor, int stay_ms)
{
    for (HWND w = NULL; (w = FindWindowExW(NULL, w, NOTICE_CLASS, NULL));)
        if (w != N.hwnd)
            PostMessageW(w, WM_CLOSE, 0, 0); /* one at a time: the one before, of another helper, goes */
    N.at = on_monitor;
    N.corner = true;
    notice_show(line, path, stay_ms);
}

/* until it has faded */
void notice_wait(void)
{
    MSG m;
    while (N.hwnd && IsWindowVisible(N.hwnd) && GetMessageW(&m, NULL, 0, 0) > 0)
        DispatchMessageW(&m);
}

/* ---- the panel: the text beside the selection ---- */

static void panel_status(const WCHAR *t)
{
    if (U.status == t)
        return;
    U.status = t;
    panel_caption(false, -1);
    if (U.panel) {
        RECT rc;
        GetClientRect(U.panel, &rc);
        rc.top = rc.bottom - px(40);
        InvalidateRect(U.panel, &rc, FALSE);
    }
}

/* Tab stops that make the columns of a table line up: each column as wide as its
 * widest cell. An edit control counts them in quarters of a character's width. */
static void edit_tabs(void)
{
    enum { COLS = 64 };
    int wide[COLS] = {0}, ncol = 0;
    UINT stop[COLS];
    HDC dc = GetDC(U.edit);
    HGDIOBJ old = SelectObject(dc, U.font);
    TEXTMETRICW tm;
    SIZE letters = {0, 0};
    GetTextMetricsW(dc, &tm);
    GetTextExtentPoint32W(dc, L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, &letters);
    for (const WCHAR *p = U.tab.p, *end = p + U.tab.n; p < end;) {
        int col = 0;
        for (;; col++) {
            const WCHAR *q = p;
            while (q < end && *q != L'\t' && *q != L'\r')
                q++;
            SIZE sz;
            if (col < COLS && q > p && GetTextExtentPoint32W(dc, p, (int)(q - p), &sz))
                wide[col] = MAXI(wide[col], sz.cx);
            p = q;
            if (p >= end || *p != L'\t')
                break;
            p++;
        }
        ncol = MAXI(ncol, MINI(col + 1, COLS));
        while (p < end && (*p == L'\r' || *p == L'\n'))
            p++;
    }
    SelectObject(dc, old);
    ReleaseDC(U.edit, dc);
    int unit = MAXI(tm.tmAveCharWidth, 1), at = 0;
    if (letters.cx > 0)
        unit = (letters.cx / 26 + 1) / 2; /* a character's width as dialogs count it */
    U.table_col_count = ncol;
    for (int c = 0; c < 64; c++) {
        U.table_col_preferred[c] = c < ncol ? wide[c] + px(16) : 0;
        U.table_col_width[c] = U.table_col_preferred[c];
    }
    for (int c = 0; c < ncol; c++) {
        at += U.table_col_width[c];
        stop[c] = (UINT)((at * 4 + unit - 1) / unit);
    }
    U.table_px = U.table_preferred_px = at;
    U.table_layout_width = -1;
    SendMessageW(U.edit, EM_SETTABSTOPS, (WPARAM)ncol, (LPARAM)stop);
}

/* The table as Markdown: | a | b | for every row, the rule Markdown wants under the
 * first. Every row gets as many cells as the widest; a | inside a cell is escaped. */
static void md_build(void)
{
    const WCHAR *p = U.tab.p, *end = p + U.tab.n;
    int ncol = 1, col = 1;
    for (const WCHAR *c = p; c < end; c++)
        if (*c == L'\t') {
            col++;
        } else if (*c == L'\n') {
            ncol = MAXI(ncol, col);
            col = 1;
        }
    ncol = MAXI(ncol, col);
    U.md.n = 0;
    for (int row = 0; p < end; row++) {
        str_add(&U.md, L"|");
        for (int c = 0; c < ncol; c++) {
            str_add(&U.md, L" ");
            for (; p < end && *p != L'\t' && *p != L'\r' && *p != L'\n'; p++) {
                if (*p == L'|')
                    str_add(&U.md, L"\\");
                str_addn(&U.md, p, 1);
            }
            str_add(&U.md, L" |");
            if (p < end && *p == L'\t')
                p++;
        }
        while (p < end && (*p == L'\r' || *p == L'\n'))
            p++;
        if (row == 0) {
            str_add(&U.md, L"\r\n|");
            for (int c = 0; c < ncol; c++)
                str_add(&U.md, L" --- |");
        }
        if (p < end)
            str_add(&U.md, L"\r\n");
    }
}

/* The edit control is made anew for each way of showing the text: lines wrap, a
 * table scrolls sideways, and a control cannot change between the two. */
static void edit_make(void)
{
    bool focus = U.edit && GetFocus() == U.edit;
    if (U.edit)
        DestroyWindow(U.edit);
    RECT rc;
    GetClientRect(U.panel, &rc);
    /* shown only when its text is in it: a control that gets a scroll bar after its first paint leaves lines undrawn */
    DWORD style = WS_CHILD | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL;
    if (U.as_table)
        style |= WS_HSCROLL | ES_AUTOHSCROLL;
    int top = px(40);
    U.edit = CreateWindowExW(0, L"EDIT", NULL, style, px(8), top, rc.right - px(16), MAXI(0, rc.bottom - px(48) - top), U.panel,
                             (HMENU)(INT_PTR)ID_EDIT, GetModuleHandleW(NULL), NULL);
    U.edit_original = (WNDPROC)SetWindowLongPtrW(U.edit, GWLP_WNDPROC, (LONG_PTR)panel_edit_proc);
    SendMessageW(U.edit, WM_SETFONT, (WPARAM)U.font, 0);
    SendMessageW(U.edit, EM_SETLIMITTEXT, 0, 0);
    if (U.as_table)
        edit_tabs();
    const Str *t = !U.as_table ? &U.plain : U.as_md ? &U.md : &U.tab;
    SetWindowTextW(U.edit, t->n ? t->p : L"");
    SetWindowPos(U.edit, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
                 (U.collapsed || !U.as_table || !U.as_md ? SWP_HIDEWINDOW : SWP_SHOWWINDOW));
    if (focus && U.as_table && U.as_md && !U.collapsed)
        SetFocus(U.edit);
}

static void panel_table_load(void)
{
    if (!U.table_list)
        return;
    SendMessageW(U.table_list, LB_RESETCONTENT, 0, 0);
    if (!U.as_table || !U.tab.p || U.tab.n <= 0)
        return;
    WCHAR *rows = mem_alloc(((size_t)U.tab.n + 1) * sizeof(WCHAR));
    if (!rows)
        return;
    memcpy(rows, U.tab.p, (size_t)U.tab.n * sizeof(WCHAR));
    rows[U.tab.n] = 0;
    WCHAR *p = rows, *end = rows + U.tab.n;
    while (p < end) {
        WCHAR *q = p;
        while (q < end && *q != L'\r' && *q != L'\n')
            q++;
        WCHAR separator = q < end ? *q : 0;
        if (q < end)
            *q = 0;
        SendMessageW(U.table_list, LB_ADDSTRING, 0, (LPARAM)p);
        if (q < end)
            *q = separator;
        while (q < end && (*q == L'\r' || *q == L'\n'))
            q++;
        p = q;
    }
    mem_free(rows);
    U.table_layout_width = -1;
    SendMessageW(U.table_list, LB_SETHORIZONTALEXTENT, 0, U.table_px);
    panel_table_reflow();
}

static void panel_list_reset(HWND list)
{
    if (list)
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
}

static int panel_list_add(HWND list, const WCHAR *text, int n, int score)
{
    if (!list || !text || n < 0)
        return LB_ERR;
    WCHAR *copy = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
    if (!copy)
        return LB_ERRSPACE;
    memcpy(copy, text, (size_t)n * sizeof(WCHAR));
    copy[n] = 0;
    int item = (int)SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)copy);
    mem_free(copy);
    if (item >= 0)
        SendMessageW(list, LB_SETITEMDATA, item, score < 0 ? 0 : (LPARAM)CLAMPI(score, 0, 100) + 1);
    return item;
}

static bool panel_list_text(HWND list, Str *text)
{
    if (!list || !text)
        return false;
    text->n = 0;
    int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; ++i) {
        int n = (int)SendMessageW(list, LB_GETTEXTLEN, i, 0);
        if (n < 0)
            return false;
        WCHAR *line = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
        if (!line)
            return false;
        SendMessageW(list, LB_GETTEXT, i, (LPARAM)line);
        bool ok = (!i || str_append_checked(text, L"\r\n\r\n", 4)) && str_append_checked(text, line, n);
        mem_free(line);
        if (!ok)
            return false;
    }
    return true;
}

static void panel_list_add_paragraphs(HWND list, const WCHAR *source, int length)
{
    if (!list || !source || length <= 0) {
        panel_list_add(list, L"", 0, -1);
        return;
    }
    WCHAR *joined = mem_alloc(((size_t)length * 2 + 1) * sizeof(WCHAR));
    if (!joined)
        return;
    WCHAR *p = joined;
    for (int i = 0; i < length; ++i)
        *p++ = source[i];
    *p = 0;
    ocr_translate_join_lines(joined, joined + length + 1);
    WCHAR *normalized = joined + length + 1;
    WCHAR *at = normalized;
    while (*at) {
        while (*at == L'\r' || *at == L'\n') at++;
        if (!*at) break;
        WCHAR *begin = at;
        while (*at) {
            if (*at != L'\r' && *at != L'\n') { at++; continue; }
            WCHAR *breaks = at;
            int count = 0;
            while (*at == L'\r' || *at == L'\n') { at++; count++; }
            if (count >= 2) {
                panel_list_add(list, begin, (int)(breaks - begin), -1);
                begin = at;
                break;
            }
        }
        if (!*at && begin < at)
            panel_list_add(list, begin, (int)(at - begin), -1);
    }
    if (!SendMessageW(list, LB_GETCOUNT, 0, 0))
        panel_list_add(list, L"", 0, -1);
    mem_free(joined);
}

static void panel_rows_load(const OcrOut *rows)
{
    panel_list_reset(U.list);
    panel_list_reset(U.source_list);
    if (U.as_table) {
        panel_layout();
        return;
    }
    if (U.translated) {
        panel_list_add_paragraphs(U.source_list, U.original.p, U.original.n);
        panel_list_add_paragraphs(U.list, U.plain.p, U.plain.n);
    } else if (rows && rows->n > 0 && rows->line && rows->chars.p) {
        for (int i = 0; i < rows->n; ++i) {
            const OcrLine *line = &rows->line[i];
            int score = (int)lroundf(line->score * 100.f);
            panel_list_add(U.list, rows->chars.p + line->text, line->len, score);
        }
    } else {
        panel_list_add_paragraphs(U.list, U.plain.p, U.plain.n);
    }
    U.hover_item = -1;
    U.hover_list = NULL;
    U.active_list = U.translated && U.show_bilingual ? U.source_list : U.list;
    panel_update_copy();
    panel_fit_text();
}

static bool panel_rebuild_ocr_text(void)
{
    int count = (int)SendMessageW(U.list, LB_GETCOUNT, 0, 0);
    if (!U.image_text.n || count != U.image_text.n || !U.image_text.line)
        return false;
    OcrLine *lines = mem_alloc((size_t)count * sizeof *lines);
    if (!lines)
        return false;
    memcpy(lines, U.image_text.line, (size_t)count * sizeof *lines);
    Str chars = {0};
    for (int i = 0; i < count; ++i) {
        int n = (int)SendMessageW(U.list, LB_GETTEXTLEN, i, 0);
        WCHAR *line = n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
        if (!line) { mem_free(lines); str_free(&chars); return false; }
        SendMessageW(U.list, LB_GETTEXT, i, (LPARAM)line);
        lines[i].text = chars.n;
        lines[i].len = n;
        bool ok = str_append_checked(&chars, line, n);
        mem_free(line);
        if (!ok) { mem_free(lines); str_free(&chars); return false; }
    }
    mem_free(U.image_text.line);
    str_free(&U.image_text.chars);
    U.image_text.line = lines;
    U.image_text.chars = chars;
    U.plain.n = 0;
    return ocr_text(&U.image_text, L' ', &U.plain);
}

static void panel_tooltip_hide(void)
{
    if (!U.tip)
        return;
    TTTOOLINFOW tool = {sizeof tool, TTF_TRACK, U.panel, 1};
    SendMessageW(U.tip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&tool);
    KillTimer(U.panel, TIMER_ROW_TIP);
}

static void panel_tooltip_show(HWND list, int item)
{
    if (!U.tip || !list || item < 0)
        return;
    int n = (int)SendMessageW(list, LB_GETTEXTLEN, item, 0);
    if (n < 0 || n >= 2048)
        return;
    WCHAR *text = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
    if (!text)
        return;
    SendMessageW(list, LB_GETTEXT, item, (LPARAM)text);
    text[n] = 0;
    str_free(&U.tip_text);
    U.tip_text = (Str){text, n, n + 1};
    TTTOOLINFOW tool = {sizeof tool, TTF_TRACK | TTF_TRANSPARENT, U.panel, 1};
    tool.lpszText = U.tip_text.p;
    SendMessageW(U.tip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&tool);
    POINT p;
    if (GetCursorPos(&p)) {
        SendMessageW(U.tip, TTM_TRACKPOSITION, 0, MAKELONG(p.x + px(14), p.y + px(18)));
        SendMessageW(U.tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&tool);
    }
}

static int panel_list_hit(HWND list, LPARAM point)
{
    LRESULT hit = SendMessageW(list, LB_ITEMFROMPOINT, 0, point);
    int item = LOWORD(hit);
    return HIWORD(hit) || item >= SendMessageW(list, LB_GETCOUNT, 0, 0) ? -1 : item;
}

static void panel_list_invalidate_item(HWND list, int item);

static LRESULT CALLBACK panel_list_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    WNDPROC original = h == U.list ? U.list_original : U.source_list_original;
    if (msg == WM_MOUSEMOVE) {
        if (!U.list_tracking) {
            TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, h, HOVER_DEFAULT};
            U.list_tracking = TrackMouseEvent(&track) != FALSE;
        }
        U.active_list = h;
        int hit = panel_list_hit(h, lp);
        if (U.hover_list != h || U.hover_item != hit) {
            panel_list_invalidate_item(U.hover_list, U.hover_item);
            U.hover_list = h;
            U.hover_item = hit;
            panel_list_invalidate_item(h, hit);
            panel_tooltip_hide();
            if (hit >= 0)
                SetTimer(U.panel, TIMER_ROW_TIP, 600, NULL);
        }
    } else if (msg == WM_MOUSELEAVE) {
        U.list_tracking = false;
        if (U.hover_list == h) {
            int item = U.hover_item;
            U.hover_list = NULL;
            U.hover_item = -1;
            panel_list_invalidate_item(h, item);
        }
        panel_tooltip_hide();
    } else if (msg == WM_LBUTTONUP) {
        int hit = panel_list_hit(h, lp);
        RECT rc;
        GetClientRect(h, &rc);
        bool copy = hit >= 0 && LOWORD(lp) >= rc.right - px(30);
        LRESULT result = original ? CallWindowProcW(original, h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
        if (copy) {
            U.active_list = h;
            SendMessageW(U.panel, WM_APP_ROW_COPY, (WPARAM)hit, (LPARAM)h);
        } else if (hit < 0) {
            SendMessageW(h, LB_SETCURSEL, -1, 0);
            U.active_list = h;
            panel_update_copy();
            InvalidateRect(h, NULL, FALSE);
        }
        return result;
    } else if (msg == WM_LBUTTONDBLCLK) {
        int hit = panel_list_hit(h, lp);
        if (hit >= 0) {
            SendMessageW(U.panel, WM_APP_ROW_EDIT, (WPARAM)hit, (LPARAM)h);
            return 0;
        }
    } else if (msg == WM_KEYDOWN && wp == VK_F2) {
        int hit = (int)SendMessageW(h, LB_GETCURSEL, 0, 0);
        if (hit >= 0)
            SendMessageW(U.panel, WM_APP_ROW_EDIT, (WPARAM)hit, (LPARAM)h);
        return 0;
    } else if (msg == WM_KEYUP) {
        LRESULT result = original ? CallWindowProcW(original, h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
        panel_update_copy();
        return result;
    } else if (msg == WM_SETCURSOR) {
        POINT p;
        RECT rc;
        if (GetCursorPos(&p)) {
            ScreenToClient(h, &p);
            GetClientRect(h, &rc);
            if (p.x >= rc.right - px(30)) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
        }
    }
    return original ? CallWindowProcW(original, h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK row_edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        row_edit_finish(true);
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
        row_edit_finish(false);
        return 0;
    }
    if (msg == WM_KILLFOCUS) {
        PostMessageW(U.panel, WM_APP_ROW_COMMIT, 0, (LPARAM)h);
    }
    return U.row_edit_original ? CallWindowProcW(U.row_edit_original, h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

static void panel_row_edit_begin(HWND list, int item)
{
    if (!list || item < 0)
        return;
    if (U.row_edit)
        row_edit_finish(true);
    RECT r;
    if (SendMessageW(list, LB_GETITEMRECT, item, (LPARAM)&r) == LB_ERR)
        return;
    MapWindowPoints(list, U.panel, (POINT *)&r, 2);
    int n = (int)SendMessageW(list, LB_GETTEXTLEN, item, 0);
    WCHAR *text = n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
    if (!text)
        return;
    SendMessageW(list, LB_GETTEXT, item, (LPARAM)text);
    U.edit_list = list;
    U.edit_index = item;
    U.row_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                 r.left + px(4), r.top, MAXI(px(80), r.right - r.left - px(36)), r.bottom - r.top,
                                 U.panel, (HMENU)(INT_PTR)ID_ROW_EDIT, GetModuleHandleW(NULL), NULL);
    mem_free(text);
    if (!U.row_edit)
        return;
    U.row_edit_original = (WNDPROC)SetWindowLongPtrW(U.row_edit, GWLP_WNDPROC, (LONG_PTR)row_edit_proc);
    SendMessageW(U.row_edit, WM_SETFONT, (WPARAM)U.font, FALSE);
    SendMessageW(U.row_edit, EM_SETSEL, 0, GetWindowTextLengthW(U.row_edit));
    SetFocus(U.row_edit);
    SetWindowPos(U.row_edit, (HWND)0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
}

static void panel_row_edit_commit(void)
{
    HWND list = U.edit_list;
    int item = U.edit_index;
    if (!list || item < 0 || !U.row_edit)
        return;
    int n = GetWindowTextLengthW(U.row_edit);
    WCHAR *text = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
    if (!text)
        return;
    GetWindowTextW(U.row_edit, text, n + 1);
    LPARAM data = SendMessageW(list, LB_GETITEMDATA, item, 0);
    int inserted = (int)SendMessageW(list, LB_INSERTSTRING, item, (LPARAM)text);
    if (inserted >= 0) {
        SendMessageW(list, LB_SETITEMDATA, inserted, data);
        SendMessageW(list, LB_DELETESTRING, item + 1, 0);
        SendMessageW(list, LB_SETCURSEL, inserted, 0);
        if (list == U.list && !U.translated) {
            if (!panel_rebuild_ocr_text())
                panel_list_text(U.list, &U.plain);
        } else if (list == U.source_list) {
            panel_list_text(U.source_list, &U.original);
        } else {
            panel_list_text(U.list, &U.plain);
        }
        U.edited = true;
        U.active_list = list;
        panel_status(NULL);
        panel_update_copy();
        InvalidateRect(U.panel, NULL, FALSE);
    }
    mem_free(text);
}

static void row_edit_finish(bool commit)
{
    HWND h = U.row_edit;
    if (!h)
        return;
    if (commit)
        panel_row_edit_commit();
    U.row_edit = NULL;
    if (GetFocus() == h && U.edit_list)
        SetFocus(U.edit_list);
    DestroyWindow(h);
    U.edit_list = NULL;
    U.edit_index = -1;
}

static int panel_selected_index(void)
{
    HWND list = U.active_list;
    if (!list || !IsWindowVisible(list))
        list = U.translated && U.show_bilingual ? U.source_list : U.list;
    return U.as_table || !list ? LB_ERR : (int)SendMessageW(list, LB_GETCURSEL, 0, 0);
}

static void panel_update_copy(void)
{
    if (!U.copy)
        return;
    int selected = panel_selected_index();
    WCHAR label[64];
    if (selected >= 0)
        wsprintfW(label, T(OCR_COPY_SELECTED), 1);
    else
        lstrcpynW(label, U.translated && !U.as_table ? T(OCR_COPY_TRANSLATED) : T(OCR_COPY_ALL), COUNTOF(label));
    SetWindowTextW(U.copy, label);
}

static void panel_button_metrics(int widths[5], bool visible[5])
{
    bool expanded = !U.collapsed;
    widths[0] = px(106), widths[1] = px(84), widths[2] = px(90), widths[3] = px(70), widths[4] = px(96);
    visible[0] = expanded && U.show_copy;
    visible[1] = expanded && U.show_translate;
    visible[2] = expanded && U.translated && !U.as_table;
    visible[3] = expanded && U.show_table;
    visible[4] = expanded && U.show_mark;
}

static int panel_footer_min_width(void)
{
    int widths[5], count = 0, total = 0;
    bool visible[5];
    panel_button_metrics(widths, visible);
    for (int i = 0; i < 5; ++i)
        if (visible[i]) {
            total += widths[i];
            count++;
        }
    return count ? total + px(8) * count + px(18) + px(10) + px(72) : 0;
}

static int panel_list_text_width(HWND list, HDC dc)
{
    int widest = 0;
    int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        int n = (int)SendMessageW(list, LB_GETTEXTLEN, i, 0);
        WCHAR buffer[4096];
        WCHAR *text = n >= 0 && n < COUNTOF(buffer) ? buffer : n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
        if (!text)
            continue;
        SendMessageW(list, LB_GETTEXT, i, (LPARAM)text);
        const WCHAR *line = text, *end = text + n;
        for (const WCHAR *p = text; p <= end; p++)
            if (p == end || *p == L'\r' || *p == L'\n') {
                SIZE size;
                int length = (int)(p - line);
                if (length && GetTextExtentPoint32W(dc, line, length, &size))
                    widest = MAXI(widest, size.cx);
                line = p < end ? p + 1 : end;
            }
        if (text != buffer)
            mem_free(text);
    }
    return widest;
}

static void panel_fit_text(void)
{
    if (U.user_sized) {
        panel_layout();
        return;
    }
    HDC dc = GetDC(U.panel);
    if (!dc) {
        panel_layout();
        return;
    }
    HGDIOBJ old_font = SelectObject(dc, U.font);
    int rows = (int)SendMessageW(U.list, LB_GETCOUNT, 0, 0);
    int text_width = panel_list_text_width(U.list, dc);
    if (U.translated && U.show_bilingual && U.source_list) {
        rows = MAXI(rows, (int)SendMessageW(U.source_list, LB_GETCOUNT, 0, 0));
        text_width += panel_list_text_width(U.source_list, dc) + px(8);
    }
    SelectObject(dc, old_font);
    ReleaseDC(U.panel, dc);
    U.pw = CLAMPI(MAXI(panel_footer_min_width(), text_width + px(48)), px(220), px(680));
    int height = CLAMPI(px(88) + rows * px(29), px(180), px(540));
    U.ph = MINI(height, MAXI(px(180), U.at.bottom - U.at.top));
    panel_move();
}

static void panel_table_reflow(void)
{
    if (!U.table_list || !U.table_col_count || !IsWindow(U.table_list))
        return;
    RECT rc;
    GetClientRect(U.table_list, &rc);
    int width = rc.right - rc.left;
    if (width <= 0 || width == U.table_layout_width)
        return;
    int preferred = 0;
    for (int c = 0; c < U.table_col_count; c++)
        preferred += U.table_col_preferred[c];
    int min_width = px(64);
    int share = width / U.table_col_count;
    int at = 0;
    for (int c = 0; c < U.table_col_count; c++) {
        int col = U.table_col_preferred[c];
        if (preferred > width)
            col = MINI(col, MAXI(min_width, share));
        U.table_col_width[c] = MAXI(px(24), col);
        at += U.table_col_width[c];
    }
    U.table_px = at;
    SendMessageW(U.table_list, LB_SETHORIZONTALEXTENT, 0, at);

    HDC dc = GetDC(U.table_list);
    if (!dc)
        return;
    U.table_layout_width = width;
    HGDIOBJ old_font = SelectObject(dc, U.font);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    int line_height = MAXI(tm.tmHeight + tm.tmExternalLeading, px(1));
    int count = (int)SendMessageW(U.table_list, LB_GETCOUNT, 0, 0);
    SendMessageW(U.table_list, WM_SETREDRAW, FALSE, 0);
    for (int row_index = 0; row_index < count; row_index++) {
        int n = (int)SendMessageW(U.table_list, LB_GETTEXTLEN, row_index, 0);
        WCHAR row_buffer[4096];
        bool row_allocated = false;
        WCHAR *row = n >= 0 && n < COUNTOF(row_buffer) ? row_buffer : n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
        int row_height = line_height + px(8);
        if (row) {
            row_allocated = row != row_buffer;
            SendMessageW(U.table_list, LB_GETTEXT, row_index, (LPARAM)row);
            const WCHAR *p = row, *end = row + n;
            for (int c = 0; c < U.table_col_count; c++) {
                const WCHAR *q = p;
                while (q < end && *q != L'\t')
                    q++;
                RECT cell = {0, 0, MAXI(px(1), U.table_col_width[c] - px(14)), 0};
                int chars = (int)(q - p);
                DrawTextW(dc, p, chars, &cell, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT | DT_EDITCONTROL);
                row_height = MAXI(row_height, cell.bottom - cell.top + px(8));
                p = q < end ? q + 1 : end;
            }
            if (row_allocated)
                mem_free(row);
        }
        SendMessageW(U.table_list, LB_SETITEMHEIGHT, row_index, row_height);
    }
    SendMessageW(U.table_list, WM_SETREDRAW, TRUE, 0);
    SelectObject(dc, old_font);
    ReleaseDC(U.table_list, dc);
    InvalidateRect(U.table_list, NULL, FALSE);
}

static void panel_layout(void)
{
    if (!U.panel)
        return;
    RECT rc;
    GetClientRect(U.panel, &rc);
    int gap = px(8), header = px(32), footer_h = px(40);
    int footer_top = rc.bottom - footer_h;
    bool expanded = !U.collapsed;
    bool table = expanded && U.as_table && U.result_ready;
    bool table_preview = table && !U.as_md;
    bool table_markdown = table && U.as_md;
    bool bilingual = expanded && U.translated && U.show_bilingual && !U.as_table;
    bool show_list = expanded && U.result_ready && !U.as_table;
    if (U.view)
        SetWindowTextW(U.view, U.show_bilingual ? T(OCR_TRANSLATION_ONLY) : T(OCR_BILINGUAL));
    if (U.translate)
        SetWindowTextW(U.translate, U.translated && !U.as_table ? T(OCR_RETRANSLATE) : U.translated ? T(OCR_ORIGINAL) : T(OCR_TRANSLATE));
    if (U.source_label) SetWindowTextW(U.source_label, T(OCR_ORIGINAL));
    if (U.translated_label) SetWindowTextW(U.translated_label, T(OCR_TRANSLATION_LABEL));

    if (U.title) ShowWindow(U.title, expanded ? SW_SHOWNA : SW_HIDE);
    if (U.close) ShowWindow(U.close, expanded ? SW_SHOWNA : SW_HIDE);
    if (U.view) ShowWindow(U.view, expanded && U.translated && !U.as_table ? SW_SHOWNA : SW_HIDE);
    if (U.fold) {
        if (U.collapsed) {
            SetWindowPos(U.fold, HWND_TOP, 0, 0, px(110), px(28), SWP_NOACTIVATE);
        } else {
            SetWindowPos(U.fold, NULL, rc.right - gap - px(24) - px(28), px(3), px(24), px(24), SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowTextW(U.fold, L"^");
        }
        ShowWindow(U.fold, SW_SHOWNA);
    }
    if (U.close && expanded)
        SetWindowPos(U.close, NULL, rc.right - gap - px(22), px(3), px(22), px(24), SWP_NOZORDER | SWP_NOACTIVATE);
    if (U.title && expanded)
        SetWindowPos(U.title, NULL, gap, px(3), MAXI(px(80), rc.right - gap * 4 - px(52)), px(24), SWP_NOZORDER | SWP_NOACTIVATE);

    HWND buttons[] = {U.copy, U.translate, U.view, U.table, U.mark};
    int widths[5];
    bool visible[5];
    panel_button_metrics(widths, visible);
    int x = rc.right - gap - px(18), by = footer_top + (footer_h - px(28)) / 2;
    for (int i = 0; i < (int)COUNTOF(buttons); ++i) {
        if (!buttons[i])
            continue;
        ShowWindow(buttons[i], visible[i] ? SW_SHOWNA : SW_HIDE);
        if (!visible[i])
            continue;
        x -= widths[i];
        SetWindowPos(buttons[i], HWND_TOP, x, by, widths[i], px(28), SWP_NOACTIVATE);
        x -= gap;
    }
    U.status_right = MAXI(gap, x);

    int top = header + gap, bottom = footer_top - gap, content_w = rc.right - gap * 2;
    if (U.edit)
        SetWindowPos(U.edit, HWND_TOP, gap, top, content_w, MAXI(0, bottom - top),
                     SWP_NOACTIVATE | (table_markdown ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    if (U.table_list)
        SetWindowPos(U.table_list, HWND_TOP, gap, top, content_w, MAXI(0, bottom - top),
                     SWP_NOACTIVATE | (table_preview ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    panel_table_reflow();
    if (U.list) {
        if (show_list && !bilingual) {
            SetWindowPos(U.list, HWND_TOP, gap, top, content_w, MAXI(0, bottom - top), SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else if (bilingual) {
            int col_gap = gap;
            int col_w = (content_w - col_gap) / 2;
            int label_h = px(20);
            if (U.source_list) {
                SetWindowPos(U.source_list, HWND_TOP, gap, top + label_h, col_w, MAXI(0, bottom - top - label_h), SWP_NOACTIVATE | SWP_SHOWWINDOW);
                SetWindowPos(U.list, HWND_TOP, gap + col_w + col_gap, top + label_h, col_w, MAXI(0, bottom - top - label_h), SWP_NOACTIVATE | SWP_SHOWWINDOW);
                if (U.source_label) SetWindowPos(U.source_label, HWND_TOP, gap, top, col_w, label_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
                if (U.translated_label) SetWindowPos(U.translated_label, HWND_TOP, gap + col_w + col_gap, top, col_w, label_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            }
        } else {
            ShowWindow(U.list, SW_HIDE);
        }
    }
    if (U.source_list && !bilingual)
        ShowWindow(U.source_list, SW_HIDE);
    if (U.source_label && !bilingual)
        ShowWindow(U.source_label, SW_HIDE);
    if (U.translated_label && !bilingual)
        ShowWindow(U.translated_label, SW_HIDE);
    if (U.row_edit && U.edit_list) {
        RECT item, list_rc;
        if (SendMessageW(U.edit_list, LB_GETITEMRECT, U.edit_index, (LPARAM)&item) != LB_ERR) {
            MapWindowPoints(U.edit_list, U.panel, (POINT *)&item, 2);
            GetClientRect(U.edit_list, &list_rc);
            SetWindowPos(U.row_edit, HWND_TOP, item.left + px(4), item.top,
                         MAXI(px(80), item.right - item.left - px(36)), item.bottom - item.top, SWP_NOACTIVATE);
        }
    }
    if (U.grip) {
        SetWindowPos(U.grip, HWND_TOP, rc.right - px(18), rc.bottom - px(18), px(16), px(16), SWP_NOACTIVATE);
        ShowWindow(U.grip, expanded ? SW_SHOWNA : SW_HIDE);
    }
    panel_update_copy();
    RECT bar = {0, footer_top, rc.right, rc.bottom};
    InvalidateRect(U.panel, NULL, FALSE);
    InvalidateRect(U.panel, &bar, FALSE);
}

static void panel_paint(HWND h)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc, header, footer;
    GetClientRect(h, &rc);
    header = rc;
    header.bottom = MINI(rc.bottom, px(32));
    footer = rc;
    footer.top = MAXI(0, rc.bottom - px(40));
    HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
    HBRUSH pale = CreateSolidBrush(RGB(248, 249, 251));
    HBRUSH border = CreateSolidBrush(RGB(229, 231, 235));
    FillRect(dc, &rc, white);
    FillRect(dc, &header, pale);
    FillRect(dc, &footer, pale);
    RECT rule = {0, header.bottom - 1, rc.right, header.bottom};
    FillRect(dc, &rule, border);
    rule.top = footer.top;
    rule.bottom = footer.top + 1;
    FillRect(dc, &rule, border);
    RECT frame = rc;
    FrameRect(dc, &frame, border);
    if (!U.collapsed) {
        const WCHAR *text = U.status;
        WCHAR summary[64];
        if (!text && U.edited)
            text = T(OCR_EDITED);
        if (!text) {
            wsprintfW(summary, T(OCR_SELECTED_COUNT), panel_selected_index() >= 0 ? 1 : 0);
            text = summary;
        }
        if (text) {
            HGDIOBJ old = SelectObject(dc, U.fold_font ? U.fold_font : U.font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, U.status ? RGB(150, 80, 20) : RGB(110, 116, 124));
            RECT r = {px(10), footer.top, MAXI(px(10), U.status_right), footer.bottom};
            DrawTextW(dc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, old);
        }
    }
    DeleteObject(white);
    DeleteObject(pale);
    DeleteObject(border);
    EndPaint(h, &ps);
}

static void job_drop(Wire *w)
{
    if (w && w->map)
        CloseHandle((HANDLE)(UINT_PTR)w->map);
    mem_free(w);
}

static void panel_hide(bool by_user)
{
    row_edit_finish(true);
    image_clear();
    job_drop(U.next_panel);
    U.next_panel = NULL;
    U.panel_generation++;
    KillTimer(U.hub, TIMER_SLOW);
    if (!U.panel || !IsWindowVisible(U.panel))
        return;
    ShowWindow(U.panel, SW_HIDE);
    if (IsWindow(U.owner))
        InvalidateRect(U.owner, NULL, FALSE);
    if (by_user && IsWindow(U.owner))
        SetForegroundWindow(U.owner); /* the keyboard back to the capture */
}

/* the whole text to the clipboard, and the capture is done. When the clipboard cannot be
 * had, the panel stays with its text for another try. */
static bool panel_list_get(HWND list, int item, Str *out)
{
    if (!list || item < 0 || !out)
        return false;
    int n = (int)SendMessageW(list, LB_GETTEXTLEN, item, 0);
    WCHAR *text = n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
    if (!text)
        return false;
    SendMessageW(list, LB_GETTEXT, item, (LPARAM)text);
    bool ok = str_append_checked(out, text, n);
    mem_free(text);
    return ok;
}

static void panel_copy_row(HWND list, int item)
{
    row_edit_finish(true);
    Str text = {0};
    if (!panel_list_get(list, item, &text) || !text.n) {
        str_free(&text);
        return;
    }
    if (clip_put_text(U.panel, text.p))
        panel_status(T(OCR_COPIED));
    else
        notice_show(T(COPY_FAILED), NULL, 3000);
    str_free(&text);
}

static void panel_copy(void)
{
    if (!U.copy || !IsWindowEnabled(U.copy))
        return;
    row_edit_finish(true);
    Str text = {0};
    if (U.as_table) {
        int n = U.edit ? GetWindowTextLengthW(U.edit) : 0;
        WCHAR *value = n > 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
        if (value) {
            GetWindowTextW(U.edit, value, n + 1);
            str_addn(&text, value, n);
            mem_free(value);
        }
    } else {
        HWND list = U.active_list && IsWindowVisible(U.active_list) ? U.active_list :
                    U.translated && U.show_bilingual ? U.source_list : U.list;
        int selected = list ? (int)SendMessageW(list, LB_GETCURSEL, 0, 0) : LB_ERR;
        if (selected >= 0)
            panel_list_get(list, selected, &text);
        else if (U.translated && U.plain.n)
            str_addn(&text, U.plain.p, U.plain.n);
        else
            str_addn(&text, U.plain.p, U.plain.n);
    }
    if (!text.n) {
        str_free(&text);
        return;
    }
    N.at.x = (U.at.left + U.at.right) / 2, N.at.y = (U.at.top + U.at.bottom) / 2;
    if (!clip_put_text(U.panel, text.p)) {
        notice_show(T(COPY_FAILED), NULL, 3000);
        str_free(&text);
        return;
    }
    panel_hide(false);
    if (U.daemon) {
        WCHAR token[17];
        panel_token_text(U.panel_token, token);
        WCHAR *argv[] = {L"_cancel", token};
        Str reply = {0};
        ipc_call(U.daemon, COUNTOF(argv), argv, &reply);
        str_free(&reply);
    }
    notice_show(T(OCR_COPIED), text.p, 1300);
    str_free(&text);
}

static void panel_draw_copy_icon(HDC dc, RECT r)
{
    int w = r.right - r.left, h = r.bottom - r.top;
    int old_mode = SetBkMode(dc, TRANSPARENT);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(DC_PEN));
    COLORREF old_pen_color = SetDCPenColor(dc, RGB(90, 98, 108));
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    Rectangle(dc, r.left + w / 3, r.top + h / 5, r.right - w / 5, r.bottom - h / 4);
    Rectangle(dc, r.left + w / 5, r.top + h / 3, r.right - w / 3, r.bottom - h / 6);
    SelectObject(dc, old_brush);
    SetDCPenColor(dc, old_pen_color);
    SelectObject(dc, old_pen);
    SetBkMode(dc, old_mode);
}

static void panel_draw_table_item(const DRAWITEMSTRUCT *d)
{
    bool selected = (d->itemState & ODS_SELECTED) != 0;
    HGDIOBJ old_brush = SelectObject(d->hDC, GetStockObject(DC_BRUSH));
    COLORREF old_brush_color = SetDCBrushColor(d->hDC, selected ? RGB(226, 239, 255) : RGB(255, 255, 255));
    FillRect(d->hDC, &d->rcItem, GetStockObject(DC_BRUSH));
    SetDCBrushColor(d->hDC, old_brush_color);
    SelectObject(d->hDC, old_brush);
    int n = (int)SendMessageW(d->hwndItem, LB_GETTEXTLEN, d->itemID, 0);
    WCHAR row_buffer[4096];
    WCHAR *row = n >= 0 && n < COUNTOF(row_buffer) ? row_buffer : n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
    if (row) {
        SendMessageW(d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM)row);
        HGDIOBJ old_font = SelectObject(d->hDC, U.font);
        int old_mode = SetBkMode(d->hDC, TRANSPARENT);
        COLORREF old_color = SetTextColor(d->hDC, RGB(32, 32, 32));
        HGDIOBJ old_pen = SelectObject(d->hDC, GetStockObject(DC_PEN));
        COLORREF old_pen_color = SetDCPenColor(d->hDC, RGB(224, 228, 233));
        int x = d->rcItem.left;
        const WCHAR *p = row, *end = row + n;
        for (int c = 0; c < U.table_col_count; c++) {
            const WCHAR *q = p;
            while (q < end && *q != L'\t')
                q++;
            RECT cell = {x + px(7), d->rcItem.top + px(4), x + U.table_col_width[c] - px(7), d->rcItem.bottom - px(4)};
            DrawTextW(d->hDC, p, (int)(q - p), &cell,
                      DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
            x += U.table_col_width[c];
            if (c + 1 < U.table_col_count) {
                MoveToEx(d->hDC, x, d->rcItem.top, NULL);
                LineTo(d->hDC, x, d->rcItem.bottom);
            }
            p = q < end ? q + 1 : end;
        }
        MoveToEx(d->hDC, d->rcItem.left, d->rcItem.bottom - 1, NULL);
        LineTo(d->hDC, d->rcItem.right, d->rcItem.bottom - 1);
        SetDCPenColor(d->hDC, old_pen_color);
        SelectObject(d->hDC, old_pen);
        SetTextColor(d->hDC, old_color);
        SetBkMode(d->hDC, old_mode);
        SelectObject(d->hDC, old_font);
        if (row != row_buffer)
            mem_free(row);
    }
    if (d->itemState & ODS_FOCUS)
        DrawFocusRect(d->hDC, &d->rcItem);
}

static void panel_list_invalidate_item(HWND list, int item)
{
    RECT rc;
    if (list && item >= 0 && SendMessageW(list, LB_GETITEMRECT, item, (LPARAM)&rc) != LB_ERR)
        InvalidateRect(list, &rc, FALSE);
}

static void panel_draw_item(const DRAWITEMSTRUCT *d)
{
    if (d->itemID == (UINT)-1) {
        FillRect(d->hDC, &d->rcItem, U.white);
        return;
    }
    if (d->hwndItem == U.table_list) {
        panel_draw_table_item(d);
        return;
    }
    int old_mode = SetBkMode(d->hDC, TRANSPARENT);
    COLORREF old_color = SetTextColor(d->hDC, RGB(32, 32, 32));
    bool selected = (d->itemState & ODS_SELECTED) != 0;
    bool hover = U.hover_list == d->hwndItem && U.hover_item == (int)d->itemID;
    COLORREF fill = selected ? RGB(226, 239, 255) : hover ? RGB(244, 246, 249) : RGB(255, 255, 255);
    HGDIOBJ old_brush = SelectObject(d->hDC, GetStockObject(DC_BRUSH));
    COLORREF old_brush_color = SetDCBrushColor(d->hDC, fill);
    FillRect(d->hDC, &d->rcItem, GetStockObject(DC_BRUSH));
    RECT text = d->rcItem;
    int score = (int)d->itemData - 1;
    if (score >= 0 && score < 70) {
        RECT dot = {text.left + px(7), text.top + (text.bottom - text.top - px(7)) / 2,
                    text.left + px(14), text.top + (text.bottom - text.top + px(7)) / 2};
        SetDCBrushColor(d->hDC, RGB(231, 176, 42));
        Ellipse(d->hDC, dot.left, dot.top, dot.right, dot.bottom);
        SetDCBrushColor(d->hDC, fill);
        text.left += px(20);
    } else {
        text.left += px(8);
    }
    if (hover) {
        RECT action = {d->rcItem.right - px(32), d->rcItem.top + px(2), d->rcItem.right - px(3), d->rcItem.bottom - px(2)};
        SetDCBrushColor(d->hDC, RGB(232, 236, 242));
        FillRect(d->hDC, &action, GetStockObject(DC_BRUSH));
        SetDCBrushColor(d->hDC, fill);
        panel_draw_copy_icon(d->hDC, action);
        text.right = action.left - px(3);
    }
    int n = (int)SendMessageW(d->hwndItem, LB_GETTEXTLEN, d->itemID, 0);
    WCHAR label_buffer[4096];
    WCHAR *label = n >= 0 && n < COUNTOF(label_buffer) ? label_buffer : n >= 0 ? mem_alloc(((size_t)n + 1) * sizeof(WCHAR)) : NULL;
    if (label) {
        SendMessageW(d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM)label);
        HGDIOBJ old = SelectObject(d->hDC, U.font);
        DrawTextW(d->hDC, label, n, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(d->hDC, old);
        if (label != label_buffer)
            mem_free(label);
    }
    if (d->itemState & ODS_FOCUS)
        DrawFocusRect(d->hDC, &d->rcItem);
    SetDCBrushColor(d->hDC, old_brush_color);
    SelectObject(d->hDC, old_brush);
    SetTextColor(d->hDC, old_color);
    SetBkMode(d->hDC, old_mode);
}

static void panel_draw_button(const DRAWITEMSTRUCT *d)
{
    RECT r = d->rcItem;
    bool disabled = (d->itemState & ODS_DISABLED) != 0;
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool capsule = d->hwndItem == U.fold && U.collapsed;
    bool hover = (d->itemState & ODS_HOTLIGHT) != 0 || (capsule && U.fold_hover);
    bool primary = d->hwndItem == U.copy;
    bool checked = (d->hwndItem == U.table && U.as_table) || (d->hwndItem == U.mark && U.as_md);
    COLORREF fill = primary ? (disabled ? RGB(190, 196, 203) : pressed ? RGB(0, 91, 166) : RGB(0, 120, 212)) :
                    capsule ? (pressed ? RGB(235, 241, 248) : hover ? RGB(245, 247, 250) : RGB(255, 255, 255)) :
                    checked ? RGB(226, 239, 255) : pressed ? RGB(235, 241, 248) : hover ? RGB(245, 247, 250) : RGB(255, 255, 255);
    COLORREF edge = primary ? fill : checked ? RGB(0, 120, 212) : RGB(209, 213, 219);
    COLORREF ink = disabled ? RGB(130, 136, 144) : primary ? RGB(255, 255, 255) : checked ? RGB(0, 85, 160) : RGB(32, 32, 32);
    HBRUSH background = CreateSolidBrush(fill), border = CreateSolidBrush(edge);
    FillRect(d->hDC, &r, background);
    FrameRect(d->hDC, &r, border);
    DeleteObject(background);
    DeleteObject(border);
    if ((d->itemState & ODS_FOCUS) && !primary && !checked && !capsule) {
        RECT focus = d->rcItem;
        InflateRect(&focus, -px(3), -px(3));
        HBRUSH focus_edge = CreateSolidBrush(RGB(0, 120, 212));
        FrameRect(d->hDC, &focus, focus_edge);
        DeleteObject(focus_edge);
    }
    WCHAR label[64];
    GetWindowTextW(d->hwndItem, label, COUNTOF(label));
    InflateRect(&r, -px(5), -px(2));
    int old_mode = SetBkMode(d->hDC, TRANSPARENT);
    COLORREF old_color = SetTextColor(d->hDC, ink);
    HGDIOBJ old_font = SelectObject(d->hDC, d->hwndItem == U.fold ? U.fold_font : U.font);
    DrawTextW(d->hDC, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(d->hDC, old_font);
    SetTextColor(d->hDC, old_color);
    SetBkMode(d->hDC, old_mode);
}

static LRESULT CALLBACK panel_grip_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_SETCURSOR) {
        SetCursor(LoadCursorW(NULL, IDC_SIZENWSE));
        return TRUE;
    }
    if (msg == WM_LBUTTONDOWN) {
        GetWindowRect(U.panel, &U.resize_rect);
        GetCursorPos(&U.resize_start);
        U.resizing = true;
        SetCapture(h);
        return 0;
    }
    if (msg == WM_MOUSEMOVE && U.resizing && GetCapture() == h) {
        POINT p;
        if (GetCursorPos(&p)) {
            MONITORINFO mi = {sizeof mi};
            GetMonitorInfoW(MonitorFromWindow(U.panel, MONITOR_DEFAULTTONEAREST), &mi);
            int max_w = MAXI(px(180), mi.rcMonitor.right - U.resize_rect.left - px(8));
            int min_w = MINI(MAXI(px(300), panel_footer_min_width()), max_w);
            int max_h = MAXI(px(180), mi.rcMonitor.bottom - U.resize_rect.top - px(8));
            int w = CLAMPI(U.resize_rect.right - U.resize_rect.left + p.x - U.resize_start.x, min_w, max_w);
            int hgt = CLAMPI(U.resize_rect.bottom - U.resize_rect.top + p.y - U.resize_start.y, px(180), max_h);
            SetWindowPos(U.panel, NULL, U.resize_rect.left, U.resize_rect.top, w, hgt, SWP_NOACTIVATE | SWP_NOZORDER);
        }
        return 0;
    }
    if (msg == WM_LBUTTONUP && U.resizing) {
        U.resizing = false;
        ReleaseCapture();
        RECT r;
        GetWindowRect(U.panel, &r);
        U.pw = r.right - r.left;
        U.ph = r.bottom - r.top;
        U.user_sized = true;
        panel_layout();
        if (IsWindow(U.owner))
            InvalidateRect(U.owner, NULL, FALSE);
        return 0;
    }
    return U.grip_original ? CallWindowProcW(U.grip_original, h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK panel_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *)lp;
        if (measure->CtlID == ID_TABLE_LIST) {
            measure->itemHeight = px(29);
            return TRUE;
        }
        return FALSE;
    }
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *d = (const DRAWITEMSTRUCT *)lp;
        if (d->CtlID == ID_LIST || d->CtlID == ID_SOURCE_LIST || d->CtlID == ID_TABLE_LIST)
            panel_draw_item(d);
        else if (d->hwndItem == U.fold || d->hwndItem == U.close || d->hwndItem == U.view ||
                 d->hwndItem == U.copy || d->hwndItem == U.table || d->hwndItem == U.mark || d->hwndItem == U.translate)
            panel_draw_button(d);
        else
            return FALSE;
        return TRUE;
    }
    case WM_PAINT: panel_paint(h); return 0;
    case WM_SIZE: panel_layout(); return 0;
    case WM_TIMER:
        if (wp == TIMER_ROW_TIP) {
            KillTimer(h, TIMER_ROW_TIP);
            panel_tooltip_show(U.hover_list, U.hover_item);
            return 0;
        }
        break;
    case WM_APP_ROW_COPY:
        panel_copy_row((HWND)lp, (int)wp);
        return 0;
    case WM_APP_ROW_EDIT:
        panel_row_edit_begin((HWND)lp, (int)wp);
        return 0;
    case WM_APP_ROW_COMMIT:
        if (U.row_edit == (HWND)lp)
            row_edit_finish(true);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !U.collapsed) {
            row_edit_finish(true);
            panel_set_collapsed(true);
        }
        break;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)wp, RGB(255, 255, 255));
        return (LRESULT)U.white;
    case WM_NCHITTEST: {
        POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
        RECT rc;
        ScreenToClient(h, &p);
        GetClientRect(h, &rc);
        return !U.collapsed && p.y < px(32) && p.x < rc.right - px(58) ? HTCAPTION : HTCLIENT;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_COPY) {
            panel_copy();
        } else if (LOWORD(wp) == ID_PANEL_TOGGLE) {
            panel_set_collapsed(!U.collapsed);
        } else if (LOWORD(wp) == ID_PANEL_CLOSE) {
            panel_hide(true);
        } else if (LOWORD(wp) == ID_VIEW) {
            row_edit_finish(true);
            U.show_bilingual = !U.show_bilingual;
            U.active_list = U.show_bilingual ? U.source_list : U.list;
            panel_layout();
        } else if ((LOWORD(wp) == ID_LIST || LOWORD(wp) == ID_SOURCE_LIST) && HIWORD(wp) == LBN_SELCHANGE) {
            U.active_list = (HWND)lp;
            panel_update_copy();
            InvalidateRect(U.panel, NULL, FALSE);
        } else if (LOWORD(wp) == ID_EDIT && HIWORD(wp) == EN_CHANGE) {
            U.edited = true;
            panel_status(NULL);
        } else if (LOWORD(wp) == ID_TRANSLATE) {
            panel_translate();
        } else if (LOWORD(wp) == ID_TABLE || LOWORD(wp) == ID_MD) {
            if (LOWORD(wp) == ID_TABLE)
                U.as_table = !U.as_table;
            else
                U.as_md = !U.as_md;
            U.show_mark = U.as_table;
            if (U.as_table && U.as_md)
                md_build();
            panel_layout();
            edit_make();
            InvalidateRect(U.table, NULL, TRUE);
            InvalidateRect(U.mark, NULL, TRUE);
        } else if (LOWORD(wp) == IDCANCEL) {
            panel_hide(true);
        }
        return 0;
    case WM_CLOSE:
        panel_hide(true);
        return 0;
    case WM_DESTROY: /* the capture window took it along */
        panel_tooltip_hide();
        if (U.tip) DestroyWindow(U.tip);
        U.tip = NULL;
        U.panel = U.edit = U.copy = U.table = U.mark = U.translate = U.fold = NULL;
        U.title = U.source_label = U.translated_label = U.close = U.view = NULL;
        U.list = U.source_list = U.table_list = U.row_edit = U.grip = NULL;
        U.active_list = U.hover_list = U.edit_list = NULL;
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

/* The right-side window's anchor, not the capture's largest intersection, owns its DPI. */
static HMONITOR panel_monitor(const RECT *sel)
{
    POINT anchor = {sel->right + 1, (int)(((int64_t)sel->top + sel->bottom) / 2)};
    HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    for (int i = 0; i < 3; i++) {
        anchor.x = sel->right + (int)(8.0f * dpi_scale_of(mon) + 0.5f);
        HMONITOR next = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
        if (next == mon)
            break;
        mon = next;
    }
    return mon;
}

/* Keep the capsule and expanded card on the screenshot's right side. */
static void panel_move(void)
{
    const RECT *sel = &U.at;
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(panel_monitor(sel), &mi);
    const RECT *mon = &mi.rcWork;
    int gap = px(8);
    int sel_w = sel->right - sel->left, sel_h = sel->bottom - sel->top;
    int monitor_w = mon->right - mon->left, monitor_h = mon->bottom - mon->top;
    int pw, ph, x = 0, y = 0;
    if (U.collapsed) {
        pw = px(110);
        ph = px(28);
    } else {
        int actions = panel_footer_min_width();
        int preferred = U.as_table ? MAXI(MAXI(U.pw, px(340)), actions) :
                        U.translated ? MAXI(px(560), actions) : MAXI(CLAMPI(sel_w / 2, px(320), px(380)), actions);
        pw = U.pw > 0 ? MAXI(U.pw, actions) : preferred;
        pw = MINI(pw, MAXI(px(220), monitor_w - 2 * gap));
        ph = U.ph > 0 ? U.ph : CLAMPI(sel_h * 65 / 100, px(180), px(540));
        ph = MINI(ph, MAXI(px(160), monitor_h - 2 * gap));
    }
    x = sel->right + gap;
    y = CLAMPI(sel->top, mon->top + gap, MAXI(mon->top + gap, mon->bottom - gap - ph));
    if (U.collapsed)
        U.button_at = (RECT){x, y, x + pw, y + ph};
    U.moving = true;
    SetWindowPos(U.panel, HWND_TOP, x, y, pw, ph, SWP_NOACTIVATE | (U.button_hidden ? 0 : SWP_SHOWWINDOW));
    U.moving = false;
    panel_layout();
}

static void panel_drag(bool hide)
{
    if (hide) {
        U.fold_hover = U.fold_tracking = false;
        if (U.collapsed && U.panel && IsWindowVisible(U.panel)) {
            U.button_hidden = true;
            ShowWindow(U.panel, SW_HIDE);
        }
    } else if (U.button_hidden) {
        U.button_hidden = false;
        panel_move();
    }
}

static void panel_set_collapsed(bool collapsed)
{
    if (U.collapsed == collapsed)
        return;
    row_edit_finish(true);
    U.collapsed = collapsed;
    panel_caption(false, -1);
    if (U.panel && IsWindowVisible(U.panel))
        panel_move();
    else
        panel_layout();
    if (IsWindow(U.owner))
        InvalidateRect(U.owner, NULL, FALSE);
}

static void panel_place(const Wire *w)
{
    row_edit_finish(true);
    image_clear();
    RECT sel = w->at;
    float s = dpi_scale_of(panel_monitor(&sel));
    HWND owner = (HWND)(UINT_PTR)w->owner;
    if (U.panel && (U.owner != owner || s != U.s)) {
        DestroyWindow(U.panel); /* another capture window or another scaling: begin again */
        U.panel = U.edit = NULL;
    }
    U.owner = owner, U.at = sel;
    U.daemon = (HWND)(UINT_PTR)w->daemon;
    U.collapsed = true;
    U.button_hidden = U.image_tracking = U.fold_tracking = U.fold_hover = false;
    U.list_tracking = false;
    U.edited = U.show_bilingual = U.user_sized = false;
    U.as_table = false;
    U.pw = U.ph = 0;
    U.hover_item = U.edit_index = -1;
    U.active_list = U.hover_list = U.edit_list = NULL;
    U.line_count = U.low_confidence_lines = U.confidence = 0;
    U.result_ready = U.has_confidence = false;
    U.show_copy = true, U.show_table = U.show_mark = U.show_translate = false;
    U.status = NULL;
    U.panel_token = w->panel_token;
    if (!U.panel) {
        WNDCLASSW wc = {0};
        wc.style = CS_DROPSHADOW;
        wc.lpfnWndProc = panel_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = PANEL_CLASS;
        RegisterClassW(&wc);
        U.s = s;
        if (U.font)
            DeleteObject(U.font);
        if (U.fold_font)
            DeleteObject(U.fold_font);
        U.font = ui_font(s, 14.f);
        U.fold_font = ui_font(s, 11.f);
        if (!U.white)
            U.white = CreateSolidBrush(RGB(255, 255, 255));
        U.panel = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_CONTROLPARENT | WS_EX_WINDOWEDGE, PANEL_CLASS, L"SnapRail",
                                  WS_POPUP | WS_CLIPCHILDREN, 0, 0, 0, 0, owner, NULL, wc.hInstance, NULL);
        if (!U.panel)
            return;
        int round = 2; /* DWMWCP_ROUND, Windows 11; ignored before */
        DwmSetWindowAttribute(U.panel, 33, &round, sizeof round);
        U.fold = CreateWindowExW(0, L"BUTTON", T(OCR_WORKING), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                 (HMENU)(INT_PTR)ID_PANEL_TOGGLE, wc.hInstance, NULL);
        U.fold_original = (WNDPROC)SetWindowLongPtrW(U.fold, GWLP_WNDPROC, (LONG_PTR)fold_button_proc);
        SendMessageW(U.fold, WM_SETFONT, (WPARAM)U.fold_font, TRUE);
        U.title = CreateWindowExW(0, L"STATIC", T(OCR_RESULT_TITLE), WS_CHILD | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 0, 0, 0, 0, U.panel,
                                  NULL, wc.hInstance, NULL);
        U.close = CreateWindowExW(0, L"BUTTON", L"×", WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                  (HMENU)(INT_PTR)ID_PANEL_CLOSE, wc.hInstance, NULL);
        U.view = CreateWindowExW(0, L"BUTTON", T(OCR_BILINGUAL), WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                 (HMENU)(INT_PTR)ID_VIEW, wc.hInstance, NULL);
        U.copy = CreateWindowExW(0, L"BUTTON", T(OCR_COPY_ALL), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                 (HMENU)(INT_PTR)ID_COPY, wc.hInstance, NULL);
        U.table = CreateWindowExW(0, L"BUTTON", T(OCR_TABLE), WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                  (HMENU)(INT_PTR)ID_TABLE, wc.hInstance, NULL);
        U.mark = CreateWindowExW(0, L"BUTTON", L"Markdown", WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                 (HMENU)(INT_PTR)ID_MD, wc.hInstance, NULL);
        U.translate = CreateWindowExW(0, L"BUTTON", T(OCR_TRANSLATE), WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, U.panel,
                                      (HMENU)(INT_PTR)ID_TRANSLATE, wc.hInstance, NULL);
        U.source_label = CreateWindowExW(0, L"STATIC", T(OCR_ORIGINAL), WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 0, 0, 0, 0, U.panel,
                                         NULL, wc.hInstance, NULL);
        U.translated_label = CreateWindowExW(0, L"STATIC", T(OCR_TRANSLATION_LABEL), WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 0, 0, 0, 0, U.panel,
                                             NULL, wc.hInstance, NULL);
        DWORD list_style = WS_CHILD | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_OWNERDRAWFIXED;
        U.list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL, list_style, 0, 0, 0, 0, U.panel,
                                 (HMENU)(INT_PTR)ID_LIST, wc.hInstance, NULL);
        U.source_list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL, list_style, 0, 0, 0, 0, U.panel,
                                        (HMENU)(INT_PTR)ID_SOURCE_LIST, wc.hInstance, NULL);
        DWORD table_style = (list_style & ~LBS_OWNERDRAWFIXED) | LBS_OWNERDRAWVARIABLE | WS_HSCROLL;
        U.table_list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL, table_style, 0, 0, 0, 0, U.panel,
                                       (HMENU)(INT_PTR)ID_TABLE_LIST, wc.hInstance, NULL);
        U.grip = CreateWindowExW(0, L"STATIC", L"◢", WS_CHILD | WS_TABSTOP | SS_NOTIFY | SS_CENTER, 0, 0, 0, 0, U.panel,
                                 NULL, wc.hInstance, NULL);
        if (U.grip)
            U.grip_original = (WNDPROC)SetWindowLongPtrW(U.grip, GWLP_WNDPROC, (LONG_PTR)panel_grip_proc);
        if (U.list)
            U.list_original = (WNDPROC)SetWindowLongPtrW(U.list, GWLP_WNDPROC, (LONG_PTR)panel_list_proc);
        if (U.source_list)
            U.source_list_original = (WNDPROC)SetWindowLongPtrW(U.source_list, GWLP_WNDPROC, (LONG_PTR)panel_list_proc);
        U.tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, U.panel, NULL, wc.hInstance, NULL);
        if (U.tip) {
            TTTOOLINFOW tool = {sizeof tool, TTF_TRACK, U.panel, 1};
            tool.lpszText = L"";
            SendMessageW(U.tip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
            SendMessageW(U.tip, TTM_SETMAXTIPWIDTH, 0, px(420));
        }
        SendMessageW(U.fold, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.copy, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.table, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.mark, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.translate, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.title, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.close, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.view, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.source_label, WM_SETFONT, (WPARAM)U.fold_font, 0);
        SendMessageW(U.translated_label, WM_SETFONT, (WPARAM)U.fold_font, 0);
        SendMessageW(U.list, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.source_list, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.table_list, WM_SETFONT, (WPARAM)U.font, 0);
        SendMessageW(U.grip, WM_SETFONT, (WPARAM)U.fold_font, 0);
        SendMessageW(U.list, LB_SETITEMHEIGHT, 0, px(29));
        SendMessageW(U.source_list, LB_SETITEMHEIGHT, 0, px(29));
        SendMessageW(U.table_list, LB_SETITEMHEIGHT, 0, px(29));
        U.plain.n = U.tab.n = 0;
        U.as_table = false;
        U.status = NULL;
        ShowWindow(U.translate, SW_HIDE);
        ShowWindow(U.view, SW_HIDE);
        ShowWindow(U.close, SW_HIDE);
        ShowWindow(U.title, SW_HIDE);
        ShowWindow(U.list, SW_HIDE);
        ShowWindow(U.source_list, SW_HIDE);
        ShowWindow(U.table_list, SW_HIDE);
        ShowWindow(U.source_label, SW_HIDE);
        ShowWindow(U.translated_label, SW_HIDE);
        ShowWindow(U.grip, SW_HIDE);
    }
    if (!IsWindowVisible(U.panel))
        U.pw = 0;
    panel_caption(false, -1);
    panel_move();
    if (IsWindow(U.owner))
        InvalidateRect(U.owner, NULL, FALSE);
    str_free(&U.plain);
    str_free(&U.tab);
    str_free(&U.md);
    str_free(&U.original);
    U.translated = false;
    ShowWindow(U.table, SW_HIDE);
    ShowWindow(U.mark, SW_HIDE);
    ShowWindow(U.translate, SW_HIDE);
    panel_layout();
    edit_make();
    EnableWindow(U.edit, FALSE);
    EnableWindow(U.copy, FALSE);
    EnableWindow(U.table, FALSE);
    EnableWindow(U.mark, FALSE);
    EnableWindow(U.translate, FALSE);
    panel_status(T(OCR_WORKING));
    InvalidateRect(U.panel, NULL, FALSE);
    UpdateWindow(U.panel);
}

static void panel_fit_table(void)
{
    if (U.user_sized) {
        panel_layout();
        return;
    }
    int want = U.as_table ? MAXI(MINI(U.table_preferred_px + px(10) + GetSystemMetrics(SM_CXVSCROLL) + px(12), px(680)),
                                 panel_footer_min_width()) : 0;
    if (want != U.pw) {
        U.pw = want;
        if (U.as_table)
            panel_move();
    }
    if (!U.as_table) {
        if (U.ph) {
            U.ph = 0;
            panel_move();
        }
        return;
    }
    int content_height = 0;
    int count = (int)SendMessageW(U.table_list, LB_GETCOUNT, 0, 0);
    int content_limit = px(540) - px(88);
    for (int i = 0; i < count && content_height < content_limit; i++) {
        int row_height = (int)SendMessageW(U.table_list, LB_GETITEMHEIGHT, i, 0);
        if (row_height > 0)
            content_height = MINI(content_limit, content_height + row_height);
    }
    int height = CLAMPI(px(88) + content_height, px(180), px(540));
    height = MINI(height, MAXI(px(180), U.at.bottom - U.at.top));
    if (height != U.ph) {
        U.ph = height;
        panel_move();
    }
}

static void panel_fill(Result *r)
{
    U.line_count = 0;
    U.low_confidence_lines = 0;
    U.confidence = 0;
    if (r->good) {
        float score = 0;
        for (int i = 0; i < r->image_text.n; ++i) {
            const OcrLine *line = &r->image_text.line[i];
            if (line->len <= 0)
                continue;
            score += line->score;
            U.line_count++;
            if (line->score < 0.70f)
                U.low_confidence_lines++;
        }
        if (U.line_count)
            U.confidence = (int)(score * 100.0f / U.line_count + 0.5f);
    }
    U.has_confidence = U.line_count > 0;
    U.result_ready = true;
    panel_caption(false, -1);
    str_free(&U.plain);
    str_free(&U.tab);
    str_free(&U.original);
    U.plain = r->plain, U.tab = r->tab;
    memset(&r->plain, 0, sizeof r->plain);
    memset(&r->tab, 0, sizeof r->tab);
    U.translated = false;
    SetWindowTextW(U.translate, T(OCR_TRANSLATE));
    U.as_table = r->table;
    U.show_copy = true;
    U.show_table = r->table;
    U.show_mark = r->table;
    U.show_translate = r->good && U.plain.n && translate_installed();
    if (r->table && U.as_md)
        md_build();
    edit_make();
    panel_table_load();
    EnableWindow(U.edit, TRUE);
    if (!r->good)
        SetWindowTextW(U.edit, r->why); /* the reason, whole: the line at the bottom has no room for it */
    panel_fit_table();
    panel_layout();
    EnableWindow(U.copy, U.plain.n > 0);
    EnableWindow(U.table, r->table);
    EnableWindow(U.mark, r->table);
    EnableWindow(U.translate, !U.translate_running && U.show_translate && U.plain.n > 0);
    panel_status(!r->good ? T(OCR_FAILED) : U.plain.n ? NULL : T(OCR_NONE));
    InvalidateRect(U.panel, NULL, FALSE);
}

/* A Han-dominant OCR result is already in the target language. ASCII letters
 * keep a short Chinese name inside an English sentence from suppressing translation. */
static bool text_is_mostly_han_n(const WCHAR *text, int n)
{
    if (!text || n <= 0)
        return false;
    unsigned int han = 0, latin = 0;
    for (int i = 0; i < n; i++) {
        unsigned int c = (unsigned short)text[i];
        if (c >= 0xd800 && c <= 0xdbff && i + 1 < n &&
            (unsigned short)text[i + 1] >= 0xdc00 && (unsigned short)text[i + 1] <= 0xdfff) {
            c = 0x10000 + ((c - 0xd800) << 10) + (unsigned short)text[++i] - 0xdc00;
        }
        if ((c >= 0x3400 && c <= 0x4dbf) || (c >= 0x4e00 && c <= 0x9fff) ||
            (c >= 0xf900 && c <= 0xfaff) || (c >= 0x20000 && c <= 0x323af))
            han++;
        else if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'))
            latin++;
    }
    return han && han >= latin;
}

static bool text_is_mostly_han(const WCHAR *text)
{
    return text && text_is_mostly_han_n(text, lstrlenW(text));
}

static bool table_append(Str *out, const WCHAR *text, int n)
{
    int before = out->n;
    str_addn(out, text, n);
    return out->n == before + n;
}

static bool table_append_cell(Str *out, const WCHAR *text, int n)
{
    bool space = false;
    for (int i = 0; i < n; i++) {
        if (text[i] == L'\t' || text[i] == L'\r' || text[i] == L'\n') {
            if (!space && !table_append(out, L" ", 1))
                return false;
            space = true;
        } else {
            if (!table_append(out, text + i, 1))
                return false;
            space = false;
        }
    }
    return true;
}

static bool table_header_cell(const WCHAR *source, size_t column, const WCHAR **text, int *length)
{
    const WCHAR *p = source;
    for (size_t i = 0;; i++) {
        const WCHAR *cell = p;
        while (*p && *p != L'\t' && *p != L'\r' && *p != L'\n')
            p++;
        if (i == column) {
            *text = cell;
            *length = (int)(p - cell);
            return true;
        }
        if (*p != L'\t')
            return false;
        p++;
    }
}

static bool table_context_prompt(Str *prompt, const WCHAR *source, bool first_row, size_t column,
                                 const WCHAR *cell, int n)
{
    if (first_row) {
        if (!table_append(prompt, L"Column header: ", 15))
            return false;
    } else {
        const WCHAR *header = NULL;
        int header_n = 0;
        if (table_header_cell(source, column, &header, &header_n) && header_n > 0 &&
            !text_is_mostly_han_n(header, header_n)) {
            for (int i = 0; i < header_n; i++) {
                WCHAR c = header[i] == L':' || header[i] == L'\uFF1A' ? L' ' : header[i];
                if (!table_append(prompt, &c, 1))
                    return false;
            }
            if (!table_append(prompt, L": ", 2))
                return false;
        } else if (!table_append(prompt, L"Column value: ", 14)) {
            return false;
        }
    }
    return table_append(prompt, cell, n);
}

static bool table_translation_value(const Str *result, const WCHAR **text, int *length)
{
    int separator = 0;
    while (separator < result->n && result->p[separator] != L':' &&
           result->p[separator] != L'\uFF1A')
        separator++;
    if (separator == result->n)
        return false;
    int begin = separator + 1;
    while (begin < result->n && (result->p[begin] == L' ' || result->p[begin] == L'\t'))
        begin++;
    int end = result->n;
    while (end > begin && (result->p[end - 1] == L' ' || result->p[end - 1] == L'\t'))
        end--;
    if (begin == end)
        return false;
    *text = result->p + begin;
    *length = end - begin;
    return true;
}

static bool translate_table_text(const WCHAR *source, Str *translated, bool *changed)
{
    if (!source || !translated || !changed)
        return false;
    *changed = false;
    const WCHAR *p = source;
    size_t column = 0;
    bool first_row = true;
    while (*p) {
        const WCHAR *cell = p;
        while (*p && *p != L'\t' && *p != L'\r' && *p != L'\n')
            p++;
        int n = (int)(p - cell);
        if (n) {
            WCHAR *text = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
            if (!text)
                goto failed;
            memcpy(text, cell, (size_t)n * sizeof(WCHAR));
            text[n] = 0;
            if (text_is_mostly_han(text)) {
                mem_free(text);
                if (!table_append(translated, cell, n))
                    goto failed;
            } else {
                Str prompt = {0};
                Str result = {0};
                bool good = table_context_prompt(&prompt, source, first_row, column, cell, n) &&
                            translate_text(prompt.p, &result);
                str_free(&prompt);
                mem_free(text);
                if (!good) {
                    str_free(&result);
                    goto failed;
                }
                const WCHAR *value = NULL;
                int value_n = 0;
                if (table_translation_value(&result, &value, &value_n)) {
                    if (!table_append_cell(translated, value, value_n)) {
                        str_free(&result);
                        goto failed;
                    }
                    *changed = true;
                } else if (!table_append(translated, cell, n)) {
                    str_free(&result);
                    goto failed;
                }
                str_free(&result);
            }
        }
        if (*p == L'\t') {
            if (!table_append(translated, p++, 1))
                goto failed;
            column++;
        } else if (*p == L'\r') {
            if (!table_append(translated, p++, 1))
                goto failed;
            if (*p == L'\n' && !table_append(translated, p++, 1))
                goto failed;
            first_row = false;
            column = 0;
        } else if (*p == L'\n') {
            if (!table_append(translated, p++, 1))
                goto failed;
            first_row = false;
            column = 0;
        }
    }
    if (!*changed)
        goto failed;
    return translated->n > 0;

failed:
    str_free(translated);
    return false;
}



static void panel_translate(void)
{
    if (U.translate_running || U.running || U.next_panel || U.next_copy || !U.panel || !IsWindowVisible(U.panel))
        return;
    row_edit_finish(true);
    if (U.translated && U.as_table) {
        Str t = U.tab;
        U.tab = U.original;
        U.original = t;
                if (U.as_md)
                    md_build();
                U.translated = false;
                SetWindowTextW(U.translate, T(OCR_TRANSLATE));
                edit_make();
                panel_table_load();
                panel_fit_table();
        EnableWindow(U.table, TRUE);
        EnableWindow(U.mark, TRUE);
        EnableWindow(U.copy, U.plain.n > 0);
        EnableWindow(U.translate, U.plain.n > 0);
        panel_status(NULL);
        InvalidateRect(U.panel, NULL, FALSE);
        return;
    }
    bool table = U.as_table;
    const WCHAR *text = U.translated ? U.original.p : U.plain.p;
    int n = table && !U.as_md ? GetWindowTextLengthW(U.edit) : table ? U.tab.n : U.translated ? lstrlenW(text) : U.plain.n;
    if (n <= 0)
        return;
    if (n >= TRANSLATE_INPUT_CAP) {
        panel_status(T(TRANSLATE_FAILED));
        return;
    }
    WCHAR *source = mem_alloc(((size_t)n + 1) * sizeof(WCHAR));
    if (!source) {
        panel_status(T(TRANSLATE_FAILED));
        return;
    }
    if (table && U.as_md)
        memcpy(source, U.tab.p, ((size_t)n + 1) * sizeof(WCHAR));
    else if (table)
        GetWindowTextW(U.edit, source, n + 1);
    else
        memcpy(source, text, ((size_t)n + 1) * sizeof(WCHAR));
    if (!table && text_is_mostly_han(source)) {
        mem_free(source);
        panel_status(T(TRANSLATE_ALREADY_CHINESE));
        return;
    }
    TranslateJob *job = mem_alloc(sizeof *job);
    if (!job) {
        mem_free(source);
        panel_status(T(TRANSLATE_FAILED));
        return;
    }
    memset(job, 0, sizeof *job);
    job->hub = U.hub;
    job->source = source;
    job->table = table;
    job->generation = U.panel_generation;
    U.translate_running = true;
    if (table)
        EnableWindow(U.edit, FALSE);
    else {
        EnableWindow(U.list, FALSE);
        EnableWindow(U.source_list, FALSE);
    }
    EnableWindow(U.translate, FALSE);
    if (table) {
        EnableWindow(U.table, FALSE);
        EnableWindow(U.mark, FALSE);
    }
    panel_status(T(TRANSLATE_WORKING));
    HANDLE th = CreateThread(NULL, 0, translate_thread, job, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        U.translate_running = false;
        if (table)
            EnableWindow(U.edit, TRUE);
        else {
            EnableWindow(U.list, TRUE);
            EnableWindow(U.source_list, TRUE);
        }
        EnableWindow(U.translate, TRUE);
        if (table) {
            EnableWindow(U.table, TRUE);
            EnableWindow(U.mark, TRUE);
        }
        panel_status(T(TRANSLATE_FAILED));
        mem_free(job->source);
        str_free(&job->translated);
        mem_free(job);
    }
    InvalidateRect(U.panel, NULL, FALSE);
}

static void translate_done(TranslateJob *job)
{
    U.translate_running = false;
    if (job->generation == U.panel_generation && U.panel && IsWindowVisible(U.panel)) {
        if (job->table)
            EnableWindow(U.edit, TRUE);
        else {
            EnableWindow(U.list, TRUE);
            EnableWindow(U.source_list, TRUE);
        }
        if (job->table) {
            EnableWindow(U.table, TRUE);
            EnableWindow(U.mark, TRUE);
        }
        if (job->good && job->translated.n && job->changed) {
            str_free(&U.original);
            if (job->table) {
                U.original.p = job->source;
                U.original.n = lstrlenW(job->source);
                U.original.cap = U.original.n + 1;
                job->source = NULL;
                str_free(&U.tab);
                U.tab = job->translated;
                memset(&job->translated, 0, sizeof job->translated);
                if (U.as_md)
                    md_build();
            } else {
                U.original.p = job->source;
                U.original.n = lstrlenW(job->source);
                U.original.cap = U.original.n + 1;
                job->source = NULL;
                str_free(&U.plain);
                U.plain = job->translated;
                memset(&job->translated, 0, sizeof job->translated);
                U.as_table = false;
                U.show_table = U.show_mark = false;
            }
            U.translated = true;
            if (job->table) {
                SetWindowTextW(U.translate, T(OCR_ORIGINAL));
                edit_make();
                panel_table_load();
                panel_fit_table();
                panel_layout();
            } else {
                U.show_bilingual = true;
                U.user_sized = false;
                U.pw = U.ph = 0;
                panel_rows_load(NULL);
                panel_move();
            }
            if (job->table) {
                EnableWindow(U.table, FALSE);
                EnableWindow(U.mark, FALSE);
            }
            EnableWindow(U.copy, U.plain.n > 0);
            EnableWindow(U.translate, U.plain.n > 0);
            panel_status(NULL);
        } else if (job->good && !job->changed) {
            EnableWindow(U.translate, U.plain.n > 0 && U.show_translate);
            panel_status(T(TRANSLATE_ALREADY_CHINESE));
        } else {
            EnableWindow(U.translate, U.plain.n > 0 && U.show_translate);
            if (!job->table) {
                EnableWindow(U.list, TRUE);
                EnableWindow(U.source_list, TRUE);
            }
            panel_status(T(TRANSLATE_FAILED));
        }
        InvalidateRect(U.panel, NULL, FALSE);
    }
    mem_free(job->source);
    str_free(&job->translated);
    mem_free(job);
    job_pump();
}


/* ---- jobs ---- */

static DWORD WINAPI read_thread(void *arg)
{
    Result *r = arg;
    const Wire *w = &r->wire;
    HANDLE map = (HANDLE)(UINT_PTR)w->map;
    const uint32_t *pic = NULL;
    if (map)
        pic = MapViewOfFile(map, FILE_MAP_READ, 0, 0, (SIZE_T)w->w * w->h * sizeof *pic);
    OcrOut out;
    POINT mid = {(w->at.left + w->at.right) / 2, (w->at.top + w->at.bottom) / 2};
    r->good = pic && ocr_run(pic, w->w, w->w, w->h, dpi_scale_at(mid), &out);
    if (r->good) {
        r->good = ocr_text(&out, L' ', &r->plain);
        if (r->good)
            r->table = ocr_table(&out, pic, w->w, w->w, w->h, &r->tab);
        if (r->good && w->image.eM11 * w->image.eM22 != w->image.eM12 * w->image.eM21)
            r->image_text = out;
        else
            ocr_free(&out);
    }
    if (!r->good)
        lstrcpynW(r->why, pic ? ocr_error() : L"", COUNTOF(r->why));
    if (pic)
        UnmapViewOfFile(pic);
    CloseHandle(map);
    if (!PostMessageW(U.hub, WM_APP_DONE, 0, (LPARAM)r))
        InterlockedExchangePointer(&U.unposted_result, r);
    return 0;
}

static void job_pump(void)
{
    while (!U.running && !U.translate_running && (U.next_copy || U.next_panel)) {
        Wire **queue = U.next_copy ? &U.next_copy : &U.next_panel;
        Wire *w = *queue;
        *queue = NULL;
        bool copy = w->op == OP_COPY;
        Result *r = mem_alloc(sizeof *r);
        HANDLE th = NULL;
        if (r) {
            r->wire = *w;
            r->generation = U.panel_generation;
            if (ocr_backend_preference() != (int)w->backend)
                translate_unload();
            ocr_set_backend((int)w->backend);
            th = CreateThread(NULL, 0, read_thread, r, 0, NULL);
        }
        if (copy)
            N.at = (POINT){(w->at.left + w->at.right) / 2, (w->at.top + w->at.bottom) / 2};
        if (th) {
            CloseHandle(th);
            mem_free(w);
            U.running = true;
            SetTimer(U.hub, TIMER_SLOW, 350, NULL);
        } else {
            mem_free(r);
            job_drop(w);
            if (copy)
                notice_show(T(OCR_FAILED), NULL, 3000);
            else
                panel_status(T(OCR_FAILED));
        }
    }
}

static void job_take(Wire *w)
{
    if (w->op == OP_HIDE) {
        panel_hide(false);
        job_drop(w);
        return;
    }
    if ((w->op != OP_PANEL && w->op != OP_COPY) || !w->map || !ocr_size_valid(w->w, w->h)) {
        job_drop(w);
        return;
    }
    Wire **queue = &U.next_copy;
    if (w->op == OP_PANEL) {
        U.panel_generation++;
        panel_place(w);
        queue = &U.next_panel;
    }
    job_drop(*queue);
    *queue = w;
    job_pump();
}

static void job_done(Result *r)
{
    U.running = false;
    KillTimer(U.hub, TIMER_SLOW);
    if (r->wire.op == OP_PANEL) {
        if (r->generation == U.panel_generation && U.panel && IsWindowVisible(U.panel)) {
            panel_fill(r);
            image_show(r);
            panel_rows_load(U.image_text.n ? &U.image_text : &r->image_text);
        }
    } else if (!r->good) {
        notice_show(T(OCR_FAILED), r->why, 3000);
    } else if (!r->plain.n) {
        notice_show(T(OCR_NONE), NULL, 1300);
    } else {
        const Str *t = r->table ? &r->tab : &r->plain;
        if (clip_put_text(U.hub, t->p))
            notice_show(T(OCR_COPIED), r->plain.p, 1500);
        else
            notice_show(T(COPY_FAILED), NULL, 3000);
    }
    str_free(&r->plain);
    str_free(&r->tab);
    ocr_free(&r->image_text);
    mem_free(r);
    job_pump();
}

/* Anything on the screen or already accepted by the UI. In-flight packets are
 * counted separately, including ones the pipe's thread has not seen yet. */
static bool at_work(void)
{
    return U.running || U.translate_running || U.next_panel || U.next_copy ||
           (U.panel && IsWindowVisible(U.panel)) || (N.hwnd && IsWindowVisible(N.hwnd));
}

static LRESULT CALLBACK hub_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_APP_JOB:
        job_take((Wire *)lp);
        helper_delivered(U.pending);
        return 0;
    case WM_APP_DONE:
        if (lp)
            job_done((Result *)lp);
        return 0;
    case WM_APP_TRANSLATED:
        translate_done((TranslateJob *)lp);
        return 0;
    case WM_APP_EOF:
        U.eof = true;
        panel_hide(false);
        return 0;
    case WM_TIMER:
        if (wp != TIMER_SLOW) {
            bool ended = !U.eof && InterlockedCompareExchange(&U.input_ended, 0, 0);
            Result *unposted = InterlockedCompareExchangePointer(&U.unposted_result, NULL, NULL);
            TranslateJob *translation = InterlockedCompareExchangePointer(&unposted_translation, NULL, NULL);
            if (ended || unposted || translation) {
                MSG queued;
                if (PeekMessageW(&queued, h, WM_APP_JOB, WM_APP_TRANSLATED, PM_NOREMOVE))
                    return 0; /* honor posted work and EOF before completing a deferred result */
                if (ended) {
                    U.eof = true;
                    panel_hide(false);
                }
                if (unposted)
                    job_done(InterlockedExchangePointer(&U.unposted_result, NULL));
                if (translation)
                    translate_done(InterlockedExchangePointer(&unposted_translation, NULL));
            }
        }
        if (wp == TIMER_SLOW) { /* long enough to wonder: say that it is being read */
            KillTimer(h, TIMER_SLOW);
            if (U.panel && IsWindowVisible(U.panel))
                panel_status(T(OCR_WORKING));
            else if (U.running)
                notice_show(T(OCR_WORKING), NULL, 60000);
        } else if (at_work()) {
            U.idle = GetTickCount();
        } else if (U.eof || (GetTickCount() - U.idle > HELPER_IDLE_MS &&
                   (!U.pending || InterlockedCompareExchange(U.pending, HELPER_RETIRED, 0) == 0))) {
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static DWORD WINAPI pipe_thread(void *arg)
{
    (void)arg;
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    for (;;) {
        Wire packet;
        DWORD got = 0;
        if (!ReadFile(in, &packet, sizeof packet, &got, NULL) || got != sizeof packet)
            break;
        Wire *w = mem_alloc(sizeof *w);
        if (!w) {
            if (packet.map)
                CloseHandle((HANDLE)(UINT_PTR)packet.map);
            helper_delivered(U.pending);
            continue;
        }
        *w = packet;
        if (!PostMessageW(U.hub, WM_APP_JOB, 0, (LPARAM)w)) {
            job_drop(w);
            helper_delivered(U.pending);
        }
    }
    if (U.pending)
        InterlockedOr(U.pending, HELPER_RETIRED);
    InterlockedExchange(&U.input_ended, 1);
    PostMessageW(U.hub, WM_APP_EOF, 0, 0);
    return 0;
}

/* SnapRail.exe --ocr-file <picture> [--tab]: the text on standard output */
static int ocr_file(int argc, WCHAR **argv)
{
    cli_attach_console();
    Img img;
    OcrOut out;
    if (argc < 3 || !image_load_bounded(argv[2], &img, SNAPRAIL_OCR_MAX_DIM, SNAPRAIL_OCR_MAX_PIXELS))
        return EXIT_USAGE;
    Str text = {0};
    bool good = ocr_run(img.px, img.w, img.w, img.h, 1.0f, &out);
    int lines = 0;
    if (good) {
        lines = out.n;
        if (!(argc > 3 && arg_eq(argv[3], L"--tab") && ocr_table(&out, img.px, img.w, img.w, img.h, &text)))
            good = ocr_text(&out, L' ', &text);
        ocr_free(&out);
    }
    img_destroy(&img);
    if (good) {
        good = ocr_text_append(&text, L"\r\n", 2) && cli_print(text.p, false);
    }
    str_free(&text);
    return !good ? EXIT_FAIL : lines ? EXIT_OK : EXIT_NOTHING;
}

static HANDLE lifetime_handle(const WCHAR *arg)
{
    DWORD value = 0;
    for (; *arg; arg++) {
        unsigned digit = (unsigned)(*arg - L'0');
        if (digit > 9 || value > (UINT32_MAX - digit) / 10)
            return NULL;
        value = value * 10 + digit;
    }
    return (HANDLE)(UINT_PTR)value;
}

/* SnapRail.exe --ocr: load the module, then do what comes down the pipe */
int ocr_helper(int argc, WCHAR **argv)
{
    Config config;
    config_load(&config);
    ocr_set_backend(config.ocr_backend);
    if (argc > 1 && arg_eq(argv[1], L"--ocr-file"))
        return ocr_file(argc, argv);
    if (argc > 2) {
        HANDLE lifetime = lifetime_handle(argv[2]);
        if (!lifetime)
            return EXIT_USAGE;
        U.pending = MapViewOfFile(lifetime, FILE_MAP_WRITE, 0, 0, sizeof *U.pending);
        CloseHandle(lifetime);
        if (!U.pending)
            return EXIT_FAIL;
    }
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = hub_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = HUB_CLASS;
    RegisterClassW(&wc);
    U.hub = CreateWindowExW(0, HUB_CLASS, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    if (!U.hub)
        return EXIT_FAIL;
    U.idle = GetTickCount();
    HANDLE th = CreateThread(NULL, 0, pipe_thread, NULL, 0, NULL);
    if (!th)
        return EXIT_FAIL;
    CloseHandle(th);
    ocr_load(NULL, 0); /* jobs that came meanwhile wait in the queue; a failure is told with the first */
    SetTimer(U.hub, TIMER_IDLE, 2000, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (U.panel && (m.hwnd == U.panel || IsChild(U.panel, m.hwnd))) {
            if (m.message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && m.wParam == VK_RETURN) {
                panel_copy(); /* Ctrl+Enter: like the copy button */
                continue;
            }
            if (m.message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && m.wParam == 'A' && m.hwnd == U.edit) {
                SendMessageW(U.edit, EM_SETSEL, 0, -1);
                continue;
            }
            if (IsDialogMessageW(U.panel, &m)) /* Tab between the controls, Esc closes */
                continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    image_clear();
    translate_unload();
    return EXIT_OK;
}
