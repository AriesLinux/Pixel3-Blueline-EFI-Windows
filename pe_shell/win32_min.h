#ifndef WIN32_MIN_H
#define WIN32_MIN_H

typedef unsigned char       BYTE;
typedef unsigned short      WORD;
typedef unsigned short      WCHAR;
typedef unsigned int        DWORD;
typedef unsigned int        UINT;
typedef unsigned long       ULONG;
typedef int                 INT;
typedef int                 BOOL;
typedef int                 LONG;
typedef long long           LONGLONG;
typedef unsigned long long  ULONGLONG;
typedef unsigned long long  UINT_PTR;
typedef unsigned long long  ULONG_PTR;
typedef long long           INT_PTR;
typedef long long           LONG_PTR;
typedef UINT_PTR            WPARAM;
typedef LONG_PTR            LPARAM;
typedef LONG_PTR            LRESULT;
typedef DWORD               COLORREF;
typedef unsigned long long  SIZE_T;

typedef void*               HANDLE;
typedef void*               HWND;
typedef void*               HDC;
typedef void*               HINSTANCE;
typedef void*               HMODULE;
typedef void*               HICON;
typedef void*               HCURSOR;
typedef void*               HBRUSH;
typedef void*               HPEN;
typedef void*               HFONT;
typedef void*               HBITMAP;
typedef void*               HGDIOBJ;
typedef void*               HMENU;
typedef void*               HRGN;
typedef WCHAR*              LPWSTR;
typedef const WCHAR*        LPCWSTR;
typedef const char*         LPCSTR;
typedef void*               LPVOID;
typedef const void*         LPCVOID;
typedef unsigned short      ATOM;

#define NULL ((void*)0)
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define MAX_PATH 260

#define RGB(r,g,b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#define LOWORD(l) ((WORD)(((ULONG_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((ULONG_PTR)(l)) >> 16) & 0xffff))
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))

typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef BOOL (*WNDENUMPROC)(HWND, LPARAM);

typedef struct { LONG x; LONG y; } POINT;
typedef struct { LONG left; LONG top; LONG right; LONG bottom; } RECT;
typedef struct { LONG cx; LONG cy; } SIZE;

typedef struct {
    HWND   hwnd;
    UINT   message;
    UINT   _pad0;
    WPARAM wParam;
    LPARAM lParam;
    DWORD  time;
    POINT  pt;
    DWORD  _pad1;
} MSG;
_Static_assert(sizeof(MSG) == 48, "MSG size");

typedef struct {
    UINT      cbSize;
    UINT      style;
    WNDPROC   lpfnWndProc;
    int       cbClsExtra;
    int       cbWndExtra;
    HINSTANCE hInstance;
    HICON     hIcon;
    HCURSOR   hCursor;
    HBRUSH    hbrBackground;
    LPCWSTR   lpszMenuName;
    LPCWSTR   lpszClassName;
    HICON     hIconSm;
} WNDCLASSEXW;
_Static_assert(sizeof(WNDCLASSEXW) == 80, "WNDCLASSEXW size");

typedef struct {
    HDC  hdc;
    BOOL fErase;
    RECT rcPaint;
    BOOL fRestore;
    BOOL fIncUpdate;
    BYTE rgbReserved[32];
} PAINTSTRUCT;
_Static_assert(sizeof(PAINTSTRUCT) == 72, "PAINTSTRUCT size");

typedef struct {
    LONG      dx;
    LONG      dy;
    DWORD     mouseData;
    DWORD     dwFlags;
    DWORD     time;
    DWORD     _pad;
    ULONG_PTR dwExtraInfo;
} MOUSEINPUT;
_Static_assert(sizeof(MOUSEINPUT) == 32, "MOUSEINPUT size");

typedef struct {
    WORD      wVk;
    WORD      wScan;
    DWORD     dwFlags;
    DWORD     time;
    DWORD     _pad;
    ULONG_PTR dwExtraInfo;
} KEYBDINPUT;
_Static_assert(sizeof(KEYBDINPUT) == 24, "KEYBDINPUT size");

