#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

using namespace Gdiplus;

// Exact colors from SteamClientHomebrew/Installer src/include/theme.h
static const Color COL_WIN_BG(255, 17, 18, 20);        // #111214
static const Color COL_FOOTER_BG(255, 20, 21, 23);     // #141517
static const Color COL_SURFACE(255, 25, 26, 28);       // #191a1c
static const Color COL_CARD_HOVER(255, 20, 21, 24);    // #141518
static const Color COL_CARD_SEL(255, 22, 24, 28);      // #16181c
static const Color COL_BORDER_DEF(255, 43, 44, 46);    // #2b2c2e
static const Color COL_BORDER_HOV(255, 68, 68, 72);    // #444448
static const Color COL_BORDER_SEL(255, 255, 255, 255); // #ffffff
static const Color COL_TEXT_WHITE(255, 244, 244, 245); // #f4f4f5
static const Color COL_TEXT_DESC(255, 108, 108, 113);  // #6c6c71
static const Color COL_TEXT_DISC(255, 82, 83, 87);     // #525357
static const Color COL_BTN_DIS(255, 128, 128, 128);    // #808080
static const Color COL_BTN_HOV(255, 204, 204, 204);    // #cccccc
static const Color COL_CLOSE_HOV(255, 196, 43, 28);    // #c42b1c
static const Color COL_PLOT(255, 102, 102, 102);       // #666666
static const Color COL_LINK(255, 104, 134, 232);       // #6886e8

static const int WIN_W = 700;
static const int WIN_H = 440;
static const int TITLE_H = 44;
static const int FOOTER_H = 84;

enum Screen { SCR_HOME, SCR_INSTALL, SCR_REMOVE, SCR_RUNNING, SCR_DONE };
enum PickMode { PICK_NONE, PICK_INSTALL, PICK_REMOVE };

struct CheckItem {
    std::wstring id;
    std::wstring title;
    std::wstring desc;
    bool checked;
    RectF rect;
};

static Screen g_screen = SCR_HOME;
static PickMode g_pick = PICK_NONE;
static int g_hoverId = 0; // 0=none, 1=close, 2=back, 3=installCard, 4=removeCard, 5=nextBtn, 6=link, 100+i=check
static POINT g_mouse = { -1, -1 };
static float g_spinAngle = 0.0f;
static float g_progress = 0.0f;
static std::wstring g_statusText = L"Подготовка...";
static std::wstring g_doneSummary = L"";
static std::wstring g_baseDir;
static std::wstring g_diskFolder = L"T:\\VymiOS";
static RectF R_PICK_FOLDER(30.f, 294.f, 640.f, 38.f);
static Image* g_logoImg = nullptr;
static ULONG_PTR g_gdiToken = 0;
static HWND g_hwnd = nullptr;

static std::vector<CheckItem> g_instItems = {
    { L"wt",        L"Windows Terminal (+)",  L"Профиль Vymi OS в меню «+»", true,  {} },
    { L"welcome",   L"Vymi Welcome + Поиск",  L"Ярлыки в Пуск / Поиск Windows", true,  {} },
    { L"sandbox",   L"Песочница Vymi OS",     L"Ярлык изоляции (Windows Sandbox)", true,  {} },
    { L"vhdx",      L"Диск V:\\ (.VHDX)",     L"Отдельный том на 16 ГБ",     false, {} },
};

static std::vector<CheckItem> g_remItems = {
    { L"rem_wt",      L"Профиль Terminal",   L"Убрать Vymi OS из меню «+»", true,  {} },
    { L"rem_sidebar", L"Пункт Проводника",   L"Убрать Vymi OS слева",       true,  {} },
    { L"rem_drive",   L"Иконка и subst V:",  L"Очистить DriveIcons\\V",     true,  {} },
    { L"repair",      L"Починить Vymi OS",   L"Пересобрать (Maintenance)",  false, {} },
};

static RectF R_CLOSE(WIN_W - 50.f, 0.f, 50.f, (float)TITLE_H);
static RectF R_BACK(12.f, 8.f, 34.f, 28.f);
static RectF R_CARD_L(30.f, 134.f, 308.f, 132.f);
static RectF R_CARD_R(362.f, 134.f, 308.f, 132.f);
static RectF R_NEXT(WIN_W - 30.f - 138.f, (float)(WIN_H - FOOTER_H + 22), 138.f, 40.f);
static RectF R_LINK(230.f, 245.f, 240.f, 26.f);

