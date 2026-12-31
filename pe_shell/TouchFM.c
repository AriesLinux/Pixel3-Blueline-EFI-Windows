#include "win32_min.h"

#define MAX_ITEMS       1024
#define MAX_DRIVES      12
#define ROW_HEIGHT      88
#define HEADER_H        356
#define STATUS_H        64

typedef struct {
    WCHAR     name[MAX_PATH];
    BOOL      isDir;
    ULONGLONG size;
} FileItem;

typedef struct {
    WCHAR letter;
    WCHAR label[32];
    RECT  rc;
} DriveBtn;

typedef struct {
    RECT    rc;
    LPCWSTR text;
    int     cmd;
} ToolBtn;

static HINSTANCE g_hInst = NULL;
static HWND      g_hwnd = NULL;
static int       g_winW = 1080;
static int       g_winH = 2040;

static WCHAR     g_curDir[MAX_PATH * 2];
static FileItem* g_items = NULL;
static int       g_itemCount = 0;
static int       g_selIdx = -1;
static int       g_scrollY = 0;
static int       g_maxScroll = 0;

static DriveBtn  g_drives[MAX_DRIVES];
static int       g_driveCount = 0;
static ToolBtn   g_tools[12]; /* 0=Up, 1=Refresh, 2..11=2x5 actions */
static int       g_toolCount = 0;

/* Clipboard */
static WCHAR     g_clipPath[MAX_PATH * 2];
static WCHAR     g_clipName[MAX_PATH];
static BOOL      g_clipIsDir = FALSE;
static BOOL      g_clipIsCut = FALSE;
static WCHAR     g_statusMsg[256];

/* Touch drag-scroll state */
static BOOL      g_dragging = FALSE;
static BOOL      g_moved = FALSE;
static int       g_downY = 0;
static int       g_downX = 0;
static int       g_startScroll = 0;
static int       g_lastTapIdx = -1;
static DWORD     g_lastTapTick = 0;

/* Fonts */
static HFONT     g_fPath = NULL;
static HFONT     g_fDrv  = NULL;
static HFONT     g_fTool = NULL;
static HFONT     g_fItem = NULL;
static HFONT     g_fSize = NULL;

/* Input Dialog state */
static HWND      g_inDlg = NULL;
static HWND      g_inEdit = NULL;
static WCHAR     g_inResult[MAX_PATH];
static BOOL      g_inOk = FALSE;
static BOOL      g_inDone = FALSE;

static void FormatSize(ULONGLONG sz, WCHAR* out, int cap) {
    if (sz < 1024ULL) {
        _snwprintf(out, cap, L"%u B", (DWORD)sz);
    } else if (sz < 1024ULL * 1024ULL) {
        _snwprintf(out, cap, L"%u KB", (DWORD)((sz + 512) / 1024ULL));
    } else if (sz < 1024ULL * 1024ULL * 1024ULL) {
        DWORD mb10 = (DWORD)((sz * 10ULL) / (1024ULL * 1024ULL));
        _snwprintf(out, cap, L"%u.%u MB", mb10 / 10, mb10 % 10);
    } else {
        DWORD gb10 = (DWORD)((sz * 10ULL) / (1024ULL * 1024ULL * 1024ULL));
        _snwprintf(out, cap, L"%u.%u GB", gb10 / 10, gb10 % 10);
    }
}

static void JoinPath(WCHAR* out, int cap, LPCWSTR dir, LPCWSTR name) {
    wstr_copy(out, dir, cap);
    int len = wstr_len(out);
    if (len > 0 && out[len - 1] != L'\\') {
        wstr_cat(out, L"\\", cap);
    }
    wstr_cat(out, name, cap);
}

static void ScanDrives(void) {
    g_driveCount = 0;
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26 && g_driveCount < MAX_DRIVES; i++) {
        if (!(mask & (1U << i))) continue;
        WCHAR root[4] = { (WCHAR)('A' + i), L':', L'\\', 0 };
        ULONGLONG freeB = 0, totB = 0, totFree = 0;
        WCHAR szStr[24] = L"";
        if (GetDiskFreeSpaceExW(root, &freeB, &totB, &totFree) && totB > 0) {
            FormatSize(totB, szStr, 24);
        }
        DriveBtn* d = &g_drives[g_driveCount++];
        d->letter = (WCHAR)('A' + i);
        if (szStr[0]) {
            _snwprintf(d->label, 32, L"%c:\\ (%s)", d->letter, szStr);
        } else {
            _snwprintf(d->label, 32, L"%c:\\", d->letter);
        }
    }
}

