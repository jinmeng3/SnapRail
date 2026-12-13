/* Pin windows: drag to move, wheel to zoom, Ctrl+wheel for opacity,
 * double-click or Esc to close, right-click for a menu. */
#include "pin.h"
#include "image.h"
#include "image_edit.h"
#include "ov_layout.inc"
#include "lang.h"
#include "ocr.h"
#include "overlay.h"
#include "config.h"
#include "settings.h"
#include <dwmapi.h>
#include <math.h>
#include <windowsx.h>
#include <gdiplus.h>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

#define TIMER_LABEL 1
#define TIMER_REST 2 /* the wheel has stopped zooming */
#define TIMER_RACK_TRACK 3
#define RACK_WINDOW_H 220
#define RACK_EDGE_MS 120
#define RACK_HIDE_MS 500
#define RACK_ANIM_MS 180
#define RACK_NAV_MS 220
#define RACK_PEEK_MS 2500
#define RACK_SWAY_MS 560
#define RACK_SHIFT_MS 180
#define RACK_ENTRY_MS 260
#define WM_APP_OUTLINE (WM_APP + 7)
enum { CM_COPY = 1, CM_SAVE, CM_EDIT, CM_OCR, CM_RESET, CM_TOP_ALL, CM_TOP, CM_CLOSE, CM_CLOSE_ALL, CM_SETTINGS, CM_RACK, CM_STORE };
enum { RACK_PAD = 16, RACK_STEP = 190, RACK_CARD_MAX_W = 164, RACK_CARD_MAX_H = 98, RACK_CARD_FRAME = 4, RACK_PIN_OFFSET = 10, RACK_ENTRY_DISTANCE = 22, RACK_ROPE_TOP = 50, RACK_ROPE_SAG = 12 };
enum { RACK_STYLE_CLASSIC, RACK_STYLE_POLAROID, RACK_STYLE_FILMSTRIP };
enum { RACK_MENU_RESTORE = 1, RACK_MENU_CLOSE, RACK_MENU_CLASSIC, RACK_MENU_POLAROID, RACK_MENU_FILMSTRIP };
typedef struct Pin {
    HWND hwnd; /* NULL: the window is gone, a save still holds the picture */
    Img img;
    float zoom;
    int alpha; /* percent, 10..100 */
    bool top;
    bool drag;
    POINT drag_pt, win_pt;
    bool stored;
    int rack_index;
    int rack_style;
    RECT restore_rect; /* bounds before dragging or storing; zoom and opacity stay intact */
    Img thumb;
    ULONGLONG rack_sway_start;
    bool rack_swaying;
    float rack_shift_px;
    ULONGLONG rack_shift_start;
    bool rough;    /* shrunk while the wheel turns: stretched the fast way until it rests */
    bool saving;   /* the save dialog is using this pin's image */
    RECT label_rc; /* what the label covers; empty: none shows */
    float label_s; /* the scale label_rc was measured at */
    WCHAR label[32];
    struct Pin *next;
} Pin;

static struct {
    HINSTANCE inst;
    HWND daemon;
    Pin *list;
    Pin **rack_items;
    int rack_count, rack_capacity;
    int count;
    bool top_all; /* the setting: every pin above other windows */
    HWND rack, rack_down;
    int rack_first;
    bool rack_open;
    bool rack_bottom;
    int rack_hover, rack_pressed, rack_dpi;
    bool rack_tracking;
    Img rack_img;
    Img pin_frame;
    HFONT rack_font, rack_hint;
    HPEN rack_rope_pen;
    bool rack_reorder;
    POINT rack_down_pt;
    int rack_selected;
    HMONITOR rack_monitor;
    RECT rack_screen, rack_work;
    int rack_open_x, rack_open_y, rack_hidden_y;
    int rack_width, rack_height, rack_current_y, rack_anim_from;
    ULONGLONG rack_edge_since, rack_away_since, rack_peek_until, rack_anim_start;
    bool rack_revealed, rack_global_hidden, rack_drag_reveal;
    float rack_scroll_from, rack_scroll_to;
    ULONGLONG rack_scroll_start;
} P;

/* Paint while cloaked. WM_PAINT can finish before DWM picks up the GDI
 * surface, leaving a white frame if the cloak comes off immediately. */
