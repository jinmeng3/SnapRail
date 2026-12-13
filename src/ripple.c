#include "ripple.h"

void ripple_ellipse(HDC dc, RECT box, int inset, int corner, POINT p, int radius, COLORREF color)
{
    InflateRect(&box, -inset, -inset);
    int save = SaveDC(dc);
    if (!save)
        return;
    HRGN clip = CreateRoundRectRgn(box.left, box.top, box.right + 1, box.bottom + 1, corner, corner);
    if (!clip) {
        RestoreDC(dc, save);
        return;
    }
    int clipped = ExtSelectClipRgn(dc, clip, RGN_AND);
    DeleteObject(clip);
    if (clipped != ERROR && clipped != NULLREGION) {
        SelectObject(dc, GetStockObject(NULL_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, color);
        Ellipse(dc, p.x - radius, p.y - radius, p.x + radius, p.y + radius);
    }
    RestoreDC(dc, save);
}
