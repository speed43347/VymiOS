#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comctl32.lib")

using namespace Gdiplus;

static const int WIN_W = 660;
static const int WIN_H = 136;
static const int HOTKEY_ID = 777;
static const int EDIT_ID = 101;
static const UINT WM_REFRESH_UI = WM_APP + 1;

static const Color COL_BG(255, 20, 21, 24);         // #141518
static const Color COL_INPUT_BG(255, 26, 27, 32);   // #1a1b20
static const Color COL_BORDER(255, 50, 53, 62);     // #32353e
static const Color COL_DIV(255, 38, 40, 48);        // #262830
static const Color COL_MIC(255, 36, 38, 45);        // #24262d
static const Color COL_MIC_HOV(255, 54, 57, 68);    // #363944
static const Color COL_MIC_REC(255, 96, 205, 255);  // #60cdff Fluent cyan
static const Color COL_TEXT(255, 244, 244, 245);    // #f4f4f5
static const Color COL_MUTED(255, 161, 161, 170);   // #a1a1aa
static const Color COL_CLOSE_HOV(255, 196, 43, 28); // #c42b1c

static RectF R_MIC(WIN_W - 88.f, 18.f, 36.f, 36.f);
static RectF R_CLOSE(WIN_W - 44.f, 18.f, 30.f, 36.f);

static HWND g_hwnd = nullptr;
static HWND g_edit = nullptr;
static HFONT g_font = nullptr;
static HBRUSH g_editBrush = nullptr;
static ULONG_PTR g_gdiToken = 0;
static std::wstring g_reply = L"Alt+Space — вызвать  ·  Esc — скрыть  ·  Enter — спросить";
static bool g_busy = false;
static bool g_listening = false;
static bool g_visible = true;
static int g_hover = 0; // 0=none, 1=mic, 2=close

static std::wstring GetTempDir() {
    if (GetFileAttributesW(L"V:\\tmp") != INVALID_FILE_ATTRIBUTES) return L"V:\\tmp";
    wchar_t buf[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, buf);
    std::wstring d(buf);
    if (!d.empty() && d.back() == L'\\') d.pop_back();
    return d;
}

static std::wstring ReadKey() {
    wchar_t envBuf[512] = {};
    if (GetEnvironmentVariableW(L"GEMINI_API_KEY", envBuf, 512) > 0) return envBuf;
    const wchar_t* paths[] = {
        L"V:\\home\\.gemini_key",
        L"D:\\Остальное\\VumiOS\\vumi_space\\home\\.gemini_key"
    };
    for (auto p : paths) {
        HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        char buf[512] = {};
        DWORD rd = 0;
        ReadFile(h, buf, 511, &rd, nullptr);
        CloseHandle(h);
        if (rd > 0) {
            std::string s(buf, rd);
            while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
            int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
            if (len > 1) {
                std::wstring w(len - 1, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), len);
                return w;
            }
        }
    }
    return L"";
}

static std::wstring ReadUtf8File(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    char buf[4096] = {};
    DWORD rd = 0;
    ReadFile(h, buf, 4095, &rd, nullptr);
    CloseHandle(h);
    if (rd == 0) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, w.data(), len);
    while (!w.empty() && (w.back() == L'\r' || w.back() == L'\n' || w.back() == L' ')) w.pop_back();
    return w;
}

static void RefreshUI() {
    if (g_hwnd) PostMessageW(g_hwnd, WM_REFRESH_UI, 0, 0);
}