static void pin_reveal(Pin *first, Pin *end)
{
    BOOL on = TRUE, off = FALSE;
    for (Pin *p = first; p != end; p = p->next) {
        if (p->stored)
            continue;
        DwmSetWindowAttribute(p->hwnd, DWMWA_CLOAK, &on, sizeof on);
        ShowWindow(p->hwnd, SW_SHOWNOACTIVATE);
        RedrawWindow(p->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    GdiFlush();
    DwmFlush();
    for (Pin *p = first; p != end; p = p->next)
        if (!p->stored)
            DwmSetWindowAttribute(p->hwnd, DWMWA_CLOAK, &off, sizeof off);
}

static void pin_layer(Pin *p)
{
    SetWindowPos(p->hwnd, p->top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void pin_top_all(bool on)
{
    if (P.top_all == on)
        return;
    P.top_all = on;
    for (Pin *p = P.list; p; p = p->next) {
        p->top = on;
        pin_layer(p);
    }
    image_edit_set_topmost(on);
}

static Pin *pin_of(HWND h) { return (Pin *)GetWindowLongPtrW(h, GWLP_USERDATA); }

static int rack_px(int n)
{
    return MulDiv(n, P.rack ? (int)GetDpiForWindow(P.rack) : 96, 96);
}

static int rack_count(void) { return P.rack_count; }

static bool rack_reserve(int need)
{
    if (need <= P.rack_capacity)
        return true;
    int cap = P.rack_capacity ? P.rack_capacity : 8;
    while (cap < need) {
        if (cap > need / 2) {
            cap = need;
            break;
        }
        cap *= 2;
    }
    Pin **items = mem_grow(P.rack_items, (size_t)cap * sizeof *items);
    if (!items)
        return false;
    P.rack_items = items;
    P.rack_capacity = cap;
    return true;
}

static void rack_reindex(int from)
{
    for (int i = from; i < P.rack_count; i++)
        P.rack_items[i]->rack_index = i;
}

static void rack_insert(Pin *p, int at)
{
    memmove(P.rack_items + at + 1, P.rack_items + at, (size_t)(P.rack_count - at) * sizeof *P.rack_items);
    P.rack_items[at] = p;
    P.rack_count++;
    if (P.rack_selected >= at)
        P.rack_selected++;
    p->stored = true;
    rack_reindex(at);
}

static int rack_remove(Pin *p)
{
    if (!p || !p->stored)
        return -1;
    int at = p->rack_index;
    if (at < 0 || at >= P.rack_count || P.rack_items[at] != p) {
        for (at = 0; at < P.rack_count && P.rack_items[at] != p; at++)
            ;
        if (at == P.rack_count) {
            p->stored = false;
            p->rack_index = -1;
            return -1;
        }
    }
    memmove(P.rack_items + at, P.rack_items + at + 1, (size_t)(P.rack_count - at - 1) * sizeof *P.rack_items);
    P.rack_count--;
    if (P.rack_selected > at)
        P.rack_selected--;
    else if (P.rack_selected == at)
        P.rack_selected = MINI(at, P.rack_count - 1);
    if (P.rack_down == p->hwnd) {
        P.rack_down = NULL;
        P.rack_pressed = -1;
        P.rack_reorder = false;
    }
    p->stored = false;
    p->rack_index = -1;
    rack_reindex(at);
    if (!P.rack_count) {
        mem_free(P.rack_items);
        P.rack_items = NULL;
        P.rack_capacity = 0;
    }
    return at;
}

static int rack_slots(void)
{
    RECT r = {0};
    if (P.rack)
        GetClientRect(P.rack, &r);
    return MAXI(1, (r.right - rack_px(2 * RACK_PAD)) / rack_px(RACK_STEP));
}

static int rack_visible_slots(void)
{
    return MINI(rack_slots(), MAXI(0, rack_count() - P.rack_first));
}


static void rack_card_insets(Pin *p, int *left, int *top, int *right, int *bottom)
{
    int frame = rack_px(RACK_CARD_FRAME);
    *left = *top = *right = *bottom = frame;
    if (p && p->rack_style == RACK_STYLE_POLAROID)
        *bottom += rack_px(12);
    else if (p && p->rack_style == RACK_STYLE_FILMSTRIP) {
        *left += rack_px(6);
        *right += rack_px(6);
    }
}

static void rack_card_size(Pin *p, int *width, int *height)
{
    int left, top, right, bottom;
    rack_card_insets(p, &left, &top, &right, &bottom);
    int photo_w = p && p->thumb.w > 0 ? p->thumb.w : rack_px(RACK_CARD_MAX_W);
    int photo_h = p && p->thumb.h > 0 ? p->thumb.h : rack_px(RACK_CARD_MAX_H);
    *width = photo_w + left + right;
    *height = photo_h + top + bottom;
}

static void rack_rope_bounds(int width, int *left, int *right)
{
    *left = rack_px(4);
    *right = MAXI(*left + 1, width - rack_px(4));
}

static int rack_rope_y(int x, int width)
{
    int left, right;
    rack_rope_bounds(width, &left, &right);
    float t = (float)(x - left) / (float)(right - left);
    t = fmaxf(0.f, fminf(1.f, t));
    float sag = 4.f * t * (1.f - t) * rack_px(RACK_ROPE_SAG);
    int base = P.rack_bottom ? rack_px(RACK_WINDOW_H - RACK_ROPE_TOP) : rack_px(RACK_ROPE_TOP);
    return base + (P.rack_bottom ? -(int)lroundf(sag) : (int)lroundf(sag));
}

static int rack_sway_offset(Pin *p, ULONGLONG now)
{
    /* A short, low-amplitude swing, interpolated with smoothstep. */
    static const signed char offsets[] = {0, 2, 3, 2, 0, -2, -2, -1, 0};
    if (!p || !p->rack_swaying)
        return 0;
    ULONGLONG elapsed = now - p->rack_sway_start;
    if (elapsed >= RACK_SWAY_MS)
        return 0;
    unsigned step_ms = RACK_SWAY_MS / (COUNTOF(offsets) - 1);
    unsigned index = (unsigned)(elapsed / step_ms);
    float t = (float)(elapsed % step_ms) / step_ms;
    t = t * t * (3.f - 2.f * t);
    float offset = offsets[index] + (offsets[index + 1] - offsets[index]) * t;
    return (int)lroundf(offset * rack_px(1));
}

static int rack_shift_offset(Pin *p, ULONGLONG now)
{
    if (!p || !p->rack_shift_start)
        return 0;
    ULONGLONG elapsed = now - p->rack_shift_start;
    if (elapsed >= RACK_SHIFT_MS)
        return 0;
    float t = (float)elapsed / RACK_SHIFT_MS;
    t = t * t * (3.f - 2.f * t);
    return (int)lroundf(p->rack_shift_px * (1.f - t));
}

/* AHEasing-compatible curves kept local for the no-CRT app. */
static float rack_cubic_ease_out(float t)
{
    float remaining = 1.f - t;
    return 1.f - remaining * remaining * remaining;
}

static float rack_back_ease_out(float t)
{
    float u = t - 1.f;
    return 1.f + 2.70158f * u * u * u + 1.70158f * u * u;
}
static int rack_entry_offset(Pin *p, ULONGLONG now)
{
    if (!p || !p->rack_swaying)
        return 0;
    ULONGLONG elapsed = now - p->rack_sway_start;
    if (elapsed >= RACK_ENTRY_MS)
        return 0;
    float t = (float)elapsed / RACK_ENTRY_MS;
    float eased = rack_back_ease_out(t);
    float direction = P.rack_bottom ? 1.f : -1.f;
    return (int)lroundf(direction * (1.f - eased) * rack_px(RACK_ENTRY_DISTANCE));
}

static float rack_scroll_position(ULONGLONG now)
{
    if (!P.rack_scroll_start)
        return (float)P.rack_first;
    ULONGLONG elapsed = now - P.rack_scroll_start;
    if (elapsed >= RACK_NAV_MS)
        return P.rack_scroll_to;
    float t = (float)elapsed / RACK_NAV_MS;
    t = t * t * (3.f - 2.f * t);
    return P.rack_scroll_from + (P.rack_scroll_to - P.rack_scroll_from) * t;
}
/* Navigation positions are clamped nonnegative, so integer conversion is floor. */
static int rack_scroll_first(float position)
{
    return MAXI(0, (int)position);
}

static int rack_scroll_last(float position, int count)
{
    int whole = (int)position;
    int end = whole + (position > (float)whole);
    return MINI(count - 1, end + rack_slots() - 1);
}


static RECT rack_card_rect_index(int index, RECT client, ULONGLONG now, int extra_x)
{
    Pin *p = index >= 0 && index < P.rack_count ? P.rack_items[index] : NULL;
    int width, height;
    rack_card_size(p, &width, &height);
    int visible = MINI(rack_slots(), rack_count());
    int span = rack_px((visible - 1) * RACK_STEP);
    float position = rack_scroll_position(now);
    int center = (client.right - span) / 2 + (int)lroundf((index - position) * rack_px(RACK_STEP)) +
                 rack_sway_offset(p, now) + rack_shift_offset(p, now) + extra_x;
    int rope = rack_rope_y(center, client.right);
    int top = (P.rack_bottom ? rope - rack_px(RACK_PIN_OFFSET) - height
                             : rope + rack_px(RACK_PIN_OFFSET)) + rack_entry_offset(p, now);
    return (RECT){center - width / 2, top, center - width / 2 + width, top + height};
}

static RECT rack_card_rect_at(int slot, RECT client, ULONGLONG now, int extra_x)
{
    return rack_card_rect_index(P.rack_first + slot, client, now, extra_x);
}

static void rack_scroll_to(int first)
{
    int target = CLAMPI(first, 0, MAXI(0, rack_count() - rack_slots()));
    ULONGLONG now = GetTickCount64();
    float current = rack_scroll_position(now);
    P.rack_first = target;
    if (fabsf(current - target) < 0.001f) {
        P.rack_scroll_start = 0;
        P.rack_scroll_from = P.rack_scroll_to = (float)target;
        return;
    }
    P.rack_scroll_from = current;
    P.rack_scroll_to = (float)target;
    P.rack_scroll_start = now;
}


static void rack_refresh(void)
{
    if (!P.rack)
        return;
    P.rack_first = CLAMPI(P.rack_first, 0, MAXI(0, rack_count() - rack_slots()));
    if (P.rack_scroll_start && P.rack_scroll_to != (float)P.rack_first) {
        ULONGLONG now = GetTickCount64();
        P.rack_scroll_from = rack_scroll_position(now);
        P.rack_scroll_to = (float)P.rack_first;
        P.rack_scroll_start = now;
    }
    InvalidateRect(P.rack, NULL, FALSE);
}

static RECT rack_button(int i)
{
    RECT r;
    GetClientRect(P.rack, &r);
    int close_y = P.rack_bottom ? r.bottom - rack_px(36) : rack_px(8);
    if (i == 2)
        return (RECT){r.right - rack_px(40), close_y, r.right - rack_px(12), close_y + rack_px(28)};
    int x = r.right - rack_px(80 - i * 36);
    int row_y = P.rack_bottom ? rack_px(8) : r.bottom - rack_px(34);
    return (RECT){x, row_y, x + rack_px(28), row_y + rack_px(28)};
}

/* 0..2: header buttons; index + 3: cards; -1: background. */
static int rack_target(POINT pt)
{
    RECT r;
    GetClientRect(P.rack, &r);
    if (!rect_has(&r, pt.x, pt.y))
        return -1;
    for (int i = 0; i < 3; i++) {
        RECT b = rack_button(i);
        if (rect_has(&b, pt.x, pt.y))
            return i;
    }
    ULONGLONG now = GetTickCount64();
    float position = rack_scroll_position(now);
    int first = P.rack_scroll_start ? rack_scroll_first(position) : P.rack_first;
    int last = P.rack_scroll_start ? rack_scroll_last(position, rack_count())
                                   : P.rack_first + rack_visible_slots() - 1;
    for (int index = first; index <= last; index++) {
        RECT card = rack_card_rect_index(index, r, now, 0);
        if (rect_has(&card, pt.x, pt.y))
            return index + 3;
    }
    return -1;
}

static void rack_invalidate_target(HWND h, int target)
{
    if (target < 0)
        return;
    RECT r;
    if (target < 3) {
        r = rack_button(target);
    } else {
        RECT client;
        GetClientRect(h, &client);
        r = rack_card_rect_index(target - 3, client, GetTickCount64(), 0);
    }
    InvalidateRect(h, &r, FALSE);
}

static Pin *rack_at(int at);

static Pin *rack_hit(POINT pt)
{
    int target = rack_target(pt);
    if (target < 3)
        return NULL;
    return rack_at(target - 3);
}

static void rack_restore(Pin *p);

static Pin *rack_at(int at)
{
    return at >= 0 && at < P.rack_count ? P.rack_items[at] : NULL;
}

static int rack_index(Pin *pin)
{
    return pin && pin->stored ? pin->rack_index : -1;
}

static void rack_move(Pin *from, Pin *to)
{
    if (!from || !to || from == to || !from->stored || !to->stored)
        return;
    int src = from->rack_index, dst = to->rack_index;
    if (src < 0 || dst < 0 || src >= P.rack_count || dst >= P.rack_count ||
        P.rack_items[src] != from || P.rack_items[dst] != to)
        return;
    ULONGLONG now = GetTickCount64();
    if (src < dst) {
        memmove(P.rack_items + src, P.rack_items + src + 1, (size_t)(dst - src - 1) * sizeof *P.rack_items);
        P.rack_items[dst - 1] = from;
        rack_reindex(src);
        from->rack_shift_px = (float)rack_px((src - dst + 1) * RACK_STEP);
        from->rack_shift_start = now;
        for (int i = src; i < dst - 1; i++) {
            P.rack_items[i]->rack_shift_px = (float)rack_px(RACK_STEP);
            P.rack_items[i]->rack_shift_start = now;
        }
    } else {
        memmove(P.rack_items + dst + 1, P.rack_items + dst, (size_t)(src - dst) * sizeof *P.rack_items);
        P.rack_items[dst] = from;
        rack_reindex(dst);
        from->rack_shift_px = (float)rack_px((src - dst) * RACK_STEP);
        from->rack_shift_start = now;
        for (int i = dst + 1; i <= src; i++) {
            P.rack_items[i]->rack_shift_px = (float)-rack_px(RACK_STEP);
            P.rack_items[i]->rack_shift_start = now;
        }
    }
}

static void rack_context(Pin *p, POINT at)
{
    if (!p)
        return;
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    AppendMenuW(menu, MF_STRING, RACK_MENU_RESTORE, T(RACK_RESTORE));
    AppendMenuW(menu, MF_STRING, RACK_MENU_CLOSE, T(RACK_CLOSE_ONE));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | (p->rack_style == RACK_STYLE_CLASSIC ? MF_CHECKED : 0), RACK_MENU_CLASSIC,
                T(RACK_CARD_CLASSIC));
    AppendMenuW(menu, MF_STRING | (p->rack_style == RACK_STYLE_POLAROID ? MF_CHECKED : 0), RACK_MENU_POLAROID,
                T(RACK_CARD_POLAROID));
    AppendMenuW(menu, MF_STRING | (p->rack_style == RACK_STYLE_FILMSTRIP ? MF_CHECKED : 0), RACK_MENU_FILMSTRIP,
                T(RACK_CARD_FILMSTRIP));
    HWND hwnd = p->hwnd;
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, P.rack, NULL);
    DestroyMenu(menu);
    if (!IsWindow(hwnd) || pin_of(hwnd) != p)
        return;
    if (cmd == RACK_MENU_RESTORE)
        rack_restore(p);
    else if (cmd == RACK_MENU_CLOSE)
        DestroyWindow(hwnd);
    else if (cmd >= RACK_MENU_CLASSIC && cmd <= RACK_MENU_FILMSTRIP)
        p->rack_style = cmd - RACK_MENU_CLASSIC;
}

static void rack_restore(Pin *p)
{
    rack_remove(p);
    img_destroy(&p->thumb);
    RECT r = p->restore_rect;
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
    int w = r.right - r.left, h = r.bottom - r.top;
    int x = CLAMPI(r.left, mi.rcWork.left, MAXI(mi.rcWork.left, mi.rcWork.right - w));
    int y = CLAMPI(r.top, mi.rcWork.top, MAXI(mi.rcWork.top, mi.rcWork.bottom - h));
    SetWindowPos(p->hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    pin_reveal(p, p->next);
    rack_refresh();
}

static bool rack_edge_hot(POINT pt, HMONITOR *monitor)
{
    HMONITOR hmon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof mi};
    if (!GetMonitorInfoW(hmon, &mi))
        return false;
    if (monitor)
        *monitor = hmon;
    int top = MAXI(4, mi.rcWork.top - mi.rcMonitor.top + 2);
    int bottom = MAXI(4, mi.rcMonitor.bottom - mi.rcWork.bottom + 2);
    return P.rack_bottom ? pt.y >= mi.rcMonitor.bottom - bottom : pt.y < mi.rcMonitor.top + top;
}

static void rack_layout_monitor(HMONITOR monitor)
{
    MONITORINFO mi = {sizeof mi};
    if (!monitor || !GetMonitorInfoW(monitor, &mi))
        return;
    POINT at = {mi.rcMonitor.left + (mi.rcMonitor.right - mi.rcMonitor.left) / 2,
                mi.rcMonitor.top + (mi.rcMonitor.bottom - mi.rcMonitor.top) / 2};
    float scale = dpi_scale_at(at);
    int height = (int)lroundf(RACK_WINDOW_H * scale);
    int width = mi.rcMonitor.right - mi.rcMonitor.left;
    int open_y = P.rack_bottom ? mi.rcMonitor.bottom - height : mi.rcMonitor.top;
    open_y = CLAMPI(open_y, mi.rcMonitor.top, MAXI(mi.rcMonitor.top, mi.rcMonitor.bottom - height));
    P.rack_monitor = monitor;
    P.rack_screen = mi.rcMonitor;
    P.rack_work = mi.rcWork;
    P.rack_open_x = mi.rcMonitor.left;
    P.rack_open_y = open_y;
    P.rack_hidden_y = P.rack_bottom ? mi.rcMonitor.bottom - (int)lroundf(4.f * scale)
                                     : mi.rcMonitor.top - height + (int)lroundf(4.f * scale);
    P.rack_width = width;
    P.rack_height = height;
    P.rack_current_y = P.rack_revealed ? P.rack_open_y : P.rack_hidden_y;
    P.rack_anim_start = 0;
    if (P.rack) {
        P.rack_dpi = 0;
        SetWindowPos(P.rack, NULL, P.rack_open_x, P.rack_current_y, width, height,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING);
        rack_refresh();
    }
}

static void rack_set_revealed(bool revealed, bool peek)
{
    if (!P.rack)
        return;
    ULONGLONG now = GetTickCount64();
    if (P.rack_revealed == revealed) {
        if (revealed && peek)
            P.rack_peek_until = now + RACK_PEEK_MS;
        return;
    }
    P.rack_revealed = revealed;
    P.rack_anim_from = P.rack_current_y;
    P.rack_anim_start = now;
    P.rack_edge_since = P.rack_away_since = 0;
    if (revealed && peek)
        P.rack_peek_until = now + RACK_PEEK_MS;
    if (!revealed) {
        P.rack_peek_until = 0;
        P.rack_hover = P.rack_pressed = -1;
        P.rack_tracking = false;
        if (GetCapture() == P.rack)
            ReleaseCapture();
        InvalidateRect(P.rack, NULL, FALSE);
    }
}

static void rack_pass_through(bool pass)
{
    if (!P.rack)
        return;
    LONG_PTR style = GetWindowLongPtrW(P.rack, GWL_EXSTYLE);
    LONG_PTR changed = pass ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT;
    if (style != changed)
        SetWindowLongPtrW(P.rack, GWL_EXSTYLE, changed);
}

static void rack_sway_update(ULONGLONG now)
{
    bool navigation = P.rack_scroll_start != 0;
    if (navigation && now - P.rack_scroll_start >= RACK_NAV_MS)
        P.rack_scroll_start = 0;
    bool active = navigation, have_dirty = false;
    RECT client = {0}, dirty = {0};
    bool have_client = GetClientRect(P.rack, &client) && client.right > 0 && client.bottom > 0;
    int slots = rack_visible_slots();
    for (int slot = 0; slot < slots; slot++) {
        int index = P.rack_first + slot;
        if (index < 0 || index >= P.rack_count)
            continue;
        Pin *p = P.rack_items[index];
        if (!p)
            continue;
        bool sway = p->rack_swaying;
        bool shift = p->rack_shift_start != 0;
        if (!sway && !shift)
            continue;
        active = true;
        if (have_client) {
            int extra_y = RACK_PIN_OFFSET + RACK_ROPE_SAG + 4;
            if (sway && now - p->rack_sway_start < RACK_ENTRY_MS)
                extra_y += RACK_ENTRY_DISTANCE;
            RECT current = rack_card_rect_at(slot, client, now, 0);
            InflateRect(&current, rack_px(4), rack_px(extra_y));
            if (shift) {
                int current_shift = rack_shift_offset(p, now);
                RECT start = rack_card_rect_at(slot, client, now, (int)lroundf(p->rack_shift_px) - current_shift);
                InflateRect(&start, rack_px(4), rack_px(extra_y));
                current.left = MINI(current.left, start.left);
                current.top = MINI(current.top, start.top);
                current.right = MAXI(current.right, start.right);
                current.bottom = MAXI(current.bottom, start.bottom);
            }
            if (!have_dirty) {
                dirty = current;
                have_dirty = true;
            } else {
                dirty.left = MINI(dirty.left, current.left);
                dirty.top = MINI(dirty.top, current.top);
                dirty.right = MAXI(dirty.right, current.right);
                dirty.bottom = MAXI(dirty.bottom, current.bottom);
            }
        }
        if (p->rack_swaying && now - p->rack_sway_start >= RACK_SWAY_MS) {
            p->rack_swaying = false;
            p->rack_sway_start = 0;
        }
        if (p->rack_shift_start && now - p->rack_shift_start >= RACK_SHIFT_MS) {
            p->rack_shift_start = 0;
            p->rack_shift_px = 0.f;
        }
    }
    if (navigation) {
        InvalidateRect(P.rack, NULL, FALSE);
    } else if (active) {
        RECT clipped = dirty;
        if (have_dirty && have_client && clipped.right > clipped.left && clipped.bottom > clipped.top &&
            IntersectRect(&clipped, &dirty, &client))
            InvalidateRect(P.rack, &clipped, FALSE);
        else
            InvalidateRect(P.rack, NULL, FALSE);
    }
}

static void rack_track(void)
{
    if (!P.rack || !P.rack_open || P.rack_global_hidden)
        return;
    ULONGLONG now = GetTickCount64();
    rack_sway_update(now);
    POINT cursor;
    GetCursorPos(&cursor);
    bool pin_dragging = false;
    for (Pin *p = P.list; p; p = p->next)
        pin_dragging |= p->drag;
    if (!pin_dragging)
        P.rack_drag_reveal = false;
    HMONITOR edge_monitor = NULL;
    bool edge = rack_edge_hot(cursor, &edge_monitor) && (rack_count() > 0 || pin_dragging);
    if (edge) {
        if (edge_monitor != P.rack_monitor)
            rack_layout_monitor(edge_monitor);
        if (pin_dragging) {
            P.rack_drag_reveal = true;
            if (!P.rack_revealed)
                rack_set_revealed(true, false);
        } else {
            if (!P.rack_edge_since)
                P.rack_edge_since = now;
            if (!P.rack_revealed && now - P.rack_edge_since >= RACK_EDGE_MS)
                rack_set_revealed(true, false);
        }
    } else {
        P.rack_edge_since = 0;
    }
    if (P.rack_peek_until && now >= P.rack_peek_until)
        P.rack_peek_until = 0;
    if (P.rack_peek_until && !P.rack_revealed)
        rack_set_revealed(true, false);

    int target = -1;
    if (P.rack_revealed) {
        POINT local = cursor;
        ScreenToClient(P.rack, &local);
        target = rack_target(local);
    }
    bool over_control = target >= 0;
    rack_pass_through(!over_control && !P.rack_down);
    if (over_control) {
        P.rack_away_since = 0;
    } else if (!edge && !P.rack_peek_until && !P.rack_drag_reveal) {
        if (!P.rack_away_since)
            P.rack_away_since = now;
        if (P.rack_revealed && now - P.rack_away_since >= RACK_HIDE_MS)
            rack_set_revealed(false, false);
    }

    int target_y = P.rack_revealed ? P.rack_open_y : P.rack_hidden_y;
    if (P.rack_current_y != target_y) {
        if (!P.rack_anim_start) {
            P.rack_anim_from = P.rack_current_y;
            P.rack_anim_start = now;
        }
        float t = fminf(1.f, (float)(now - P.rack_anim_start) / RACK_ANIM_MS);
        float eased = rack_cubic_ease_out(t);
        int y = P.rack_anim_from + (int)lroundf((target_y - P.rack_anim_from) * eased);
        P.rack_current_y = y;
        /* Layered content stays cached while only its screen position changes. */
        SetWindowPos(P.rack, NULL, P.rack_open_x, y, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING | SWP_NOREDRAW);
        if (t >= 1.f)
            P.rack_anim_start = 0;
    }
}

static void rack_dismiss(void)
{
    P.rack_open = false;
    P.rack_revealed = false;
    P.rack_global_hidden = false;
    P.rack_peek_until = P.rack_anim_start = 0;
    if (P.rack) {
        KillTimer(P.rack, TIMER_RACK_TRACK);
        rack_pass_through(true);
        ShowWindow(P.rack, SW_HIDE);
    }
    for (Pin *p = P.list; p; p = p->next)
        if (p->stored)
            rack_restore(p);
}

static Img rack_supersample;
static Img rack_rope_image;
static RECT rack_rope_image_rect;
static int rack_rope_cache_width, rack_rope_cache_height, rack_rope_cache_dpi;
static bool rack_rope_cache_bottom, rack_rope_cache_attempted, rack_rope_cache_valid;
static ULONG_PTR rack_gdiplus_token;
static bool rack_gdiplus_attempted, rack_gdiplus_started;

static bool rack_gdiplus_start(void)
{
    if (rack_gdiplus_attempted)
        return rack_gdiplus_started;
    GdiplusStartupInput input = {1, NULL, FALSE, FALSE};
    rack_gdiplus_attempted = true;
    rack_gdiplus_started = GdiplusStartup(&rack_gdiplus_token, &input, NULL) == Ok;
    return rack_gdiplus_started;
}

static bool rack_rope_render(int width, int height)
{
    int left, right;
    rack_rope_bounds(width, &left, &right);
    int span = right - left;
    if (span <= 0 || !rack_gdiplus_start())
        return false;

    int base = P.rack_bottom ? rack_px(RACK_WINDOW_H - RACK_ROPE_TOP) : rack_px(RACK_ROPE_TOP);
    int direction = P.rack_bottom ? -1 : 1;
    int sag = rack_px(RACK_ROPE_SAG);
    int control = sag * 4 / 3;
    int stroke = rack_px(2);
    int pad = stroke + 2;
    int curve_end = base + direction * sag;
    RECT bounds = {MAXI(0, left - pad), MAXI(0, MINI(base, curve_end) - pad),
                   MINI(width, right + pad + 1), MINI(height, MAXI(base, curve_end) + pad + 1)};
    if (bounds.right <= bounds.left || bounds.bottom <= bounds.top)
        return false;

    Img image = {0};
    if (!img_create(&image, bounds.right - bounds.left, bounds.bottom - bounds.top)) {
        img_destroy(&image);
        return false;
    }
    memset(image.px, 0, (size_t)image.w * image.h * sizeof(*image.px));

    GpBitmap *bitmap = NULL;
    GpGraphics *graphics = NULL;
    GpPen *pen = NULL;
    GpStatus status = GdipCreateBitmapFromScan0(image.w, image.h, image.w * 4, PixelFormat32bppPARGB,
                                                 (BYTE *)image.px, &bitmap);
    if (status == Ok)
        status = GdipGetImageGraphicsContext((GpImage *)bitmap, &graphics);
    if (status == Ok)
        status = GdipSetPageUnit(graphics, UnitPixel);
    if (status == Ok)
        status = GdipGraphicsClear(graphics, 0);
    if (status == Ok)
        status = GdipSetSmoothingMode(graphics, SmoothingModeAntiAlias);
    if (status == Ok)
        status = GdipSetPixelOffsetMode(graphics, PixelOffsetModeHalf);
    if (status == Ok)
        status = GdipSetCompositingMode(graphics, CompositingModeSourceOver);
    if (status == Ok)
        status = GdipCreatePen1(0xFFBECCDEu, (REAL)stroke, UnitPixel, &pen);
    if (status == Ok)
        status = GdipSetPenStartCap(pen, LineCapRound);
    if (status == Ok)
        status = GdipSetPenEndCap(pen, LineCapRound);
    if (status == Ok)
        status = GdipSetPenLineJoin(pen, LineJoinRound);
    if (status == Ok)
        status = GdipDrawBezier(graphics, pen,
                                (REAL)(left - bounds.left), (REAL)(base - bounds.top),
                                (REAL)(left + span / 3 - bounds.left), (REAL)(base + direction * control - bounds.top),
                                (REAL)(right - span / 3 - bounds.left), (REAL)(base + direction * control - bounds.top),
                                (REAL)(right - bounds.left), (REAL)(base - bounds.top));
    if (status == Ok)
        status = GdipFlush(graphics, FlushIntentionSync);
    if (pen)
        GdipDeletePen(pen);
    if (graphics)
        GdipDeleteGraphics(graphics);
    if (bitmap)
        GdipDisposeImage((GpImage *)bitmap);
    if (status != Ok) {
        img_destroy(&image);
        return false;
    }
    rack_rope_image = image;
    rack_rope_image_rect = bounds;
    return true;
}

static void rack_rope_cache_update(int width, int height, int dpi)
{
    if (rack_rope_cache_attempted && rack_rope_cache_width == width &&
        rack_rope_cache_height == height && rack_rope_cache_dpi == dpi &&
        rack_rope_cache_bottom == P.rack_bottom)
        return;
    img_destroy(&rack_rope_image);
    rack_rope_cache_valid = false;
    rack_rope_cache_attempted = true;
    rack_rope_cache_width = width;
    rack_rope_cache_height = height;
    rack_rope_cache_dpi = dpi;
    rack_rope_cache_bottom = P.rack_bottom;
    rack_rope_cache_valid = rack_rope_render(width, height);
}

static uint32_t rack_over(uint32_t foreground, uint32_t background)
{
    unsigned alpha = foreground >> 24;
    unsigned inverse = 255u - alpha;
    return (alpha + (((background >> 24) * inverse + 127u) / 255u)) << 24 |
           (((foreground >> 16) & 255u) + (((background >> 16) & 255u) * inverse + 127u) / 255u) << 16 |
           (((foreground >> 8) & 255u) + (((background >> 8) & 255u) * inverse + 127u) / 255u) << 8 |
           ((foreground & 255u) + ((background & 255u) * inverse + 127u) / 255u);
}


static void rack_box(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius)
{
    HGDIOBJ brush = SelectObject(dc, GetStockObject(DC_BRUSH));
    HGDIOBJ pen = SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, edge);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rack_px(radius), rack_px(radius));
    SelectObject(dc, pen);
    SelectObject(dc, brush);
}