static void LayoutChrome(void) {
    int pad = 12;
    /* Row 0: Drives bar (y=10..96) */
    if (g_driveCount > 0) {
        int bw = (g_winW - pad * (g_driveCount + 1)) / g_driveCount;
        if (bw > 240) bw = 240;
        if (bw < 130) bw = 130;
        for (int i = 0; i < g_driveCount; i++) {
            g_drives[i].rc.left   = pad + i * (bw + pad);
            g_drives[i].rc.top    = 10;
            g_drives[i].rc.right  = g_drives[i].rc.left + bw;
            g_drives[i].rc.bottom = 96;
        }
    }

    g_toolCount = 0;
    /* Nav buttons (y=106..182): Up + Refresh */
    g_tools[g_toolCount++] = (ToolBtn){ { pad, 106, pad + 148, 182 }, L"\x2B06 \x4E0A\x7EA7", 100 };
    g_tools[g_toolCount++] = (ToolBtn){ { g_winW - pad - 140, 106, g_winW - pad, 182 }, L"\x5237\x65B0", 101 };

    /* 2 rows x 5 buttons (y=192..348) */
    const WCHAR* row1[5] = {
        L"\x6253\x5F00",     /* 打开 */
        L"\x8BB0\x4E8B\x672C", /* 记事本 */
        L"\x5F00 CMD",       /* 开 CMD */
        L"\x5EFA\x76EE\x5F55", /* 建目录 */
        L"\x5EFA\x6587\x4EF6"  /* 建文件 */
    };
    const WCHAR* row2[5] = {
        L"\x590D\x5236",     /* 复制 */
        L"\x526A\x5207",     /* 剪切 */
        L"\x7C98\x8D34",     /* 粘贴 */
        L"\x91CD\x547D\x540D", /* 重命名 */
        L"\x5220\x9664"      /* 删除 */
    };
    int bw = (g_winW - pad * 6) / 5;
    for (int i = 0; i < 5; i++) {
        int x = pad + i * (bw + pad);
        g_tools[g_toolCount++] = (ToolBtn){ { x, 192, x + bw, 264 }, row1[i], 200 + i };
    }
    for (int i = 0; i < 5; i++) {
        int x = pad + i * (bw + pad);
        g_tools[g_toolCount++] = (ToolBtn){ { x, 274, x + bw, 346 }, row2[i], 210 + i };
    }
}

static void SortItems(void) {
    /* Simple insertion sort: directories first, then case-insensitive name */
    for (int i = 1; i < g_itemCount; i++) {
        FileItem key = g_items[i];
        int j = i - 1;
        while (j >= 0) {
            BOOL swap = FALSE;
            if (key.isDir && !g_items[j].isDir) swap = TRUE;
            else if (key.isDir == g_items[j].isDir && _wcsicmp(key.name, g_items[j].name) < 0) swap = TRUE;
            if (!swap) break;
            g_items[j + 1] = g_items[j];
            j--;
        }
        g_items[j + 1] = key;
    }
}

static void UpdateMaxScroll(void) {
    int listH = g_winH - HEADER_H - STATUS_H;
    int totalH = g_itemCount * ROW_HEIGHT;
    g_maxScroll = (totalH > listH) ? (totalH - listH) : 0;
    if (g_scrollY > g_maxScroll) g_scrollY = g_maxScroll;
    if (g_scrollY < 0) g_scrollY = 0;
}