static void SpeakText(const std::wstring& text) {
    if (text.empty()) return;
    std::wstring esc = text;
    for (size_t pos = 0; (pos = esc.find(L"'", pos)) != std::wstring::npos; pos += 2)
        esc.replace(pos, 1, L"''");
    std::wstring ps =
        L"Add-Type -AssemblyName System.Speech;"
        L"$s=New-Object System.Speech.Synthesis.SpeechSynthesizer;"
        L"$s.Rate=1;$s.Speak('" + esc + L"');$s.Dispose()";
    STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + ps + L"\"";
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static bool TryFastLocal(const std::wstring& raw) {
    std::wstring low = raw;
    for (auto& ch : low) ch = (wchar_t)towlower(ch);

    if (low.find(L"калькулятор") != std::wstring::npos || low == L"calc") {
        ShellExecuteW(nullptr, L"open", L"calc.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт калькулятор";
        return true;
    }
    if (low.find(L"блокнот") != std::wstring::npos || low == L"notepad") {
        ShellExecuteW(nullptr, L"open", L"notepad.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт блокнот";
        return true;
    }
    if (low.find(L"песочниц") != std::wstring::npos || low.find(L"sandbox") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"C:\\Windows\\System32\\WindowsSandbox.exe",
            L"\"D:\\Остальное\\VumiOS\\VymiOS_Sandbox.wsb\"", nullptr, SW_SHOWNORMAL);
        g_reply = L"Запущена Vymi Sandbox";
        return true;
    }
    if (low.find(L"диск v") != std::wstring::npos || low == L"v:") {
        ShellExecuteW(nullptr, L"open", L"explorer.exe", L"V:\\", nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт диск V:\\";
        return true;
    }
    if (low.find(L"welcome") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"D:\\Остальное\\VumiOS\\VymiWelcome.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт Vymi Welcome";
        return true;
    }
    if (low.find(L"setup") != std::wstring::npos || low.find(L"настройк") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"D:\\Остальное\\VumiOS\\VymiSetup.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт Vymi Setup";
        return true;
    }
    if (low.find(L"vs code") != std::wstring::npos || low.find(L"vscode") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"code", L"V:\\projects", nullptr, SW_SHOWNORMAL);
        g_reply = L"Открыт VS Code (V:\\projects)";
        return true;
    }
    return false;
}

static bool RunPS(const std::wstring& ps, DWORD timeoutMs) {
    STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + ps + L"\"";
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    WaitForSingleObject(pi.hProcess, timeoutMs);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

struct QueryArgs { std::wstring query; };

static DWORD WINAPI QueryThread(LPVOID param) {
    auto* qa = (QueryArgs*)param;
    std::wstring key = ReadKey();
    if (key.empty()) {
        g_reply = L"Нет API-ключа (V:\\home\\.gemini_key)";
        g_busy = false;
        RefreshUI();
        delete qa;
        return 0;
    }

    std::wstring tmp = GetTempDir();
    std::wstring shotPath = tmp + L"\\jarvis_screen.jpg";
    std::wstring outFile = tmp + L"\\jarvis_reply.txt";

    // Briefly hide overlay to capture clean desktop frame
    ShowWindow(g_hwnd, SW_HIDE);
    Sleep(45);
    std::wstring capPs =
        L"Add-Type -AssemblyName System.Windows.Forms,System.Drawing;"
        L"$b=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds;"
        L"$src=New-Object System.Drawing.Bitmap $b.Width,$b.Height;"
        L"$g=[System.Drawing.Graphics]::FromImage($src);"
        L"$g.CopyFromScreen($b.Location,[System.Drawing.Point]::Empty,$b.Size);"
        L"$tw=1024;$th=[int]($b.Height*($tw/$b.Width));"
        L"$dst=New-Object System.Drawing.Bitmap $tw,$th;"
        L"$gd=[System.Drawing.Graphics]::FromImage($dst);"
        L"$gd.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBilinear;"
        L"$gd.DrawImage($src,0,0,$tw,$th);"
        L"$enc=[System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders()|Where-Object{$_.MimeType -eq 'image/jpeg'};"
        L"$ep=New-Object System.Drawing.Imaging.EncoderParameters(1);"
        L"$ep.Param[0]=New-Object System.Drawing.Imaging.EncoderParameter([System.Drawing.Imaging.Encoder]::Quality,70L);"
        L"$dst.Save('" + shotPath + L"',$enc,$ep);"
        L"$gd.Dispose();$dst.Dispose();$g.Dispose();$src.Dispose()";
    RunPS(capPs, 5000);
    if (g_visible) { ShowWindow(g_hwnd, SW_SHOW); SetForegroundWindow(g_hwnd); }

    std::wstring qEsc = qa->query;
    for (size_t pos = 0; (pos = qEsc.find(L"'", pos)) != std::wstring::npos; pos += 2)
        qEsc.replace(pos, 1, L"''");

    std::wstring ps =
        L"$ErrorActionPreference='Stop';"
        L"$imgB64=[Convert]::ToBase64String([System.IO.File]::ReadAllBytes('" + shotPath + L"'));"
        L"$in=@(@{type='image';mime_type='image/jpeg';data=$imgB64},@{type='text';text='Ты JARVIS, видишь текущий экран пользователя. Ответь максимально кратко (1-2 предложения) по-русски: " + qEsc + L"'}) ;"
        L"$b=@{model='gemini-3-flash-preview';input=$in}|ConvertTo-Json -Compress -Depth 6;"
        L"$resp=Invoke-WebRequest -UseBasicParsing -Uri 'https://generativelanguage.googleapis.com/v1beta/interactions' -Method Post "
        L"-ContentType 'application/json; charset=utf-8' -Headers @{'x-goog-api-key'='" + key + L"'} "
        L"-Body ([System.Text.Encoding]::UTF8.GetBytes($b));"
        L"$sr=New-Object System.IO.StreamReader($resp.RawContentStream,[System.Text.Encoding]::UTF8);"
        L"$r=$sr.ReadToEnd()|ConvertFrom-Json;$sr.Dispose();"
        L"$m=$r.steps|Where-Object{$_.type -eq 'model_output'}|Select-Object -Last 1;"
        L"$t=if($m){($m.content|ForEach-Object{$_.text})-join ''}else{''};"
        L"[System.IO.File]::WriteAllText('" + outFile + L"',($t|Out-String).Trim(),(New-Object System.Text.UTF8Encoding($false)))";

    if (RunPS(ps, 18000)) {
        std::wstring ans = ReadUtf8File(outFile);
        g_reply = ans.empty() ? L"Пустой ответ от Gemini." : ans;
        if (!ans.empty()) SpeakText(ans);
    } else {
        g_reply = L"Ошибка запроса к Gemini API (проверь ключ или сеть).";
    }

    g_busy = false;
    RefreshUI();
    delete qa;
    return 0;
}

static DWORD WINAPI MicThread(LPVOID) {
    std::wstring outFile = GetTempDir() + L"\\jarvis_mic.txt";
    std::wstring ps =
        L"Add-Type -AssemblyName System.Speech;"
        L"$rec=New-Object System.Speech.Recognition.SpeechRecognitionEngine;"
        L"$rec.LoadGrammar((New-Object System.Speech.Recognition.DictationGrammar));"
        L"$rec.SetInputToDefaultAudioDevice();"
        L"$r=$rec.Recognize([TimeSpan]::FromSeconds(7));"
        L"$t=if($r){$r.Text}else{''};"
        L"[System.IO.File]::WriteAllText('" + outFile + L"',$t,(New-Object System.Text.UTF8Encoding($false)));"
        L"$rec.Dispose()";

    RunPS(ps, 12000);
    g_listening = false;
    std::wstring recognized = ReadUtf8File(outFile);
    if (recognized.empty()) {
        g_reply = L"Не расслышал — проверь микрофон и попробуй снова.";
        g_busy = false;
        RefreshUI();
        return 0;
    }

    if (TryFastLocal(recognized)) {
        g_busy = false;
        RefreshUI();
        return 0;
    }

    g_reply = L"«" + recognized + L"» — анализ экрана...";
    RefreshUI();
    CreateThread(nullptr, 0, QueryThread, new QueryArgs{ recognized }, 0, nullptr);
    return 0;
}

static void SubmitQuery() {
    if (g_busy) return;
    wchar_t buf[512] = {};
    GetWindowTextW(g_edit, buf, 512);
    std::wstring q(buf);
    if (q.empty()) return;
    SetWindowTextW(g_edit, L"");

    if (TryFastLocal(q)) {
        SpeakText(g_reply);
        RefreshUI();
        return;
    }
    g_busy = true;
    g_reply = L"Анализирую экран и думаю...";
    RefreshUI();
    CreateThread(nullptr, 0, QueryThread, new QueryArgs{ q }, 0, nullptr);
}

static void StartMic() {
    if (g_busy) return;
    g_busy = true;
    g_listening = true;
    g_reply = L"Слушаю микрофон (до 7 сек)...";
    RefreshUI();
    CreateThread(nullptr, 0, MicThread, nullptr, 0, nullptr);
}

static void ToggleOverlay() {
    g_visible = !g_visible;
    ShowWindow(g_hwnd, g_visible ? SW_SHOW : SW_HIDE);
    if (g_visible) { SetForegroundWindow(g_hwnd); SetFocus(g_edit); }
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

static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) { SubmitQuery(); return 0; }
        if (wp == VK_ESCAPE) { ToggleOverlay(); return 0; }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void DrawScene(HDC hdc) {
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
    HGDIOBJ old = SelectObject(memDC, bmp);

    Graphics g(memDC);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    SolidBrush bg(COL_BG);
    g.FillRectangle(&bg, 0, 0, WIN_W, WIN_H);

    // Subtle input pill backdrop
    FillRoundRect(g, RectF(16.f, 16.f, WIN_W - 114.f, 40.f), 10.f, COL_INPUT_BG);
    StrokeRoundRect(g, RectF(16.f, 16.f, WIN_W - 114.f, 40.f), 10.f, COL_BORDER, 1.f);

    // Minimal "V/" badge on left inside input pill
    FontFamily ff(L"Segoe UI");
    Font fBadge(&ff, 11.f, FontStyleBold, UnitPoint);
    SolidBrush brWhite(COL_TEXT);
    StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(L"V/", -1, &fBadge, RectF(22.f, 16.f, 28.f, 40.f), &sfC, &brWhite);

    // Modern rounded custom microphone button (Fluent MDL2 glyph \xE720)
    Color micBg = g_listening ? COL_MIC_REC : ((g_hover == 1) ? COL_MIC_HOV : COL_MIC);
    FillRoundRect(g, R_MIC, 10.f, micBg);
    StrokeRoundRect(g, R_MIC, 10.f, g_listening ? COL_MIC_REC : COL_BORDER, 1.f);
    FontFamily ffIco(L"Segoe MDL2 Assets");
    Font fIco(&ffIco, 12.f, FontStyleRegular, UnitPoint);
    SolidBrush brMic(g_listening ? Color(255, 10, 14, 18) : COL_TEXT);
    g.DrawString(L"\xE720", -1, &fIco, R_MIC, &sfC, &brMic);

    // Sleek minimal close button
    if (g_hover == 2) FillRoundRect(g, R_CLOSE, 8.f, COL_CLOSE_HOV);
    Font fClose(&ff, 10.f, FontStyleRegular, UnitPoint);
    SolidBrush brClose(g_hover == 2 ? COL_TEXT : COL_MUTED);
    g.DrawString(L"✕", -1, &fClose, R_CLOSE, &sfC, &brClose);

    // Hairline divider
    Pen div(COL_DIV, 1.f);
    g.DrawLine(&div, 18, 70, WIN_W - 18, 70);

    // Reply text
    Font fReply(&ff, 9.75f, FontStyleRegular, UnitPoint);
    SolidBrush brMuted(g_busy ? COL_TEXT : COL_MUTED);
    RectF rText(20.f, 80.f, WIN_W - 40.f, WIN_H - 92.f);
    g.DrawString(g_reply.c_str(), -1, &fReply, rText, nullptr, &brMuted);

    // Hairline outer frame
    Pen bdr(COL_BORDER, 1.f);
    g.DrawRectangle(&bdr, 0, 0, WIN_W - 1, WIN_H - 1);

    BitBlt(hdc, 0, 0, WIN_W, WIN_H, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, old);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_editBrush = CreateSolidBrush(RGB(26, 27, 32));
        g_font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            56, 24, WIN_W - 166, 26, hwnd, (HMENU)(INT_PTR)EDIT_ID, nullptr, nullptr);
        SendMessageW(g_edit, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_edit, 0x1501, TRUE, (LPARAM)L"Спроси JARVIS (видит экран)...");
        SetWindowSubclass(g_edit, EditProc, 1, 0);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, RGB(244, 244, 245));
        SetBkColor(hdc, RGB(26, 27, 32));
        return (LRESULT)g_editBrush;
    }
    case WM_REFRESH_UI:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        DrawScene(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int h = Hit(R_MIC, pt) ? 1 : (Hit(R_CLOSE, pt) ? 2 : 0);
        if (h != g_hover) {
            g_hover = h;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, h != 0 ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (Hit(R_MIC, pt)) { StartMic(); return 0; }
        if (Hit(R_CLOSE, pt)) { DestroyWindow(hwnd); return 0; }
        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    }
    case WM_HOTKEY:
        if (wp == HOTKEY_ID) ToggleOverlay();
        return 0;
    case WM_DESTROY:
        UnregisterHotKey(hwnd, HOTKEY_ID);
        if (g_editBrush) DeleteObject(g_editBrush);
        if (g_font) DeleteObject(g_font);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    GdiplusStartupInput gi;
    GdiplusStartup(&g_gdiToken, &gi, nullptr);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"VymiJarvisOverlay";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"JARVIS Overlay",
        WS_POPUP | WS_VISIBLE,
        sx, 110, WIN_W, WIN_H,
        nullptr, nullptr, hInst, nullptr
    );

    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof(dark));
    DWORD corner = 2;
    DwmSetWindowAttribute(g_hwnd, 33, &corner, sizeof(corner));

    RegisterHotKey(g_hwnd, HOTKEY_ID, MOD_ALT, VK_SPACE);
    SetForegroundWindow(g_hwnd);
    SetFocus(g_edit);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    GdiplusShutdown(g_gdiToken);
    return 0;
}