static void rack_rope_stroke(HDC dc, int width, int offset, COLORREF color)
{
    int left, right;
    rack_rope_bounds(width, &left, &right);
    int span = right - left;
    if (span <= 0)
        return;
    int base = P.rack_bottom ? rack_px(RACK_WINDOW_H - RACK_ROPE_TOP) : rack_px(RACK_ROPE_TOP);
    int direction = P.rack_bottom ? -1 : 1;
    int control = rack_px(RACK_ROPE_SAG) * 4 / 3;
    int y = base + offset, cy = y + direction * control;
    POINT curve[] = {{left, y}, {left + span / 3, cy}, {right - span / 3, cy}, {right, y}};
    HGDIOBJ old = NULL;
    if (offset == 0 && P.rack_rope_pen)
        old = SelectObject(dc, P.rack_rope_pen);
    else
        SetDCPenColor(dc, color);
    PolyBezier(dc, curve, COUNTOF(curve));
    if (old)
        SelectObject(dc, old);
}



static void rack_paint(HWND h)
{
    PAINTSTRUCT ps;
    HDC target = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) {
        EndPaint(h, &ps);
        return;
    }
    if (P.rack_img.w != rc.right || P.rack_img.h != rc.bottom) {
        img_destroy(&P.rack_img);
        if (!img_create(&P.rack_img, rc.right, rc.bottom)) {
            EndPaint(h, &ps);
            return;
        }
        memset(P.rack_img.px, 0, (size_t)rc.right * rc.bottom * sizeof(*P.rack_img.px));
    }
    const int aa_scale = 2;
    if (rack_supersample.w != rc.right * aa_scale || rack_supersample.h != rc.bottom * aa_scale) {
        img_destroy(&rack_supersample);
        img_create(&rack_supersample, rc.right * aa_scale, rc.bottom * aa_scale);
    }
    int scale = rack_supersample.dc ? aa_scale : 1;
    HDC dc = scale == aa_scale ? rack_supersample.dc : P.rack_img.dc;

    int dpi = (int)GetDpiForWindow(h);
    if (dpi != P.rack_dpi) {
        DeleteObject(P.rack_font);
        DeleteObject(P.rack_hint);
        P.rack_font = CreateFontW(-rack_px(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                  CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, T(FONT));
        P.rack_hint = CreateFontW(-rack_px(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                  CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, T(FONT));
        DeleteObject(P.rack_rope_pen);
        LOGBRUSH rope_brush = {BS_SOLID, RGB(190, 204, 222), 0};
        P.rack_rope_pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                                       rack_px(2), &rope_brush, 0, NULL);
        P.rack_dpi = dpi;
    }
    rack_rope_cache_update(rc.right, rc.bottom, dpi);

    int saved = SaveDC(dc);
    if (!saved) {
        EndPaint(h, &ps);
        return;
    }
    if (scale > 1) {
        SetMapMode(dc, MM_ANISOTROPIC);
        SetWindowExtEx(dc, 1, 1, NULL);
        SetViewportExtEx(dc, scale, scale, NULL);
    }
    RECT dirty = ps.rcPaint;
    if (dirty.right <= dirty.left || dirty.bottom <= dirty.top)
        dirty = rc;
    dirty.left = CLAMPI(dirty.left, 0, rc.right);
    dirty.top = CLAMPI(dirty.top, 0, rc.bottom);
    dirty.right = CLAMPI(dirty.right, dirty.left, rc.right);
    dirty.bottom = CLAMPI(dirty.bottom, dirty.top, rc.bottom);
    bool dirty_valid = dirty.right > dirty.left && dirty.bottom > dirty.top;
    if (!dirty_valid)
        dirty = rc;
    IntersectClipRect(dc, dirty.left, dirty.top, dirty.right, dirty.bottom);
    HGDIOBJ font = SelectObject(dc, P.rack_font);
    HGDIOBJ pen = SelectObject(dc, GetStockObject(DC_PEN));
    SetBkMode(dc, TRANSPARENT);
    SetDCBrushColor(dc, RGB(1, 0, 1));
    FillRect(dc, &rc, GetStockObject(DC_BRUSH));

    int count = rack_count(), slots = rack_visible_slots();
    ULONGLONG now = GetTickCount64();
    if (!rack_rope_cache_valid)
        rack_rope_stroke(dc, rc.right, 0, RGB(190, 204, 222));

    if (!count) {
        int cx = rc.right / 2, cy = rack_px(96);
        RECT back = {cx - rack_px(14), cy - rack_px(14), cx + rack_px(12), cy + rack_px(6)};
        RECT front = {cx - rack_px(8), cy - rack_px(8), cx + rack_px(18), cy + rack_px(12)};
        rack_box(dc, back, RGB(239, 243, 251), RGB(194, 207, 230), 5);
        rack_box(dc, front, RGB(250, 251, 253), RGB(124, 151, 201), 5);
        SelectObject(dc, P.rack_hint);
        RECT hint = {rack_px(20), rack_px(126), rc.right - rack_px(20), rc.bottom - rack_px(44)};
        SetTextColor(dc, RGB(112, 123, 144));
        DrawTextW(dc, T(RACK_HINT), -1, &hint, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    } else {
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        float position = rack_scroll_position(now);
        int first = P.rack_scroll_start ? rack_scroll_first(position) : P.rack_first;
        int last = P.rack_scroll_start ? rack_scroll_last(position, count)
                                       : P.rack_first + slots - 1;
        for (int index = first; index <= last; index++) {
            Pin *p = P.rack_items[index];
            RECT card = rack_card_rect_index(index, rc, now, 0);
            RECT damage = card, overlap;
            InflateRect(&damage, rack_px(4), rack_px(RACK_PIN_OFFSET + RACK_ROPE_SAG + RACK_ENTRY_DISTANCE + 4));
            if (!IntersectRect(&overlap, &damage, &dirty))
                continue;
            int cx = (card.left + card.right) / 2;
            bool selected = index == P.rack_selected;
            bool hot = P.rack_hover == index + 3, pressed = hot && P.rack_pressed == index + 3;
            int rope = rack_rope_y(cx, rc.right);
            int edge = P.rack_bottom ? card.bottom : card.top;

            COLORREF bg = RGB(255, 255, 255), border = RGB(255, 255, 255);
            COLORREF shadow_color = RGB(190, 198, 211);
            int card_radius = 8, photo_radius = 6;
            if (p->rack_style == RACK_STYLE_POLAROID) {
                bg = RGB(250, 248, 241);
                border = RGB(226, 218, 201);
                shadow_color = RGB(185, 178, 164);
                card_radius = 4;
                photo_radius = 2;
            } else if (p->rack_style == RACK_STYLE_FILMSTRIP) {
                bg = RGB(42, 46, 55);
                border = RGB(76, 84, 98);
                shadow_color = RGB(135, 141, 153);
                card_radius = 5;
                photo_radius = 2;
            }
            if (pressed)
                bg = p->rack_style == RACK_STYLE_FILMSTRIP ? RGB(55, 61, 73)
                     : p->rack_style == RACK_STYLE_POLAROID ? RGB(255, 252, 246) : RGB(248, 250, 255);
            if (selected || hot)
                border = RGB(104, 143, 224);
            RECT shadow = {card.left + rack_px(2), card.top + rack_px(3), card.right + rack_px(2), card.bottom + rack_px(3)};
            rack_box(dc, shadow, shadow_color, shadow_color, card_radius);
            rack_box(dc, card, bg, border, card_radius);
            int inset_left, inset_top, inset_right, inset_bottom;
            rack_card_insets(p, &inset_left, &inset_top, &inset_right, &inset_bottom);
            RECT photo = {card.left + inset_left, card.top + inset_top,
                          card.right - inset_right, card.bottom - inset_bottom};
            int photo_state = SaveDC(dc);
            HRGN photo_clip = photo_state ? CreateRoundRectRgn(photo.left * scale, photo.top * scale,
                                                               photo.right * scale, photo.bottom * scale,
                                                               rack_px(photo_radius) * scale, rack_px(photo_radius) * scale) : NULL;
            if (photo_clip)
                SelectClipRgn(dc, photo_clip);
            StretchBlt(dc, photo.left, photo.top, photo.right - photo.left, photo.bottom - photo.top,
                       p->thumb.dc, 0, 0, p->thumb.w, p->thumb.h, SRCCOPY);
            if (photo_state)
                RestoreDC(dc, photo_state);
            if (photo_clip)
                DeleteObject(photo_clip);
            if (p->rack_style == RACK_STYLE_FILMSTRIP) {
                int hole_w = rack_px(4), hole_h = rack_px(5), hole_step = rack_px(12);
                for (int y = card.top + rack_px(8); y + hole_h < card.bottom - rack_px(4); y += hole_step) {
                    RECT hole = {card.left + rack_px(3), y, card.left + rack_px(3) + hole_w, y + hole_h};
                    rack_box(dc, hole, RGB(185, 192, 204), RGB(185, 192, 204), 2);
                    hole.left = card.right - rack_px(3) - hole_w;
                    hole.right = card.right - rack_px(3);
                    rack_box(dc, hole, RGB(185, 192, 204), RGB(185, 192, 204), 2);
                }
            }

            RECT peg = {cx - rack_px(4), P.rack_bottom ? edge - rack_px(7) : rope - rack_px(3),
                        cx + rack_px(4), P.rack_bottom ? rope + rack_px(3) : edge + rack_px(7)};
            rack_box(dc, peg, RGB(246, 249, 253), RGB(183, 197, 214), 4);
            RECT grip = {cx - rack_px(1), peg.top + rack_px(4), cx + rack_px(2), peg.bottom - rack_px(4)};
            rack_box(dc, grip, RGB(190, 210, 238), RGB(190, 210, 238), 2);
        }
    }

    for (int i = 0; i < 3; i++) {
        RECT b = rack_button(i);
        bool enabled = i == 2 || (i == 0 ? P.rack_first > 0 : P.rack_first + slots < count);
        bool hot = P.rack_hover == i && enabled, pressed = hot && P.rack_pressed == i;
        if (!hot && !pressed)
            continue;
        COLORREF bg = i == 2 ? RGB(255, 235, 237) : pressed ? RGB(224, 232, 248) : RGB(236, 241, 250);
        rack_box(dc, b, bg, bg, 8);
        SetDCPenColor(dc, i == 2 ? RGB(195, 62, 79) : RGB(83, 97, 122));
        int x = (b.left + b.right) / 2, y = (b.top + b.bottom) / 2, d = rack_px(4);
        if (i == 2) {
            MoveToEx(dc, x - d, y - d, NULL); LineTo(dc, x + d + 1, y + d + 1);
            MoveToEx(dc, x + d, y - d, NULL); LineTo(dc, x - d - 1, y + d + 1);
        } else {
            int dir = i == 0 ? -1 : 1;
            POINT arrow[] = {{x - dir * d / 2, y - d}, {x + dir * d / 2, y}, {x - dir * d / 2, y + d}};
            Polyline(dc, arrow, COUNTOF(arrow));
        }
    }
    RestoreDC(dc, saved);

    Img *source = scale == aa_scale ? &rack_supersample : &P.rack_img;
    const uint32_t key = (uint32_t)RGB(1, 0, 1);
    const unsigned samples = (unsigned)(scale * scale);
    for (int y = dirty.top; y < dirty.bottom; y++) {
        const uint32_t *row = source->px + (size_t)(y * scale) * source->w;
        uint32_t *out = P.rack_img.px + (size_t)y * rc.right;
        for (int x = dirty.left; x < dirty.right; x++) {
            unsigned covered = 0, red = 0, green = 0, blue = 0;
            if (scale == aa_scale) {
                const uint32_t *pixel = row + (size_t)x * 2;
                uint32_t color = pixel[0] & 0x00FFFFFFu;
                if (color != key) {
                    covered++;
                    red += (color >> 16) & 255u;
                    green += (color >> 8) & 255u;
                    blue += color & 255u;
                }
                color = pixel[1] & 0x00FFFFFFu;
                if (color != key) {
                    covered++;
                    red += (color >> 16) & 255u;
                    green += (color >> 8) & 255u;
                    blue += color & 255u;
                }
                color = pixel[source->w] & 0x00FFFFFFu;
                if (color != key) {
                    covered++;
                    red += (color >> 16) & 255u;
                    green += (color >> 8) & 255u;
                    blue += color & 255u;
                }
                color = pixel[source->w + 1] & 0x00FFFFFFu;
                if (color != key) {
                    covered++;
                    red += (color >> 16) & 255u;
                    green += (color >> 8) & 255u;
                    blue += color & 255u;
                }
            } else {
                uint32_t color = row[x] & 0x00FFFFFFu;
                if (color != key) {
                    covered = 1;
                    red = (color >> 16) & 255u;
                    green = (color >> 8) & 255u;
                    blue = color & 255u;
                }
            }
            uint32_t pixel = ((covered * 255u + samples / 2u) / samples << 24) |
                             ((red + samples / 2u) / samples << 16) |
                             ((green + samples / 2u) / samples << 8) |
                             ((blue + samples / 2u) / samples);
            if (rack_rope_cache_valid && x >= rack_rope_image_rect.left && x < rack_rope_image_rect.right &&
                y >= rack_rope_image_rect.top && y < rack_rope_image_rect.bottom) {
                const uint32_t *rope = rack_rope_image.px +
                                       (size_t)(y - rack_rope_image_rect.top) * rack_rope_image.w +
                                       (x - rack_rope_image_rect.left);
                pixel = rack_over(pixel, *rope);
            }
            out[x] = pixel;
        }
    }

    RECT window;
    if (GetWindowRect(h, &window)) {
        POINT dest = {window.left, window.top}, src = {0, 0};
        SIZE size = {rc.right, rc.bottom};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        HDC screen = GetDC(NULL);
        if (screen) {
            BOOL updated = FALSE;
            if (dirty_valid) {
                UPDATELAYEREDWINDOWINFO info = {0};
                info.cbSize = sizeof info;
                info.hdcDst = screen;
                info.pptDst = &dest;
                info.psize = &size;
                info.hdcSrc = P.rack_img.dc;
                info.pptSrc = &src;
                info.pblend = &blend;
                info.dwFlags = ULW_ALPHA;
                info.prcDirty = &dirty;
                updated = UpdateLayeredWindowIndirect(h, &info);
            }
            if (!updated)
                UpdateLayeredWindow(h, screen, &dest, &size, P.rack_img.dc, &src, 0, &blend, ULW_ALPHA);
            ReleaseDC(NULL, screen);
        }
    }
    (void)target;
    (void)font;
    (void)pen;
    EndPaint(h, &ps);
}

static LRESULT CALLBACK rack_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_SHOWWINDOW:
        if (!wp) {
            P.rack_hover = P.rack_pressed = -1;
            P.rack_tracking = false;
            if (GetCapture() == h)
                ReleaseCapture();
        }
        break;
    case WM_PAINT: rack_paint(h); return 0;
    case WM_TIMER:
        if (wp == TIMER_RACK_TRACK) {
            rack_track();
            return 0;
        }
        break;
    case WM_NCCALCSIZE:
        if (wp)
            return 0;
        break;
    case WM_NCACTIVATE: return DefWindowProcW(h, m, wp, -1);
    case WM_MOUSEMOVE: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        int hover = rack_target(pt);
        if (P.rack_down && (wp & MK_LBUTTON) && !P.rack_reorder) {
            int dx = pt.x - P.rack_down_pt.x, dy = pt.y - P.rack_down_pt.y;
            if (dx * dx + dy * dy >= rack_px(16) * rack_px(16))
                P.rack_reorder = true;
        }
        if (P.rack_reorder) {
            if (hover != P.rack_hover) {
                int old = P.rack_hover;
                P.rack_hover = hover;
                rack_invalidate_target(h, old);
                rack_invalidate_target(h, hover);
            }
            return 0;
        }
        if (hover != P.rack_hover) {
            int old = P.rack_hover;
            P.rack_hover = hover;
            rack_invalidate_target(h, old);
            rack_invalidate_target(h, hover);
        }
        if (!P.rack_tracking) {
            TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, h, 0};
            P.rack_tracking = TrackMouseEvent(&track);
        }
        return 0;
    }
    case WM_MOUSELEAVE: {
        int old = P.rack_hover;
        P.rack_tracking = false;
        P.rack_hover = -1;
        rack_invalidate_target(h, old);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(h, &pt);
            SetCursor(LoadCursorW(NULL, rack_hit(pt) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_NCHITTEST: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(h, &pt);
        return rack_target(pt) >= 0 ? HTCLIENT : HTTRANSPARENT;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        Pin *p = rack_hit(pt);
        P.rack_down = p ? p->hwnd : NULL;
        P.rack_down_pt = pt;
        P.rack_reorder = false;
        P.rack_pressed = rack_target(pt);
        P.rack_selected = rack_index(p);
        SetFocus(h);
        InvalidateRect(h, NULL, FALSE);
        SetCapture(h);
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        HWND down = P.rack_down;
        int pressed = P.rack_pressed;
        bool reorder = P.rack_reorder;
        P.rack_down = NULL;
        P.rack_pressed = -1;
        P.rack_reorder = false;
        ReleaseCapture();
        RECT r;
        GetClientRect(h, &r);
        if (!rect_has(&r, pt.x, pt.y))
            return 0;
        int button = rack_target(pt);
        if (button >= 0 && button < 3 && button == pressed) {
            if (button == 2)
                rack_dismiss();
            else
                rack_scroll_to(P.rack_first + (button == 0 ? -rack_slots() : rack_slots()));
        } else if (pressed >= 3 && button >= 3) {
            Pin *from = pin_of(down), *to = rack_hit(pt);
            if (reorder && from && to && from != to) {
                rack_move(from, to);
                P.rack_selected = rack_index(from);
                if (P.rack_selected < P.rack_first || P.rack_selected >= P.rack_first + rack_slots())
                    P.rack_first = P.rack_selected;
            } else if (!reorder && from && from == to) {
                rack_restore(from);
                SetForegroundWindow(from->hwnd);
            }
        }
        rack_refresh();
        return 0;
    }
    case WM_CAPTURECHANGED:
        P.rack_down = NULL;
        P.rack_pressed = -1;
        P.rack_reorder = false;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        rack_scroll_to(P.rack_first + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1));
        rack_refresh();
        return 0;
    case WM_DPICHANGED:
        rack_layout_monitor(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST));
        rack_refresh();
        return 0;
    case WM_RBUTTONUP: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        Pin *p = rack_hit(pt);
        ClientToScreen(h, &pt);
        rack_context(p, pt);
        rack_refresh();
        return 0;
    }
    case WM_SETFOCUS:
        if (P.rack_selected < 0 && rack_count())
            P.rack_selected = P.rack_first;
        rack_refresh();
        return 0;
    case WM_KEYDOWN: {
        int count = rack_count();
        if (wp == VK_ESCAPE) {
            rack_dismiss();
        } else if (count && (wp == VK_LEFT || wp == VK_RIGHT || wp == VK_HOME || wp == VK_END)) {
            if (P.rack_selected < 0) P.rack_selected = P.rack_first;
            if (wp == VK_LEFT) P.rack_selected = MAXI(0, P.rack_selected - 1);
            if (wp == VK_RIGHT) P.rack_selected = MINI(count - 1, P.rack_selected + 1);
            if (wp == VK_HOME) P.rack_selected = 0;
            if (wp == VK_END) P.rack_selected = count - 1;
            rack_scroll_to(CLAMPI(P.rack_selected, 0, MAXI(0, count - rack_slots())));
            rack_refresh();
        } else if ((wp == VK_RETURN || wp == VK_DELETE) && P.rack_selected >= 0) {
            Pin *p = rack_at(P.rack_selected);
            if (p && wp == VK_RETURN)
                rack_restore(p);
            else if (p)
                DestroyWindow(p->hwnd);
        }
        return 0;
    }
    case WM_CLOSE: rack_dismiss(); return 0;
    case WM_NCDESTROY:
        KillTimer(h, TIMER_RACK_TRACK);
        P.rack = P.rack_down = NULL;
        DeleteObject(P.rack_rope_pen);
        P.rack_rope_pen = NULL;
        img_destroy(&rack_rope_image);
        rack_rope_cache_valid = rack_rope_cache_attempted = false;
        rack_rope_cache_width = rack_rope_cache_height = rack_rope_cache_dpi = 0;
        if (rack_gdiplus_started)
            GdiplusShutdown(rack_gdiplus_token);
        rack_gdiplus_started = rack_gdiplus_attempted = false;
        rack_gdiplus_token = 0;
        img_destroy(&P.rack_img);
        img_destroy(&rack_supersample);
        DeleteObject(P.rack_font);
        DeleteObject(P.rack_hint);
        P.rack_font = P.rack_hint = NULL;
        P.rack_dpi = 0;
        P.rack_hover = P.rack_pressed = -1;
        P.rack_scroll_start = 0;
        P.rack_scroll_from = P.rack_scroll_to = 0.f;
        P.rack_tracking = false;
        P.rack_open = P.rack_revealed = P.rack_global_hidden = false;
        P.rack_first = 0;
        P.rack_monitor = NULL;
        P.rack_anim_start = P.rack_peek_until = 0;
        break;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static bool rack_show(HWND pin)
{
    RECT pin_rect = {0};
    HMONITOR monitor = NULL;
    if (pin && IsWindow(pin) && GetWindowRect(pin, &pin_rect))
        monitor = MonitorFromRect(&pin_rect, MONITOR_DEFAULTTONEAREST);
    else {
        POINT cursor;
        GetCursorPos(&cursor);
        monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    }
    if (!P.rack || monitor != P.rack_monitor)
        rack_layout_monitor(monitor);
    if (!P.rack) {
        P.rack_hover = P.rack_pressed = P.rack_selected = -1;
        P.rack = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED,
                                L"SnapRail.rack", T(RACK_TITLE), WS_POPUP,
                                P.rack_open_x, P.rack_hidden_y, P.rack_width, P.rack_height,
                                P.daemon, NULL, P.inst, NULL);
        if (!P.rack)
            return false;
        SetWindowPos(P.rack, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    P.rack_open = true;
    P.rack_global_hidden = false;
    rack_pass_through(true);
    ShowWindow(P.rack, SW_SHOWNOACTIVATE);
    SetWindowPos(P.rack, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetTimer(P.rack, TIMER_RACK_TRACK, 16, NULL);
    P.rack_peek_until = GetTickCount64() + RACK_PEEK_MS;
    rack_set_revealed(true, false);
    rack_refresh();
    return true;
}

void pin_rack_bottom(bool bottom)
{
    P.rack_bottom = bottom;
    if (P.rack && IsWindow(P.rack))
        rack_layout_monitor(P.rack_monitor);
}


static void rack_store(Pin *p, RECT restore)
{
    if (p->stored || !rack_show(p->hwnd))
        return;
    int at = 0;
    Pin *q;
    for (q = P.list; q && q != p; q = q->next)
        at += q->stored;
    if (q != p || !rack_reserve(P.rack_count + 1))
        return;
    float fit = fminf((float)rack_px(RACK_CARD_MAX_W) / p->img.w, (float)rack_px(RACK_CARD_MAX_H) / p->img.h);
    int w = MAXI(1, (int)lroundf(p->img.w * fit)), h = MAXI(1, (int)lroundf(p->img.h * fit));
    if (!img_create(&p->thumb, w, h))
        return;
    SetStretchBltMode(p->thumb.dc, HALFTONE);
    SetBrushOrgEx(p->thumb.dc, 0, 0, NULL);
    if (!StretchBlt(p->thumb.dc, 0, 0, w, h, p->img.dc, 0, 0, p->img.w, p->img.h, SRCCOPY)) {
        img_destroy(&p->thumb);
        return;
    }
    p->restore_rect = restore;
    p->rack_shift_px = 0.f;
    p->rack_shift_start = 0;
    p->rack_sway_start = GetTickCount64();
    p->rack_swaying = true;
    rack_insert(p, at);
    p->label_rc = (RECT){0};
    KillTimer(p->hwnd, TIMER_LABEL);
    ShowWindow(p->hwnd, SW_HIDE);
    P.rack_first = at / rack_slots() * rack_slots();
    rack_refresh();
}
static float pin_scale(Pin *p) { return (float)GetDpiForWindow(p->hwnd) / 96.f; }

static HFONT label_font(float s)
{
    return CreateFontW(-(int)lroundf(12.f * s), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, T(FONT));
}

/* Stretched at the fast quality while zooming, into the pin frame buffer. */
static bool enlarged(Pin *p, const RECT *rc)
{
    return rc->right >= p->img.w && (rc->right != p->img.w || rc->bottom != p->img.h);
}

static void label_changed(Pin *p, RECT place)
{
    RECT rc;
    GetClientRect(p->hwnd, &rc);
    InvalidateRect(p->hwnd, enlarged(p, &rc) ? NULL : &place, FALSE);
}

static void flash_label(Pin *p, const WCHAR *text)
{
    lstrcpynW(p->label, text, COUNTOF(p->label));
    int len = lstrlenW(p->label);
    if (len && p->label[len - 1] == L'\n')
        p->label[--len] = 0;
    float s = pin_scale(p);
    int pad = (int)lroundf(6.f * s);
    HDC dc = GetDC(p->hwnd);
    HFONT f = label_font(s);
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(dc, p->label, len, &sz);
    SelectObject(dc, of);
    DeleteObject(f);
    ReleaseDC(p->hwnd, dc);
    RECT was = p->label_rc;
    p->label_rc = (RECT){0, 0, sz.cx + pad * 2, sz.cy + pad};
    p->label_s = s;
    SetTimer(p->hwnd, TIMER_LABEL, 900, NULL);
    label_changed(p, rect_union(was, p->label_rc));
}

static void set_zoom(Pin *p, float z, POINT anchor)
{
    float maxz = fminf(16.f, 16000.f / (float)MAXI(p->img.w, p->img.h));
    z = fmaxf(0.05f, fminf(z, maxz));
    RECT wr;
    GetWindowRect(p->hwnd, &wr);
    float fx = (float)(anchor.x - wr.left) / (float)MAXI(1, wr.right - wr.left);
    float fy = (float)(anchor.y - wr.top) / (float)MAXI(1, wr.bottom - wr.top);
    int nw = MAXI(8, (int)lroundf((float)p->img.w * z)), nh = MAXI(8, (int)lroundf((float)p->img.h * z));
    int nx = anchor.x - (int)lroundf(fx * (float)nw), ny = anchor.y - (int)lroundf(fy * (float)nh);
    p->zoom = z;
    SetWindowPos(p->hwnd, NULL, nx, ny, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
    if (nw != wr.right - wr.left || nh != wr.bottom - wr.top) {
        p->rough = nw < p->img.w && SetTimer(p->hwnd, TIMER_REST, 120, NULL);
        InvalidateRect(p->hwnd, NULL, FALSE);
    }
    WCHAR t[16];
    wsprintfW(t, L"%d%%", (int)lroundf(z * 100.f));
    flash_label(p, t);
}

static void set_alpha(Pin *p, int pct)
{
    p->alpha = CLAMPI(pct, 10, 100);
    LONG ex = GetWindowLongW(p->hwnd, GWL_EXSTYLE);
    if (p->alpha < 100) {
        if (!(ex & WS_EX_LAYERED))
            SetWindowLongW(p->hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        SetLayeredWindowAttributes(p->hwnd, 0, (BYTE)(p->alpha * 255 / 100), LWA_ALPHA);
    } else if (ex & WS_EX_LAYERED) {
        /* fully opaque again: drop the layered style, it costs composition work */
        SetWindowLongW(p->hwnd, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        RedrawWindow(p->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_FRAME);
    }
    WCHAR t[24];
    wsprintfW(t, T(PIN_OPACITY), p->alpha);
    flash_label(p, t);
}

static void pin_copy(Pin *p)
{
    bool copied = clip_put_image(P.daemon, p->img.px, p->img.w, p->img.w, p->img.h);
    flash_label(p, copied ? T(PIN_COPIED) : T(COPY_FAILED));
}

static void pin_free(Pin *p)
{
    img_destroy(&p->img);
    mem_free(p);
}

static void pin_save(Pin *p)
{
    /* The dialog runs a nested message loop in which this pin may be closed: while a save
     * is under way, WM_NCDESTROY leaves the picture and the Pin to it. */
    RECT bounds;
    if (p->saving || !GetWindowRect(p->hwnd, &bounds))
        return;
    WCHAR path[MAX_PATH * 2];
    p->saving = true;
    bool named = save_dialog(path, COUNTOF(path), bounds.left + (bounds.right - bounds.left) / 2,
                             bounds.top + (bounds.bottom - bounds.top) / 2);
    bool ok = named && image_save(path, p->img.px, p->img.w, p->img.w, p->img.h);
    p->saving = false;
    if (!p->hwnd)
        pin_free(p);
    else if (named)
        flash_label(p, ok ? T(PIN_SAVED) : T(PIN_SAVE_FAILED));
}

static void pin_edit(Pin *p)
{
    if (!p->saving && !p->drag && !p->stored && !ov_active() &&
        !image_edit_begin(p->img.px, p->img.w, p->img.h, p->hwnd, MonitorFromWindow(p->hwnd, MONITOR_DEFAULTTONEAREST)))
        MessageBeep(MB_ICONWARNING);
}

bool pin_replace_image(HWND window, Img *img)
{
    for (Pin *p = P.list; p; p = p->next) {
        if (p->hwnd != window || p->saving || p->img.w != img->w || p->img.h != img->h)
            continue;
        img_destroy(&p->img);
        p->img = *img;
        img_destroy(&p->thumb);
        InvalidateRect(window, NULL, FALSE);
        return true;
    }
    return false;
}

bool pin_bounds(HWND window, RECT *bounds)
{
    return pin_of(window) && GetWindowRect(window, bounds);
}

void pin_restore(HWND window, HWND behind, int dx, int dy)
{
    RECT bounds;
    if (!pin_bounds(window, &bounds))
        return;
    bool order = behind && IsWindow(behind);
    SetWindowPos(window, behind, bounds.left + dx, bounds.top + dy, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | (order ? 0 : SWP_NOZORDER));
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

static void pin_menu(Pin *p, POINT at)
{
    HMENU m = CreatePopupMenu();
    if (!m)
        return;
    AppendMenuW(m, MF_STRING, CM_COPY, T(PM_COPY));
    AppendMenuW(m, MF_STRING | (p->saving ? MF_GRAYED : 0), CM_SAVE, T(PM_SAVE));
    AppendMenuW(m, MF_STRING | (ov_active() || p->saving ? MF_GRAYED : 0), CM_EDIT, T(PM_EDIT));
    if (ocr_there)
        AppendMenuW(m, MF_STRING, CM_OCR, T(PM_OCR));
    AppendMenuW(m, MF_STRING | (p->zoom == 1.f && p->alpha == 100 ? MF_GRAYED : 0), CM_RESET, T(PM_RESET));
    AppendMenuW(m, MF_STRING | (P.top_all ? MF_CHECKED : 0), CM_TOP_ALL, T(PM_TOP_ALL));
    AppendMenuW(m, MF_STRING | (p->top ? MF_CHECKED : 0), CM_TOP, T(PM_TOP));
    AppendMenuW(m, MF_STRING, CM_STORE, T(PM_STORE));
    AppendMenuW(m, MF_STRING, CM_RACK, T(RACK_TITLE));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, CM_CLOSE, T(PM_CLOSE));
    AppendMenuW(m, MF_STRING, CM_CLOSE_ALL, T(M_CLOSE_PINS));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, CM_SETTINGS, T(M_SETTINGS)); /* a way in that does not need the tray icon */
    HWND h = p->hwnd;
    SetForegroundWindow(h);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, at.x, at.y, 0, h, NULL);
    DestroyMenu(m);
    if (pin_of(h) != p)
        return;
    PostMessageW(h, WM_NULL, 0, 0);
    switch (cmd) {
    case CM_COPY: pin_copy(p); break;
    case CM_SAVE: pin_save(p); break;
    case CM_EDIT: pin_edit(p); break;
    case CM_OCR: { /* the text of the picture as it was pinned, to the clipboard */
        RECT wr;
        GetWindowRect(h, &wr);
        ocr_picture(p->img.px, p->img.w, p->img.h, wr, NULL);
        break;
    }
    case CM_RESET: {
        RECT wr;
        GetWindowRect(h, &wr);
        POINT tl = {wr.left, wr.top};
        set_alpha(p, 100);
        set_zoom(p, 1.f, tl);
        break;
    }
    case CM_TOP_ALL:
        if (!pin_default_top_set(!P.top_all))
            flash_label(p, T(PIN_SAVE_FAILED));
        break;
    case CM_TOP:
        p->top = !p->top;
        pin_layer(p);
        break;
    case CM_CLOSE: DestroyWindow(h); break;
    case CM_CLOSE_ALL: pin_close_all(); break;
    case CM_SETTINGS: settings_open(NULL); break;
    case CM_RACK: rack_show(h); break;
    case CM_STORE: {
        RECT r;
        GetWindowRect(h, &r);
        rack_store(p, r);
        break;
    }
    }
}

static void paint_picture(Pin *p, HDC dc, const RECT *rc)
{
    if (rc->right == p->img.w && rc->bottom == p->img.h) {
        BitBlt(dc, 0, 0, rc->right, rc->bottom, p->img.dc, 0, 0, SRCCOPY);
    } else {
        SetStretchBltMode(dc, enlarged(p, rc) || p->rough ? COLORONCOLOR : HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchBlt(dc, 0, 0, rc->right, rc->bottom, p->img.dc, 0, 0, p->img.w, p->img.h, SRCCOPY);
    }
}

/* An outline, so a pin stands out from what is behind it: the accent color on the pin in use. Its last row
 * is where the frame reaches into the window (for the shadow). DWM shows the frame through pixels without
 * alpha, which is how GDI paints, so that row is drawn from a pixel that has it. */
static void paint_outline(Pin *p, HDC dc, const RECT *rc)
{
    uint32_t c = GetForegroundWindow() == p->hwnd ? 0xFF1A8CFF : 0xFF808080;
    HBRUSH edge = CreateSolidBrush(RGB(c >> 16 & 0xFF, c >> 8 & 0xFF, c & 0xFF));
    FrameRect(dc, rc, edge);
    DeleteObject(edge);
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 1, 1, 1, 32, BI_RGB}};
    SetStretchBltMode(dc, COLORONCOLOR); /* HALFTONE drops the alpha */
    StretchDIBits(dc, 0, rc->bottom - 1, rc->right, 1, 0, 0, 1, 1, &c, &bi, DIB_RGB_COLORS, SRCCOPY);
}

static bool pin_frame_reserve(int width, int height)
{
    if (P.pin_frame.dc && width <= P.pin_frame.w && height <= P.pin_frame.h)
        return true;

    int cap_w = MAXI(width, P.pin_frame.w + P.pin_frame.w / 2);
    int cap_h = MAXI(height, P.pin_frame.h + P.pin_frame.h / 2);
    Img next = {0};
    if (!img_create(&next, cap_w, cap_h)) {
        img_destroy(&next);
        if (cap_w == width && cap_h == height)
            return false;
        if (!img_create(&next, width, height)) {
            img_destroy(&next);
            return false;
        }
    }
    img_destroy(&P.pin_frame);
    P.pin_frame = next;
    return true;
}

static void paint_frame(Pin *p, HDC dc, const RECT *rc)
{
    paint_picture(p, dc, rc);
    paint_outline(p, dc, rc);
    if (rect_empty(&p->label_rc))
        return;
    HFONT f = label_font(p->label_s);
    HGDIOBJ old = SelectObject(dc, f);
    SetDCBrushColor(dc, RGB(32, 32, 32));
    FillRect(dc, &p->label_rc, GetStockObject(DC_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, p->label, -1, &p->label_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    DeleteObject(f);
}

static void paint(Pin *p)
{
    PAINTSTRUCT ps;
    HDC target = BeginPaint(p->hwnd, &ps);
    RECT rc;
    GetClientRect(p->hwnd, &rc);
    if (pin_frame_reserve(rc.right, rc.bottom)) {
        paint_frame(p, P.pin_frame.dc, &rc);
        BitBlt(target, ps.rcPaint.left, ps.rcPaint.top,
               ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top,
               P.pin_frame.dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
    } else {
        paint_frame(p, target, &rc);
    }
    EndPaint(p->hwnd, &ps);
}

static LRESULT CALLBACK pin_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_NCCREATE) {
        Pin *np = ((CREATESTRUCTW *)lp)->lpCreateParams;
        np->hwnd = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)np);
    }
    Pin *p = pin_of(h);
    if (!p)
        return DefWindowProcW(h, m, wp, lp);
    switch (m) {
    case WM_NCCALCSIZE:
        if (wp)
            return 0; /* no non-client area: the image is the whole window */
        break;
    case WM_NCHITTEST:
        return HTCLIENT;
    case WM_NCACTIVATE:
        return DefWindowProcW(h, m, wp, -1); /* do not repaint a frame we do not have */
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = mm->ptMinTrackSize.y = 1;
        mm->ptMaxTrackSize.x = mm->ptMaxTrackSize.y = 32000;
        return 0;
    }
    case WM_SYSCOMMAND: {
        UINT c = (UINT)(wp & 0xFFF0);
        if (c == SC_MAXIMIZE || c == SC_MINIMIZE || c == SC_SIZE || c == SC_RESTORE)
            return 0;
        break;
    }
    case WM_DPICHANGED:
        return 0; /* keep physical pixel size across monitors */
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATE: /* the outline changes color; posted, as GetForegroundWindow is right only after the activation */
        PostMessageW(h, WM_APP_OUTLINE, 0, 0);
        break;
    case WM_APP_OUTLINE: { /* straight onto the window: nothing else is painted for it */
        RECT rc;
        GetClientRect(h, &rc);
        HDC dc = GetDC(h);
        ExcludeClipRect(dc, 0, 0, p->label_rc.right, p->label_rc.bottom);
        paint_outline(p, dc, &rc);
        ReleaseDC(h, dc);
        return 0;
    }
    case WM_PAINT:
        paint(p);
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(h);
        p->drag = true;
        GetCursorPos(&p->drag_pt);
        {
            RECT wr;
            GetWindowRect(h, &wr);
            p->win_pt.x = wr.left;
            p->win_pt.y = wr.top;
            p->restore_rect = wr;
        }
        return 0;
    case WM_MOUSEMOVE:
        if (p->drag) {
            POINT c;
            GetCursorPos(&c);
            SetWindowPos(h, NULL, p->win_pt.x + c.x - p->drag_pt.x, p->win_pt.y + c.y - p->drag_pt.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            if (!P.rack || !IsWindowVisible(P.rack))
                rack_show(h);
            else if (P.rack_open && !P.rack_global_hidden && rack_edge_hot(c, NULL))
                rack_track();
        }
        return 0;
    case WM_LBUTTONUP:
        if (p->drag) {
            p->drag = false;
            ReleaseCapture();
            POINT at;
            RECT r;
            GetCursorPos(&at);
            if (P.rack && IsWindowVisible(P.rack) && GetWindowRect(P.rack, &r) && rect_has(&r, at.x, at.y))
                rack_store(p, p->restore_rect);
        }
        return 0;
    case WM_CAPTURECHANGED:
        p->drag = false;
        return 0;
    case WM_LBUTTONDBLCLK:
        DestroyWindow(h);
        return 0;
    case WM_MOUSEWHEEL: {
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        if (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) {
            set_alpha(p, p->alpha + (d > 0 ? 10 : -10));
        } else {
            POINT c = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            float z = p->zoom * (d > 0 ? 1.1f : 1.f / 1.1f);
            if ((p->zoom < 1.f && z > 1.f) || (p->zoom > 1.f && z < 1.f) || fabsf(z - 1.f) < 0.02f)
                z = 1.f; /* always stop at 100% on the way through */
            set_zoom(p, z, c);
        }
        return 0;
    }
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        UINT mods = (ctrl ? MOD_CONTROL : 0) | (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0) |
                    (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0);
        unsigned action = editor_binding((UINT)wp, mods);
        if (wp == VK_ESCAPE)
            DestroyWindow(h);
        else if (wp == VK_SPACE && !mods && !(lp & (1u << 30)))
            pin_edit(p);
        else if (action == BK_COPY + 1)
            pin_copy(p);
        else if (action == BK_SAVE + 1)
            pin_save(p);
        else if (mods == MOD_CONTROL && wp == 'H') {
            RECT r;
            GetWindowRect(h, &r);
            rack_store(p, r);
        } else if (m == WM_SYSKEYDOWN)
            return DefWindowProcW(h, m, wp, lp);
        return 0;
    }
    case WM_CONTEXTMENU: {
        POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (at.x == -1 && at.y == -1) {
            RECT wr;
            GetWindowRect(h, &wr);
            at.x = wr.left;
            at.y = wr.top;
        }
        pin_menu(p, at);
        return 0;
    }
    case WM_TIMER:
        if (wp == TIMER_LABEL) {
            KillTimer(h, TIMER_LABEL);
            label_changed(p, p->label_rc);
            p->label_rc = (RECT){0};
        } else if (wp == TIMER_REST) {
            KillTimer(h, TIMER_REST);
            if (p->rough) {
                p->rough = false;
                RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
                GdiFlush();
                DwmFlush();
            }
        }
        return 0;
    case WM_NCDESTROY: {
        RemovePropW(h, L"NonRudeHWND");
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        if (image_edit_pin() == h)
            image_edit_pin_destroyed(h);
        Pin **pp = &P.list;
        while (*pp && *pp != p)
            pp = &(*pp)->next;
        if (*pp) { /* not listed yet = creation failed; pin_add frees it */
            if (p->stored)
                rack_remove(p);
            *pp = p->next;
            P.count--;
            img_destroy(&p->thumb);
            p->hwnd = NULL;
            if (!p->saving)
                pin_free(p);
            if (!P.list)
                img_destroy(&P.pin_frame);
            if (!P.list && P.rack)
                DestroyWindow(P.rack);
            else
                rack_refresh();
        }
        return 0;
    }
    }
    return DefWindowProcW(h, m, wp, lp);
}