static void LoadDirectory(LPCWSTR path) {
    wstr_copy(g_curDir, path, MAX_PATH * 2);
    int len = wstr_len(g_curDir);
    if (len == 2 && g_curDir[1] == L':') {
        g_curDir[2] = L'\\'; g_curDir[3] = 0;
    }

    WCHAR pattern[MAX_PATH * 2];
    JoinPath(pattern, MAX_PATH * 2, g_curDir, L"*");

    g_itemCount = 0;
    g_selIdx = -1;
    g_scrollY = 0;

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wstr_eq(fd.cFileName, L".") || wstr_eq(fd.cFileName, L"..")) continue;
            if (g_itemCount >= MAX_ITEMS) break;
            FileItem* it = &g_items[g_itemCount++];
            wstr_copy(it->name, fd.cFileName, MAX_PATH);
            it->isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? TRUE : FALSE;
            it->size  = (((ULONGLONG)fd.nFileSizeHigh) << 32) | (ULONGLONG)fd.nFileSizeLow;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }

    SortItems();
    UpdateMaxScroll();
    if (g_clipPath[0]) {
        _snwprintf(g_statusMsg, 256, L"\x5171 %d \x9879  |  %s: %s",
                   g_itemCount, g_clipIsCut ? L"\x5DF2\x526A\x5207" : L"\x5DF2\x590D\x5236", g_clipName);
    } else {
        _snwprintf(g_statusMsg, 256, L"\x5171 %d \x9879  |  \x4E0A\x4E0B\x6ED1\x52A8\x6D4F\x89C8\xFF0C\x53CC\x51FB\x6216\x70B9\"\x6253\x5F00\"", g_itemCount);
    }
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static void GoUpDir(void) {
    int len = wstr_len(g_curDir);
    if (len <= 3) return; /* Already at root like X:\ */
    WCHAR tmp[MAX_PATH * 2];
    wstr_copy(tmp, g_curDir, MAX_PATH * 2);
    if (tmp[len - 1] == L'\\') tmp[--len] = 0;
    int slash = -1;
    for (int i = len - 1; i >= 0; i--) {
        if (tmp[i] == L'\\') { slash = i; break; }
    }
    if (slash >= 0) {
        if (slash <= 2) tmp[slash + 1] = 0;
        else tmp[slash] = 0;
        LoadDirectory(tmp);
    }
}

static BOOL DeleteTreeRecursive(LPCWSTR path) {
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return FALSE;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return DeleteFileW(path);
    }
    WCHAR* pat = (WCHAR*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR) * MAX_PATH * 2);
    WCHAR* sub = (WCHAR*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR) * MAX_PATH * 2);
    WIN32_FIND_DATAW* fd = (WIN32_FIND_DATAW*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WIN32_FIND_DATAW));
    if (!pat || !sub || !fd) return FALSE;

    JoinPath(pat, MAX_PATH * 2, path, L"*");
    HANDLE h = FindFirstFileW(pat, fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wstr_eq(fd->cFileName, L".") || wstr_eq(fd->cFileName, L"..")) continue;
            JoinPath(sub, MAX_PATH * 2, path, fd->cFileName);
            DeleteTreeRecursive(sub);
        } while (FindNextFileW(h, fd));
        FindClose(h);
    }
    HeapFree(GetProcessHeap(), 0, pat);
    HeapFree(GetProcessHeap(), 0, sub);
    HeapFree(GetProcessHeap(), 0, fd);
    return RemoveDirectoryW(path);
}

static BOOL CopyTreeRecursive(LPCWSTR src, LPCWSTR dst) {
    DWORD attr = GetFileAttributesW(src);
    if (attr == INVALID_FILE_ATTRIBUTES) return FALSE;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return CopyFileW(src, dst, FALSE);
    }
    CreateDirectoryW(dst, NULL);
    WCHAR* pat = (WCHAR*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR) * MAX_PATH * 2);
    WCHAR* s2  = (WCHAR*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR) * MAX_PATH * 2);
    WCHAR* d2  = (WCHAR*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR) * MAX_PATH * 2);
    WIN32_FIND_DATAW* fd = (WIN32_FIND_DATAW*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WIN32_FIND_DATAW));
    if (!pat || !s2 || !d2 || !fd) return FALSE;

    JoinPath(pat, MAX_PATH * 2, src, L"*");
    HANDLE h = FindFirstFileW(pat, fd);
    BOOL ok = TRUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wstr_eq(fd->cFileName, L".") || wstr_eq(fd->cFileName, L"..")) continue;
            JoinPath(s2, MAX_PATH * 2, src, fd->cFileName);
            JoinPath(d2, MAX_PATH * 2, dst, fd->cFileName);
            if (!CopyTreeRecursive(s2, d2)) ok = FALSE;
        } while (FindNextFileW(h, fd));
        FindClose(h);
    }
    HeapFree(GetProcessHeap(), 0, pat);
    HeapFree(GetProcessHeap(), 0, s2);
    HeapFree(GetProcessHeap(), 0, d2);
    HeapFree(GetProcessHeap(), 0, fd);
    return ok;
}

