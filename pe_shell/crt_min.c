#include "win32_min.h"

void* memset(void* dst, int val, SIZE_T n) {
    BYTE* p = (BYTE*)dst;
    while (n--) *p++ = (BYTE)val;
    return dst;
}

void* memcpy(void* dst, const void* src, SIZE_T n) {
    BYTE* d = (BYTE*)dst;
    const BYTE* s = (const BYTE*)src;
    while (n--) *d++ = *s++;
    return dst;
}

int wstr_len(const WCHAR* s) {
    int n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

void wstr_copy(WCHAR* dst, const WCHAR* src, int max_chars) {
    if (!dst || max_chars <= 0) return;
    int i = 0;
    if (src) {
        while (i < max_chars - 1 && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = 0;
}

void wstr_cat(WCHAR* dst, const WCHAR* src, int max_chars) {
    int len = wstr_len(dst);
    if (len < max_chars) {
        wstr_copy(dst + len, src, max_chars - len);
    }
}

BOOL wstr_eq(const WCHAR* a, const WCHAR* b) {
    if (!a || !b) return FALSE;
    return _wcsicmp(a, b) == 0;
}

static BOOL g_has_msyh = FALSE;

void LoadPixelUiFont(void) {
    if (AddFontResourceW(L"X:\\Windows\\Fonts\\msyh.ttc") > 0) {
        g_has_msyh = TRUE;
    } else if (AddFontResourceW(L"X:\\Windows\\Fonts\\simhei.ttf") > 0) {
        g_has_msyh = TRUE;
    }
}

HFONT MakeUiFont(int pxHeight, int weight) {
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -pxHeight;
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wstr_copy(lf.lfFaceName, g_has_msyh ? L"Microsoft YaHei" : L"Segoe UI", 32);
    return CreateFontIndirectW(&lf);
}

void DrawRoundBox(HDC hdc, int l, int t, int r, int b, int rad, COLORREF fill, COLORREF border, int borderW) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = (borderW > 0) ? CreatePen(PS_SOLID, borderW, border) : (HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    if (rad > 0) {
        RoundRect(hdc, l, t, r, b, rad, rad);
    } else {
        Rectangle(hdc, l, t, r, b);
    }
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    if (borderW > 0) DeleteObject(pen);
}

void DrawGradRect(HDC hdc, int l, int t, int r, int b, COLORREF c1, COLORREF c2, BOOL vertical) {
    TRIVERTEX v[2];
    v[0].x = l;
    v[0].y = t;
    v[0].Red   = (WORD)((c1 & 0xFF) << 8);
    v[0].Green = (WORD)(((c1 >> 8) & 0xFF) << 8);
    v[0].Blue  = (WORD)(((c1 >> 16) & 0xFF) << 8);
    v[0].Alpha = 0xFF00;

    v[1].x = r;
    v[1].y = b;
    v[1].Red   = (WORD)((c2 & 0xFF) << 8);
    v[1].Green = (WORD)(((c2 >> 8) & 0xFF) << 8);
    v[1].Blue  = (WORD)(((c2 >> 16) & 0xFF) << 8);
    v[1].Alpha = 0xFF00;

    GRADIENT_RECT gr = { 0, 1 };
    GradientFill(hdc, v, 2, &gr, 1, vertical ? GRADIENT_FILL_RECT_V : GRADIENT_FILL_RECT_H);
}

void LaunchExe(LPCWSTR cmdLine, LPCWSTR workDir, BOOL useCmdPos) {
    WCHAR buf[1024];
    wstr_copy(buf, cmdLine, 1024);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNORMAL;
    if (useCmdPos) {
        si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE;
        si.dwX = 10;
        si.dwY = 10;
        si.dwXSize = 1060;
        si.dwYSize = 1280;
    }
    if (CreateProcessW(NULL, buf, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, workDir, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}
