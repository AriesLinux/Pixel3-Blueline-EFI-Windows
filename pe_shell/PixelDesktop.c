#include "win32_min.h"

#define TIMER_CLOCK   1
#define TIMER_TASKS   2
#define MAX_TASKS     4
#define NUM_TILES     9

typedef struct {
    RECT     rc;
    LPCWSTR  title;
    LPCWSTR  sub;
    COLORREF accent;
    int      iconId;
} DeskTile;

typedef struct {
    HWND  hwnd;
    WCHAR title[40];
    RECT  rc;
    BOOL  active;
} TaskItem;

static HINSTANCE g_hInst = NULL;
static HWND      g_deskWnd = NULL;
static HWND      g_barWnd = NULL;
static int       g_scrW = 1080;
static int       g_scrH = 2160;
static int       g_pressedTile = -1;
static int       g_pressedBarBtn = -1; /* -1 none, 0=Home, 1..4=task, 10=Close, 11=KB */

static DeskTile  g_tiles[NUM_TILES];
static TaskItem  g_tasks[MAX_TASKS];
static int       g_taskCount = 0;

static RECT      g_rcHome, g_rcClose, g_rcKb;

static HFONT     g_fTitle = NULL;
static HFONT     g_fClock = NULL;
static HFONT     g_fInfo  = NULL;
static HFONT     g_fTile  = NULL;
static HFONT     g_fSub   = NULL;
static HFONT     g_fBar   = NULL;
static HFONT     g_fBarSm = NULL;

static void ToggleKB(void) {
    HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
    if (!kb) {
        LaunchExe(L"X:\\Windows\\System32\\TouchKB.exe", L"X:\\Windows\\System32", FALSE);
        Sleep(250);
        kb = FindWindowW(PIXEL_KB_CLASS, NULL);
        if (kb) PostMessageW(kb, WM_PIXEL_SHOW_KB, 0, 0);
    } else {
        PostMessageW(kb, WM_PIXEL_TOGGLE_KB, 0, 0);
    }
}

static void ShowKB(void) {
    HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
    if (kb) PostMessageW(kb, WM_PIXEL_SHOW_KB, 0, 0);
}

static BOOL EnumTasksProc(HWND hwnd, LPARAM lp) {
    (void)lp;
    if (g_taskCount >= MAX_TASKS) return FALSE;
    if (hwnd == g_deskWnd || hwnd == g_barWnd) return TRUE;
    if (!IsWindowVisible(hwnd)) return TRUE;
    LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != NULL) return TRUE;

    WCHAR cls[64];
    cls[0] = 0;
    GetClassNameW(hwnd, cls, 64);
    if (wstr_eq(cls, PIXEL_KB_CLASS) || wstr_eq(cls, PIXEL_DESK_CLASS) || wstr_eq(cls, PIXEL_BAR_CLASS))
        return TRUE;

    WCHAR title[128];
    title[0] = 0;
    GetWindowTextW(hwnd, title, 128);
    if (title[0] == 0) return TRUE;

    TaskItem* it = &g_tasks[g_taskCount++];
    it->hwnd = hwnd;
    if (wstr_eq(cls, L"ConsoleWindowClass")) {
        wstr_copy(it->title, L"CMD \x7EC8\x7AEF", 40);
    } else if (wstr_eq(cls, PIXEL_FM_CLASS)) {
        wstr_copy(it->title, L"\x6587\x4EF6\x7BA1\x7406", 40);
    } else if (wstr_eq(cls, L"Notepad")) {
        wstr_copy(it->title, L"\x8BB0\x4E8B\x672C", 40);
    } else if (wstr_eq(cls, L"RegEdit_RegEdit")) {
        wstr_copy(it->title, L"\x6CE8\x518C\x8868", 40);
    } else if (wstr_eq(cls, L"TaskManagerWindow")) {
        wstr_copy(it->title, L"\x4EFB\x52A1\x7BA1\x7406", 40);
    } else {
        wstr_copy(it->title, title, 18);
    }
    it->active = (hwnd == GetForegroundWindow());
    return TRUE;
}

