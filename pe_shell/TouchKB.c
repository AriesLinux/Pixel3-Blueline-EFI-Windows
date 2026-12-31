#include "win32_min.h"

#define KB_HEIGHT        710
#define MAX_KEYS         70
#define TIMER_AUTO       1
#define TIMER_REPEAT_1   2
#define TIMER_REPEAT_N   3

#define KT_CHAR   0   /* printable ASCII char */
#define KT_VK     1   /* special virtual key */
#define KT_SHIFT  2
#define KT_CTRL   3
#define KT_ALT    4
#define KT_SYM    5   /* toggle ABC / ?123 */
#define KT_HIDE   6

typedef struct {
    RECT  rc;
    WCHAR label[12];
    WCHAR shiftLabel[12];
    char  ch;
    char  shiftCh;
    BYTE  vk;
    BYTE  type;
    BYTE  extended;
    BYTE  repeatable;
} KeyDef;

static HINSTANCE g_hInst = NULL;
static HWND      g_hwnd = NULL;
static int       g_scrW = 1080;
static int       g_scrH = 2160;
static BOOL      g_visible = FALSE;
static BOOL      g_symPage = FALSE;
static int       g_shiftState = 0; /* 0=off, 1=sticky, 2=capslock */
static BOOL      g_ctrlOn = FALSE;
static BOOL      g_altOn  = FALSE;
static int       g_pressedIdx = -1;
static DWORD     g_lastShiftTap = 0;
static BOOL      g_manualOverride = FALSE;
static HWND      g_dismissedFg = NULL;
static HWND      g_lastFg = NULL;

static KeyDef    g_keys[MAX_KEYS];
static int       g_keyCount = 0;

static HFONT     g_fontBig = NULL;
static HFONT     g_fontMed = NULL;
static HFONT     g_fontSmall = NULL;

typedef struct {
    char ch;
    BYTE vk;
    BYTE shift;
} AsciiMap;

static const AsciiMap g_asciiMap[] = {
    {'`', VK_OEM_3, 0}, {'~', VK_OEM_3, 1},
    {'1', '1', 0}, {'!', '1', 1},
    {'2', '2', 0}, {'@', '2', 1},
    {'3', '3', 0}, {'#', '3', 1},
    {'4', '4', 0}, {'$', '4', 1},
    {'5', '5', 0}, {'%', '5', 1},
    {'6', '6', 0}, {'^', '6', 1},
    {'7', '7', 0}, {'&', '7', 1},
    {'8', '8', 0}, {'*', '8', 1},
    {'9', '9', 0}, {'(', '9', 1},
    {'0', '0', 0}, {')', '0', 1},
    {'-', VK_OEM_MINUS, 0}, {'_', VK_OEM_MINUS, 1},
    {'=', VK_OEM_PLUS,  0}, {'+', VK_OEM_PLUS,  1},
    {'[', VK_OEM_4, 0}, {'{', VK_OEM_4, 1},
    {']', VK_OEM_6, 0}, {'}', VK_OEM_6, 1},
    {'\\', VK_OEM_5, 0}, {'|', VK_OEM_5, 1},
    {';', VK_OEM_1, 0}, {':', VK_OEM_1, 1},
    {'\'', VK_OEM_7, 0}, {'"', VK_OEM_7, 1},
    {',', VK_OEM_COMMA, 0}, {'<', VK_OEM_COMMA, 1},
    {'.', VK_OEM_PERIOD, 0}, {'>', VK_OEM_PERIOD, 1},
    {'/', VK_OEM_2, 0}, {'?', VK_OEM_2, 1},
    {' ', VK_SPACE, 0},
    {0, 0, 0}
};

static void FillKeyInput(INPUT* in, BYTE vk, BOOL up, BOOL extended) {
    memset(in, 0, sizeof(INPUT));
    in->type = INPUT_KEYBOARD;
    in->ki.wVk = vk;
    in->ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in->ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (extended ? KEYEVENTF_EXTENDEDKEY : 0);
}