typedef struct {
    DWORD type;
    DWORD _pad;
    union {
        MOUSEINPUT mi;
        KEYBDINPUT ki;
    };
} INPUT;
_Static_assert(sizeof(INPUT) == 40, "INPUT size");
_Static_assert(__builtin_offsetof(INPUT, ki) == 8, "INPUT.ki offset");

typedef struct {
    LONG x;
    LONG y;
    WORD Red;
    WORD Green;
    WORD Blue;
    WORD Alpha;
} TRIVERTEX;
_Static_assert(sizeof(TRIVERTEX) == 16, "TRIVERTEX size");

typedef struct {
    ULONG UpperLeft;
    ULONG LowerRight;
} GRADIENT_RECT;

typedef struct {
    LONG  lfHeight;
    LONG  lfWidth;
    LONG  lfEscapement;
    LONG  lfOrientation;
    LONG  lfWeight;
    BYTE  lfItalic;
    BYTE  lfUnderline;
    BYTE  lfStrikeOut;
    BYTE  lfCharSet;
    BYTE  lfOutPrecision;
    BYTE  lfClipPrecision;
    BYTE  lfQuality;
    BYTE  lfPitchAndFamily;
    WCHAR lfFaceName[32];
} LOGFONTW;
_Static_assert(sizeof(LOGFONTW) == 92, "LOGFONTW size");