static void RefreshTasks(void) {
    g_taskCount = 0;
    EnumWindows(EnumTasksProc, 0);

    int barY = 12;
    int barH = TASKBAR_HEIGHT - 24;
    g_rcHome.left = 10; g_rcHome.top = barY; g_rcHome.right = 164; g_rcHome.bottom = barY + barH;
    g_rcClose.left = g_scrW - 332; g_rcClose.top = barY; g_rcClose.right = g_scrW - 230; g_rcClose.bottom = barY + barH;
    g_rcKb.left = g_scrW - 220; g_rcKb.top = barY; g_rcKb.right = g_scrW - 10; g_rcKb.bottom = barY + barH;

    int areaL = g_rcHome.right + 10;
    int areaR = g_rcClose.left - 10;
    int areaW = areaR - areaL;
    if (g_taskCount > 0 && areaW > 60) {
        int gap = 8;
        int eachW = (areaW - gap * (g_taskCount - 1)) / g_taskCount;
        if (eachW > 240) eachW = 240;
        for (int i = 0; i < g_taskCount; i++) {
            g_tasks[i].rc.left   = areaL + i * (eachW + gap);
            g_tasks[i].rc.top    = barY;
            g_tasks[i].rc.right  = g_tasks[i].rc.left + eachW;
            g_tasks[i].rc.bottom = barY + barH;
        }
    }
}

static void MinimizeAllApps(void) {
    RefreshTasks();
    BOOL anyVisibleNotMin = FALSE;
    for (int i = 0; i < g_taskCount; i++) {
        if (!IsIconic(g_tasks[i].hwnd)) {
            anyVisibleNotMin = TRUE;
            break;
        }
    }
    for (int i = 0; i < g_taskCount; i++) {
        ShowWindow(g_tasks[i].hwnd, anyVisibleNotMin ? SW_MINIMIZE : SW_RESTORE);
    }
    if (anyVisibleNotMin) {
        HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
        if (kb) PostMessageW(kb, WM_PIXEL_HIDE_KB, 0, 0);
    } else if (g_taskCount > 0) {
        SetForegroundWindow(g_tasks[0].hwnd);
    }
}

static void LayoutTiles(void) {
    const WCHAR* titles[NUM_TILES] = {
        L"\x6587\x4EF6\x7BA1\x7406",   /* 文件管理 */
        L"\x547D\x4EE4\x63D0\x793A\x7B26", /* 命令提示符 */
        L"\x865A\x62DF\x952E\x76D8",   /* 虚拟键盘 */
        L"\x8BB0\x4E8B\x672C",         /* 记事本 */
        L"\x78C1\x76D8\x5206\x533A",   /* 磁盘分区 */
        L"\x4EFB\x52A1\x7BA1\x7406",   /* 任务管理 */
        L"\x6CE8\x518C\x8868",         /* 注册表 */
        L"\x91CD\x542F\x624B\x673A",   /* 重启手机 */
        L"\x5B89\x5168\x9000\x51FA"    /* 安全退出 */
    };
    const WCHAR* subs[NUM_TILES] = {
        L"TouchFM",
        L"cmd.exe",
        L"TouchKB",
        L"notepad.exe",
        L"diskpart",
        L"taskmgr.exe",
        L"regedit.exe",
        L"Reboot",
        L"No Shutdown"
    };
    COLORREF cols[NUM_TILES] = {
        RGB(245, 158, 11),  /* Amber - File Manager */
        RGB(16, 185, 129),  /* Emerald - CMD */
        RGB(59, 130, 246),  /* Blue - Keyboard */
        RGB(14, 165, 233),  /* Sky - Notepad */
        RGB(249, 115, 22),  /* Orange - Diskpart */
        RGB(168, 85, 247),  /* Purple - TaskMgr */
        RGB(99, 102, 241),  /* Indigo - Regedit */
        RGB(234, 179, 8),   /* Yellow - Reboot */
        RGB(239, 68, 68)    /* Red - Shutdown */
    };

    int margin = 36;
    int gap = 28;
    int topY = 330;
    int colW = (g_scrW - margin * 2 - gap * 2) / 3;
    int rowH = 310;

    for (int i = 0; i < NUM_TILES; i++) {
        int r = i / 3;
        int c = i % 3;
        g_tiles[i].rc.left   = margin + c * (colW + gap);
        g_tiles[i].rc.top    = topY + r * (rowH + gap);
        g_tiles[i].rc.right  = g_tiles[i].rc.left + colW;
        g_tiles[i].rc.bottom = g_tiles[i].rc.top + rowH;
        g_tiles[i].title     = titles[i];
        g_tiles[i].sub       = subs[i];
        g_tiles[i].accent    = cols[i];
        g_tiles[i].iconId    = i;
    }
}