static void LayoutChecks(std::vector<CheckItem>& items) {
    float startX = 30.f, startY = 122.f, w = 308.f, h = 74.f, gx = 24.f, gy = 16.f;
    for (size_t i = 0; i < items.size(); ++i) {
        int col = (int)(i % 2);
        int row = (int)(i / 2);
        items[i].rect = RectF(startX + col * (w + gx), startY + row * (h + gy), w, h);
    }
}

static std::wstring GetBaseDir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf);
    size_t pos = path.find_last_of(L"\\/");
    std::wstring dir = (pos != std::wstring::npos) ? path.substr(0, pos) : L".";
    if (GetFileAttributesW((dir + L"\\assets").c_str()) != INVALID_FILE_ATTRIBUTES) {
        return dir;
    }
    return dir;
}

static bool RunHiddenProcess(const std::wstring& cmdLine, bool wait = true) {
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring mut = cmdLine;
    if (!CreateProcessW(nullptr, mut.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    if (wait) {
        WaitForSingleObject(pi.hProcess, 60000);
    }
    DWORD code = 1;
    if (wait) GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return !wait || code == 0;
}

static bool RunHiddenPS(const std::wstring& script) {
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + script + L"\"";
    return RunHiddenProcess(cmd, true);
}

static bool ExtractEmbeddedResource(WORD resId, const std::wstring& outPath) {
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return false;
    HGLOBAL hData = LoadResource(nullptr, hRes);
    if (!hData) return false;
    DWORD size = SizeofResource(nullptr, hRes);
    const void* ptr = LockResource(hData);
    if (!ptr || size == 0) return false;

    HANDLE hFile = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, ptr, size, &written, nullptr);
    CloseHandle(hFile);
    return ok && written == size;
}

static std::wstring ExecAction(const std::wstring& id) {
    if (id == L"wt") {
        std::wstring exe = g_baseDir + L"\\target\\release\\VymiOS.exe";
        if (RunHiddenProcess(L"\"" + exe + L"\" --wt-install", true))
            return L"Windows Terminal (+) настроен";
        return L"Ошибка настройки Windows Terminal";
    }
    if (id == L"welcome") {
        std::wstring welcomeExe = g_baseDir + L"\\VymiWelcome.exe";
        std::wstring vymiExe = g_baseDir + L"\\VymiOS.exe";
        // Extract bundled VymiWelcome.exe and VymiOS.exe directly from inside VymiSetup.exe
        bool okW = ExtractEmbeddedResource(101, welcomeExe);
        bool okV = ExtractEmbeddedResource(102, vymiExe);
        if (!okW && GetFileAttributesW(welcomeExe.c_str()) == INVALID_FILE_ATTRIBUTES) {
            return L"Ошибка распаковки VymiWelcome.exe";
        }
        (void)okV;
        std::wstring setupExe = g_baseDir + L"\\VymiSetup.exe";
        std::wstring wsb = g_baseDir + L"\\VymiOS_Sandbox.wsb";
        std::wstring ico = g_baseDir + L"\\assets\\vumios_icon.ico";
        std::wstring sIco = g_baseDir + L"\\assets\\vumi_sandbox.ico";
        std::wstring ps =
            L"$dir=Join-Path ([Environment]::GetFolderPath('Programs')) 'Vymi OS';"
            L"New-Item -ItemType Directory -Force -Path $dir|Out-Null;"
            L"$s=New-Object -ComObject WScript.Shell;"
            L"$a=$s.CreateShortcut(\"$dir\\Vymi OS.lnk\");$a.TargetPath='wt.exe';$a.Arguments='-p {8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}';$a.IconLocation='" + ico + L",0';$a.Save();"
            L"$b=$s.CreateShortcut(\"$dir\\Vymi Welcome.lnk\");$b.TargetPath='" + welcomeExe + L"';$b.IconLocation='" + ico + L",0';$b.Save();"
            L"$c=$s.CreateShortcut(\"$dir\\Vymi Sandbox.lnk\");$c.TargetPath='C:\\Windows\\System32\\WindowsSandbox.exe';$c.Arguments='\"" + wsb + L"\"';$c.IconLocation='" + sIco + L",0';$c.Save();"
            L"$d=$s.CreateShortcut(\"$dir\\Vymi Setup.lnk\");$d.TargetPath='" + setupExe + L"';$d.IconLocation='" + ico + L",0';$d.Save();";
        return RunHiddenPS(ps) ? L"Vymi Welcome и ярлыки добавлены в Поиск Windows" : L"Ошибка создания ярлыков в Пуск";
    }
    if (id == L"sandbox") {
        std::wstring wsb = g_baseDir + L"\\VymiOS_Sandbox.wsb";
        std::wstring ico = g_baseDir + L"\\assets\\vumios_icon.ico";
        std::wstring ps =
            L"$s=New-Object -ComObject WScript.Shell;"
            L"$lnk=$s.CreateShortcut([Environment]::GetFolderPath('Desktop')+'\\Vymi OS Sandbox.lnk');"
            L"$lnk.TargetPath='C:\\Windows\\System32\\WindowsSandbox.exe';"
            L"$lnk.Arguments='\"" + wsb + L"\"';"
            L"$lnk.IconLocation='" + ico + L",0';"
            L"$lnk.Description='Vymi OS isolated sandbox (no network, read-only)';"
            L"$lnk.Save();";
        return RunHiddenPS(ps) ? L"Ярлык «Vymi OS Sandbox» создан на рабочем столе" : L"Ошибка создания ярлыка песочницы";
    }
    if (id == L"sidebar") {
        std::wstring icon = g_baseDir + L"\\assets\\vumios_icon.ico";
        std::wstring target = g_baseDir + L"\\vumi_space";
        if (GetFileAttributesW(L"V:\\") != INVALID_FILE_ATTRIBUTES) target = L"V:\\";
        std::wstring ps =
            L"$c='{7E5F9A21-4B83-4C1D-9E6F-8A2C5D1B3F01}';"
            L"$k=\"HKCU:\\Software\\Classes\\CLSID\\$c\";"
            L"New-Item -Path $k -Force|Out-Null;"
            L"Set-ItemProperty $k '(Default)' 'Vymi OS';"
            L"Set-ItemProperty $k 'System.IsPinnedToNameSpaceTree' 1 -Type DWord;"
            L"Set-ItemProperty $k 'SortOrderIndex' 0x42 -Type DWord;"
            L"New-Item \"$k\\DefaultIcon\" -Force|Out-Null;"
            L"Set-ItemProperty \"$k\\DefaultIcon\" '(Default)' '" + icon + L"';"
            L"New-Item \"$k\\InProcServer32\" -Force|Out-Null;"
            L"Set-ItemProperty \"$k\\InProcServer32\" '(Default)' '%SystemRoot%\\system32\\shell32.dll';"
            L"New-Item \"$k\\Instance\" -Force|Out-Null;"
            L"Set-ItemProperty \"$k\\Instance\" 'CLSID' '{0E5AAE11-A475-4c5b-AB00-C66DE400274E}';"
            L"New-Item \"$k\\Instance\\InitPropertyBag\" -Force|Out-Null;"
            L"Set-ItemProperty \"$k\\Instance\\InitPropertyBag\" 'Attributes' 0x11 -Type DWord;"
            L"Set-ItemProperty \"$k\\Instance\\InitPropertyBag\" 'TargetFolderPath' '" + target + L"';"
            L"New-Item \"$k\\ShellFolder\" -Force|Out-Null;"
            L"Set-ItemProperty \"$k\\ShellFolder\" 'FolderValueFlags' 0x28 -Type DWord;"
            L"Set-ItemProperty \"$k\\ShellFolder\" 'Attributes' 0xF080004D -Type DWord;"
            L"$ns=\"HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Desktop\\NameSpace\\$c\";"
            L"New-Item $ns -Force|Out-Null;Set-ItemProperty $ns '(Default)' 'Vymi OS';"
            L"$h='HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\HideDesktopIcons\\NewStartPanel';"
            L"New-Item $h -Force|Out-Null;Set-ItemProperty $h $c 1 -Type DWord;ie4uinit.exe -show";
        return RunHiddenPS(ps) ? L"Закреплено в Проводнике" : L"Ошибка Проводника";
    }
    if (id == L"wallpaper") {
        std::wstring wp = g_baseDir + L"\\assets\\vumi_wallpaper.png";
        if (SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (PVOID)wp.c_str(), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE))
            return L"Обои Vymi OS применены";
        return L"Ошибка установки обоев";
    }
    if (id == L"vhdx") {
        std::wstring script = g_baseDir + L"\\create_vumi_disk.ps1";
        std::wstring vhdxPath = g_diskFolder;
        if (!vhdxPath.empty() && vhdxPath.back() != L'\\') vhdxPath += L'\\';
        vhdxPath += L"vumi_disk.vhdx";
        ShellExecuteW(nullptr, L"open", L"powershell.exe",
            (L"-NoProfile -ExecutionPolicy Bypass -File \"" + script + L"\" -VhdxPath \"" + vhdxPath + L"\"").c_str(),
            nullptr, SW_SHOWNORMAL);
        return L"Запущен мастер диска: " + vhdxPath;
    }
    if (id == L"rem_wt") {
        std::wstring ps =
            L"$wt=\"$env:LOCALAPPDATA\\Packages\\Microsoft.WindowsTerminal_8wekyb3d8bbwe\\LocalState\\settings.json\";"
            L"if(Test-Path $wt){Copy-Item $wt \"$wt.vumi.uninstall.bak\" -Force;"
            L"$j=Get-Content -Raw -Encoding UTF8 $wt|ConvertFrom-Json;"
            L"$j.profiles.list=@($j.profiles.list|Where-Object{$_.guid -ne '{8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}' -and $_.name -ne 'Vymi OS'});"
            L"$j|ConvertTo-Json -Depth 12|Set-Content $wt -Encoding UTF8}";
        return RunHiddenPS(ps) ? L"Профиль Terminal удалён" : L"Ошибка удаления профиля";
    }
    if (id == L"rem_sidebar") {
        std::wstring ps =
            L"$c='{7E5F9A21-4B83-4C1D-9E6F-8A2C5D1B3F01}';"
            L"Remove-Item \"HKCU:\\Software\\Classes\\CLSID\\$c\" -Recurse -Force -ErrorAction SilentlyContinue;"
            L"Remove-Item \"HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Desktop\\NameSpace\\$c\" -Recurse -Force -ErrorAction SilentlyContinue;"
            L"Remove-ItemProperty 'HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\HideDesktopIcons\\NewStartPanel' $c -ErrorAction SilentlyContinue;"
            L"ie4uinit.exe -show";
        return RunHiddenPS(ps) ? L"Удалено из Проводника" : L"Ошибка удаления из Проводника";
    }
    if (id == L"rem_drive") {
        std::wstring ps =
            L"Remove-Item 'HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\DriveIcons\\V' -Recurse -Force -ErrorAction SilentlyContinue;"
            L"subst V: /D 2>$null|Out-Null;ie4uinit.exe -show";
        return RunHiddenPS(ps) ? L"Иконка и subst V: очищены" : L"Ошибка очистки V:";
    }
    if (id == L"repair") {
        std::wstring cmd = L"cmd.exe /C cd /d \"" + g_baseDir + L"\" && cargo build --release --bin VymiOS";
        return RunHiddenProcess(cmd, true) ? L"VymiOS.exe пересобран" : L"Ошибка пересборки";
    }
    return L"Готово";
}

