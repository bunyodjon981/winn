#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <vector>
#include <string>
#include <cstdio>
#include <cwchar>

#include "WallpaperEngine.h"
#include "IconManager.h"

using namespace Gdiplus;

#define WM_TRAYICON       (WM_USER + 100)
#define WM_DESKTOP_CLICK  (WM_USER + 101)

#define IDC_SEARCH_EDIT   1001
#define IDC_CAT_COMBO     1002
#define IDC_EFF_COMBO     1003
#define IDC_SNOW_CHK      1004
#define IDC_WALL_LIST     1005
#define IDC_BTN_LIVE      1006
#define IDC_BTN_STATIC    1007
#define IDC_PACK_COMBO    1008
#define IDC_SHORTCUT_LIST 1009
#define IDC_BTN_ICON_ONE  1010
#define IDC_BTN_ICON_ALL  1011
#define IDC_BTN_ICON_RST  1012
#define IDC_STARTUP_CHK   1013
#define IDC_PREVIEW_BOX   1014

#define ID_TRAY_OPEN      2001
#define ID_TRAY_EXIT      2002

static WallpaperEngine* g_engine = NULL;
static IconManager* g_iconMgr = NULL;

static HWND g_hMain = NULL;
static HWND g_hLive = NULL;
static HWND g_hSnow = NULL;
static HWND g_hPreview = NULL;
static HWND g_hSearch = NULL;
static HWND g_hCatCombo = NULL;
static HWND g_hEffCombo = NULL;
static HWND g_hSnowChk = NULL;
static HWND g_hWallList = NULL;
static HWND g_hPackCombo = NULL;
static HWND g_hShortcutList = NULL;
static HWND g_hStartupChk = NULL;
static HWND g_hStatusLabel = NULL;

static HHOOK g_mouseHook = NULL;
static HFONT g_uiFont = NULL;
static HFONT g_boldFont = NULL;
static HBRUSH g_bgBrush = NULL;
static HBRUSH g_panelBrush = NULL;

static std::vector<int> g_filteredIds;
static std::vector<ShortcutItem> g_shortcuts;
static int g_selectedId = 1;
static ClickEffectType g_clickEffect = EFF_RIPPLE;
static bool g_snowOnIcons = true;
static float g_timeSec = 0.0f;
static float g_mouseXNorm = 0.5f;
static float g_mouseYNorm = 0.45f;
static int g_frameCounter = 0;
static std::vector<RECT> g_cachedIconRects;
static NOTIFYICONDATAW g_nid;

// ---------------------------------------------------------------------------
// Desktop WorkerW & SysListView32 helpers (Windows 7 32-bit native)
// ---------------------------------------------------------------------------
struct EnumWorkerData {
    HWND workerW;
};

static BOOL CALLBACK EnumWindowsFindWorker(HWND hwnd, LPARAM lParam) {
    HWND shellView = FindWindowExW(hwnd, NULL, L"SHELLDLL_DefView", NULL);
    if (shellView != NULL) {
        EnumWorkerData* data = (EnumWorkerData*)lParam;
        data->workerW = FindWindowExW(NULL, hwnd, L"WorkerW", NULL);
        return FALSE;
    }
    return TRUE;
}

static HWND GetDesktopWorkerW() {
    HWND progman = FindWindowW(L"Progman", NULL);
    if (!progman) return NULL;
    DWORD_PTR res = 0;
    SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &res);

    EnumWorkerData data;
    data.workerW = NULL;
    EnumWindows(EnumWindowsFindWorker, (LPARAM)&data);
    if (data.workerW == NULL) {
        data.workerW = progman;
    }
    return data.workerW;
}

static BOOL CALLBACK EnumWindowsFindListView(HWND hwnd, LPARAM lParam) {
    HWND shellView = FindWindowExW(hwnd, NULL, L"SHELLDLL_DefView", NULL);
    if (shellView != NULL) {
        HWND lv = FindWindowExW(shellView, NULL, L"SysListView32", NULL);
        if (lv != NULL) {
            *(HWND*)lParam = lv;
            return FALSE;
        }
    }
    return TRUE;
}

static HWND GetDesktopListView() {
    HWND lv = NULL;
    HWND progman = FindWindowW(L"Progman", NULL);
    if (progman) {
        HWND shell = FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL);
        if (shell) lv = FindWindowExW(shell, NULL, L"SysListView32", NULL);
    }
    if (!lv) {
        EnumWindows(EnumWindowsFindListView, (LPARAM)&lv);
    }
    return lv;
}