static void DrawTileGlyph(HDC hdc, int cx, int cy, int iconId, COLORREF accent) {
    /* Icon badge circle/rounded square */
    DrawRoundBox(hdc, cx - 56, cy - 56, cx + 56, cy + 56, 28, accent, RGB(255, 255, 255), 0);

    const WCHAR* glyph = L"?";
    switch (iconId) {
    case 0: /* Folder vector */
        DrawRoundBox(hdc, cx - 32, cy - 22, cx - 4, cy - 8, 6, RGB(255, 255, 255), 0, 0);
        DrawRoundBox(hdc, cx - 32, cy - 14, cx + 32, cy + 26, 8, RGB(255, 255, 255), 0, 0);
        return;
    case 1: glyph = L">_"; break;
    case 2: glyph = L"KB"; break;
    case 3: glyph = L"TXT"; break;
    case 4: glyph = L"DSK"; break;
    case 5: glyph = L"CPU"; break;
    case 6: glyph = L"REG"; break;
    case 7: glyph = L"\x21BB"; break;
    case 8: glyph = L"OFF"; break;
    }
    SelectObject(hdc, g_fTile);
    SetTextColor(hdc, RGB(255, 255, 255));
    RECT r = { cx - 56, cy - 56, cx + 56, cy + 56 };
    DrawTextW(hdc, glyph, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static void PaintDesktop(HDC hdc) {
    RECT rc;
    GetClientRect(g_deskWnd, &rc);
    int w = rc.right, h = rc.bottom;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    /* Deep space modern gradient wallpaper */
    DrawGradRect(mem, 0, 0, w, h / 2, RGB(15, 23, 42), RGB(22, 38, 72), TRUE);
    DrawGradRect(mem, 0, h / 2, w, h, RGB(22, 38, 72), RGB(11, 17, 32), TRUE);

    SetBkMode(mem, TRANSPARENT);

    /* Header status card */
    int cardL = 36, cardT = 40, cardR = w - 36, cardB = 282;
    DrawRoundBox(mem, cardL, cardT, cardR, cardB, 28, RGB(24, 34, 56), RGB(56, 82, 130), 2);

    /* Title + Time */
    SYSTEMTIME st;
    GetLocalTime(&st);
    WCHAR timeBuf[32];
    _snwprintf(timeBuf, 32, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);

    SelectObject(mem, g_fTitle);
    SetTextColor(mem, RGB(248, 250, 252));
    RECT rTitle = { cardL + 30, cardT + 24, cardR - 260, cardT + 88 };
    DrawTextW(mem, L"Pixel 3 \x00B7 Windows PE", -1, &rTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(mem, g_fClock);
    SetTextColor(mem, RGB(96, 165, 250));
    RECT rTime = { cardR - 260, cardT + 20, cardR - 28, cardT + 90 };
    DrawTextW(mem, timeBuf, -1, &rTime, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    /* RAM & Drives line */
    MEMORYSTATUSEX ms;
    memset(&ms, 0, sizeof(ms));
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    DWORD usedMB  = (DWORD)((ms.ullTotalPhys - ms.ullAvailPhys) / (1024ULL * 1024ULL));
    DWORD totalMB = (DWORD)(ms.ullTotalPhys / (1024ULL * 1024ULL));

    WCHAR drvList[128];
    drvList[0] = 0;
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; i++) {
        if (mask & (1U << i)) {
            WCHAR item[8];
            _snwprintf(item, 8, L"%c: ", (WCHAR)('A' + i));
            wstr_cat(drvList, item, 128);
        }
    }

    WCHAR info1[256];
    _snwprintf(info1, 256, L"ARM64  |  \x5185\x5B58: %u / %u MB (%u%%)  |  \x78C1\x76D8: %s",
               usedMB, totalMB, ms.dwMemoryLoad, drvList);
    SelectObject(mem, g_fInfo);
    SetTextColor(mem, RGB(148, 163, 184));
    RECT rInfo1 = { cardL + 30, cardT + 104, cardR - 30, cardT + 154 };
    DrawTextW(mem, info1, -1, &rInfo1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    /* Helpful hint line */
    SetTextColor(mem, RGB(56, 189, 248));
    RECT rHint = { cardL + 30, cardT + 166, cardR - 30, cardT + 220 };
    DrawTextW(mem, L"\x63D0\x793A: \x5355\x51FB\x56FE\x6807\x6253\x5F00  |  \x70B9\x51FB\x547D\x4EE4\x884C\x81EA\x52A8\x5F39\x51FA\x952E\x76D8  |  \x53F3\x4E0B\x89D2\x968F\x65F6\x5207\x6362\x952E\x76D8",
              -1, &rHint, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    /* App Tiles */
    for (int i = 0; i < NUM_TILES; i++) {
        DeskTile* t = &g_tiles[i];
        COLORREF cardBg = (i == g_pressedTile) ? RGB(44, 66, 108) : RGB(24, 34, 56);
        COLORREF cardBd = (i == g_pressedTile) ? RGB(96, 165, 250) : RGB(48, 66, 102);
        DrawRoundBox(mem, t->rc.left, t->rc.top, t->rc.right, t->rc.bottom, 28, cardBg, cardBd, 2);

        int cx = (t->rc.left + t->rc.right) / 2;
        int cy = t->rc.top + 104;
        DrawTileGlyph(mem, cx, cy, t->iconId, t->accent);

        SelectObject(mem, g_fTile);
        SetTextColor(mem, RGB(241, 245, 249));
        RECT rt = { t->rc.left + 8, t->rc.top + 178, t->rc.right - 8, t->rc.top + 234 };
        DrawTextW(mem, t->title, -1, &rt, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        SelectObject(mem, g_fSub);
        SetTextColor(mem, RGB(148, 163, 184));
        RECT rs = { t->rc.left + 8, t->rc.top + 234, t->rc.right - 8, t->rc.bottom - 14 };
        DrawTextW(mem, t->sub, -1, &rs, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    /* Footer signature */
    SelectObject(mem, g_fSub);
    SetTextColor(mem, RGB(100, 116, 139));
    RECT rFoot = { 36, h - 70, w - 36, h - 20 };
    DrawTextW(mem, L"Google Pixel 3 (blueline) \x00B7 SDM845 UEFI + STFT0521 Native Touch",
              -1, &rFoot, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static void LaunchTileAction(int idx) {
    switch (idx) {
    case 0: /* TouchFM */
        LaunchExe(L"X:\\Windows\\System32\\TouchFM.exe", L"X:\\", FALSE);
        break;
    case 1: /* CMD */
        LaunchExe(L"X:\\Windows\\System32\\cmd.exe", L"X:\\", TRUE);
        ShowKB();
        break;
    case 2: /* Virtual Keyboard */
        ToggleKB();
        break;
    case 3: /* Notepad */
        LaunchExe(L"X:\\Windows\\System32\\notepad.exe", L"X:\\", FALSE);
        break;
    case 4: /* Diskpart */
        LaunchExe(L"X:\\Windows\\System32\\cmd.exe /k diskpart", L"X:\\", TRUE);
        ShowKB();
        break;
    case 5: /* Task Manager */
        LaunchExe(L"X:\\Windows\\System32\\taskmgr.exe", L"X:\\", FALSE);
        break;
    case 6: /* Regedit */
        LaunchExe(L"X:\\Windows\\regedit.exe", L"X:\\", FALSE);
        break;
    case 7: /* Reboot */
        if (MessageBoxW(g_deskWnd, L"\x786E\x5B9A\x8981\x91CD\x542F Pixel 3 \x5417\xFF1F", L"\x91CD\x542F\x786E\x8BA4", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES) {
            LaunchExe(L"X:\\Windows\\System32\\wpeutil.exe reboot", L"X:\\Windows\\System32", FALSE);
        }
        break;
    case 8: /* Safe Exit warning (wpeutil shutdown disabled to prevent Pixel 3 EDL 9008!) */
        MessageBoxW(
            g_deskWnd,
            L"\x5DF2\x7981\x7528 WinPE \x5173\x673A\xFF08\x9632\x6B62\x6389\x5165 9008\xFF09\xFF01\r\n\r\n"
            L"\x5207\x52FF\x5728 Pixel 3 WinPE \x4E2D\x6267\x884C wpeutil shutdown\x3002\r\n"
            L"\x5982\x9700\x5173\x673A\xFF0C\x8BF7\x70B9\x300C\x91CD\x542F\x624B\x673A\x300D\x6216\x957F\x6309\x7535\x6E90+\x97F3\x91CF\x51CF\x8FDB\x5165 Fastboot\xFF0C\r\n"
            L"\x518D\x5728\x539F\x5382 Fastboot \x83DC\x5355\x9009\x62E9 Power off\x3002",
            L"\x5B89\x5168\x63D0\x793A - \x7981\x6B62\x76F4\x63A5\x5173\x673A",
            MB_OK | MB_ICONWARNING | MB_TOPMOST
        );
        break;
    }
}

static LRESULT DeskWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintDesktop(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ACTIVATE:
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return 0;

    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        g_pressedTile = -1;
        for (int i = 0; i < NUM_TILES; i++) {
            RECT* r = &g_tiles[i].rc;
            if (x >= r->left && x <= r->right && y >= r->top && y <= r->bottom) {
                g_pressedTile = i;
                SetCapture(hwnd);
                InvalidateRect(hwnd, r, FALSE);
                break;
            }
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int idx = g_pressedTile;
        g_pressedTile = -1;
        ReleaseCapture();
        if (idx >= 0) {
            RECT* r = &g_tiles[idx].rc;
            InvalidateRect(hwnd, r, FALSE);
            if (x >= r->left && x <= r->right && y >= r->top && y <= r->bottom) {
                LaunchTileAction(idx);
            }
        }
        return 0;
    }

    case WM_TIMER:
        if (wp == TIMER_CLOCK) {
            RECT rCard = { 36, 40, g_scrW - 36, 282 };
            InvalidateRect(hwnd, &rCard, FALSE);
        }
        return 0;

    case WM_CLOSE:
        return 0; /* Keep desktop alive */
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void PaintTaskbar(HDC hdc) {
    RECT rc;
    GetClientRect(g_barWnd, &rc);
    int w = rc.right, h = rc.bottom;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    DrawGradRect(mem, 0, 0, w, h, RGB(15, 23, 42), RGB(9, 13, 24), TRUE);
    DrawRoundBox(mem, 0, 0, w, 2, 0, RGB(51, 65, 85), 0, 0);
    SetBkMode(mem, TRANSPARENT);

    /* Home button */
    DrawRoundBox(mem, g_rcHome.left, g_rcHome.top, g_rcHome.right, g_rcHome.bottom, 18,
                 (g_pressedBarBtn == 0) ? RGB(59, 130, 246) : RGB(30, 41, 59), RGB(71, 85, 105), 1);
    SelectObject(mem, g_fBar);
    SetTextColor(mem, RGB(248, 250, 252));
    RECT r1 = g_rcHome;
    DrawTextW(mem, L"\x684C\x9762", -1, &r1, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    /* Running windows */
    SelectObject(mem, g_fBarSm);
    for (int i = 0; i < g_taskCount; i++) {
        TaskItem* it = &g_tasks[i];
        COLORREF bg = it->active ? RGB(37, 99, 235) : RGB(30, 41, 59);
        COLORREF bd = it->active ? RGB(147, 197, 253) : RGB(51, 65, 85);
        if (g_pressedBarBtn == i + 1) bg = RGB(59, 130, 246);
        DrawRoundBox(mem, it->rc.left, it->rc.top, it->rc.right, it->rc.bottom, 16, bg, bd, 1);
        SetTextColor(mem, RGB(241, 245, 249));
        RECT rt = { it->rc.left + 8, it->rc.top, it->rc.right - 8, it->rc.bottom };
        DrawTextW(mem, it->title, -1, &rt, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }

    /* Close active app button */
    DrawRoundBox(mem, g_rcClose.left, g_rcClose.top, g_rcClose.right, g_rcClose.bottom, 18,
                 (g_pressedBarBtn == 10) ? RGB(220, 38, 38) : RGB(127, 29, 29), RGB(248, 113, 113), 1);
    SelectObject(mem, g_fBar);
    SetTextColor(mem, RGB(254, 226, 226));
    RECT rC = g_rcClose;
    DrawTextW(mem, L"\x2715", -1, &rC, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    /* Keyboard button */
    HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
    BOOL kbVis = (kb && IsWindowVisible(kb));
    COLORREF kbBg = (g_pressedBarBtn == 11) ? RGB(96, 165, 250) : (kbVis ? RGB(37, 99, 235) : RGB(2, 132, 199));
    DrawRoundBox(mem, g_rcKb.left, g_rcKb.top, g_rcKb.right, g_rcKb.bottom, 18, kbBg, RGB(125, 211, 252), 2);
    SelectObject(mem, g_fBar);
    SetTextColor(mem, RGB(255, 255, 255));
    RECT rK = g_rcKb;
    DrawTextW(mem, kbVis ? L"\x6536\x8D77\x952E\x76D8" : L"\x952E\x76D8 KB", -1, &rK, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static BOOL PtIn(const RECT* r, int x, int y) {
    return x >= r->left && x <= r->right && y >= r->top && y <= r->bottom;
}

static LRESULT BarWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintTaskbar(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        g_pressedBarBtn = -1;
        if (PtIn(&g_rcHome, x, y)) {
            g_pressedBarBtn = 0;
        } else if (PtIn(&g_rcClose, x, y)) {
            g_pressedBarBtn = 10;
        } else if (PtIn(&g_rcKb, x, y)) {
            g_pressedBarBtn = 11;
        } else {
            for (int i = 0; i < g_taskCount; i++) {
                if (PtIn(&g_tasks[i].rc, x, y)) {
                    g_pressedBarBtn = i + 1;
                    break;
                }
            }
        }
        if (g_pressedBarBtn >= 0) {
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        int btn = g_pressedBarBtn;
        g_pressedBarBtn = -1;
        ReleaseCapture();
        if (btn == 0) {
            MinimizeAllApps();
        } else if (btn == 10) {
            HWND fg = GetForegroundWindow();
            if (fg && fg != g_deskWnd && fg != g_barWnd) {
                WCHAR cls[64]; cls[0] = 0;
                GetClassNameW(fg, cls, 64);
                if (!wstr_eq(cls, PIXEL_KB_CLASS) && !wstr_eq(cls, PIXEL_DESK_CLASS)) {
                    PostMessageW(fg, WM_CLOSE, 0, 0);
                }
            }
        } else if (btn == 11) {
            ToggleKB();
        } else if (btn >= 1 && btn <= g_taskCount) {
            HWND target = g_tasks[btn - 1].hwnd;
            if (IsWindow(target)) {
                if (IsIconic(target)) ShowWindow(target, SW_RESTORE);
                SetForegroundWindow(target);
            }
        }
        RefreshTasks();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_TIMER:
        if (wp == TIMER_TASKS) {
            RefreshTasks();
            SetWindowPos(hwnd, HWND_TOPMOST, 0, g_scrH - TASKBAR_HEIGHT, g_scrW, TASKBAR_HEIGHT, SWP_NOACTIVATE);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_CLOSE:
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void WinMainCRTStartup(void) {
    HANDLE mtx = CreateMutexW(NULL, TRUE, L"Global\\Pixel3Desktop_Mutex");
    if (mtx && GetLastError() == 183) {
        ExitProcess(0);
    }

    g_hInst = GetModuleHandleW(NULL);
    LoadPixelUiFont();
    g_scrW = GetSystemMetrics(SM_CXSCREEN);
    g_scrH = GetSystemMetrics(SM_CYSCREEN);
    if (g_scrW < 400) g_scrW = 1080;
    if (g_scrH < 600) g_scrH = 2160;

    /* Reserve bottom taskbar workarea so maximized apps never hide behind taskbar */
    RECT work = { 0, 0, g_scrW, g_scrH - TASKBAR_HEIGHT };
    SystemParametersInfoW(SPI_SETWORKAREA, 0, &work, SPIF_SENDCHANGE);

    g_fTitle = MakeUiFont(46, FW_BOLD);
    g_fClock = MakeUiFont(46, FW_BOLD);
    g_fInfo  = MakeUiFont(26, FW_NORMAL);
    g_fTile  = MakeUiFont(34, FW_BOLD);
    g_fSub   = MakeUiFont(24, FW_NORMAL);
    g_fBar   = MakeUiFont(32, FW_BOLD);
    g_fBarSm = MakeUiFont(26, FW_SEMIBOLD);

    LayoutTiles();

    /* Start background TouchKB service */
    if (!FindWindowW(PIXEL_KB_CLASS, NULL)) {
        LaunchExe(L"X:\\Windows\\System32\\TouchKB.exe", L"X:\\Windows\\System32", FALSE);
    }

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = DeskWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = PIXEL_DESK_CLASS;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = BarWndProc;
    wc.lpszClassName = PIXEL_BAR_CLASS;
    RegisterClassExW(&wc);

    g_deskWnd = CreateWindowExW(
        0, PIXEL_DESK_CLASS, L"Pixel3 Desktop",
        WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN,
        0, 0, g_scrW, g_scrH - TASKBAR_HEIGHT,
        NULL, NULL, g_hInst, NULL
    );
    SetWindowPos(g_deskWnd, HWND_BOTTOM, 0, 0, g_scrW, g_scrH - TASKBAR_HEIGHT, SWP_SHOWWINDOW);

    g_barWnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        PIXEL_BAR_CLASS, L"Pixel3 Taskbar",
        WS_POPUP | WS_VISIBLE,
        0, g_scrH - TASKBAR_HEIGHT, g_scrW, TASKBAR_HEIGHT,
        NULL, NULL, g_hInst, NULL
    );

    RefreshTasks();
    /* Minimize the initial startnet.cmd console cleanly so user lands straight on the desktop */
    for (int i = 0; i < g_taskCount; i++) {
        WCHAR cls[64]; cls[0] = 0;
        GetClassNameW(g_tasks[i].hwnd, cls, 64);
        if (wstr_eq(cls, L"ConsoleWindowClass")) {
            ShowWindow(g_tasks[i].hwnd, SW_MINIMIZE);
        }
    }
    RefreshTasks();
    SetTimer(g_deskWnd, TIMER_CLOCK, 1000, NULL);
    SetTimer(g_barWnd, TIMER_TASKS, 350, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ExitProcess(0);
}