bool pin_init(HINSTANCE inst, HWND daemon)
{
    P.inst = inst;
    P.daemon = daemon;
    P.top_all = true; /* until the settings say otherwise */
    WNDCLASSW wc = {0};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = pin_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_SIZEALL);
    wc.lpszClassName = L"SnapRail.pin";
    if (!RegisterClassW(&wc))
        return false;
    wc.style = 0;
    wc.lpfnWndProc = rack_proc;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"SnapRail.rack";
    return RegisterClassW(&wc) != 0;
}

bool pin_try_add(Img *img, int x, int y, bool at_cursor)
{
    Pin *p = mem_alloc(sizeof *p);
    if (!p)
        return false;
    p->img = *img;
    p->zoom = 1.f;
    p->alpha = 100;
    p->top = P.top_all;
    p->rack_style = RACK_STYLE_CLASSIC;
    int w = p->img.w, h = p->img.h;
    if (at_cursor) {
        POINT c = {0, 0};
        GetCursorPos(&c);
        MONITORINFO mi = {sizeof mi};
        if (!GetMonitorInfoW(MonitorFromPoint(c, MONITOR_DEFAULTTONEAREST), &mi)) {
            mem_free(p);
            return false;
        }
        RECT wa = mi.rcWork;
        float fit = fminf(0.9f * (float)(wa.right - wa.left) / (float)w, 0.9f * (float)(wa.bottom - wa.top) / (float)h);
        if (fit < 1.f) {
            p->zoom = fit;
            w = MAXI(8, (int)lroundf((float)w * fit));
            h = MAXI(8, (int)lroundf((float)h * fit));
        }
        x = CLAMPI((int)c.x - w / 2, (int)wa.left, (int)wa.right - w);
        y = CLAMPI((int)c.y - h / 2, (int)wa.top, (int)wa.bottom - h);
    }
    /* WS_CAPTION (non-client area removed in WM_NCCALCSIZE) gives the native DWM shadow. */
    HWND hw = CreateWindowExW((p->top ? WS_EX_TOPMOST : 0) | WS_EX_TOOLWINDOW, L"SnapRail.pin", L"SnapRail", WS_POPUP | WS_CAPTION, x, y, w,
                              h, NULL, NULL, P.inst, p);
    if (!hw) {
        mem_free(p);
        return false;
    }
    memset(img, 0, sizeof *img);
    p->next = P.list;
    P.list = p;
    P.count++;
    MARGINS mg = {0, 0, 0, 1};
    DwmExtendFrameIntoClientArea(hw, &mg);
    DWORD corner = 1; /* DWMWCP_DONOTROUND */
    DwmSetWindowAttribute(hw, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof corner);
    BOOL still = TRUE; /* it is there at once: no opening or closing animation */
    DwmSetWindowAttribute(hw, DWMWA_TRANSITIONS_FORCEDISABLED, &still, sizeof still);
    SetPropW(hw, L"NonRudeHWND", (HANDLE)1);
    SetWindowPos(hw, p->top ? HWND_TOPMOST : HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_NOACTIVATE);
    pin_reveal(p, p->next);
    SetForegroundWindow(hw);
    return true;
}

