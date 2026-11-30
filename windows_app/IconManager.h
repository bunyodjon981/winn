#ifndef ICON_MANAGER_H
#define ICON_MANAGER_H

#include <windows.h>
#include <string>
#include <vector>

struct ShortcutItem {
    std::wstring name;
    std::wstring lnkPath;
    std::wstring originalIconPath;
    int originalIconIndex;
};

class IconManager {
public:
    static const int PACK_COUNT = 8;
    static const wchar_t* GetPackName(int index);
    static COLORREF GetPackColor(int index);

    std::vector<ShortcutItem> ScanDesktopShortcuts();
    std::wstring GenerateThemeIcon(int packIndex, int glyphIndex, bool withSnowCap);
    bool ApplyIconToShortcut(const std::wstring& lnkPath, const std::wstring& icoPath, int iconIndex);
    int ApplyPackToAllShortcuts(int packIndex, bool withSnowCap);
    int RestoreAllShortcuts();

private:
    std::wstring GetAppDataDir();
    void SaveBackupIfMissing(const std::wstring& lnkPath, const std::wstring& origIcon, int origIdx);
    bool SaveBitmapAsIco(void* gdiplusBitmapPtr, const std::wstring& icoPath);
};

#endif
