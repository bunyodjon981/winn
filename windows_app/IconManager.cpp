#include "IconManager.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

using namespace Gdiplus;

static const wchar_t* kPackNames[8] = {
    L"Win7 Aero Shisha",
    L"Qishki Muz",
    L"Neon Kiber",
    L"Win7 Klassik",
    L"Oltin Lyuks",
    L"Minimal Oq",
    L"Zumrad Tabiat",
    L"Retro Piksel"
};

static const COLORREF kPackColors[8] = {
    RGB(56, 189, 248),
    RGB(224, 242, 254),
    RGB(34, 211, 238),
    RGB(59, 130, 246),
    RGB(251, 191, 36),
    RGB(241, 245, 249),
    RGB(52, 211, 153),
    RGB(244, 114, 182)
};

const wchar_t* IconManager::GetPackName(int index) {
    if (index < 0 || index >= PACK_COUNT) index = 0;
    return kPackNames[index];
}

COLORREF IconManager::GetPackColor(int index) {
    if (index < 0 || index >= PACK_COUNT) index = 0;
    return kPackColors[index];
}

std::wstring IconManager::GetAppDataDir() {
    wchar_t base[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base))) {
        std::wstring dir = std::wstring(base) + L"\\JonliFon";
        CreateDirectoryW(dir.c_str(), NULL);
        std::wstring iconDir = dir + L"\\Icons";
        CreateDirectoryW(iconDir.c_str(), NULL);
        return dir;
    }
    return L".";
}

std::vector<ShortcutItem> IconManager::ScanDesktopShortcuts() {
    std::vector<ShortcutItem> items;
    wchar_t desktop[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desktop))) {
        return items;
    }

    std::wstring pattern = std::wstring(desktop) + L"\\*.lnk";
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return items;

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            std::wstring fname = fd.cFileName;
            size_t dot = fname.rfind(L'.');
            std::wstring title = (dot != std::wstring::npos) ? fname.substr(0, dot) : fname;
            ShortcutItem sc;
            sc.name = title;
            sc.lnkPath = std::wstring(desktop) + L"\\" + fname;
            sc.originalIconIndex = 0;
            items.push_back(sc);
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
    return items;
}

static void AddRoundedRectPath(GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

bool IconManager::SaveBitmapAsIco(void* gdiplusBitmapPtr, const std::wstring& icoPath) {
    Bitmap* bmp = (Bitmap*)gdiplusBitmapPtr;
    if (!bmp) return false;

    const int w = 64;
    const int h = 64;
    BitmapData bd;
    Rect lockRect(0, 0, w, h);
    if (bmp->LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB, &bd) != Ok) {
        return false;
    }

    HANDLE hf = CreateFileW(icoPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        bmp->UnlockBits(&bd);
        return false;
    }

    DWORD written = 0;
    // ICONDIR (6 bytes)
    WORD iconDir[3] = { 0, 1, 1 };
    WriteFile(hf, iconDir, 6, &written, NULL);

    DWORD xorSize = w * h * 4;
    DWORD andStride = ((w + 31) / 32) * 4;
    DWORD andSize = andStride * h;
    DWORD imgSize = sizeof(BITMAPINFOHEADER) + xorSize + andSize;

    // ICONDIRENTRY (16 bytes)
#pragma pack(push, 1)
    struct IconDirEntry {
        BYTE bWidth;
        BYTE bHeight;
        BYTE bColorCount;
        BYTE bReserved;
        WORD wPlanes;
        WORD wBitCount;
        DWORD dwBytesInRes;
        DWORD dwImageOffset;
    };
#pragma pack(pop)
    IconDirEntry entry;
    entry.bWidth = (BYTE)w;
    entry.bHeight = (BYTE)h;
    entry.bColorCount = 0;
    entry.bReserved = 0;
    entry.wPlanes = 1;
    entry.wBitCount = 32;
    entry.dwBytesInRes = imgSize;
    entry.dwImageOffset = 22;
    WriteFile(hf, &entry, sizeof(entry), &written, NULL);

    BITMAPINFOHEADER bih;
    ZeroMemory(&bih, sizeof(bih));
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = w;
    bih.biHeight = h * 2;
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = xorSize + andSize;
    WriteFile(hf, &bih, sizeof(bih), &written, NULL);

    // Bottom-up BGRA rows
    const BYTE* basePtr = (const BYTE*)bd.Scan0;
    for (int y = h - 1; y >= 0; --y) {
        const BYTE* row = basePtr + y * bd.Stride;
        WriteFile(hf, row, w * 4, &written, NULL);
    }

    std::vector<BYTE> zeros(andSize, 0);
    WriteFile(hf, &zeros[0], andSize, &written, NULL);

    CloseHandle(hf);
    bmp->UnlockBits(&bd);
    return true;
}

