#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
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

// Windows 11 Fluent UI Dark Design Tokens
static const Color COL_BG(255, 28, 28, 28);            // #1c1c1c base
static const Color COL_SIDEBAR(255, 34, 34, 34);       // #222222 subtle mica-like nav
static const Color COL_CARD(255, 43, 43, 43);          // #2b2b2b card fill
static const Color COL_CARD_HOV(255, 52, 52, 52);      // #343434 card hover
static const Color COL_CARD_BDR(255, 58, 58, 58);      // #3a3a3a stroke
static const Color COL_NAV_HOV(255, 48, 48, 48);       // #303030
static const Color COL_NAV_ACT(255, 46, 46, 46);       // #2e2e2e
static const Color COL_ACCENT(255, 96, 205, 255);      // #60cdff Win11 Fluent Accent Blue
static const Color COL_ACCENT_SOFT(255, 114, 224, 152);// #72e098 WSL green link
static const Color COL_TEXT(255, 255, 255, 255);       // #ffffff
static const Color COL_TEXT_SEC(255, 200, 200, 204);   // #c8c8cc
static const Color COL_TEXT_MUT(255, 148, 148, 156);   // #94949c
static const Color COL_DIVIDER(255, 48, 48, 48);       // #303030
static const Color COL_CLOSE_HOV(255, 196, 43, 28);    // #c42b1c

static const int WIN_W = 1020;
static const int WIN_H = 640;
static const int TITLE_H = 44;
static const int SIDEBAR_W = 264;

struct ActionCard {
    const wchar_t* iconGlyph;
    const wchar_t* title;
    const wchar_t* subtitle;
    const wchar_t* action;
    RectF rect;
};

struct NavItem {
    const wchar_t* glyph; // Segoe MDL2 Assets / Fluent glyph
    const wchar_t* label;
    const wchar_t* title;
    const wchar_t* desc;
    std::vector<ActionCard> cards;
    RectF rect;
};