struct WorkerArgs {
    std::vector<CheckItem> items;
};

static DWORD WINAPI WorkerThread(LPVOID param) {
    auto* wa = (WorkerArgs*)param;
    std::wstring summary;
    size_t n = wa->items.size();
    for (size_t i = 0; i < n; ++i) {
        g_statusText = L"Выполнение: " + wa->items[i].title + L"...";
        InvalidateRect(g_hwnd, nullptr, FALSE);
        std::wstring res = ExecAction(wa->items[i].id);
        if (!summary.empty()) summary += L" · ";
        summary += res;
        g_progress = (float)(i + 1) / (float)n;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        Sleep(220);
    }
    delete wa;
    Sleep(320);
    g_doneSummary = summary.empty() ? L"Готово." : summary;
    g_screen = SCR_DONE;
    InvalidateRect(g_hwnd, nullptr, FALSE);
    return 0;
}

static void AddRoundRect(GraphicsPath& path, RectF r, float radius) {
    float d = radius * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

static void FillRoundRect(Graphics& g, RectF r, float radius, Color c) {
    GraphicsPath p; AddRoundRect(p, r, radius);
    SolidBrush b(c); g.FillPath(&b, &p);
}

static void StrokeRoundRect(Graphics& g, RectF r, float radius, Color c, float width = 1.0f) {
    GraphicsPath p; AddRoundRect(p, r, radius);
    Pen pen(c, width); g.DrawPath(&pen, &p);
}

static bool Hit(RectF r, POINT pt) {
    return pt.x >= r.X && pt.x <= r.X + r.Width && pt.y >= r.Y && pt.y <= r.Y + r.Height;
}

static void PickDiskFolder(HWND hwnd) {
    BROWSEINFOW bi = {};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = L"Выберите диск и папку для Vymi OS (.VHDX)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH] = {};
        if (SHGetPathFromIDListW(pidl, path)) {
            g_diskFolder = path;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        CoTaskMemFree(pidl);
    }
}

static void DrawScene(HDC hdc) {
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
    HGDIOBJ oldBmp = SelectObject(memDC, bmp);

    Graphics g(memDC);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    // Window background (#111214)
    SolidBrush bgBrush(COL_WIN_BG);
    g.FillRectangle(&bgBrush, 0, 0, WIN_W, WIN_H);

    FontFamily ff(L"Segoe UI");
    Font fTitle(&ff, 10.5f, FontStyleRegular, UnitPoint);
    Font fCardTitle(&ff, 12.f, FontStyleBold, UnitPoint);
    Font fDesc(&ff, 9.75f, FontStyleRegular, UnitPoint);
    Font fBtn(&ff, 10.f, FontStyleBold, UnitPoint);
    Font fDisc(&ff, 9.f, FontStyleRegular, UnitPoint);
    Font fSection(&ff, 11.f, FontStyleBold, UnitPoint);

    SolidBrush brWhite(COL_TEXT_WHITE);
    SolidBrush brDesc(COL_TEXT_DESC);
    SolidBrush brDisc(COL_TEXT_DISC);
    SolidBrush brBlack(Color(255, 0, 0, 0));

    // Titlebar back button
    float titleX = 18.f;
    if (g_screen == SCR_INSTALL || g_screen == SCR_REMOVE) {
        Color backBg = (g_hoverId == 2) ? COL_CARD_HOVER : COL_WIN_BG;
        FillRoundRect(g, R_BACK, 6.f, backBg);
        StrokeRoundRect(g, R_BACK, 6.f, COL_BORDER_DEF, 1.f);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(L"←", -1, &fTitle, R_BACK, &sfC, &brWhite);
        titleX = 58.f;
    }

    // Titlebar logo + title
    if (g_logoImg) {
        g.DrawImage(g_logoImg, titleX, 13.f, 18.f, 18.f);
        titleX += 26.f;
    }
    g.DrawString(L"Vymi OS", -1, &fTitle, PointF(titleX, 12.f), &brWhite);

    // Titlebar close button (exact Millennium red hover #c42b1c)
    if (g_hoverId == 1) {
        SolidBrush redB(COL_CLOSE_HOV);
        g.FillRectangle(&redB, R_CLOSE);
    }
    StringFormat sfClose; sfClose.SetAlignment(StringAlignmentCenter); sfClose.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(L"✕", -1, &fTitle, R_CLOSE, &sfClose, &brWhite);

    // Screens
    if (g_screen == SCR_HOME) {
        // Install card
        bool selI = (g_pick == PICK_INSTALL);
        bool hovI = (g_hoverId == 3);
        FillRoundRect(g, R_CARD_L, 10.f, selI ? COL_CARD_SEL : (hovI ? COL_CARD_HOVER : COL_WIN_BG));
        StrokeRoundRect(g, R_CARD_L, 10.f, selI ? COL_BORDER_SEL : (hovI ? COL_BORDER_HOV : COL_BORDER_DEF), 1.f);
        g.DrawString(L"Установить", -1, &fCardTitle, PointF(R_CARD_L.X + 22, R_CARD_L.Y + 22), &brWhite);
        RectF dL(R_CARD_L.X + 22, R_CARD_L.Y + 54, R_CARD_L.Width - 44, 58);
        g.DrawString(L"Интегрировать Vymi OS в Windows Terminal, Проводник и рабочий стол.", -1, &fDesc, dL, nullptr, &brDesc);

        // Remove card
        bool selR = (g_pick == PICK_REMOVE);
        bool hovR = (g_hoverId == 4);
        FillRoundRect(g, R_CARD_R, 10.f, selR ? COL_CARD_SEL : (hovR ? COL_CARD_HOVER : COL_WIN_BG));
        StrokeRoundRect(g, R_CARD_R, 10.f, selR ? COL_BORDER_SEL : (hovR ? COL_BORDER_HOV : COL_BORDER_DEF), 1.f);
        g.DrawString(L"Удалить", -1, &fCardTitle, PointF(R_CARD_R.X + 22, R_CARD_R.Y + 22), &brWhite);
        RectF dR(R_CARD_R.X + 22, R_CARD_R.Y + 54, R_CARD_R.Width - 44, 58);
        g.DrawString(L"Выборочно удалить компоненты и интеграцию Vymi OS.", -1, &fDesc, dR, nullptr, &brDesc);
    } else if (g_screen == SCR_INSTALL || g_screen == SCR_REMOVE) {
        auto& items = (g_screen == SCR_INSTALL) ? g_instItems : g_remItems;
        const wchar_t* heading = (g_screen == SCR_INSTALL)
            ? L"Выберите компоненты для установки"
            : L"Выберите компоненты для удаления";
        g.DrawString(heading, -1, &fSection, PointF(30.f, 84.f), &brWhite);

        for (size_t i = 0; i < items.size(); ++i) {
            auto& it = items[i];
            bool hov = (g_hoverId == (int)(100 + i));
            FillRoundRect(g, it.rect, 10.f, it.checked ? COL_CARD_SEL : (hov ? COL_CARD_HOVER : COL_WIN_BG));
            StrokeRoundRect(g, it.rect, 10.f, it.checked ? COL_BORDER_SEL : (hov ? COL_BORDER_HOV : COL_BORDER_DEF), 1.f);

            RectF chkR(it.rect.X + 16, it.rect.Y + 18, 16, 16);
            if (it.checked) {
                FillRoundRect(g, chkR, 4.f, COL_TEXT_WHITE);
                StringFormat sfK; sfK.SetAlignment(StringAlignmentCenter); sfK.SetLineAlignment(StringAlignmentCenter);
                Font fChk(&ff, 8.5f, FontStyleBold, UnitPoint);
                g.DrawString(L"✓", -1, &fChk, chkR, &sfK, &brBlack);
            } else {
                StrokeRoundRect(g, chkR, 4.f, Color(255, 86, 89, 97), 1.4f);
            }

            g.DrawString(it.title.c_str(), -1, &fTitle, PointF(it.rect.X + 44, it.rect.Y + 15), &brWhite);
            g.DrawString(it.desc.c_str(), -1, &fDesc, PointF(it.rect.X + 44, it.rect.Y + 38), &brDesc);
        }

        // Native drive/folder picker bar on Install screen
        if (g_screen == SCR_INSTALL) {
            bool hovP = (g_hoverId == 7);
            FillRoundRect(g, R_PICK_FOLDER, 8.f, hovP ? COL_CARD_HOVER : COL_CARD_SEL);
            StrokeRoundRect(g, R_PICK_FOLDER, 8.f, hovP ? COL_BORDER_HOV : COL_BORDER_DEF, 1.f);
            std::wstring pLabel = L"Папка для диска (.VHDX):  " + g_diskFolder + L"\\vumi_disk.vhdx";
            StringFormat sfP; sfP.SetLineAlignment(StringAlignmentCenter);
            RectF plR(R_PICK_FOLDER.X + 14.f, R_PICK_FOLDER.Y, R_PICK_FOLDER.Width - 130.f, R_PICK_FOLDER.Height);
            g.DrawString(pLabel.c_str(), -1, &fDesc, plR, &sfP, &brWhite);
            RectF pbR(R_PICK_FOLDER.X + R_PICK_FOLDER.Width - 110.f, R_PICK_FOLDER.Y, 100.f, R_PICK_FOLDER.Height);
            StringFormat sfPR; sfPR.SetAlignment(StringAlignmentFar); sfPR.SetLineAlignment(StringAlignmentCenter);
            g.DrawString(L"Выбрать...", -1, &fBtn, pbR, &sfPR, &brWhite);
        }
    } else if (g_screen == SCR_RUNNING) {
        // Spinner (installer.cc: radius 14, 3px stroke)
        Pen spinBg(Color(64, 255, 255, 255), 3.f);
        Pen spinFg(COL_TEXT_WHITE, 3.f);
        spinFg.SetStartCap(LineCapRound);
        spinFg.SetEndCap(LineCapRound);
        float cx = WIN_W / 2.f - 14.f, cy = 148.f;
        g.DrawEllipse(&spinBg, cx, cy, 28.f, 28.f);
        g.DrawArc(&spinFg, cx, cy, 28.f, 28.f, g_spinAngle, 150.f);

        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter);
        RectF stR(40.f, 204.f, WIN_W - 80.f, 30.f);
        g.DrawString(g_statusText.c_str(), -1, &fTitle, stR, &sfC, &brWhite);

        // Progress bar (300x4px)
        RectF tr(WIN_W / 2.f - 150.f, 246.f, 300.f, 4.f);
        FillRoundRect(g, tr, 2.f, COL_SURFACE);
        float fw = std::max(0.f, std::min(1.f, g_progress)) * 300.f;
        if (fw > 1.f) {
            RectF fl(tr.X, tr.Y, fw, 4.f);
            FillRoundRect(g, fl, 2.f, COL_PLOT);
        }
    } else if (g_screen == SCR_DONE) {
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter);
        RectF tR(40.f, 138.f, WIN_W - 80.f, 32.f);
        g.DrawString(L"Готово", -1, &fCardTitle, tR, &sfC, &brWhite);
        RectF sR(60.f, 180.f, WIN_W - 120.f, 54.f);
        g.DrawString(g_doneSummary.c_str(), -1, &fDesc, sR, &sfC, &brDesc);
        SolidBrush brLink(COL_LINK);
        g.DrawString(L"Вернуться в начало", -1, &fDesc, R_LINK, &sfC, &brLink);
    }

    // Bottom bar (#141517) — shown on Home, Install, Remove, Done
    if (g_screen != SCR_RUNNING) {
        SolidBrush fBrush(COL_FOOTER_BG);
        g.FillRectangle(&fBrush, 0, WIN_H - FOOTER_H, WIN_W, FOOTER_H);

        // Info circle
        RectF infoR(30.f, (float)(WIN_H - FOOTER_H + 31), 22.f, 22.f);
        SolidBrush brInfo(COL_TEXT_DISC);
        g.FillEllipse(&brInfo, infoR);
        StringFormat sfI; sfI.SetAlignment(StringAlignmentCenter); sfI.SetLineAlignment(StringAlignmentCenter);
        SolidBrush brFoot(COL_FOOTER_BG);
        g.DrawString(L"i", -1, &fBtn, infoR, &sfI, &brFoot);

        g.DrawString(L"Vymi OS — локальное изолированное пространство разработки.", -1, &fDisc, PointF(68.f, (float)(WIN_H - FOOTER_H + 24)), &brDisc);
        g.DrawString(L"Ваши проекты в vumi_space/projects сохраняются при удалении.", -1, &fDisc, PointF(68.f, (float)(WIN_H - FOOTER_H + 42)), &brDisc);

        bool btnEnabled = (g_screen != SCR_HOME) || (g_pick != PICK_NONE);
        Color btnCol = !btnEnabled ? COL_BTN_DIS : ((g_hoverId == 5) ? COL_BTN_HOV : COL_TEXT_WHITE);
        FillRoundRect(g, R_NEXT, 10.f, btnCol);
        const wchar_t* label = L"Далее";
        if (g_screen == SCR_INSTALL) label = L"Установить";
        else if (g_screen == SCR_REMOVE) label = L"Выполнить";
        else if (g_screen == SCR_DONE) label = L"Открыть Vymi OS";
        StringFormat sfB; sfB.SetAlignment(StringAlignmentCenter); sfB.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(label, -1, &fBtn, R_NEXT, &sfB, &brBlack);
    }

    // Subtle 1px outer border
    Pen outPen(Color(255, 36, 38, 42), 1.f);
    g.DrawRectangle(&outPen, 0, 0, WIN_W - 1, WIN_H - 1);

    BitBlt(hdc, 0, 0, WIN_W, WIN_H, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

static int HitTest(POINT pt) {
    if (Hit(R_CLOSE, pt)) return 1;
    if ((g_screen == SCR_INSTALL || g_screen == SCR_REMOVE) && Hit(R_BACK, pt)) return 2;
    if (g_screen == SCR_HOME) {
        if (Hit(R_CARD_L, pt)) return 3;
        if (Hit(R_CARD_R, pt)) return 4;
    } else if (g_screen == SCR_INSTALL || g_screen == SCR_REMOVE) {
        auto& items = (g_screen == SCR_INSTALL) ? g_instItems : g_remItems;
        for (size_t i = 0; i < items.size(); ++i)
            if (Hit(items[i].rect, pt)) return (int)(100 + i);
        if (g_screen == SCR_INSTALL && Hit(R_PICK_FOLDER, pt)) return 7;
    } else if (g_screen == SCR_DONE) {
        if (Hit(R_LINK, pt)) return 6;
    }
    if (g_screen != SCR_RUNNING && Hit(R_NEXT, pt)) return 5;
    return 0;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        DrawScene(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (g_screen == SCR_RUNNING) {
            g_spinAngle += 14.f;
            if (g_spinAngle >= 360.f) g_spinAngle -= 360.f;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE: {
        g_mouse.x = GET_X_LPARAM(lp);
        g_mouse.y = GET_Y_LPARAM(lp);
        int h = HitTest(g_mouse);
        if (h != g_hoverId) {
            g_hoverId = h;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, h != 0 ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int h = HitTest(pt);
        if (h == 1) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (h == 2) {
            g_screen = SCR_HOME;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (h == 3) {
            g_pick = (g_pick == PICK_INSTALL) ? PICK_NONE : PICK_INSTALL;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (h == 4) {
            g_pick = (g_pick == PICK_REMOVE) ? PICK_NONE : PICK_REMOVE;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (h >= 100) {
            auto& items = (g_screen == SCR_INSTALL) ? g_instItems : g_remItems;
            size_t idx = (size_t)(h - 100);
            if (idx < items.size()) {
                items[idx].checked = !items[idx].checked;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (h == 7) {
            PickDiskFolder(hwnd);
            return 0;
        }
        if (h == 6) {
            g_screen = SCR_HOME;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (h == 5) {
            if (g_screen == SCR_HOME) {
                if (g_pick == PICK_INSTALL) g_screen = SCR_INSTALL;
                else if (g_pick == PICK_REMOVE) g_screen = SCR_REMOVE;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_screen == SCR_INSTALL || g_screen == SCR_REMOVE) {
                auto& src = (g_screen == SCR_INSTALL) ? g_instItems : g_remItems;
                auto* wa = new WorkerArgs();
                for (auto& it : src) if (it.checked) wa->items.push_back(it);
                if (wa->items.empty()) { delete wa; return 0; }
                g_progress = 0.f;
                g_screen = SCR_RUNNING;
                InvalidateRect(hwnd, nullptr, FALSE);
                CreateThread(nullptr, 0, WorkerThread, wa, 0, nullptr);
            } else if (g_screen == SCR_DONE) {
                ShellExecuteW(nullptr, L"open", L"wt.exe", L"-p {8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}", nullptr, SW_SHOWNORMAL);
                DestroyWindow(hwnd);
            }
            return 0;
        }
        // Drag frameless window by titlebar
        if (pt.y < TITLE_H) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    GdiplusStartupInput gi;
    GdiplusStartup(&g_gdiToken, &gi, nullptr);

    g_baseDir = GetBaseDir();
    LayoutChecks(g_instItems);
    LayoutChecks(g_remItems);

    std::wstring logoPath = g_baseDir + L"\\assets\\vumios_icon.png";
    g_logoImg = Image::FromFile(logoPath.c_str());

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"VymiSetupNative";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    std::wstring icoPath = g_baseDir + L"\\assets\\vumios_icon.ico";
    wc.hIcon = (HICON)LoadImageW(nullptr, icoPath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;

    g_hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"Vymi OS",
        WS_POPUP | WS_VISIBLE | WS_MINIMIZEBOX,
        sx, sy, WIN_W, WIN_H,
        nullptr, nullptr, hInst, nullptr
    );

    // Enable native Windows 11 rounded corners
    DWORD cornerPref = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(g_hwnd, 33, &cornerPref, sizeof(cornerPref));

    SetTimer(g_hwnd, 1, 20, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    delete g_logoImg;
    GdiplusShutdown(g_gdiToken);
    return 0;
}