std::wstring IconManager::GenerateThemeIcon(int packIndex, int glyphIndex, bool withSnowCap) {
    if (packIndex < 0 || packIndex >= PACK_COUNT) packIndex = 0;
    std::wstring baseDir = GetAppDataDir();
    wchar_t pathBuf[MAX_PATH] = {0};
    swprintf(pathBuf, MAX_PATH, L"%ls\\Icons\\jf_%d_%d_%d.ico", baseDir.c_str(), packIndex, glyphIndex % 8, withSnowCap ? 1 : 0);

    Bitmap bmp(64, 64, PixelFormat32bppARGB);
    {
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.Clear(Color(0, 0, 0, 0));

        COLORREF c = GetPackColor(packIndex);
        Color mainCol(235, GetRValue(c), GetGValue(c), GetBValue(c));
        Color darkCol(235, (BYTE)(GetRValue(c) / 4 + 8), (BYTE)(GetGValue(c) / 4 + 12), (BYTE)(GetBValue(c) / 3 + 20));

        GraphicsPath box;
        AddRoundedRectPath(box, 6.0f, 10.0f, 52.0f, 48.0f, 12.0f);
        LinearGradientBrush bg(PointF(6.0f, 10.0f), PointF(58.0f, 58.0f), mainCol, darkCol);
        g.FillPath(&bg, &box);
        Pen border(Color(220, 255, 255, 255), 2.0f);
        g.DrawPath(&border, &box);

        Color glyphCol = (packIndex == 5) ? Color(255, 20, 30, 50) : Color(255, 255, 255, 255);
        SolidBrush gb(glyphCol);
        int gType = glyphIndex % 4;
        if (gType == 0) {
            g.FillEllipse(&gb, 20, 22, 24, 24);
        } else if (gType == 1) {
            g.FillRectangle(&gb, 19, 23, 26, 20);
        } else if (gType == 2) {
            PointF pts[4] = { PointF(32, 19), PointF(44, 34), PointF(32, 49), PointF(20, 34) };
            g.FillPolygon(&gb, pts, 4);
        } else {
            PointF pts[3] = { PointF(23, 21), PointF(44, 34), PointF(23, 47) };
            g.FillPolygon(&gb, pts, 3);
        }

        if (withSnowCap) {
            GraphicsPath snow;
            snow.AddBezier(6.0f, 16.0f, 18.0f, 4.0f, 46.0f, 4.0f, 58.0f, 16.0f);
            snow.AddBezier(58.0f, 16.0f, 48.0f, 25.0f, 38.0f, 18.0f, 32.0f, 24.0f);
            snow.AddBezier(32.0f, 24.0f, 24.0f, 17.0f, 14.0f, 25.0f, 6.0f, 16.0f);
            snow.CloseFigure();
            SolidBrush sb(Color(250, 246, 251, 255));
            g.FillPath(&sb, &snow);
        }
    }

    SaveBitmapAsIco(&bmp, pathBuf);
    return pathBuf;
}

void IconManager::SaveBackupIfMissing(const std::wstring& lnkPath, const std::wstring& origIcon, int origIdx) {
    std::wstring iniPath = GetAppDataDir() + L"\\icon_backup.ini";
    wchar_t existing[MAX_PATH] = {0};
    GetPrivateProfileStringW(L"Backups", lnkPath.c_str(), L"", existing, MAX_PATH, iniPath.c_str());
    if (existing[0] == 0) {
        wchar_t val[MAX_PATH + 32] = {0};
        swprintf(val, MAX_PATH + 32, L"%ls|%d", origIcon.c_str(), origIdx);
        WritePrivateProfileStringW(L"Backups", lnkPath.c_str(), val, iniPath.c_str());
    }
}

bool IconManager::ApplyIconToShortcut(const std::wstring& lnkPath, const std::wstring& icoPath, int iconIndex) {
    IShellLinkW* psl = NULL;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&psl);
    if (FAILED(hr) || !psl) return false;

    IPersistFile* ppf = NULL;
    hr = psl->QueryInterface(IID_IPersistFile, (void**)&ppf);
    bool ok = false;
    if (SUCCEEDED(hr) && ppf) {
        if (SUCCEEDED(ppf->Load(lnkPath.c_str(), STGM_READWRITE))) {
            wchar_t curIcon[MAX_PATH] = {0};
            int curIdx = 0;
            psl->GetIconLocation(curIcon, MAX_PATH, &curIdx);
            if (wcsstr(curIcon, L"JonliFon\\Icons\\") == NULL) {
                if (curIcon[0] == 0) {
                    wchar_t target[MAX_PATH] = {0};
                    psl->GetPath(target, MAX_PATH, NULL, 0);
                    SaveBackupIfMissing(lnkPath, target, 0);
                } else {
                    SaveBackupIfMissing(lnkPath, curIcon, curIdx);
                }
            }
            if (SUCCEEDED(psl->SetIconLocation(icoPath.c_str(), iconIndex))) {
                if (SUCCEEDED(ppf->Save(lnkPath.c_str(), TRUE))) {
                    ok = true;
                }
            }
        }
        ppf->Release();
    }
    psl->Release();
    if (ok) {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    }
    return ok;
}

int IconManager::ApplyPackToAllShortcuts(int packIndex, bool withSnowCap) {
    std::vector<ShortcutItem> list = ScanDesktopShortcuts();
    int updated = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        std::wstring ico = GenerateThemeIcon(packIndex, (int)i, withSnowCap);
        if (ApplyIconToShortcut(list[i].lnkPath, ico, 0)) {
            ++updated;
        }
    }
    return updated;
}

int IconManager::RestoreAllShortcuts() {
    std::wstring iniPath = GetAppDataDir() + L"\\icon_backup.ini";
    std::vector<ShortcutItem> list = ScanDesktopShortcuts();
    int restored = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        wchar_t val[MAX_PATH + 32] = {0};
        GetPrivateProfileStringW(L"Backups", list[i].lnkPath.c_str(), L"", val, MAX_PATH + 32, iniPath.c_str());
        if (val[0] != 0) {
            std::wstring s = val;
            size_t sep = s.rfind(L'|');
            std::wstring origPath = (sep != std::wstring::npos) ? s.substr(0, sep) : s;
            int origIdx = (sep != std::wstring::npos) ? _wtoi(s.substr(sep + 1).c_str()) : 0;
            if (ApplyIconToShortcut(list[i].lnkPath, origPath, origIdx)) {
                ++restored;
            }
        }
    }
    return restored;
}