bool pin_add(Img *img, int x, int y, bool at_cursor)
{
    if (pin_try_add(img, x, y, at_cursor))
        return true;
    img_destroy(img);
    return false;
}

void pin_also_save(int x, int y)
{
    if (P.list) {
        const Img *img = &P.list->img;
        also_save(img->px, img->w, img->h, x + img->w / 2, y + img->h / 2);
    }
}

bool pin_any_visible(void)
{
    if (image_edit_pin())
        return true;
    if (P.rack && P.rack_open && P.rack_revealed && !P.rack_global_hidden)
        return true;
    for (Pin *p = P.list; p; p = p->next)
        if (IsWindowVisible(p->hwnd))
            return true;
    return false;
}

void pin_toggle_all(void)
{
    bool any_visible = pin_any_visible();
    if (any_visible) {
        if (image_edit_pin()) {
            ov_leave(LEAVE_CLOSE);
            if (image_edit_pin())
                return;
        }
        if (P.rack && P.rack_open) {
            P.rack_global_hidden = true;
            rack_set_revealed(false, false);
            rack_pass_through(true);
            ShowWindow(P.rack, SW_HIDE);
        }
        for (Pin *p = P.list; p; p = p->next)
            ShowWindow(p->hwnd, SW_HIDE);
    } else if (P.rack && P.rack_open) {
        P.rack_global_hidden = false;
        ShowWindow(P.rack, SW_SHOWNOACTIVATE);
        P.rack_peek_until = GetTickCount64() + RACK_PEEK_MS;
        rack_set_revealed(true, false);
        rack_refresh();
    }
    if (!any_visible && P.list)
        pin_reveal(P.list, NULL);
}

void pin_close_all(void)
{
    while (P.list)
        DestroyWindow(P.list->hwnd);
}

int pin_count(void) { return P.count; }
