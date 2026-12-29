/* panel_draw.inc: the F10 panel as one opaque GDI bitmap copied onto the back buffer (the technique of overlay_banner). Included at the end of overlay.c. */
#define PANEL_LINES (PN_VISIBLE + 7)

static struct {
    HDC dc;
    HBITMAP bmp;
    unsigned *px;
    int w, h, have;
    D3DFORMAT fmt;
    IDirect3DSurface9 *sys, *def;
    pn_view shown;
} P;

static void panel_free(void)
{
    if (P.sys) IDirect3DSurface9_Release(P.sys);
    if (P.def) IDirect3DSurface9_Release(P.def);
    if (P.dc) DeleteDC(P.dc);
    if (P.bmp) DeleteObject(P.bmp);
    memset(&P, 0, sizeof P);
}

static int panel_create(IDirect3DDevice9 *dev, int w, int h, D3DFORMAT fmt)
{
    if (P.dc && P.w == w && P.h == h && P.fmt == fmt) return 1;
    panel_free();
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader, bi.bmiHeader.biWidth = w, bi.bmiHeader.biHeight = -h, bi.bmiHeader.biPlanes = 1, bi.bmiHeader.biBitCount = 32, bi.bmiHeader.biCompression = BI_RGB;
    HDC sdc = GetDC(NULL);
    P.dc = CreateCompatibleDC(sdc);
    P.bmp = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, (void **)&P.px, NULL, 0);
    ReleaseDC(NULL, sdc);
    if (!P.dc || !P.bmp || !P.px || FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, (UINT)w, (UINT)h, fmt, D3DPOOL_SYSTEMMEM, &P.sys, NULL)) ||
        FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, (UINT)w, (UINT)h, fmt, D3DPOOL_DEFAULT, &P.def, NULL))) {
        g_fail_tex++;
        r2_log("overlay: panel: cannot create the surface (%dx%d, format %d)", w, h, (int)fmt);
        panel_free();
        return 0;
    }
    SelectObject(P.dc, P.bmp);
    P.w = w, P.h = h, P.fmt = fmt;
    return 1;
}

static void panel_fill(int x, int y, int w, int h, unsigned argb)
{
    for (int yy = y < 0 ? 0 : y; yy < y + h && yy < P.h; yy++)
        for (int xx = x < 0 ? 0 : x; xx < x + w && xx < P.w; xx++) P.px[(size_t)yy * (size_t)P.w + (size_t)xx] = argb;
}

static void panel_text(const char *utf8, int x, int y, int w, int h, int px, int bold, COLORREF color, UINT fmt)
{
    wchar_t ws[220];
    if (!utf8[0] || MultiByteToWideChar(CP_UTF8, 0, utf8, -1, ws, 219) <= 0) return;
    HFONT f = gdi_font(px, bold ? 0 : 1, 0);
    if (!f) return;
    HGDIOBJ old = SelectObject(P.dc, f);
    SetBkMode(P.dc, TRANSPARENT);
    SetTextColor(P.dc, color);
    RECT rc = {x, y, x + w, y + h};
    DrawTextW(P.dc, ws, -1, &rc, fmt | DT_NOPREFIX);
    SelectObject(P.dc, old);
}

static void panel_paint(const pn_view *v, int rh)
{
    const UINT one = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
    int pad = rh / 2, w = P.w - 2 * pad, font = rh * 6 / 10, y = 0;
    panel_fill(0, 0, P.w, P.h, 0xFF0C0807u);
    panel_fill(0, 0, P.w, 3, 0xFFF4902Eu), panel_fill(0, P.h - 3, P.w, 3, 0xFFC8691Eu);
    panel_fill(0, 0, 3, P.h, 0xFFC8691Eu), panel_fill(P.w - 3, 0, 3, P.h, 0xFFC8691Eu);
    y = rh / 4;
    panel_text(v->title, pad, y, w, rh * 3 / 2, rh * 8 / 10, 1, RGB(0xF2, 0xE4, 0xCC), one);
    y += rh * 3 / 2;
    panel_text(v->target, pad, y, w, rh, font, 0, RGB(0xF4, 0x90, 0x2E), one);
    if (v->more_up) panel_text("\xE2\x96\xB2 mais", pad, y, w, rh, font * 8 / 10, 0, RGB(0x8E, 0x86, 0x7C), one | DT_RIGHT);
    y += rh;
    for (int i = 0; i < PN_VISIBLE; i++, y += rh) {
        if (i >= v->nrows) continue;
        if (i == v->sel) panel_fill(pad / 2, y, P.w - pad, rh, 0xFF7A2E12u), panel_fill(pad / 2, y, 5, rh, 0xFFF4902Eu);
        panel_text(v->rows[i].label, pad, y, v->rows[i].value[0] ? w * 3 / 4 : w, rh, font, i == v->sel, RGB(0xF2, 0xE4, 0xCC), one);
        panel_text(v->rows[i].value, pad + w / 2, y, w / 2, rh, font, 0, RGB(0xF4, 0xC0, 0x80), one | DT_RIGHT);
    }
    if (v->more_down) panel_text("\xE2\x96\xBC mais", pad, y, w, rh, font * 8 / 10, 0, RGB(0x8E, 0x86, 0x7C), one | DT_RIGHT);
    y += rh;
    panel_text(v->status, pad, y, w, rh, font, 1, RGB(0x86, 0xE3, 0x94), one);
    y += rh * 5 / 4;
    panel_text(v->hint, pad, y, w, P.h - y - 4, font * 8 / 10, 0, RGB(0x8E, 0x86, 0x7C), DT_WORDBREAK);
    for (size_t i = 0, n = (size_t)P.w * (size_t)P.h; i < n; i++) P.px[i] |= 0xFF000000u;   /* GDI text leaves the alpha byte at 0 */
}

void overlay_panel(void *vdev, const pn_view *v)
{
    IDirect3DDevice9 *dev = (IDirect3DDevice9 *)vdev;
    if (!dev || g_mode != 3) return;
    IDirect3DSurface9 *bb = NULL;
    D3DSURFACE_DESC desc;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    IDirect3DSurface9_GetDesc(bb, &desc);
    int rh = (int)desc.Height / 30;
    if (rh < 16) rh = 16;
    int h = rh * PANEL_LINES + rh * 3 / 2, w = rh * 22;
    if (w > (int)desc.Width) w = (int)desc.Width;
    if (h > (int)desc.Height) h = (int)desc.Height;
    if (panel_create(dev, w, h, desc.Format)) {
        if (!P.have || memcmp(&P.shown, v, sizeof *v)) {
            D3DLOCKED_RECT lr;
            panel_paint(v, rh);
            P.have = 0;
            if (SUCCEEDED(IDirect3DSurface9_LockRect(P.sys, &lr, NULL, 0))) {
                for (int y = 0; y < P.h; y++) memcpy((unsigned char *)lr.pBits + (size_t)y * (size_t)lr.Pitch, P.px + (size_t)y * (size_t)P.w, (size_t)P.w * 4);
                IDirect3DSurface9_UnlockRect(P.sys);
                if (SUCCEEDED(IDirect3DDevice9_UpdateSurface(dev, P.sys, NULL, P.def, NULL))) P.have = 1, P.shown = *v;
            }
        }
        if (P.have) {
            int x = ((int)desc.Width - P.w) / 2, y = ((int)desc.Height - P.h) / 2;
            RECT to = {x, y, x + P.w, y + P.h};
            IDirect3DDevice9_StretchRect(dev, P.def, NULL, bb, &to, D3DTEXF_NONE);
        }
    }
    IDirect3DSurface9_Release(bb);
}