/* Touch-friendly modal Input Dialog (auto-triggers TouchKB!) */
static LRESULT InputDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDOK) {
            GetWindowTextW(g_inEdit, g_inResult, MAX_PATH);
            g_inOk = TRUE;
            g_inDone = TRUE;
            DestroyWindow(hwnd);
            return 0;
        } else if (id == IDCANCEL) {
            g_inOk = FALSE;
            g_inDone = TRUE;
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        g_inOk = FALSE;
        g_inDone = TRUE;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static BOOL ShowInputBox(LPCWSTR title, LPCWSTR initialText, WCHAR* outBuf, int maxChars) {
    g_inOk = FALSE;
    g_inDone = FALSE;
    g_inResult[0] = 0;

    int dw = 920, dh = 360;
    int dx = (g_winW - dw) / 2;
    int dy = 260;

    g_inDlg = CreateWindowExW(
        WS_EX_TOPMOST, PIXEL_INPUT_CLASS, title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh,
        g_hwnd, NULL, g_hInst, NULL
    );

    g_inEdit = CreateWindowExW(
        0, L"EDIT", initialText ? initialText : L"",
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        36, 40, dw - 90, 74,
        g_inDlg, (HMENU)1001, g_hInst, NULL
    );
    SendMessageW(g_inEdit, WM_SETFONT, (WPARAM)g_fItem, TRUE);

    HWND bOk = CreateWindowExW(
        0, L"BUTTON", L"\x786E\x5B9A (OK)",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        36, 150, 380, 96,
        g_inDlg, (HMENU)IDOK, g_hInst, NULL
    );
    HWND bCancel = CreateWindowExW(
        0, L"BUTTON", L"\x53D6\x6D88",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        460, 150, 380, 96,
        g_inDlg, (HMENU)IDCANCEL, g_hInst, NULL
    );
    SendMessageW(bOk, WM_SETFONT, (WPARAM)g_fItem, TRUE);
    SendMessageW(bCancel, WM_SETFONT, (WPARAM)g_fItem, TRUE);

    EnableWindow(g_hwnd, FALSE);
    SetForegroundWindow(g_inDlg);
    SetFocus(g_inEdit);

    /* Auto show TouchKB */
    HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
    if (kb) PostMessageW(kb, WM_PIXEL_SHOW_KB, 0, 0);

    MSG msg;
    while (!g_inDone && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            PostMessageW(g_inDlg, WM_COMMAND, IDOK, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            PostMessageW(g_inDlg, WM_COMMAND, IDCANCEL, 0);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(g_hwnd, TRUE);
    SetForegroundWindow(g_hwnd);
    if (kb) PostMessageW(kb, WM_PIXEL_HIDE_KB, 0, 0);

    if (g_inOk && g_inResult[0]) {
        wstr_copy(outBuf, g_inResult, maxChars);
        return TRUE;
    }
    return FALSE;
}

static BOOL HasExt(LPCWSTR name, LPCWSTR ext) {
    int nlen = wstr_len(name), elen = wstr_len(ext);
    if (nlen <= elen) return FALSE;
    return _wcsicmp(name + nlen - elen, ext) == 0;
}

static void OpenSelected(BOOL forceNotepad) {
    if (g_selIdx < 0 || g_selIdx >= g_itemCount) return;
    FileItem* it = &g_items[g_selIdx];
    WCHAR full[MAX_PATH * 2];
    JoinPath(full, MAX_PATH * 2, g_curDir, it->name);

    if (it->isDir) {
        if (!forceNotepad) LoadDirectory(full);
        return;
    }

    if (forceNotepad || HasExt(it->name, L".txt") || HasExt(it->name, L".inf") ||
        HasExt(it->name, L".ini") || HasExt(it->name, L".log") ||
        HasExt(it->name, L".cfg") || HasExt(it->name, L".reg") || HasExt(it->name, L".xml") ||
        HasExt(it->name, L".json") || HasExt(it->name, L".c") || HasExt(it->name, L".h") || HasExt(it->name, L".asl")) {
        WCHAR cmd[MAX_PATH * 3];
        _snwprintf(cmd, MAX_PATH * 3, L"X:\\Windows\\System32\\notepad.exe \"%s\"", full);
        LaunchExe(cmd, g_curDir, FALSE);
        return;
    }

    if (HasExt(it->name, L".exe")) {
        WCHAR cmd[MAX_PATH * 3];
        _snwprintf(cmd, MAX_PATH * 3, L"\"%s\"", full);
        LaunchExe(cmd, g_curDir, FALSE);
    } else if (HasExt(it->name, L".cmd") || HasExt(it->name, L".bat")) {
        WCHAR cmd[MAX_PATH * 3];
        _snwprintf(cmd, MAX_PATH * 3, L"X:\\Windows\\System32\\cmd.exe /k \"%s\"", full);
        LaunchExe(cmd, g_curDir, TRUE);
    } else {
        ShellExecuteW(g_hwnd, L"open", full, NULL, g_curDir, SW_SHOWNORMAL);
    }
}

static void RunToolCmd(int cmd) {
    switch (cmd) {
    case 100: GoUpDir(); break;
    case 101: ScanDrives(); LayoutChrome(); LoadDirectory(g_curDir); break;
    case 200: OpenSelected(FALSE); break;
    case 201: OpenSelected(TRUE); break;
    case 202: {
        LaunchExe(L"X:\\Windows\\System32\\cmd.exe", g_curDir, TRUE);
        HWND kb = FindWindowW(PIXEL_KB_CLASS, NULL);
        if (kb) PostMessageW(kb, WM_PIXEL_SHOW_KB, 0, 0);
        break;
    }
    case 203: { /* New Folder */
        WCHAR name[MAX_PATH];
        if (ShowInputBox(L"\x65B0\x5EFA\x6587\x4EF6\x5939", L"NewFolder", name, MAX_PATH)) {
            WCHAR full[MAX_PATH * 2];
            JoinPath(full, MAX_PATH * 2, g_curDir, name);
            if (!CreateDirectoryW(full, NULL)) {
                MessageBoxW(g_hwnd, L"\x521B\x5EFA\x6587\x4EF6\x5939\x5931\x8D25\xFF01", L"\x9519\x8BEF", MB_OK | MB_ICONERROR);
            }
            LoadDirectory(g_curDir);
        }
        break;
    }
    case 204: { /* New File */
        WCHAR name[MAX_PATH];
        if (ShowInputBox(L"\x65B0\x5EFA\x6587\x672C\x6587\x4EF6", L"notes.txt", name, MAX_PATH)) {
            WCHAR full[MAX_PATH * 2];
            JoinPath(full, MAX_PATH * 2, g_curDir, name);
            HANDLE hf = CreateFileW(full, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf != INVALID_HANDLE_VALUE) {
                CloseHandle(hf);
                LoadDirectory(g_curDir);
            } else {
                MessageBoxW(g_hwnd, L"\x521B\x5EFA\x6587\x4EF6\x5931\x8D25\xFF08\x53EF\x80FD\x5DF2\x5B58\x5728\xFF09", L"\x9519\x8BEF", MB_OK | MB_ICONERROR);
            }
        }
        break;
    }
    case 210: /* Copy */
    case 211: /* Cut */
        if (g_selIdx >= 0 && g_selIdx < g_itemCount) {
            FileItem* it = &g_items[g_selIdx];
            JoinPath(g_clipPath, MAX_PATH * 2, g_curDir, it->name);
            wstr_copy(g_clipName, it->name, MAX_PATH);
            g_clipIsDir = it->isDir;
            g_clipIsCut = (cmd == 211);
            _snwprintf(g_statusMsg, 256, L"%s: %s -> \x5207\x5230\x76EE\x6807\x76EE\x5F55\x70B9\"\x7C98\x8D34\"",
                       g_clipIsCut ? L"\x5DF2\x526A\x5207" : L"\x5DF2\x590D\x5236", g_clipName);
            InvalidateRect(g_hwnd, NULL, FALSE);
        }
        break;
    case 212: /* Paste */
        if (g_clipPath[0] && g_clipName[0]) {
            WCHAR dst[MAX_PATH * 2];
            JoinPath(dst, MAX_PATH * 2, g_curDir, g_clipName);
            if (wstr_eq(g_clipPath, dst)) {
                WCHAR alt[MAX_PATH];
                _snwprintf(alt, MAX_PATH, L"copy_%s", g_clipName);
                JoinPath(dst, MAX_PATH * 2, g_curDir, alt);
            }
            BOOL ok = FALSE;
            if (g_clipIsCut) {
                ok = MoveFileW(g_clipPath, dst);
                if (!ok) {
                    ok = CopyTreeRecursive(g_clipPath, dst);
                    if (ok) DeleteTreeRecursive(g_clipPath);
                }
                if (ok) { g_clipPath[0] = 0; g_clipName[0] = 0; }
            } else {
                ok = CopyTreeRecursive(g_clipPath, dst);
            }
            if (!ok) {
                MessageBoxW(g_hwnd, L"\x7C98\x8D34\x5931\x8D25\xFF0C\x8BF7\x68C0\x67E5\x6743\x9650\x6216\x7A7A\x95F4\xFF01", L"\x9519\x8BEF", MB_OK | MB_ICONERROR);
            }
            LoadDirectory(g_curDir);
        }
        break;
    case 213: /* Rename */
        if (g_selIdx >= 0 && g_selIdx < g_itemCount) {
            FileItem* it = &g_items[g_selIdx];
            WCHAR newName[MAX_PATH];
            if (ShowInputBox(L"\x91CD\x547D\x540D", it->name, newName, MAX_PATH)) {
                WCHAR src[MAX_PATH * 2], dst[MAX_PATH * 2];
                JoinPath(src, MAX_PATH * 2, g_curDir, it->name);
                JoinPath(dst, MAX_PATH * 2, g_curDir, newName);
                if (!MoveFileW(src, dst)) {
                    MessageBoxW(g_hwnd, L"\x91CD\x547D\x540D\x5931\x8D25\xFF01", L"\x9519\x8BEF", MB_OK | MB_ICONERROR);
                }
                LoadDirectory(g_curDir);
            }
        }
        break;
    case 214: /* Delete */
        if (g_selIdx >= 0 && g_selIdx < g_itemCount) {
            FileItem* it = &g_items[g_selIdx];
            WCHAR msg[384];
            _snwprintf(msg, 384, L"\x786E\x5B9A\x8981\x6C38\x4E45\x5220\x9664 \"%s\" \x5417\xFF1F", it->name);
            if (MessageBoxW(g_hwnd, msg, L"\x5220\x9664\x786E\x8BA4", MB_YESNO | MB_ICONWARNING) == IDYES) {
                WCHAR full[MAX_PATH * 2];
                JoinPath(full, MAX_PATH * 2, g_curDir, it->name);
                if (!DeleteTreeRecursive(full)) {
                    MessageBoxW(g_hwnd, L"\x5220\x9664\x5931\x8D25\xFF01", L"\x9519\x8BEF", MB_OK | MB_ICONERROR);
                }
                LoadDirectory(g_curDir);
            }
        }
        break;
    }
}

static void PaintFM(HDC hdc) {
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    g_winW = w; g_winH = h;
    UpdateMaxScroll();

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    /* Main bg */
    DrawRoundBox(mem, 0, 0, w, h, 0, RGB(15, 23, 42), 0, 0);
    SetBkMode(mem, TRANSPARENT);

    /* 1. Paint File List Area FIRST so top/bottom chrome cleanly clips scroll edges */
    int listTop = HEADER_H;
    int listBot = h - STATUS_H;
    int firstIdx = g_scrollY / ROW_HEIGHT;
    int lastIdx  = (g_scrollY + (listBot - listTop)) / ROW_HEIGHT + 1;
    if (lastIdx > g_itemCount) lastIdx = g_itemCount;

    for (int i = firstIdx; i < lastIdx; i++) {
        int ry = listTop + i * ROW_HEIGHT - g_scrollY;
        if (ry + ROW_HEIGHT <= listTop || ry >= listBot) continue;

        BOOL sel = (i == g_selIdx);
        COLORREF rowBg = sel ? RGB(30, 58, 138) : ((i & 1) ? RGB(18, 27, 46) : RGB(15, 23, 42));
        DrawRoundBox(mem, 8, ry + 3, w - 26, ry + ROW_HEIGHT - 3, 14, rowBg, sel ? RGB(96, 165, 250) : RGB(30, 41, 59), sel ? 2 : 1);

        FileItem* it = &g_items[i];
        /* Badge */
        if (it->isDir) {
            DrawRoundBox(mem, 24, ry + 18, 108, ry + ROW_HEIGHT - 18, 12, RGB(217, 119, 6), 0, 0);
            SelectObject(mem, g_fSize);
            SetTextColor(mem, RGB(255, 255, 255));
            RECT rb = { 24, ry + 18, 108, ry + ROW_HEIGHT - 18 };
            DrawTextW(mem, L"DIR", -1, &rb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            DrawRoundBox(mem, 24, ry + 18, 108, ry + ROW_HEIGHT - 18, 12, RGB(51, 65, 85), 0, 0);
            SelectObject(mem, g_fSize);
            SetTextColor(mem, RGB(186, 230, 253));
            RECT rb = { 24, ry + 18, 108, ry + ROW_HEIGHT - 18 };
            DrawTextW(mem, L"FILE", -1, &rb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        /* Name */
        SelectObject(mem, g_fItem);
        SetTextColor(mem, it->isDir ? RGB(253, 224, 71) : RGB(241, 245, 249));
        RECT rn = { 126, ry, w - 210, ry + ROW_HEIGHT };
        DrawTextW(mem, it->name, -1, &rn, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

        /* Size */
        if (!it->isDir) {
            WCHAR sz[32];
            FormatSize(it->size, sz, 32);
            SelectObject(mem, g_fSize);
            SetTextColor(mem, RGB(148, 163, 184));
            RECT rs = { w - 205, ry, w - 40, ry + ROW_HEIGHT };
            DrawTextW(mem, sz, -1, &rs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    }

    /* Visual scroll thumb on right */
    if (g_maxScroll > 0) {
        int trackH = listBot - listTop - 16;
        int thumbH = (trackH * (listBot - listTop)) / (g_itemCount * ROW_HEIGHT);
        if (thumbH < 60) thumbH = 60;
        int thumbY = listTop + 8 + (int)(((LONGLONG)g_scrollY * (trackH - thumbH)) / g_maxScroll);
        DrawRoundBox(mem, w - 16, thumbY, w - 6, thumbY + thumbH, 6, RGB(96, 165, 250), 0, 0);
    }

    /* 2. Top chrome area (painted OVER scrolled list top) */
    DrawRoundBox(mem, 0, 0, w, HEADER_H, 0, RGB(22, 31, 50), 0, 0);
    DrawRoundBox(mem, 0, HEADER_H - 2, w, HEADER_H, 0, RGB(51, 65, 85), 0, 0);

    /* Drive buttons */
    SelectObject(mem, g_fDrv);
    for (int i = 0; i < g_driveCount; i++) {
        DriveBtn* d = &g_drives[i];
        BOOL cur = (g_curDir[0] == d->letter || g_curDir[0] == (WCHAR)(d->letter + 32));
        DrawRoundBox(mem, d->rc.left, d->rc.top, d->rc.right, d->rc.bottom, 16,
                     cur ? RGB(37, 99, 235) : RGB(36, 48, 72),
                     cur ? RGB(147, 197, 253) : RGB(62, 78, 108), 2);
        SetTextColor(mem, RGB(248, 250, 252));
        RECT tr = d->rc;
        DrawTextW(mem, d->label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    /* Path box */
    RECT rPath = { 172, 106, w - 164, 182 };
    DrawRoundBox(mem, rPath.left, rPath.top, rPath.right, rPath.bottom, 14, RGB(13, 19, 34), RGB(56, 75, 110), 1);
    SelectObject(mem, g_fPath);
    SetTextColor(mem, RGB(125, 211, 252));
    RECT rPathTxt = { rPath.left + 16, rPath.top, rPath.right - 16, rPath.bottom };
    DrawTextW(mem, g_curDir, -1, &rPathTxt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    /* Toolbar buttons */
    SelectObject(mem, g_fTool);
    for (int i = 0; i < g_toolCount; i++) {
        ToolBtn* t = &g_tools[i];
        COLORREF bg = RGB(36, 48, 72);
        COLORREF bd = RGB(62, 78, 108);
        if (t->cmd == 214) { bg = RGB(127, 29, 29); bd = RGB(220, 38, 38); }
        else if (t->cmd == 200) { bg = RGB(29, 78, 216); bd = RGB(96, 165, 250); }
        else if (t->cmd == 212 && g_clipPath[0]) { bg = RGB(21, 128, 61); bd = RGB(74, 222, 128); }
        DrawRoundBox(mem, t->rc.left, t->rc.top, t->rc.right, t->rc.bottom, 14, bg, bd, 1);
        SetTextColor(mem, RGB(241, 245, 249));
        RECT tr = t->rc;
        DrawTextW(mem, t->text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    /* 3. Bottom status bar (painted OVER scrolled list bottom) */
    DrawRoundBox(mem, 0, listBot, w, h, 0, RGB(22, 31, 50), 0, 0);
    DrawRoundBox(mem, 0, listBot, w, listBot + 2, 0, RGB(51, 65, 85), 0, 0);
    SelectObject(mem, g_fSize);
    SetTextColor(mem, RGB(203, 213, 225));
    RECT rSt = { 20, listBot, w - 20, h };
    DrawTextW(mem, g_statusMsg, -1, &rSt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static BOOL PtInR(const RECT* r, int x, int y) {
    return x >= r->left && x <= r->right && y >= r->top && y <= r->bottom;
}

static LRESULT FmWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_SIZE:
        g_winW = LOWORD(lp);
        g_winH = HIWORD(lp);
        LayoutChrome();
        UpdateMaxScroll();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintFM(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (y < HEADER_H) {
            for (int i = 0; i < g_driveCount; i++) {
                if (PtInR(&g_drives[i].rc, x, y)) {
                    WCHAR root[4] = { g_drives[i].letter, L':', L'\\', 0 };
                    LoadDirectory(root);
                    return 0;
                }
            }
            for (int i = 0; i < g_toolCount; i++) {
                if (PtInR(&g_tools[i].rc, x, y)) {
                    RunToolCmd(g_tools[i].cmd);
                    return 0;
                }
            }
            return 0;
        }
        if (y >= HEADER_H && y < g_winH - STATUS_H) {
            g_dragging = TRUE;
            g_moved = FALSE;
            g_downX = x;
            g_downY = y;
            g_startScroll = g_scrollY;
            SetCapture(hwnd);
        }
        return 0;
    }

    case WM_MOUSEMOVE:
        if (g_dragging) {
            int y = GET_Y_LPARAM(lp);
            int dy = g_downY - y;
            if (dy > 16 || dy < -16) g_moved = TRUE;
            if (g_moved) {
                g_scrollY = g_startScroll + dy;
                if (g_scrollY < 0) g_scrollY = 0;
                if (g_scrollY > g_maxScroll) g_scrollY = g_maxScroll;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_dragging) {
            int y = GET_Y_LPARAM(lp);
            g_dragging = FALSE;
            ReleaseCapture();
            if (!g_moved && y >= HEADER_H && y < g_winH - STATUS_H) {
                int idx = (y - HEADER_H + g_scrollY) / ROW_HEIGHT;
                if (idx >= 0 && idx < g_itemCount) {
                    DWORD now = GetTickCount();
                    if (idx == g_selIdx && idx == g_lastTapIdx && (now - g_lastTapTick) < 600) {
                        OpenSelected(FALSE);
                        g_lastTapIdx = -1;
                    } else {
                        g_selIdx = idx;
                        g_lastTapIdx = idx;
                        g_lastTapTick = now;
                        FileItem* it = &g_items[idx];
                        if (it->isDir) {
                            _snwprintf(g_statusMsg, 256, L"\x5DF2\x9009\x4E2D\x76EE\x5F55: %s  (\x518D\x70B9\x4E00\x6B21\x8FDB\x5165)", it->name);
                        } else {
                            WCHAR sz[32]; FormatSize(it->size, sz, 32);
                            _snwprintf(g_statusMsg, 256, L"\x5DF2\x9009\x4E2D: %s (%s)", it->name, sz);
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void WinMainCRTStartup(void) {
    g_hInst = GetModuleHandleW(NULL);
    LoadPixelUiFont();

    g_items = (FileItem*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FileItem) * MAX_ITEMS);
    if (!g_items) ExitProcess(1);

    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int scrH = GetSystemMetrics(SM_CYSCREEN);
    if (scrW < 400) scrW = 1080;
    if (scrH < 600) scrH = 2160;
    g_winW = scrW;
    g_winH = scrH - TASKBAR_HEIGHT;

    g_fPath = MakeUiFont(28, FW_SEMIBOLD);
    g_fDrv  = MakeUiFont(26, FW_BOLD);
    g_fTool = MakeUiFont(26, FW_BOLD);
    g_fItem = MakeUiFont(32, FW_NORMAL);
    g_fSize = MakeUiFont(24, FW_SEMIBOLD);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = FmWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = PIXEL_FM_CLASS;
    RegisterClassExW(&wc);

    WNDCLASSEXW wcIn;
    memset(&wcIn, 0, sizeof(wcIn));
    wcIn.cbSize = sizeof(wcIn);
    wcIn.lpfnWndProc = InputDlgProc;
    wcIn.hInstance = g_hInst;
    wcIn.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcIn.hbrBackground = CreateSolidBrush(RGB(22, 31, 50));
    wcIn.lpszClassName = PIXEL_INPUT_CLASS;
    RegisterClassExW(&wcIn);

    ScanDrives();
    LayoutChrome();

    g_hwnd = CreateWindowExW(
        0, PIXEL_FM_CLASS, L"\x6587\x4EF6\x7BA1\x7406\x5668 - Pixel 3 WinPE",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0, 0, scrW, scrH - TASKBAR_HEIGHT,
        NULL, NULL, g_hInst, NULL
    );

    LoadDirectory(L"X:\\");
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ExitProcess(0);
}