static std::vector<RECT> ReadDesktopIconRects() {
    std::vector<RECT> out;
    HWND lv = GetDesktopListView();
    if (!lv) return out;

    int count = (int)SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0);
    if (count <= 0 || count > 256) return out;

    DWORD pid = 0;
    GetWindowThreadProcessId(lv, &pid);
    if (!pid) return out;

    HANDLE hProc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE, FALSE, pid);
    if (!hProc) return out;

    void* remoteMem = VirtualAllocEx(hProc, NULL, sizeof(RECT), MEM_COMMIT, PAGE_READWRITE);
    if (remoteMem) {
        for (int i = 0; i < count; ++i) {
            RECT req;
            ZeroMemory(&req, sizeof(req));
            req.left = LVIR_ICON;
            SIZE_T bytes = 0;
            if (WriteProcessMemory(hProc, remoteMem, &req, sizeof(RECT), &bytes)) {
                if (SendMessageW(lv, LVM_GETITEMRECT, (WPARAM)i, (LPARAM)remoteMem)) {
                    RECT rc;
                    if (ReadProcessMemory(hProc, remoteMem, &rc, sizeof(RECT), &bytes)) {
                        int w = rc.right - rc.left;
                        int h = rc.bottom - rc.top;
                        if (w > 8 && h > 8 && w < 256 && h < 256) {
                            out.push_back(rc);
                        }
                    }
                }
            }
        }
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
    }
    CloseHandle(hProc);
    return out;
}

static bool IsPointOnDesktop(POINT pt) {
    HWND hwnd = WindowFromPoint(pt);
    if (!hwnd) return false;
    wchar_t cls[128] = {0};
    GetClassNameW(hwnd, cls, 128);
    return wcscmp(cls, L"SysListView32") == 0 ||
           wcscmp(cls, L"WorkerW") == 0 ||
           wcscmp(cls, L"Progman") == 0 ||
           wcscmp(cls, L"SHELLDLL_DefView") == 0;
}

static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && wParam == WM_LBUTTONDOWN && g_hLive) {
        MSLLHOOKSTRUCT* ms = (MSLLHOOKSTRUCT*)lParam;
        if (IsPointOnDesktop(ms->pt)) {
            PostMessageW(g_hLive, WM_DESKTOP_CLICK, (WPARAM)ms->pt.x, (LPARAM)ms->pt.y);
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Live Desktop Wallpaper Window (attached behind icons via WorkerW)
// ---------------------------------------------------------------------------
static LRESULT CALLBACK LiveWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DESKTOP_CLICK: {
            int sx = (int)(short)wParam;
            int sy = (int)(short)lParam;
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 1 && h > 1) {
                g_mouseXNorm = (float)sx / (float)w;
                g_mouseYNorm = (float)sy / (float)h;
            }
            const WallpaperEntry& item = g_engine->FindById(g_selectedId);
            g_engine->SpawnClickBurst((float)sx, (float)sy, g_clickEffect, item.accent);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 1 && h > 1) {
                HDC memDc = CreateCompatibleDC(hdc);
                HBITMAP hBmp = CreateCompatibleBitmap(hdc, w, h);
                HGDIOBJ old = SelectObject(memDc, hBmp);
                {
                    Graphics g(memDc);
                    const WallpaperEntry& item = g_engine->FindById(g_selectedId);
                    g_engine->RenderScene(g, w, h, item, g_timeSec, g_mouseXNorm, g_mouseYNorm);
                    g_engine->RenderClickBursts(g);
                }
                BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
                SelectObject(memDc, old);
                DeleteObject(hBmp);
                DeleteDC(memDc);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Click-Through Snow Overlay Window (draws snow + snow caps over icons)
// ---------------------------------------------------------------------------
static void UpdateSnowOverlay() {
    if (!g_hSnow) return;
    const WallpaperEntry& item = g_engine->FindById(g_selectedId);
    bool active = g_snowOnIcons || item.isSnowy;
    if (!active) {
        if (IsWindowVisible(g_hSnow)) ShowWindow(g_hSnow, SW_HIDE);
        return;
    }
    if (!IsWindowVisible(g_hSnow)) ShowWindow(g_hSnow, SW_SHOWNA);

    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);
    if (w < 1 || h < 1) return;

    Bitmap bmp(w, h, PixelFormat32bppPARGB);
    {
        Graphics g(&bmp);
        g.Clear(Color(0, 0, 0, 0));
        g_engine->RenderSnowAndIconCaps(g, g_cachedIconRects);
    }

    HBITMAP hBmp = NULL;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &hBmp) == Ok && hBmp) {
        HDC scrDc = GetDC(NULL);
        HDC memDc = CreateCompatibleDC(scrDc);
        HGDIOBJ old = SelectObject(memDc, hBmp);

        SIZE sz = { w, h };
        POINT dstPt = { 0, 0 };
        POINT srcPt = { 0, 0 };
        BLENDFUNCTION bf;
        bf.BlendOp = AC_SRC_OVER;
        bf.BlendFlags = 0;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;

        UpdateLayeredWindow(g_hSnow, scrDc, &dstPt, &sz, memDc, &srcPt, 0, &bf, ULW_ALPHA);

        SelectObject(memDc, old);
        DeleteObject(hBmp);
        DeleteDC(memDc);
        ReleaseDC(NULL, scrDc);
    }
}