static void SendVkWithMods(BYTE vk, BOOL needShift, BOOL extended) {
    INPUT seq[12];
    int n = 0;
    BOOL useCtrl = g_ctrlOn;
    BOOL useAlt  = g_altOn;

    if (useCtrl)   FillKeyInput(&seq[n++], VK_CONTROL, FALSE, FALSE);
    if (useAlt)    FillKeyInput(&seq[n++], VK_MENU, FALSE, FALSE);
    if (needShift) FillKeyInput(&seq[n++], VK_SHIFT, FALSE, FALSE);

    FillKeyInput(&seq[n++], vk, FALSE, extended);
    FillKeyInput(&seq[n++], vk, TRUE,  extended);

    if (needShift) FillKeyInput(&seq[n++], VK_SHIFT, TRUE, FALSE);
    if (useAlt)    FillKeyInput(&seq[n++], VK_MENU, TRUE, FALSE);
    if (useCtrl)   FillKeyInput(&seq[n++], VK_CONTROL, TRUE, FALSE);

    SendInput((UINT)n, seq, sizeof(INPUT));

    if (g_shiftState == 1) g_shiftState = 0;
    if (g_ctrlOn) g_ctrlOn = FALSE;
    if (g_altOn)  g_altOn  = FALSE;
}

static void SendCharKey(char ch) {
    if (ch >= 'a' && ch <= 'z') {
        SendVkWithMods((BYTE)('A' + (ch - 'a')), FALSE, FALSE);
        return;
    }
    if (ch >= 'A' && ch <= 'Z') {
        SendVkWithMods((BYTE)ch, TRUE, FALSE);
        return;
    }
    for (int i = 0; g_asciiMap[i].ch != 0; i++) {
        if (g_asciiMap[i].ch == ch) {
            SendVkWithMods(g_asciiMap[i].vk, g_asciiMap[i].shift ? TRUE : FALSE, FALSE);
            return;
        }
    }
}

static void AddKey(int x, int y, int w, int h, LPCWSTR lbl, LPCWSTR slbl,
                   char ch, char sch, BYTE vk, BYTE type, BYTE ext, BYTE rep) {
    if (g_keyCount >= MAX_KEYS) return;
    KeyDef* k = &g_keys[g_keyCount++];
    k->rc.left = x; k->rc.top = y; k->rc.right = x + w; k->rc.bottom = y + h;
    wstr_copy(k->label, lbl, 12);
    wstr_copy(k->shiftLabel, slbl ? slbl : lbl, 12);
    k->ch = ch; k->shiftCh = sch ? sch : ch;
    k->vk = vk; k->type = type; k->extended = ext; k->repeatable = rep;
}