typedef struct {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct {
    DWORD    dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD    nFileSizeHigh;
    DWORD    nFileSizeLow;
    DWORD    dwReserved0;
    DWORD    dwReserved1;
    WCHAR    cFileName[MAX_PATH];
    WCHAR    cAlternateFileName[14];
} WIN32_FIND_DATAW;
_Static_assert(sizeof(WIN32_FIND_DATAW) == 592, "WIN32_FIND_DATAW size");

typedef struct {
    DWORD     dwLength;
    DWORD     dwMemoryLoad;
    ULONGLONG ullTotalPhys;
    ULONGLONG ullAvailPhys;
    ULONGLONG ullTotalPageFile;
    ULONGLONG ullAvailPageFile;
    ULONGLONG ullTotalVirtual;
    ULONGLONG ullAvailVirtual;
    ULONGLONG ullAvailExtendedVirtual;
} MEMORYSTATUSEX;
_Static_assert(sizeof(MEMORYSTATUSEX) == 64, "MEMORYSTATUSEX size");

typedef struct {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;
_Static_assert(sizeof(SYSTEMTIME) == 16, "SYSTEMTIME size");

typedef struct {
    DWORD   cb;
    DWORD   _pad0;
    LPWSTR  lpReserved;
    LPWSTR  lpDesktop;
    LPWSTR  lpTitle;
    DWORD   dwX;
    DWORD   dwY;
    DWORD   dwXSize;
    DWORD   dwYSize;
    DWORD   dwXCountChars;
    DWORD   dwYCountChars;
    DWORD   dwFillAttribute;
    DWORD   dwFlags;
    WORD    wShowWindow;
    WORD    cbReserved2;
    DWORD   _pad1;
    BYTE*   lpReserved2;
    HANDLE  hStdInput;
    HANDLE  hStdOutput;
    HANDLE  hStdError;
} STARTUPINFOW;
_Static_assert(sizeof(STARTUPINFOW) == 104, "STARTUPINFOW size");

typedef struct {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD  dwProcessId;
    DWORD  dwThreadId;
} PROCESS_INFORMATION;
_Static_assert(sizeof(PROCESS_INFORMATION) == 24, "PROCESS_INFORMATION size");

/* Common Win32 constants */
#define CS_HREDRAW          0x0002
#define CS_VREDRAW          0x0001
#define CS_DBLCLKS          0x0008

#define WS_OVERLAPPED       0x00000000L
#define WS_POPUP            0x80000000L
#define WS_CHILD            0x40000000L
#define WS_MINIMIZE         0x20000000L
#define WS_VISIBLE          0x10000000L
#define WS_DISABLED         0x08000000L
#define WS_CLIPSIBLINGS     0x04000000L
#define WS_CLIPCHILDREN     0x02000000L
#define WS_MAXIMIZE         0x01000000L
#define WS_CAPTION          0x00C00000L
#define WS_BORDER           0x00800000L
#define WS_SYSMENU          0x00080000L
#define WS_THICKFRAME       0x00040000L
#define WS_MINIMIZEBOX      0x00020000L
#define WS_MAXIMIZEBOX      0x00010000L
#define WS_OVERLAPPEDWINDOW (WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX)
#define ES_AUTOHSCROLL      0x0080L
#define BS_PUSHBUTTON       0x00000000L

#define WS_EX_TOPMOST       0x00000008L
#define WS_EX_TOOLWINDOW    0x00000080L
#define WS_EX_APPWINDOW     0x00040000L
#define WS_EX_NOACTIVATE    0x08000000L

#define WM_CREATE           0x0001
#define WM_DESTROY          0x0002
#define WM_SIZE             0x0005
#define WM_ACTIVATE         0x0006
#define WM_SETFOCUS         0x0007
#define WM_PAINT            0x000F
#define WM_CLOSE            0x0010
#define WM_QUIT             0x0012
#define WM_ERASEBKGND       0x0014
#define WM_MOUSEACTIVATE    0x0021
#define WM_SETFONT          0x0030
#define WM_KEYDOWN          0x0100
#define WM_COMMAND          0x0111
#define WM_TIMER            0x0113
#define WM_MOUSEMOVE        0x0200
#define WM_LBUTTONDOWN      0x0201
#define WM_LBUTTONUP        0x0202
#define WM_LBUTTONDBLCLK    0x0203
#define WM_CAPTURECHANGED   0x0215
#define WM_USER             0x0400
#define WM_APP              0x8000

#define MA_NOACTIVATE       3
#define GWL_STYLE           (-16)
#define GWL_EXSTYLE         (-20)
#define GW_OWNER            4

#define SW_HIDE             0
#define SW_SHOWNORMAL       1
#define SW_SHOWMINIMIZED    2
#define SW_SHOWMAXIMIZED    3
#define SW_SHOWNOACTIVATE   4
#define SW_SHOW             5
#define SW_MINIMIZE         6
#define SW_RESTORE          9

#define HWND_TOP            ((HWND)0)
#define HWND_BOTTOM         ((HWND)1)
#define HWND_TOPMOST        ((HWND)-1)
#define HWND_NOTOPMOST      ((HWND)-2)

#define SWP_NOSIZE          0x0001
#define SWP_NOMOVE          0x0002
#define SWP_NOZORDER        0x0004
#define SWP_NOACTIVATE      0x0010
#define SWP_SHOWWINDOW      0x0040
#define SWP_HIDEWINDOW      0x0080

#define SM_CXSCREEN         0
#define SM_CYSCREEN         1
#define SPI_SETWORKAREA     0x002F
#define SPIF_SENDCHANGE     0x0002

#define TRANSPARENT         1
#define OPAQUE              2
#define PS_SOLID            0
#define NULL_PEN            8
#define NULL_BRUSH          5
#define SRCCOPY             0x00CC0020

#define DT_LEFT             0x00000000
#define DT_CENTER           0x00000001
#define DT_RIGHT            0x00000002
#define DT_VCENTER          0x00000004
#define DT_SINGLELINE       0x00000020
#define DT_NOPREFIX         0x00000800
#define DT_END_ELLIPSIS     0x00008000

#define FW_NORMAL           400
#define FW_SEMIBOLD         600
#define FW_BOLD             700
#define DEFAULT_CHARSET     1
#define CLEARTYPE_QUALITY   5
#define GRADIENT_FILL_RECT_H 0
#define GRADIENT_FILL_RECT_V 1

#define INPUT_KEYBOARD      1
#define KEYEVENTF_EXTENDEDKEY 0x0001
#define KEYEVENTF_KEYUP     0x0002
#define KEYEVENTF_UNICODE   0x0004
#define MAPVK_VK_TO_VSC     0

#define VK_BACK             0x08
#define VK_TAB              0x09
#define VK_RETURN           0x0D
#define VK_SHIFT            0x10
#define VK_CONTROL          0x11
#define VK_MENU             0x12
#define VK_CAPITAL          0x14
#define VK_ESCAPE           0x1B
#define VK_SPACE            0x20
#define VK_PRIOR            0x21
#define VK_NEXT             0x22
#define VK_END              0x23
#define VK_HOME             0x24
#define VK_LEFT             0x25
#define VK_UP               0x26
#define VK_RIGHT            0x27
#define VK_DOWN             0x28
#define VK_DELETE           0x2E
#define VK_LWIN             0x5B
#define VK_F1               0x70
#define VK_OEM_1            0xBA  /* ;: */
#define VK_OEM_PLUS         0xBB  /* =+ */
#define VK_OEM_COMMA        0xBC  /* ,< */
#define VK_OEM_MINUS        0xBD  /* -_ */
#define VK_OEM_PERIOD       0xBE  /* .> */
#define VK_OEM_2            0xBF  /* /? */
#define VK_OEM_3            0xC0  /* `~ */
#define VK_OEM_4            0xDB  /* [{ */
#define VK_OEM_5            0xDC  /* \| */
#define VK_OEM_6            0xDD  /* ]} */
#define VK_OEM_7            0xDE  /* '" */

#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define INVALID_FILE_ATTRIBUTES  0xFFFFFFFF
#define GENERIC_WRITE       0x40000000
#define CREATE_NEW          1
#define FILE_ATTRIBUTE_NORMAL 0x80

#define MB_OK               0x00000000
#define MB_YESNO            0x00000004
#define MB_ICONQUESTION     0x00000020
#define MB_ICONWARNING      0x00000030
#define MB_ICONERROR        0x00000010
#define MB_TOPMOST          0x00040000
#define IDYES               6
#define IDOK                1
#define IDCANCEL            2
#define IDC_ARROW           ((LPCWSTR)(ULONG_PTR)32512)

#define STARTF_USESHOWWINDOW 0x00000001
#define STARTF_USESIZE       0x00000002
#define STARTF_USEPOSITION   0x00000004
#define CREATE_NEW_CONSOLE   0x00000010

#define HEAP_ZERO_MEMORY    0x00000008

/* Shared IPC constants between PixelDesktop, TouchKB, TouchFM */
#define PIXEL_KB_CLASS      L"PixelTouchKBClass"
#define PIXEL_DESK_CLASS    L"PixelDesktopClass"
#define PIXEL_BAR_CLASS     L"PixelTaskbarClass"
#define PIXEL_FM_CLASS      L"PixelTouchFMClass"
#define PIXEL_INPUT_CLASS   L"PixelTouchInputClass"
#define WM_PIXEL_TOGGLE_KB  (WM_APP + 10)
#define WM_PIXEL_SHOW_KB    (WM_APP + 11)
#define WM_PIXEL_HIDE_KB    (WM_APP + 12)
#define TASKBAR_HEIGHT      120

/* DLL imports */
#define IMP __declspec(dllimport)

/* kernel32.dll */
IMP void   ExitProcess(UINT uExitCode);
IMP HMODULE GetModuleHandleW(LPCWSTR lpModuleName);
IMP HANDLE GetProcessHeap(void);
IMP LPVOID HeapAlloc(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes);
IMP BOOL   HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem);
IMP DWORD  GetTickCount(void);
IMP void   Sleep(DWORD dwMilliseconds);
IMP void   GetLocalTime(SYSTEMTIME* lpSystemTime);
IMP BOOL   GlobalMemoryStatusEx(MEMORYSTATUSEX* lpBuffer);
IMP DWORD  GetLogicalDrives(void);
IMP UINT   GetDriveTypeW(LPCWSTR lpRootPathName);
IMP BOOL   GetDiskFreeSpaceExW(LPCWSTR lpDirectoryName, ULONGLONG* lpFreeBytesAvailableToCaller, ULONGLONG* lpTotalNumberOfBytes, ULONGLONG* lpTotalNumberOfFreeBytes);
IMP BOOL   GetVolumeInformationW(LPCWSTR lpRootPathName, LPWSTR lpVolumeNameBuffer, DWORD nVolumeNameSize, DWORD* lpVolumeSerialNumber, DWORD* lpMaximumComponentLength, DWORD* lpFileSystemFlags, LPWSTR lpFileSystemNameBuffer, DWORD nFileSystemNameSize);
IMP HANDLE FindFirstFileW(LPCWSTR lpFileName, WIN32_FIND_DATAW* lpFindFileData);
IMP BOOL   FindNextFileW(HANDLE hFindFile, WIN32_FIND_DATAW* lpFindFileData);
IMP BOOL   FindClose(HANDLE hFindFile);
IMP DWORD  GetFileAttributesW(LPCWSTR lpFileName);
IMP BOOL   CreateDirectoryW(LPCWSTR lpPathName, LPVOID lpSecurityAttributes);
IMP BOOL   RemoveDirectoryW(LPCWSTR lpPathName);
IMP BOOL   DeleteFileW(LPCWSTR lpFileName);
IMP BOOL   CopyFileW(LPCWSTR lpExistingFileName, LPCWSTR lpNewFileName, BOOL bFailIfExists);
IMP BOOL   MoveFileW(LPCWSTR lpExistingFileName, LPCWSTR lpNewFileName);
IMP HANDLE CreateFileW(LPCWSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPVOID lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
IMP BOOL   CloseHandle(HANDLE hObject);
IMP BOOL   CreateProcessW(LPCWSTR lpApplicationName, LPWSTR lpCommandLine, LPVOID lpProcessAttributes, LPVOID lpThreadAttributes, BOOL bInheritHandles, DWORD dwCreationFlags, LPVOID lpEnvironment, LPCWSTR lpCurrentDirectory, STARTUPINFOW* lpStartupInfo, PROCESS_INFORMATION* lpProcessInformation);
IMP HANDLE CreateMutexW(LPVOID lpMutexAttributes, BOOL bInitialOwner, LPCWSTR lpName);
IMP DWORD  GetLastError(void);

/* user32.dll */
IMP ATOM   RegisterClassExW(const WNDCLASSEXW* lpwcx);
IMP HWND   CreateWindowExW(DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam);
IMP BOOL   DestroyWindow(HWND hWnd);
IMP BOOL   ShowWindow(HWND hWnd, int nCmdShow);
IMP BOOL   UpdateWindow(HWND hWnd);
IMP BOOL   IsWindowVisible(HWND hWnd);
IMP BOOL   IsIconic(HWND hWnd);
IMP BOOL   IsWindow(HWND hWnd);
IMP BOOL   SetWindowPos(HWND hWnd, HWND hWndInsertAfter, int X, int Y, int cx, int cy, UINT uFlags);
IMP BOOL   GetClientRect(HWND hWnd, RECT* lpRect);
IMP BOOL   GetWindowRect(HWND hWnd, RECT* lpRect);
IMP BOOL   InvalidateRect(HWND hWnd, const RECT* lpRect, BOOL bErase);
IMP HDC    BeginPaint(HWND hWnd, PAINTSTRUCT* lpPaint);
IMP BOOL   EndPaint(HWND hWnd, const PAINTSTRUCT* lpPaint);
IMP LRESULT DefWindowProcW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
IMP BOOL   GetMessageW(MSG* lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax);
IMP BOOL   TranslateMessage(const MSG* lpMsg);
IMP LRESULT DispatchMessageW(const MSG* lpMsg);
IMP void   PostQuitMessage(int nExitCode);
IMP BOOL   PostMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
IMP LRESULT SendMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
IMP UINT_PTR SetTimer(HWND hWnd, UINT_PTR nIDEvent, UINT uElapse, LPVOID lpTimerFunc);
IMP BOOL   KillTimer(HWND hWnd, UINT_PTR uIDEvent);
IMP int    GetSystemMetrics(int nIndex);
IMP BOOL   SystemParametersInfoW(UINT uiAction, UINT uiParam, LPVOID pvParam, UINT fWinIni);
IMP HWND   SetCapture(HWND hWnd);
IMP BOOL   ReleaseCapture(void);
IMP HWND   GetForegroundWindow(void);
IMP BOOL   SetForegroundWindow(HWND hWnd);
IMP HWND   SetFocus(HWND hWnd);
IMP HWND   FindWindowW(LPCWSTR lpClassName, LPCWSTR lpWindowName);
IMP BOOL   EnumWindows(WNDENUMPROC lpEnumFunc, LPARAM lParam);
IMP int    GetWindowTextW(HWND hWnd, LPWSTR lpString, int nMaxCount);
IMP int    GetWindowTextLengthW(HWND hWnd);
IMP BOOL   SetWindowTextW(HWND hWnd, LPCWSTR lpString);
IMP int    GetClassNameW(HWND hWnd, LPWSTR lpClassName, int nMaxCount);
IMP LONG   GetWindowLongW(HWND hWnd, int nIndex);
IMP HWND   GetWindow(HWND hWnd, UINT uCmd);
IMP UINT   SendInput(UINT cInputs, INPUT* pInputs, int cbSize);
IMP UINT   MapVirtualKeyW(UINT uCode, UINT uMapType);
IMP int    FillRect(HDC hDC, const RECT* lprc, HBRUSH hbr);
IMP int    DrawTextW(HDC hdc, LPCWSTR lpchText, int cchText, RECT* lprc, UINT format);
IMP int    MessageBoxW(HWND hWnd, LPCWSTR lpText, LPCWSTR lpCaption, UINT uType);
IMP HCURSOR LoadCursorW(HINSTANCE hInstance, LPCWSTR lpCursorName);
IMP BOOL   EnableWindow(HWND hWnd, BOOL bEnable);

/* gdi32.dll */
IMP int    AddFontResourceW(LPCWSTR lpFileName);
IMP HFONT  CreateFontIndirectW(const LOGFONTW* lplf);
IMP HBRUSH CreateSolidBrush(COLORREF color);
IMP HPEN   CreatePen(int iStyle, int cWidth, COLORREF color);
IMP HGDIOBJ GetStockObject(int i);
IMP HGDIOBJ SelectObject(HDC hdc, HGDIOBJ h);
IMP BOOL   DeleteObject(HGDIOBJ ho);
IMP int    SetBkMode(HDC hdc, int mode);
IMP COLORREF SetTextColor(HDC hdc, COLORREF color);
IMP BOOL   RoundRect(HDC hdc, int left, int top, int right, int bottom, int width, int height);
IMP BOOL   Rectangle(HDC hdc, int left, int top, int right, int bottom);
IMP BOOL   Ellipse(HDC hdc, int left, int top, int right, int bottom);
IMP BOOL   MoveToEx(HDC hdc, int x, int y, POINT* lppt);
IMP BOOL   LineTo(HDC hdc, int x, int y);
IMP HDC    CreateCompatibleDC(HDC hdc);
IMP HBITMAP CreateCompatibleBitmap(HDC hdc, int cx, int cy);
IMP BOOL   DeleteDC(HDC hdc);
IMP BOOL   BitBlt(HDC hdc, int x, int y, int cx, int cy, HDC hdcSrc, int x1, int y1, DWORD rop);

/* msimg32.dll */
IMP BOOL   GradientFill(HDC hdc, TRIVERTEX* pVertex, ULONG nVertex, LPVOID pMesh, ULONG nMesh, ULONG ulMode);

/* shell32.dll */
IMP HINSTANCE ShellExecuteW(HWND hwnd, LPCWSTR lpOperation, LPCWSTR lpFile, LPCWSTR lpParameters, LPCWSTR lpDirectory, int nShowCmd);

/* msvcrt.dll */
IMP int    _snwprintf(WCHAR* buffer, SIZE_T count, const WCHAR* format, ...);
IMP int    _wcsicmp(const WCHAR* s1, const WCHAR* s2);

/* crt_min.c helpers */
void*  memset(void* dst, int val, SIZE_T n);
void*  memcpy(void* dst, const void* src, SIZE_T n);
int    wstr_len(const WCHAR* s);
void   wstr_copy(WCHAR* dst, const WCHAR* src, int max_chars);
void   wstr_cat(WCHAR* dst, const WCHAR* src, int max_chars);
BOOL   wstr_eq(const WCHAR* a, const WCHAR* b);
void   LoadPixelUiFont(void);
HFONT  MakeUiFont(int pxHeight, int weight);
void   DrawRoundBox(HDC hdc, int l, int t, int r, int b, int rad, COLORREF fill, COLORREF border, int borderW);
void   DrawGradRect(HDC hdc, int l, int t, int r, int b, COLORREF c1, COLORREF c2, BOOL vertical);
void   LaunchExe(LPCWSTR cmdLine, LPCWSTR workDir, BOOL useCmdPos);

#endif