static std::vector<NavItem> g_items = {
    {
        L"\xE80F", L"Общие",
        L"Добро пожаловать в Vymi OS",
        L"Единое изолированное пространство разработки для Windows 11: все языки программирования, виртуальный диск V:\\ и аппаратная песочница.",
        {
            { L"\xE756", L"Открыть терминал Vymi OS", L"Запустить профиль Vymi OS в Windows Terminal (диск V:\\)", L"open_wt", {} },
            { L"\xE72E", L"Vymi Sandbox", L"Аппаратно-изолированная одноразовая Windows без сети", L"open_sandbox", {} },
            { L"\xEDA2", L"Открыть диск V:\\", L"Просмотр проектов, домашней папки и файлов Vymi OS", L"open_v", {} },
        }, {}
    },
    {
        L"\xEDA2", L"Файловая система (V:\\)",
        L"Виртуальный диск .VHDX (V:\\)",
        L"Отдельный динамический диск T:\\VumiOS\\vumi_disk.vhdx (макс. 16 ГБ) с автоматическим подключением при каждом запуске Windows.",
        {
            { L"\xE8B7", L"Открыть V:\\ в Проводнике", L"Быстрый переход к корню виртуального диска", L"open_v", {} },
            { L"\xE72C", L"Подключить диск и автозапуск", L"Запустить mount_vumi_disk.ps1 (задача VymiOS_AutoMount)", L"mount_disk", {} },
            { L"\xE740", L"Увеличить объём диска V:\\", L"Расширить .VHDX без потери файлов (например до 64 ГБ)", L"expand_disk", {} },
        }, {}
    },
    {
        L"\xE943", L"Языки программирования",
        L"Все языки в одном терминале",
        L"Запускайте /python, /node (/js), /rust, /go, /java, /php, /c, /cpp, /ruby, /lua прямо из оболочки Vymi OS. Используйте /langs и /install <язык>.",
        {
            { L"\xE756", L"Запустить Vymi OS Shell", L"Открыть терминал и проверить /langs или /run <файл>", L"open_wt", {} },
            { L"\xE8B7", L"Открыть V:\\projects", L"Папка для всех ваших скриптов и проектов", L"open_projects", {} },
            { L"\xE945", L"3D ASCII-анимация (/spin)", L"Посмотреть крутящийся 3D-логотип V/ в стиле donut.c", L"open_spin", {} },
        }, {}
    },
    {
        L"\xE72E", L"Песочница (Sandbox)",
        L"Изоляция уровня гипервизора",
        L"Подозрительные файлы запускайте только внутри Windows Sandbox: сеть, камера, микрофон, принтеры и буфер обмена отключены, папка VymiOS — ReadOnly.",
        {
            { L"\xE72E", L"Vymi Sandbox (без сети)", L"Максимальная изоляция — всё стирается после закрытия", L"open_sandbox", {} },
            { L"\xE774", L"Vymi Sandbox (с сетью)", L"Тестовый режим с доступом к интернету и ReadOnly папкой", L"open_sandbox_net", {} },
            { L"\xE70F", L"Редактировать VymiOS_Sandbox.wsb", L"Открыть конфигурацию песочницы в Блокноте", L"edit_wsb", {} },
        }, {}
    },
    {
        L"\xE756", L"Windows Terminal (+)",
        L"Интеграция с меню «+»",
        L"Профиль Vymi OS добавляется в Windows Terminal рядом с PowerShell, CMD и Ubuntu со стартовой папкой V:\\ и фирменной иконкой V/.",
        {
            { L"\xE756", L"Открыть вкладку Vymi OS", L"Запуск профиля по GUID без ошибок кавычек", L"open_wt", {} },
            { L"\xE713", L"Настроить через VymiSetup.exe", L"Нативный установщик в стиле Millennium Installer", L"setup_exe", {} },
        }, {}
    },
    {
        L"\xE943", L"Интеграция VS Code",
        L"Редактирование проектов в VS Code",
        L"Открывайте V:\\projects напрямую в VS Code и запускайте код во встроенном терминале Vymi OS.",
        {
            { L"\xE943", L"Открыть V:\\projects в VS Code", L"Запуск code V:\\projects", L"open_vscode", {} },
            { L"\xE8B7", L"Показать папку в Проводнике", L"Открыть V:\\projects", L"open_projects", {} },
        }, {}
    },
    {
        L"\xE713", L"Настройки",
        L"Настройки и обслуживание",
        L"Управление установкой, обновлением и удалением компонентов Vymi OS, а также системными иконками и обоями.",
        {
            { L"\xE713", L"Запустить VymiSetup.exe", L"Установка, обслуживание и безопасное удаление", L"setup_exe", {} },
            { L"\xEB9F", L"Задать иконку диска V:\\ (для всех)", L"Прописывает HKLM + autorun.inf и обновляет кэш", L"set_icon", {} },
            { L"\xE8B7", L"Открыть папку VymiOS", L"D:\\Остальное\\VumiOS (исходники, assets, конфиги)", L"open_root", {} },
        }, {}
    },
};

static int g_active = 0;
static int g_hoverNav = -1;
static int g_hoverCard = -1;
static int g_hoverWinBtn = 0; // 0=none, 1=close, 2=min
static RectF R_CLOSE(WIN_W - 46.f, 0.f, 46.f, (float)TITLE_H);
static RectF R_MIN(WIN_W - 92.f, 0.f, 46.f, (float)TITLE_H);

static float g_spinAngle = 0.0f;
static std::wstring g_baseDir;
static Image* g_logoImg = nullptr;
static Image* g_bannerImg = nullptr;
static ULONG_PTR g_gdiToken = 0;
static HWND g_hwnd = nullptr;