static void BuildLayout(void) {
    g_keyCount = 0;
    int W = g_scrW;
    int pad = 8;
    int y = 10;

    /* Row 0: Function / Nav bar (10 keys, height 92) */
    {
        int h = 92;
        int n = 10;
        int usable = W - pad * (n + 1);
        int kw = usable / n;
        int x = pad;
        const WCHAR* lbls[10] = { L"Esc", L"Tab", L"Ctrl", L"Alt", L"Home", L"End", L"\x2190", L"\x2191", L"\x2193", L"\x2192" };
        BYTE vks[10]  = { VK_ESCAPE, VK_TAB, VK_CONTROL, VK_MENU, VK_HOME, VK_END, VK_LEFT, VK_UP, VK_DOWN, VK_RIGHT };
        BYTE tps[10]  = { KT_VK, KT_VK, KT_CTRL, KT_ALT, KT_VK, KT_VK, KT_VK, KT_VK, KT_VK, KT_VK };
        BYTE exts[10] = { 0, 0, 0, 0, 1, 1, 1, 1, 1, 1 };
        BYTE reps[10] = { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1 };
        for (int i = 0; i < n; i++) {
            int w = (i == n - 1) ? (W - pad - x) : kw;
            AddKey(x, y, w, h, lbls[i], lbls[i], 0, 0, vks[i], tps[i], exts[i], reps[i]);
            x += w + pad;
        }
        y += h + pad;
    }

    if (!g_symPage) {
        /* Row 1: Numbers 1-0 */
        int h1 = 104;
        const char* r1  = "1234567890";
        const char* r1s = "!@#$%^&*()";
        int kw = (W - pad * 11) / 10;
        int x = pad;
        for (int i = 0; i < 10; i++) {
            WCHAR a[2] = {(WCHAR)r1[i], 0}, b[2] = {(WCHAR)r1s[i], 0};
            int w = (i == 9) ? (W - pad - x) : kw;
            AddKey(x, y, w, h1, a, b, r1[i], r1s[i], 0, KT_CHAR, 0, 0);
            x += w + pad;
        }
        y += h1 + pad;

        /* Row 2: Q-P */
        int h2 = 112;
        const char* r2  = "qwertyuiop";
        const char* r2s = "QWERTYUIOP";
        x = pad;
        for (int i = 0; i < 10; i++) {
            WCHAR a[2] = {(WCHAR)r2[i], 0}, b[2] = {(WCHAR)r2s[i], 0};
            int w = (i == 9) ? (W - pad - x) : kw;
            AddKey(x, y, w, h2, a, b, r2[i], r2s[i], 0, KT_CHAR, 0, 0);
            x += w + pad;
        }
        y += h2 + pad;

        /* Row 3: A-L + \ */
        int h3 = 112;
        const char* r3  = "asdfghjkl\\";
        const char* r3s = "ASDFGHJKL|";
        x = pad;
        for (int i = 0; i < 10; i++) {
            WCHAR a[2] = {(WCHAR)r3[i], 0}, b[2] = {(WCHAR)r3s[i], 0};
            int w = (i == 9) ? (W - pad - x) : kw;
            AddKey(x, y, w, h3, a, b, r3[i], r3s[i], 0, KT_CHAR, 0, 0);
            x += w + pad;
        }
        y += h3 + pad;

        /* Row 4: Shift + Z-M + Backspace */
        int h4 = 112;
        int shW = (int)(kw * 1.45f);
        int bsW = W - pad * 10 - shW - kw * 7;
        x = pad;
        AddKey(x, y, shW, h4, L"\x21E7 Shift", L"CAPS", 0, 0, VK_SHIFT, KT_SHIFT, 0, 0);
        x += shW + pad;
        const char* r4  = "zxcvbnm";
        const char* r4s = "ZXCVBNM";
        for (int i = 0; i < 7; i++) {
            WCHAR a[2] = {(WCHAR)r4[i], 0}, b[2] = {(WCHAR)r4s[i], 0};
            AddKey(x, y, kw, h4, a, b, r4[i], r4s[i], 0, KT_CHAR, 0, 0);
            x += kw + pad;
        }
        AddKey(x, y, bsW, h4, L"\x232B", L"\x232B", 0, 0, VK_BACK, KT_VK, 0, 1);
        y += h4 + pad;
    } else {
        /* Symbol & Function page (?123) */
        int kw = (W - pad * 11) / 10;
        const char* rows[3] = {
            "!@#$%^&*()",
            "-_=+[]{}\\|",
            ";:'\",./?~`"
        };
        int hs[3] = { 104, 112, 112 };
        for (int r = 0; r < 3; r++) {
            int x = pad;
            for (int i = 0; i < 10; i++) {
                WCHAR a[2] = {(WCHAR)rows[r][i], 0};
                int w = (i == 9) ? (W - pad - x) : kw;
                AddKey(x, y, w, hs[r], a, a, rows[r][i], rows[r][i], 0, KT_CHAR, 0, 0);
                x += w + pad;
            }
            y += hs[r] + pad;
        }
        /* Row 4: F1-F8 + Del + Backspace */
        int h4 = 112;
        int x = pad;
        for (int i = 0; i < 8; i++) {
            WCHAR lbl[4];
            _snwprintf(lbl, 4, L"F%d", i + 1);
            AddKey(x, y, kw, h4, lbl, lbl, 0, 0, (BYTE)(VK_F1 + i), KT_VK, 0, 0);
            x += kw + pad;
        }
        AddKey(x, y, kw, h4, L"Del", L"Del", 0, 0, VK_DELETE, KT_VK, 1, 1);
        x += kw + pad;
        AddKey(x, y, W - pad - x, h4, L"\x232B", L"\x232B", 0, 0, VK_BACK, KT_VK, 0, 1);
        y += h4 + pad;
    }

    /* Row 5 (Bottom row): ?123/ABC, :, /, Space, ., Enter, Hide */
    {
        int h5 = KB_HEIGHT - y - 10;
        int x = pad;
        int wSym = 152, wColon = 88, wSlash = 88, wDot = 88, wEnter = 178, wHide = 104;
        int wSpace = W - pad * 8 - (wSym + wColon + wSlash + wDot + wEnter + wHide);

        AddKey(x, y, wSym, h5, g_symPage ? L"ABC" : L"?123", g_symPage ? L"ABC" : L"?123", 0, 0, 0, KT_SYM, 0, 0);
        x += wSym + pad;
        AddKey(x, y, wColon, h5, L":", L";", ':', ';', 0, KT_CHAR, 0, 0);
        x += wColon + pad;
        AddKey(x, y, wSlash, h5, L"/", L"-", '/', '-', 0, KT_CHAR, 0, 0);
        x += wSlash + pad;
        AddKey(x, y, wSpace, h5, L"\x7A7A\x683C Space", L"Space", ' ', ' ', VK_SPACE, KT_CHAR, 0, 1);
        x += wSpace + pad;
        AddKey(x, y, wDot, h5, L".", L"_", '.', '_', 0, KT_CHAR, 0, 0);
        x += wDot + pad;
        AddKey(x, y, wEnter, h5, L"\x21B5 \x56DE\x8F66", L"\x21B5", 0, 0, VK_RETURN, KT_VK, 0, 0);
        x += wEnter + pad;
        AddKey(x, y, W - pad - x, h5, L"\x2228", L"\x2228", 0, 0, 0, KT_HIDE, 0, 0);
    }
}