static LRESULT CALLBACK SnowWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Live Preview Canvas inside Main Window
// ---------------------------------------------------------------------------
static LRESULT CALLBACK PreviewWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_LBUTTONDOWN: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            const WallpaperEntry& item = g_engine->FindById(g_selectedId);
            g_engine->SpawnClickBurst((float)x, (float)y, g_clickEffect, item.accent);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 1 && h > 1) {
                HDC memDc = CreateCompatibleDC(hdc);
                HBITMAP hBmp = CreateCompatibleBitmap(hdc, w, h);
                HGDIOBJ old = SelectObject(memDc, hBmp);
                {
                    Graphics g(memDc);
                    const WallpaperEntry& item = g_engine->FindById(g_selectedId);
                    g_engine->RenderScene(g, w, h, item, g_timeSec, 0.5f, 0.45f);
                    g_engine->RenderClickBursts(g);

                    // Draw sample mini desktop icons with snow caps in preview
                    if (g_snowOnIcons || item.isSnowy) {
                        std::vector<RECT> miniIcons;
                        for (int i = 0; i < 3; ++i) {
                            RECT r = { 18, 18 + i * 54, 54, 54 + i * 54 };
                            SolidBrush ib(Color(150, 20, 45, 80));
                            g.FillRectangle(&ib, r.left, r.top, 36, 36);
                            Pen ip(Color(210, 140, 220, 255), 1.5f);
                            g.DrawRectangle(&ip, r.left, r.top, 36, 36);
                            miniIcons.push_back(r);
                        }
                        g_engine->RenderSnowAndIconCaps(g, miniIcons);
                    }
                }
                BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
                SelectObject(memDc, old);
                DeleteObject(hBmp);
                DeleteDC(memDc);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// UI Actions & Helpers
// ---------------------------------------------------------------------------
static void RefreshWallpaperList() {
    wchar_t qBuf[128] = {0};
    GetWindowTextW(g_hSearch, qBuf, 128);
    CharLowerW(qBuf);
    std::wstring query = qBuf;

    int catIdx = (int)SendMessageW(g_hCatCombo, CB_GETCURSEL, 0, 0);
    if (catIdx < 0) catIdx = 0;

    SendMessageW(g_hWallList, LB_RESETCONTENT, 0, 0);
    g_filteredIds.clear();

    const std::vector<WallpaperEntry>& all = g_engine->GetAll();
    for (size_t i = 0; i < all.size(); ++i) {
        const WallpaperEntry& w = all[i];
        bool matchCat =
            (catIdx == 0) ||
            (catIdx == 1 && w.category == CAT_LIVE) ||
            (catIdx == 2 && w.category == CAT_STATIC) ||
            (catIdx == 3 && w.category == CAT_ANIMATED) ||
            (catIdx == 4 && w.isSnowy);

        std::wstring lowerTitle = w.title;
        if (!lowerTitle.empty()) CharLowerW(&lowerTitle[0]);
        bool matchQ = query.empty() || (lowerTitle.find(query) != std::wstring::npos);

        if (matchCat && matchQ) {
            g_filteredIds.push_back(w.id);
            wchar_t line[200];
            swprintf(line, 200, L"[#%d] %ls", w.id, w.title.c_str());
            SendMessageW(g_hWallList, LB_ADDSTRING, 0, (LPARAM)line);
        }
    }
}

static void RefreshShortcutList() {
    SendMessageW(g_hShortcutList, LB_RESETCONTENT, 0, 0);
    g_shortcuts = g_iconMgr->ScanDesktopShortcuts();
    if (g_shortcuts.empty()) {
        SendMessageW(g_hShortcutList, LB_ADDSTRING, 0, (LPARAM)L"(Ish stolida .lnk yorliq topilmadi)");
        return;
    }
    for (size_t i = 0; i < g_shortcuts.size(); ++i) {
        SendMessageW(g_hShortcutList, LB_ADDSTRING, 0, (LPARAM)g_shortcuts[i].name.c_str());
    }
}

static void AttachLiveWallpaperToDesktop() {
    HWND workerW = GetDesktopWorkerW();
    if (workerW && g_hLive) {
        SetParent(g_hLive, workerW);
    }
    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(g_hLive, NULL, 0, 0, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
}

static void ApplyStaticWallpaperNow() {
    const WallpaperEntry& item = g_engine->FindById(g_selectedId);
    wchar_t base[MAX_PATH] = {0};
    SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base);
    std::wstring dir = std::wstring(base) + L"\\JonliFon";
    CreateDirectoryW(dir.c_str(), NULL);
    std::wstring bmpPath = dir + L"\\win7_wallpaper.bmp";

    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);
    if (g_engine->SaveStaticWallpaperBmp(item, w, h, bmpPath)) {
        ShowWindow(g_hLive, SW_HIDE);
        SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (PVOID)bmpPath.c_str(), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        SetWindowTextW(g_hStatusLabel, L"Statik fon rasmi Windows 7 ish stoliga o'rnatildi!");
    } else {
        MessageBoxW(g_hMain, L"Fon rasmini saqlashda xatolik yuz berdi.", L"Jonli Fon", MB_ICONERROR);
    }
}