static void LayoutUI() {
    float y = (float)TITLE_H + 14.f;
    for (size_t i = 0; i < g_items.size(); ++i) {
        if (i == g_items.size() - 1) {
            g_items[i].rect = RectF(10.f, (float)(WIN_H - 54), (float)(SIDEBAR_W - 20), 40.f);
        } else {
            g_items[i].rect = RectF(10.f, y, (float)(SIDEBAR_W - 20), 40.f);
            y += 44.f;
        }
    }
    // Layout Fluent action cards per tab
    for (size_t t = 0; t < g_items.size(); ++t) {
        float cy = (t == 0) ? ((float)TITLE_H + 392.f) : ((float)TITLE_H + 168.f);
        float cx = (float)SIDEBAR_W + 32.f;
        float cw = (float)(WIN_W - SIDEBAR_W - 64);
        float ch = (t == 0) ? 58.f : 68.f;
        float gap = (t == 0) ? 8.f : 10.f;
        for (size_t c = 0; c < g_items[t].cards.size(); ++c) {
            g_items[t].cards[c].rect = RectF(cx, cy, cw, ch);
            cy += ch + gap;
        }
    }
}

static std::wstring GetBaseDir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf);
    size_t pos = path.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? path.substr(0, pos) : L".";
}

static void ExecAction(const std::wstring& act) {
    if (act == L"open_wt") {
        ShellExecuteW(nullptr, L"open", L"wt.exe", L"-p {8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}", nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_spin") {
        ShellExecuteW(nullptr, L"open", (g_baseDir + L"\\target\\release\\VymiOS.exe").c_str(), L"--spin", nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_sandbox") {
        std::wstring p = L"\"" + g_baseDir + L"\\VymiOS_Sandbox.wsb\"";
        ShellExecuteW(nullptr, L"open", L"C:\\Windows\\System32\\WindowsSandbox.exe", p.c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_sandbox_net") {
        std::wstring p = L"\"" + g_baseDir + L"\\VymiOS_Sandbox_Net.wsb\"";
        ShellExecuteW(nullptr, L"open", L"C:\\Windows\\System32\\WindowsSandbox.exe", p.c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"edit_wsb") {
        ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + g_baseDir + L"\\VymiOS_Sandbox.wsb\"").c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_v") {
        const wchar_t* target = (GetFileAttributesW(L"V:\\") != INVALID_FILE_ATTRIBUTES) ? L"V:\\" : L"D:\\Остальное\\VumiOS\\vumi_space";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", target, nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_projects") {
        const wchar_t* target = (GetFileAttributesW(L"V:\\projects") != INVALID_FILE_ATTRIBUTES) ? L"V:\\projects" : L"D:\\Остальное\\VumiOS\\vumi_space\\projects";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", target, nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_root") {
        ShellExecuteW(nullptr, L"open", L"explorer.exe", g_baseDir.c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"open_vscode") {
        const wchar_t* target = (GetFileAttributesW(L"V:\\projects") != INVALID_FILE_ATTRIBUTES) ? L"V:\\projects" : L"D:\\Остальное\\VumiOS\\vumi_space\\projects";
        ShellExecuteW(nullptr, L"open", L"code", target, nullptr, SW_SHOWNORMAL);
    } else if (act == L"setup_exe") {
        ShellExecuteW(nullptr, L"open", (g_baseDir + L"\\VymiSetup.exe").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (act == L"mount_disk") {
        ShellExecuteW(nullptr, L"open", L"powershell.exe", (L"-NoProfile -ExecutionPolicy Bypass -File \"" + g_baseDir + L"\\mount_vumi_disk.ps1\"").c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"expand_disk") {
        ShellExecuteW(nullptr, L"open", L"powershell.exe", (L"-NoProfile -ExecutionPolicy Bypass -File \"" + g_baseDir + L"\\expand_vumi_disk.ps1\"").c_str(), nullptr, SW_SHOWNORMAL);
    } else if (act == L"set_icon") {
        ShellExecuteW(nullptr, L"open", L"powershell.exe", (L"-NoProfile -ExecutionPolicy Bypass -File \"" + g_baseDir + L"\\set_drive_icon_all_users.ps1\"").c_str(), nullptr, SW_SHOWNORMAL);
    }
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

static void StrokeRoundRect(Graphics& g, RectF r, float radius, Color c, float w = 1.f) {
    GraphicsPath p; AddRoundRect(p, r, radius);
    Pen pen(c, w); g.DrawPath(&pen, &p);
}

static bool Hit(RectF r, POINT pt) {
    return pt.x >= r.X && pt.x <= r.X + r.Width && pt.y >= r.Y && pt.y <= r.Y + r.Height;
}

// Razor-sharp 3D coin-spinning ASCII "V/" renderer (exact silhouette, zero overlap glitches)
static void DrawBannerDonut(Graphics& g, float originX, float originY, float areaW, float areaH, float angleY) {
    static const char* RAMP = " .:-=+*#%@";
    static const int RAMP_LEN = 10;
    static const int MR = 11;
    static const int MC = 34;
    // Exact silhouette matching assets/vumios_icon.png
    static const char* MASK[MR] = {
        "######            ######   ###### ",
        " ######          ######   ######  ",
        "  ######        ######   ######   ",
        "   ######      ######   ######    ",
        "    ######    ######   ######     ",
        "     ######  ######   ######      ",
        "      ############   ######       ",
        "       ##########   ######        ",
        "        ########                  ",
        "         ######    ######         ",
        "          ####    ######          ",
    };

    const int GW = 40;
    const int GH = MR;
    char out[GH][GW + 1];
    float lumBuf[GH][GW];
    for (int y = 0; y < GH; ++y) {
        for (int x = 0; x < GW; ++x) { out[y][x] = ' '; lumBuf[y][x] = 0.f; }
        out[y][GW] = '\0';
    }

    float cosY = std::cos(angleY);
    float sinY = std::sin(angleY);
    float absCos = std::fabs(cosY);
    // Keep minimum horizontal thickness when edge-on so it reads as a sleek 3D plate
    float scaleX = std::max(0.08f, absCos);
    float cx = GW * 0.5f;

    // 1. Extruded rim thickness behind the front face
    int rimShift = (int)std::round(sinY * 2.5f);
    for (int y = 0; y < MR; ++y) {
        for (int x = 0; x < MC; ++x) {
            if (MASK[y][x] == ' ') continue;
            float rx = (x - MC * 0.5f) * scaleX + cx - (float)rimShift;
            int sx = (int)std::round(rx);
            if (sx >= 0 && sx < GW && out[y][sx] == ' ') {
                out[y][sx] = (absCos < 0.25f) ? '#' : ':';
                lumBuf[y][sx] = 0.32f;
            }
        }
    }

    // 2. Crisp front/back face with smooth moving specular highlight
    float sweep = 0.5f + 0.5f * std::sin(angleY * 1.0f);
    for (int y = 0; y < MR; ++y) {
        for (int x = 0; x < MC; ++x) {
            if (MASK[y][x] == ' ') continue;
            float u = (cosY >= 0.f) ? (x - MC * 0.5f) : ((MC - 1 - x) - MC * 0.5f);
            int sx = (int)std::round(u * scaleX + cx);
            if (sx < 0 || sx >= GW) continue;

            float normX = (float)x / (float)(MC - 1);
            float normY = (float)y / (float)(MR - 1);
            float glint = std::exp(-std::pow((normX * 0.7f + normY * 0.3f) - sweep, 2.0f) * 18.0f);
            float base = (cosY >= 0.f) ? 0.78f : 0.55f;
            // Subtle darker shade on the right slanted slash (matching our brand icon!)
            if (x >= 23 - y) base *= 0.78f;
            float lum = std::max(0.20f, std::min(1.0f, base * (0.45f + 0.55f * absCos) + glint * 0.42f));
            int idx = std::min(RAMP_LEN - 1, std::max(2, (int)std::round(lum * (RAMP_LEN - 1))));
            out[y][sx] = RAMP[idx];
            lumBuf[y][sx] = lum;
        }
    }

    FontFamily ffMono(L"Consolas");
    Font fMono(&ffMono, 9.5f, FontStyleBold, UnitPoint);
    float cellH = 14.5f;
    float startY = originY + (areaH - GH * cellH) * 0.5f;
    float drawX = originX + (areaW - GW * 7.0f) * 0.5f;

    for (int y = 0; y < GH; ++y) {
        float sum = 0.0f;
        int cnt = 0;
        for (int x = 0; x < GW; ++x) {
            if (out[y][x] != ' ') { sum += lumBuf[y][x]; cnt++; }
        }
        float avg = cnt > 0 ? (sum / cnt) : 0.7f;
        int shade = (int)(160 + avg * 95);
        SolidBrush br(Color(245, (BYTE)std::min(255, shade), (BYTE)std::min(255, shade), (BYTE)std::min(255, shade + 2)));
        wchar_t wline[GW + 1];
        for (int x = 0; x < GW; ++x) wline[x] = (wchar_t)out[y][x];
        wline[GW] = L'\0';
        g.DrawString(wline, -1, &fMono, PointF(drawX, startY + y * cellH), &br);
    }
}

static void DrawScene(HDC hdc) {
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
    HGDIOBJ oldBmp = SelectObject(memDC, bmp);

    Graphics g(memDC);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    // Base Fluent layers
    SolidBrush brSide(COL_SIDEBAR);
    SolidBrush brBg(COL_BG);
    g.FillRectangle(&brSide, 0, 0, SIDEBAR_W, WIN_H);
    g.FillRectangle(&brSide, SIDEBAR_W, 0, WIN_W - SIDEBAR_W, TITLE_H);
    g.FillRectangle(&brBg, SIDEBAR_W, TITLE_H, WIN_W - SIDEBAR_W, WIN_H - TITLE_H);

    // Subtle Fluent divider
    Pen divPen(COL_DIVIDER, 1.f);
    g.DrawLine(&divPen, SIDEBAR_W, TITLE_H, SIDEBAR_W, WIN_H);
    g.DrawLine(&divPen, 0, TITLE_H, WIN_W, TITLE_H);

    FontFamily ffUI(L"Segoe UI Variable Display");
    if (ffUI.GetLastStatus() != Ok) {
        // Fallback handled automatically by Segoe UI below
    }
    FontFamily ff(L"Segoe UI");
    FontFamily ffIco(L"Segoe MDL2 Assets");

    Font fTop(&ff, 9.75f, FontStyleRegular, UnitPoint);
    Font fNav(&ff, 9.75f, FontStyleRegular, UnitPoint);
    Font fIcoNav(&ffIco, 11.5f, FontStyleRegular, UnitPoint);
    Font fIcoCard(&ffIco, 14.f, FontStyleRegular, UnitPoint);
    Font fH1(&ff, 21.f, FontStyleBold, UnitPoint);
    Font fCardTitle(&ff, 10.5f, FontStyleBold, UnitPoint);
    Font fBody(&ff, 9.75f, FontStyleRegular, UnitPoint);
    Font fSub(&ff, 9.f, FontStyleRegular, UnitPoint);

    SolidBrush brText(COL_TEXT);
    SolidBrush brSec(COL_TEXT_SEC);
    SolidBrush brMut(COL_TEXT_MUT);
    SolidBrush brAcc(COL_ACCENT);

    // Titlebar
    if (g_logoImg) g.DrawImage(g_logoImg, 16.f, 12.f, 20.f, 20.f);
    g.DrawString(L"Добро пожаловать в Vymi OS", -1, &fTop, PointF(46.f, 13.f), &brText);

    StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
    if (g_hoverWinBtn == 2) { SolidBrush bh(COL_NAV_HOV); g.FillRectangle(&bh, R_MIN); }
    if (g_hoverWinBtn == 1) { SolidBrush br(COL_CLOSE_HOV); g.FillRectangle(&br, R_CLOSE); }
    g.DrawString(L"─", -1, &fTop, R_MIN, &sfC, &brSec);
    g.DrawString(L"✕", -1, &fTop, R_CLOSE, &sfC, &brText);

    // Sidebar NavigationView items with Fluent icons + active pill indicator
    StringFormat sfL; sfL.SetLineAlignment(StringAlignmentCenter);
    for (size_t i = 0; i < g_items.size(); ++i) {
        auto& it = g_items[i];
        bool act = ((int)i == g_active);
        bool hov = ((int)i == g_hoverNav);
        if (act) {
            FillRoundRect(g, it.rect, 6.f, COL_NAV_ACT);
            RectF pill(it.rect.X + 2.f, it.rect.Y + 11.f, 3.5f, 18.f);
            FillRoundRect(g, pill, 2.f, COL_ACCENT);
        } else if (hov) {
            FillRoundRect(g, it.rect, 6.f, COL_NAV_HOV);
        }
        RectF icR(it.rect.X + 14.f, it.rect.Y, 22.f, it.rect.Height);
        g.DrawString(it.glyph, -1, &fIcoNav, icR, &sfC, act ? &brAcc : &brMut);
        RectF txR(it.rect.X + 44.f, it.rect.Y, it.rect.Width - 52.f, it.rect.Height);
        g.DrawString(it.label, -1, &fNav, txR, &sfL, act ? &brText : &brSec);
    }

    // Content pane
    auto& cur = g_items[g_active];
    float cx = (float)SIDEBAR_W + 32.f;
    float cw = (float)(WIN_W - SIDEBAR_W - 64);

    if (g_active == 0) {
        // Pure matte black hero banner — no PNG image
        RectF banR((float)SIDEBAR_W + 1.f, (float)TITLE_H + 1.f, (float)(WIN_W - SIDEBAR_W - 2), 238.f);
        SolidBrush brBlack(Color(255, 11, 12, 14)); // #0b0c0e
        g.FillRectangle(&brBlack, banR);

        // Floating 3D spinning V/ ASCII donut on the LEFT
        DrawBannerDonut(g, banR.X + 26.f, banR.Y + 20.f, 320.f, 198.f, g_spinAngle);

        // Clean VYMI DOCUMENTATION typography on the RIGHT
        Font fDoc(&ff, 22.f, FontStyleBold, UnitPoint);
        Font fDocSub(&ff, 10.f, FontStyleRegular, UnitPoint);
        float tx = banR.X + 372.f;
        g.DrawString(L"VYMI", -1, &fDoc, PointF(tx, banR.Y + 72.f), &brText);
        g.DrawString(L"DOCUMENTATION", -1, &fDoc, PointF(tx, banR.Y + 106.f), &brSec);
        g.DrawString(L"v0.97  ·  isolated environment", -1, &fDocSub, PointF(tx + 2.f, banR.Y + 148.f), &brMut);

        // Subtle bottom divider line
        Pen bp(COL_DIVIDER, 1.f);
        g.DrawLine(&bp, banR.X, banR.Y + banR.Height, banR.X + banR.Width, banR.Y + banR.Height);

        g.DrawString(cur.title, -1, &fH1, PointF(cx, (float)TITLE_H + 260.f), &brText);
        RectF dR(cx, (float)TITLE_H + 306.f, cw, 64.f);
        g.DrawString(cur.desc, -1, &fBody, dR, nullptr, &brSec);
    } else {
        g.DrawString(cur.title, -1, &fH1, PointF(cx, (float)TITLE_H + 32.f), &brText);
        RectF dR(cx, (float)TITLE_H + 80.f, cw, 74.f);
        g.DrawString(cur.desc, -1, &fBody, dR, nullptr, &brSec);
    }

    // WinUI 3 SettingsCard-style clickable action cards
    for (size_t i = 0; i < cur.cards.size(); ++i) {
        auto& c = cur.cards[i];
        bool hov = ((int)i == g_hoverCard);
        FillRoundRect(g, c.rect, 8.f, hov ? COL_CARD_HOV : COL_CARD);
        StrokeRoundRect(g, c.rect, 8.f, hov ? Color(255, 86, 86, 92) : COL_CARD_BDR, 1.f);

        RectF icR(c.rect.X + 16.f, c.rect.Y, 34.f, c.rect.Height);
        g.DrawString(c.iconGlyph, -1, &fIcoCard, icR, &sfC, hov ? &brAcc : &brSec);

        float ty = c.rect.Y + (c.rect.Height - 36.f) * 0.5f;
        g.DrawString(c.title, -1, &fCardTitle, PointF(c.rect.X + 60.f, ty), &brText);
        g.DrawString(c.subtitle, -1, &fSub, PointF(c.rect.X + 60.f, ty + 20.f), &brMut);

        RectF chvR(c.rect.X + c.rect.Width - 40.f, c.rect.Y, 28.f, c.rect.Height);
        g.DrawString(L"\xE76C", -1, &fIcoNav, chvR, &sfC, hov ? &brText : &brMut);
    }

    // Outer hairline border
    Pen outPen(Color(255, 56, 56, 62), 1.f);
    g.DrawRectangle(&outPen, 0, 0, WIN_W - 1, WIN_H - 1);

    BitBlt(hdc, 0, 0, WIN_W, WIN_H, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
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
        if (g_active == 0) {
            g_spinAngle += 0.055f;
            RECT rc = { SIDEBAR_W + 1, TITLE_H + 1, WIN_W - 1, TITLE_H + 239 };
            InvalidateRect(hwnd, &rc, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int wb = Hit(R_CLOSE, pt) ? 1 : (Hit(R_MIN, pt) ? 2 : 0);
        int hn = -1;
        for (size_t i = 0; i < g_items.size(); ++i)
            if (Hit(g_items[i].rect, pt)) { hn = (int)i; break; }
        int hc = -1;
        auto& cards = g_items[g_active].cards;
        for (size_t i = 0; i < cards.size(); ++i)
            if (Hit(cards[i].rect, pt)) { hc = (int)i; break; }

        if (wb != g_hoverWinBtn || hn != g_hoverNav || hc != g_hoverCard) {
            g_hoverWinBtn = wb;
            g_hoverNav = hn;
            g_hoverCard = hc;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, (wb || hn >= 0 || hc >= 0) ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (Hit(R_CLOSE, pt)) { DestroyWindow(hwnd); return 0; }
        if (Hit(R_MIN, pt)) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
        for (size_t i = 0; i < g_items.size(); ++i) {
            if (Hit(g_items[i].rect, pt)) {
                g_active = (int)i;
                g_hoverCard = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
        }
        auto& cards = g_items[g_active].cards;
        for (size_t i = 0; i < cards.size(); ++i) {
            if (Hit(cards[i].rect, pt)) {
                ExecAction(cards[i].action);
                return 0;
            }
        }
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
    LayoutUI();

    g_logoImg = Image::FromFile((g_baseDir + L"\\assets\\vumios_icon.png").c_str());
    g_bannerImg = Image::FromFile((g_baseDir + L"\\assets\\vymi_banner.png").c_str());

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"VymiWelcomeFluent";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(nullptr, (g_baseDir + L"\\assets\\vumios_icon.ico").c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;

    g_hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"Добро пожаловать в Vymi OS",
        WS_POPUP | WS_VISIBLE | WS_MINIMIZEBOX,
        sx, sy, WIN_W, WIN_H,
        nullptr, nullptr, hInst, nullptr
    );

    // Windows 11 Fluent attributes: dark mode + rounded corners + Mica backdrop
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(g_hwnd, 20, &darkMode, sizeof(darkMode));
    DWORD cornerPref = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(g_hwnd, 33, &cornerPref, sizeof(cornerPref));
    DWORD backdrop = 2;   // DWMSBT_MAINWINDOW (Mica)
    DwmSetWindowAttribute(g_hwnd, 38, &backdrop, sizeof(backdrop));

    SetTimer(g_hwnd, 1, 33, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    delete g_bannerImg;
    delete g_logoImg;
    GdiplusShutdown(g_gdiToken);
    return 0;
}