static void SetKbVisible(BOOL show) {
    if (g_visible == show) return;
    g_visible = show;
    if (show) {
        int y = g_scrH - TASKBAR_HEIGHT - KB_HEIGHT;
        SetWindowPos(g_hwnd, HWND_TOPMOST, 0, y, g_scrW, KB_HEIGHT, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_hwnd, NULL, FALSE);
    } else {
        ShowWindow(g_hwnd, SW_HIDE);
        KillTimer(g_hwnd, TIMER_REPEAT_1);
        KillTimer(g_hwnd, TIMER_REPEAT_N);
        g_pressedIdx = -1;
    }
}

static BOOL IsTextInputWindow(HWND fg) {
    if (!fg || fg == g_hwnd) return FALSE;
    WCHAR cls[64];
    cls[0] = 0;
    GetClassNameW(fg, cls, 64);
    if (wstr_eq(cls, L"ConsoleWindowClass")) return TRUE;
    if (wstr_eq(cls, L"Notepad")) return TRUE;
    if (wstr_eq(cls, PIXEL_INPUT_CLASS)) return TRUE;
    if (wstr_eq(cls, L"#32770")) return TRUE;
    return FALSE;
}

static BOOL IsDesktopWindow(HWND fg) {
    if (!fg) return FALSE;
    WCHAR cls[64];
    cls[0] = 0;
    GetClassNameW(fg, cls, 64);
    return wstr_eq(cls, PIXEL_DESK_CLASS);
}