static void ToggleWindowsStartup(bool enable) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        if (enable) {
            wchar_t exePath[MAX_PATH] = {0};
            GetModuleFileNameW(NULL, exePath, MAX_PATH);
            std::wstring cmd = std::wstring(L"\"") + exePath + L"\"";
            RegSetValueExW(hKey, L"JonliFonWin7", 0, REG_SZ, (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(hKey, L"JonliFonWin7");
        }
        RegCloseKey(hKey);
    }
}

static bool IsStartupEnabled() {
    HKEY hKey = NULL;
    bool exists = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, sz = 0;
        if (RegQueryValueExW(hKey, L"JonliFonWin7", NULL, &type, NULL, &sz) == ERROR_SUCCESS) {
            exists = true;
        }
        RegCloseKey(hKey);
    }
    return exists;
}

static HWND MakeControl(const wchar_t* cls, const wchar_t* text, DWORD style, DWORD exStyle,
                        int x, int y, int w, int h, HWND parent, int id) {
    HWND hw = CreateWindowExW(exStyle, cls, text, style, x, y, w, h, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (hw && g_uiFont) SendMessageW(hw, WM_SETFONT, (WPARAM)g_uiFont, TRUE);
    return hw;
}

// ---------------------------------------------------------------------------
// Main Control Window
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_bgBrush = CreateSolidBrush(RGB(10, 17, 32));
            g_panelBrush = CreateSolidBrush(RGB(19, 30, 54));
            g_uiFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            g_boldFont = CreateFontW(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

            HWND titleLbl = MakeControl(L"STATIC", L"Jonli Fon Studio — Windows 7 (32-bit) • 300 ta Fon",
                                        WS_CHILD | WS_VISIBLE, 0, 16, 12, 560, 24, hwnd, 0);
            SendMessageW(titleLbl, WM_SETFONT, (WPARAM)g_boldFont, TRUE);

            g_hStatusLabel = MakeControl(L"STATIC", L"Tayyor! Ekranga sichqoncha bilan bossangiz animatsiya chiqadi.",
                                         WS_CHILD | WS_VISIBLE, 0, 580, 14, 370, 22, hwnd, 0);

            // Top Filters
            MakeControl(L"STATIC", L"Qidirish:", WS_CHILD | WS_VISIBLE, 0, 16, 48, 60, 22, hwnd, 0);
            g_hSearch = MakeControl(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                    0, 78, 45, 200, 25, hwnd, IDC_SEARCH_EDIT);

            g_hCatCombo = MakeControl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                      0, 290, 45, 195, 200, hwnd, IDC_CAT_COMBO);
            SendMessageW(g_hCatCombo, CB_ADDSTRING, 0, (LPARAM)L"Barchasi (300)");
            SendMessageW(g_hCatCombo, CB_ADDSTRING, 0, (LPARAM)L"Jonli Fon (100)");
            SendMessageW(g_hCatCombo, CB_ADDSTRING, 0, (LPARAM)L"Fon Rasm (100)");
            SendMessageW(g_hCatCombo, CB_ADDSTRING, 0, (LPARAM)L"Animatsiyali (100)");
            SendMessageW(g_hCatCombo, CB_ADDSTRING, 0, (LPARAM)L"Qorli Fonlar");
            SendMessageW(g_hCatCombo, CB_SETCURSEL, 0, 0);

            g_hEffCombo = MakeControl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                      0, 498, 45, 195, 220, hwnd, IDC_EFF_COMBO);
            const wchar_t* effNames[8] = {
                L"To'lqin halqasi", L"Yulduz chaqnashi", L"Qor zarralari", L"Neon doira",
                L"Gul barglari", L"Chiroqchalar", L"Kiber impuls", L"Muz qirralari"
            };
            for (int i = 0; i < 8; ++i) SendMessageW(g_hEffCombo, CB_ADDSTRING, 0, (LPARAM)effNames[i]);
            SendMessageW(g_hEffCombo, CB_SETCURSEL, 0, 0);

            g_hSnowChk = MakeControl(L"BUTTON", L"Ikonkalar ustida qor", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                     0, 708, 47, 185, 22, hwnd, IDC_SNOW_CHK);
            SendMessageW(g_hSnowChk, BM_SETCHECK, BST_CHECKED, 0);

            // Left: 300 Wallpaper List
            g_hWallList = MakeControl(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
                                      0, 16, 84, 320, 445, hwnd, IDC_WALL_LIST);

            // Middle: Live Interactive Preview + Apply buttons
            g_hPreview = CreateWindowExW(WS_EX_CLIENTEDGE, L"JonliFonPreviewCls", L"",
                                         WS_CHILD | WS_VISIBLE, 350, 84, 340, 385,
                                         hwnd, (HMENU)IDC_PREVIEW_BOX, GetModuleHandleW(NULL), NULL);

            MakeControl(L"BUTTON", L"Jonli Fon Qo'yish", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        0, 350, 482, 164, 46, hwnd, IDC_BTN_LIVE);
            MakeControl(L"BUTTON", L"Statik Fon Qo'yish", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        0, 526, 482, 164, 46, hwnd, IDC_BTN_STATIC);

            // Right: Desktop Icon Customizer
            HWND iconTitle = MakeControl(L"STATIC", L"Ilova Ikonkalarini O'zgartirish:",
                                         WS_CHILD | WS_VISIBLE, 0, 706, 84, 245, 22, hwnd, 0);
            SendMessageW(iconTitle, WM_SETFONT, (WPARAM)g_boldFont, TRUE);

            g_hPackCombo = MakeControl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                       0, 706, 110, 245, 220, hwnd, IDC_PACK_COMBO);
            for (int i = 0; i < IconManager::PACK_COUNT; ++i) {
                SendMessageW(g_hPackCombo, CB_ADDSTRING, 0, (LPARAM)IconManager::GetPackName(i));
            }
            SendMessageW(g_hPackCombo, CB_SETCURSEL, 0, 0);

            g_hShortcutList = MakeControl(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
                                          0, 706, 144, 245, 225, hwnd, IDC_SHORTCUT_LIST);

            MakeControl(L"BUTTON", L"Tanlangan Ikonkani O'zgartirish", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        0, 706, 380, 245, 34, hwnd, IDC_BTN_ICON_ONE);
            MakeControl(L"BUTTON", L"Barcha Ikonkalarni O'zgartirish", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        0, 706, 422, 245, 34, hwnd, IDC_BTN_ICON_ALL);
            MakeControl(L"BUTTON", L"Asl Ikonkalarga Qaytarish", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        0, 706, 464, 245, 34, hwnd, IDC_BTN_ICON_RST);

            g_hStartupChk = MakeControl(L"BUTTON", L"Windows 7 bilan avtomatik yoqish", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                        0, 706, 508, 250, 22, hwnd, IDC_STARTUP_CHK);
            if (IsStartupEnabled()) {
                SendMessageW(g_hStartupChk, BM_SETCHECK, BST_CHECKED, 0);
            }

            RefreshWallpaperList();
            RefreshShortcutList();
            SendMessageW(g_hWallList, LB_SETCURSEL, 0, 0);

            SetTimer(hwnd, 1, 33, NULL);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(240, 248, 255));
            SetBkColor(hdc, RGB(10, 17, 32));
            return (LRESULT)g_bgBrush;
        }
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(240, 248, 255));
            SetBkColor(hdc, RGB(19, 30, 54));
            return (LRESULT)g_panelBrush;
        }
        case WM_TIMER: {
            g_timeSec += 0.033f;
            ++g_frameCounter;
            if (g_frameCounter % 35 == 1) {
                g_cachedIconRects = ReadDesktopIconRects();
            }
            const WallpaperEntry& item = g_engine->FindById(g_selectedId);
            bool snowActive = g_snowOnIcons || item.isSnowy;
            int w = GetSystemMetrics(SM_CXSCREEN);
            int h = GetSystemMetrics(SM_CYSCREEN);
            g_engine->StepParticles(0.033f, w, h, snowActive);

            if (g_hLive && IsWindowVisible(g_hLive)) InvalidateRect(g_hLive, NULL, FALSE);
            if (g_hPreview && IsWindowVisible(hwnd)) InvalidateRect(g_hPreview, NULL, FALSE);
            UpdateSnowOverlay();
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == IDC_SEARCH_EDIT && code == EN_CHANGE) {
                RefreshWallpaperList();
            } else if (id == IDC_CAT_COMBO && code == CBN_SELCHANGE) {
                RefreshWallpaperList();
            } else if (id == IDC_EFF_COMBO && code == CBN_SELCHANGE) {
                int eff = (int)SendMessageW(g_hEffCombo, CB_GETCURSEL, 0, 0);
                if (eff >= 0 && eff <= 7) g_clickEffect = (ClickEffectType)eff;
            } else if (id == IDC_SNOW_CHK) {
                g_snowOnIcons = (SendMessageW(g_hSnowChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            } else if (id == IDC_WALL_LIST && code == LBN_SELCHANGE) {
                int idx = (int)SendMessageW(g_hWallList, LB_GETCURSEL, 0, 0);
                if (idx >= 0 && idx < (int)g_filteredIds.size()) {
                    g_selectedId = g_filteredIds[idx];
                    const WallpaperEntry& item = g_engine->FindById(g_selectedId);
                    if (item.isSnowy) {
                        g_snowOnIcons = true;
                        SendMessageW(g_hSnowChk, BM_SETCHECK, BST_CHECKED, 0);
                    }
                    SetWindowTextW(g_hStatusLabel, item.title.c_str());
                }
            } else if (id == IDC_BTN_LIVE) {
                AttachLiveWallpaperToDesktop();
                SetWindowTextW(g_hStatusLabel, L"Jonli fon ish stoliga o'rnatildi!");
            } else if (id == IDC_BTN_STATIC) {
                ApplyStaticWallpaperNow();
            } else if (id == IDC_BTN_ICON_ONE) {
                int sIdx = (int)SendMessageW(g_hShortcutList, LB_GETCURSEL, 0, 0);
                int pIdx = (int)SendMessageW(g_hPackCombo, CB_GETCURSEL, 0, 0);
                if (sIdx >= 0 && sIdx < (int)g_shortcuts.size()) {
                    std::wstring ico = g_iconMgr->GenerateThemeIcon(pIdx, sIdx, g_snowOnIcons);
                    if (g_iconMgr->ApplyIconToShortcut(g_shortcuts[sIdx].lnkPath, ico, 0)) {
                        SetWindowTextW(g_hStatusLabel, L"Tanlangan ikonka o'zgartirildi!");
                    }
                } else {
                    MessageBoxW(hwnd, L"Avval ro'yxatdan birorta yorliqni tanlang.", L"Jonli Fon", MB_OK);
                }
            } else if (id == IDC_BTN_ICON_ALL) {
                int pIdx = (int)SendMessageW(g_hPackCombo, CB_GETCURSEL, 0, 0);
                int cnt = g_iconMgr->ApplyPackToAllShortcuts(pIdx, g_snowOnIcons);
                wchar_t msgBuf[128];
                swprintf(msgBuf, 128, L"%d ta ish stoli ikonkasi yangilandi!", cnt);
                SetWindowTextW(g_hStatusLabel, msgBuf);
            } else if (id == IDC_BTN_ICON_RST) {
                int cnt = g_iconMgr->RestoreAllShortcuts();
                wchar_t msgBuf[128];
                swprintf(msgBuf, 128, L"%d ta ikonka asl holiga qaytarildi!", cnt);
                SetWindowTextW(g_hStatusLabel, msgBuf);
            } else if (id == IDC_STARTUP_CHK) {
                bool on = (SendMessageW(g_hStartupChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
                ToggleWindowsStartup(on);
            } else if (id == ID_TRAY_OPEN) {
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            } else if (id == ID_TRAY_EXIT) {
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_TRAYICON: {
            if (lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            } else if (lParam == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN, L"Jonli Fon oynasini ochish");
                AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Chiqish");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(menu);
            }
            return 0;
        }
        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_bgBrush) DeleteObject(g_bgBrush);
            if (g_panelBrush) DeleteObject(g_panelBrush);
            if (g_uiFont) DeleteObject(g_uiFont);
            if (g_boldFont) DeleteObject(g_boldFont);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// WinMain Entry Point
// ---------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);

    ULONG_PTR gdiplusToken = 0;
    GdiplusStartupInput gdiInput;
    GdiplusStartup(&gdiplusToken, &gdiInput, NULL);

    g_engine = new WallpaperEngine();
    g_iconMgr = new IconManager();

    WNDCLASSEXW wcLive = {0};
    wcLive.cbSize = sizeof(wcLive);
    wcLive.lpfnWndProc = LiveWndProc;
    wcLive.hInstance = hInstance;
    wcLive.lpszClassName = L"JonliFonLiveCls";
    RegisterClassExW(&wcLive);

    WNDCLASSEXW wcSnow = {0};
    wcSnow.cbSize = sizeof(wcSnow);
    wcSnow.lpfnWndProc = SnowWndProc;
    wcSnow.hInstance = hInstance;
    wcSnow.lpszClassName = L"JonliFonSnowCls";
    RegisterClassExW(&wcSnow);

    WNDCLASSEXW wcPrev = {0};
    wcPrev.cbSize = sizeof(wcPrev);
    wcPrev.lpfnWndProc = PreviewWndProc;
    wcPrev.hInstance = hInstance;
    wcPrev.hCursor = LoadCursorW(NULL, IDC_HAND);
    wcPrev.lpszClassName = L"JonliFonPreviewCls";
    RegisterClassExW(&wcPrev);

    WNDCLASSEXW wcMain = {0};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.lpfnWndProc = MainWndProc;
    wcMain.hInstance = hInstance;
    wcMain.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcMain.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcMain.hbrBackground = CreateSolidBrush(RGB(10, 17, 32));
    wcMain.lpszClassName = L"JonliFonMainCls";
    RegisterClassExW(&wcMain);

    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int scrH = GetSystemMetrics(SM_CYSCREEN);

    g_hLive = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"JonliFonLiveCls", L"",
                              WS_POPUP, 0, 0, scrW, scrH, NULL, NULL, hInstance, NULL);
    AttachLiveWallpaperToDesktop();

    g_hSnow = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                              L"JonliFonSnowCls", L"", WS_POPUP, 0, 0, scrW, scrH, NULL, NULL, hInstance, NULL);

    g_hMain = CreateWindowExW(0, L"JonliFonMainCls", L"Jonli Fon Studio — Windows 7 (32-bit)",
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                              CW_USEDEFAULT, CW_USEDEFAULT, 980, 585, NULL, NULL, hInstance, NULL);

    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hMain;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy(g_nid.szTip, L"Jonli Fon Studio (300 ta fon)");
    Shell_NotifyIconW(NIM_ADD, &g_nid);

    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, hInstance, 0);

    ShowWindow(g_hMain, nCmdShow);
    UpdateWindow(g_hMain);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_mouseHook) UnhookWindowsHookEx(g_mouseHook);
    if (g_hSnow) DestroyWindow(g_hSnow);
    if (g_hLive) DestroyWindow(g_hLive);

    delete g_iconMgr;
    delete g_engine;
    GdiplusShutdown(gdiplusToken);
    CoUninitialize();
    return 0;
}