static void ExecuteKey(int idx) {
    if (idx < 0 || idx >= g_keyCount) return;
    KeyDef* k = &g_keys[idx];
    switch (k->type) {
    case KT_CHAR: {
        char c = (g_shiftState > 0) ? k->shiftCh : k->ch;
        SendCharKey(c);
        break;
    }
    case KT_VK:
        SendVkWithMods(k->vk, (g_shiftState > 0) ? TRUE : FALSE, k->extended ? TRUE : FALSE);
        break;
    case KT_SHIFT: {
        DWORD now = GetTickCount();
        if (g_shiftState == 0) {
            g_shiftState = 1;
            g_lastShiftTap = now;
        } else if (g_shiftState == 1 && (now - g_lastShiftTap) < 450) {
            g_shiftState = 2;
        } else {
            g_shiftState = 0;
        }
        break;
    }
    case KT_CTRL:
        g_ctrlOn = !g_ctrlOn;
        break;
    case KT_ALT:
        g_altOn = !g_altOn;
        break;
    case KT_SYM:
        g_symPage = !g_symPage;
        BuildLayout();
        break;
    case KT_HIDE:
        g_manualOverride = FALSE;
        g_dismissedFg = GetForegroundWindow();
        SetKbVisible(FALSE);
        break;
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static int HitTestKey(int x, int y) {
    for (int i = 0; i < g_keyCount; i++) {
        RECT* r = &g_keys[i].rc;
        if (x >= r->left && x <= r->right && y >= r->top && y <= r->bottom) {
            return i;
        }
    }
    return -1;
}

static void PaintKB(HDC hdc) {
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    /* Background */
    DrawGradRect(mem, 0, 0, w, h, RGB(24, 28, 36), RGB(17, 20, 26), TRUE);
    /* Top accent border */
    DrawRoundBox(mem, 0, 0, w, 3, 0, RGB(59, 130, 246), 0, 0);

    SetBkMode(mem, TRANSPARENT);

    for (int i = 0; i < g_keyCount; i++) {
        KeyDef* k = &g_keys[i];
        COLORREF bg = RGB(45, 51, 63);
        COLORREF bd = RGB(66, 74, 90);
        COLORREF fg = RGB(241, 245, 249);
        HFONT fnt = g_fontBig;

        if (k->type == KT_VK || k->type == KT_SYM || k->type == KT_HIDE ||
            k->type == KT_SHIFT || k->type == KT_CTRL || k->type == KT_ALT) {
            bg = RGB(35, 40, 50);
            fnt = g_fontMed;
        }
        if (k->type == KT_VK && k->vk == VK_RETURN) {
            bg = RGB(37, 99, 235);
            bd = RGB(96, 165, 250);
            fnt = g_fontMed;
        }
        if (k->type == KT_HIDE) {
            bg = RGB(71, 35, 42);
            bd = RGB(153, 60, 74);
        }
        if (k->type == KT_SHIFT && g_shiftState == 1) {
            bg = RGB(37, 99, 235); bd = RGB(147, 197, 253);
        } else if (k->type == KT_SHIFT && g_shiftState == 2) {
            bg = RGB(217, 119, 6); bd = RGB(251, 191, 36);
        }
        if (k->type == KT_CTRL && g_ctrlOn) {
            bg = RGB(22, 163, 74); bd = RGB(134, 239, 172);
        }
        if (k->type == KT_ALT && g_altOn) {
            bg = RGB(147, 51, 234); bd = RGB(216, 180, 254);
        }
        if (i == g_pressedIdx) {
            bg = RGB(59, 130, 246);
            bd = RGB(191, 219, 254);
            fg = RGB(255, 255, 255);
        }
        if (k->rc.bottom - k->rc.top <= 94) {
            fnt = g_fontSmall;
        }

        DrawRoundBox(mem, k->rc.left, k->rc.top, k->rc.right, k->rc.bottom, 16, bg, bd, 1);

        LPCWSTR text = (g_shiftState > 0) ? k->shiftLabel : k->label;
        if (k->type == KT_SHIFT) {
            text = (g_shiftState == 2) ? L"CAPS" : ((g_shiftState == 1) ? L"\x21E7 ON" : L"\x21E7 Shift");
        }
        SelectObject(mem, fnt);
        SetTextColor(mem, fg);
        RECT tr = k->rc;
        DrawTextW(mem, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT KbWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintKB(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        int y = GET_Y_LPARAM(lp);
        int idx = HitTestKey(x, y);
        if (idx >= 0) {
            g_pressedIdx = idx;
            SetCapture(hwnd);
            ExecuteKey(idx);
            if (g_visible && idx >= 0 && idx < g_keyCount && g_keys[idx].repeatable) {
                SetTimer(hwnd, TIMER_REPEAT_1, 380, NULL);
            }
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        KillTimer(hwnd, TIMER_REPEAT_1);
        KillTimer(hwnd, TIMER_REPEAT_N);
        if (g_pressedIdx >= 0) {
            g_pressedIdx = -1;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_TIMER:
        if (wp == TIMER_REPEAT_1) {
            KillTimer(hwnd, TIMER_REPEAT_1);
            if (g_pressedIdx >= 0 && g_pressedIdx < g_keyCount && g_keys[g_pressedIdx].repeatable) {
                ExecuteKey(g_pressedIdx);
                SetTimer(hwnd, TIMER_REPEAT_N, 65, NULL);
            }
        } else if (wp == TIMER_REPEAT_N) {
            if (g_pressedIdx >= 0 && g_pressedIdx < g_keyCount && g_keys[g_pressedIdx].repeatable) {
                ExecuteKey(g_pressedIdx);
            } else {
                KillTimer(hwnd, TIMER_REPEAT_N);
            }
        } else if (wp == TIMER_AUTO) {
            HWND fg = GetForegroundWindow();
            if (fg != g_lastFg) {
                g_lastFg = fg;
                if (fg != g_dismissedFg) {
                    g_dismissedFg = NULL;
                }
                if (IsTextInputWindow(fg)) {
                    g_manualOverride = FALSE;
                    if (!g_visible) SetKbVisible(TRUE);
                } else if (IsDesktopWindow(fg)) {
                    if (g_visible && !g_manualOverride) {
                        SetKbVisible(FALSE);
                    }
                }
            } else if (IsTextInputWindow(fg) && !g_visible && fg != g_dismissedFg) {
                SetKbVisible(TRUE);
            }
            /* Keep keyboard strictly topmost whenever visible */
            if (g_visible) {
                int y = g_scrH - TASKBAR_HEIGHT - KB_HEIGHT;
                SetWindowPos(hwnd, HWND_TOPMOST, 0, y, g_scrW, KB_HEIGHT, SWP_NOACTIVATE);
            }
        }
        return 0;

    case WM_PIXEL_TOGGLE_KB:
        if (g_visible) {
            g_manualOverride = FALSE;
            g_dismissedFg = GetForegroundWindow();
            SetKbVisible(FALSE);
        } else {
            g_manualOverride = TRUE;
            g_dismissedFg = NULL;
            SetKbVisible(TRUE);
        }
        return 0;

    case WM_PIXEL_SHOW_KB:
        g_manualOverride = TRUE;
        g_dismissedFg = NULL;
        SetKbVisible(TRUE);
        return 0;

    case WM_PIXEL_HIDE_KB:
        g_manualOverride = FALSE;
        g_dismissedFg = GetForegroundWindow();
        SetKbVisible(FALSE);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void WinMainCRTStartup(void) {
    HANDLE mtx = CreateMutexW(NULL, TRUE, L"Global\\Pixel3TouchKB_Mutex");
    if (mtx && GetLastError() == 183) { /* ERROR_ALREADY_EXISTS */
        HWND old = FindWindowW(PIXEL_KB_CLASS, NULL);
        if (old) PostMessageW(old, WM_PIXEL_TOGGLE_KB, 0, 0);
        ExitProcess(0);
    }

    g_hInst = GetModuleHandleW(NULL);
    LoadPixelUiFont();
    g_scrW = GetSystemMetrics(SM_CXSCREEN);
    g_scrH = GetSystemMetrics(SM_CYSCREEN);
    if (g_scrW < 400) g_scrW = 1080;
    if (g_scrH < 600) g_scrH = 2160;

    g_fontBig   = MakeUiFont(42, FW_SEMIBOLD);
    g_fontMed   = MakeUiFont(30, FW_SEMIBOLD);
    g_fontSmall = MakeUiFont(25, FW_BOLD);

    BuildLayout();

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = KbWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = PIXEL_KB_CLASS;
    RegisterClassExW(&wc);

    int y = g_scrH - TASKBAR_HEIGHT - KB_HEIGHT;
    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        PIXEL_KB_CLASS, L"Pixel3 TouchKB",
        WS_POPUP,
        0, y, g_scrW, KB_HEIGHT,
        NULL, NULL, g_hInst, NULL
    );

    SetTimer(g_hwnd, TIMER_AUTO, 220, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ExitProcess(0);
}
