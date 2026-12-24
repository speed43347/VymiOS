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
#include <fstream>
#include <sstream>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

using namespace Gdiplus;

static const int WIN_W = 640;
static const int WIN_H = 128;
static const int HOTKEY_ID = 777;
static const int EDIT_ID = 101;
static const int MIC_ID = 102;

static HWND g_hwnd = nullptr;
static HWND g_edit = nullptr;
static HWND g_micBtn = nullptr;
static HFONT g_font = nullptr;
static HFONT g_fontSmall = nullptr;
static HBRUSH g_bgBrush = nullptr;
static ULONG_PTR g_gdiToken = 0;
static std::wstring g_reply = L"Alt+Space — вызвать · Esc — скрыть · Enter — выполнить";
static bool g_busy = false;
static bool g_visible = true;

static std::wstring ReadKey() {
    wchar_t envBuf[512] = {};
    if (GetEnvironmentVariableW(L"GEMINI_API_KEY", envBuf, 512) > 0) {
        return envBuf;
    }
    const wchar_t* paths[] = {
        L"V:\\home\\.gemini_key",
        L"D:\\Остальное\\VumiOS\\vumi_space\\home\\.gemini_key"
    };
    for (auto p : paths) {
        HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        char buf[512] = {};
        DWORD read = 0;
        ReadFile(h, buf, 511, &read, nullptr);
        CloseHandle(h);
        if (read > 0) {
            std::string s(buf, read);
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

static bool TryFastLocal(const std::wstring& raw) {
    std::wstring low = raw;
    for (auto& ch : low) ch = (wchar_t)towlower(ch);

    if (low.find(L"калькулятор") != std::wstring::npos || low == L"calc") {
        ShellExecuteW(nullptr, L"open", L"calc.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт калькулятор (0 мс)";
        return true;
    }
    if (low.find(L"блокнот") != std::wstring::npos || low == L"notepad") {
        ShellExecuteW(nullptr, L"open", L"notepad.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт блокнот (0 мс)";
        return true;
    }
    if (low.find(L"песочниц") != std::wstring::npos || low.find(L"sandbox") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"C:\\Windows\\System32\\WindowsSandbox.exe",
            L"\"D:\\Остальное\\VumiOS\\VymiOS_Sandbox.wsb\"", nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Запущена песочница Vymi Sandbox";
        return true;
    }
    if (low.find(L"диск v") != std::wstring::npos || low == L"v:") {
        ShellExecuteW(nullptr, L"open", L"explorer.exe", L"V:\\", nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт диск V:\\";
        return true;
    }
    if (low.find(L"welcome") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"D:\\Остальное\\VumiOS\\VymiWelcome.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт Vymi Welcome";
        return true;
    }
    if (low.find(L"setup") != std::wstring::npos || low.find(L"настройк") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"D:\\Остальное\\VumiOS\\VymiSetup.exe", nullptr, nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт Vymi Setup";
        return true;
    }
    if (low.find(L"vs code") != std::wstring::npos || low.find(L"vscode") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"code", L"V:\\projects", nullptr, SW_SHOWNORMAL);
        g_reply = L"✓ Открыт VS Code (V:\\projects)";
        return true;
    }
    return false;
}

struct QueryArgs { std::wstring query; };

static DWORD WINAPI QueryThread(LPVOID param) {
    auto* qa = (QueryArgs*)param;
    std::wstring key = ReadKey();
    if (key.empty()) {
        g_reply = L"Нет API-ключа (V:\\home\\.gemini_key)";
        g_busy = false;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        delete qa;
        return 0;
    }

    // Capture a fresh 1024px JPEG of the screen (hide overlay momentarily so it doesn't block itself)
    ShowWindow(g_hwnd, SW_HIDE);
    Sleep(40);
    std::wstring shotPath = L"V:\\tmp\\jarvis_screen.jpg";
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
    {
        STARTUPINFOW csi = {}; csi.cb = sizeof(csi); csi.dwFlags = STARTF_USESHOWWINDOW; csi.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION cpi = {};
        std::wstring ccmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + capPs + L"\"";
        if (CreateProcessW(nullptr, ccmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &csi, &cpi)) {
            WaitForSingleObject(cpi.hProcess, 5000);
            CloseHandle(cpi.hThread);
            CloseHandle(cpi.hProcess);
        }
    }
    if (g_visible) { ShowWindow(g_hwnd, SW_SHOW); SetForegroundWindow(g_hwnd); }

    // Fast direct multimodal request (screen JPEG + prompt) to Gemini Interactions API
    std::wstring qEsc = qa->query;
    for (size_t pos = 0; (pos = qEsc.find(L"'", pos)) != std::wstring::npos; pos += 2)
        qEsc.replace(pos, 1, L"''");

    std::wstring outFile = L"V:\\tmp\\jarvis_reply.txt";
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

    STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + ps + L"\"";
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 15000);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);

        if (code == 0) {
            HANDLE h = CreateFileW(outFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                char buf[2048] = {};
                DWORD rd = 0;
                ReadFile(h, buf, 2047, &rd, nullptr);
                CloseHandle(h);
                int len = MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, nullptr, 0);
                if (len > 0) {
                    std::wstring w(len, L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, w.data(), len);
                    g_reply = w;
                }
            }
        } else {
            g_reply = L"Ошибка запроса к Gemini API (проверь ключ/сеть/регион).";
        }
    } else {
        g_reply = L"Не удалось запустить запрос.";
    }

    g_busy = false;
    InvalidateRect(g_hwnd, nullptr, FALSE);
    delete qa;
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
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }

    g_busy = true;
    g_reply = L"JARVIS думает...";
    InvalidateRect(g_hwnd, nullptr, FALSE);
    CreateThread(nullptr, 0, QueryThread, new QueryArgs{ q }, 0, nullptr);
}

static void ToggleOverlay() {
    g_visible = !g_visible;
    ShowWindow(g_hwnd, g_visible ? SW_SHOW : SW_HIDE);
    if (g_visible) {
        SetForegroundWindow(g_hwnd);
        SetFocus(g_edit);
    }
}

static DWORD WINAPI MicThread(LPVOID) {
    std::wstring outFile = L"V:\\tmp\\jarvis_mic.txt";
    std::wstring ps =
        L"Add-Type -AssemblyName System.Speech;"
        L"$rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine;"
        L"$rec.LoadGrammar((New-Object System.Speech.Recognition.DictationGrammar));"
        L"$rec.SetInputToDefaultAudioDevice();"
        L"$r = $rec.Recognize([TimeSpan]::FromSeconds(7));"
        L"$t = if ($r) { $r.Text } else { '' };"
        L"[System.IO.File]::WriteAllText('" + outFile + L"', $t, [System.Text.Encoding]::UTF8);"
        L"$rec.Dispose()";

    STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"" + ps + L"\"";
    std::wstring recognized;
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 12000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        HANDLE h = CreateFileW(outFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            char buf[1024] = {};
            DWORD rd = 0;
            ReadFile(h, buf, 1023, &rd, nullptr);
            CloseHandle(h);
            int len = MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, nullptr, 0);
            if (len > 0) {
                std::wstring w(len, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, w.data(), len);
                while (!w.empty() && (w.back() == L'\r' || w.back() == L'\n' || w.back() == L' ')) w.pop_back();
                recognized = w;
            }
        }
    }

    if (recognized.empty()) {
        g_reply = L"Не расслышал — проверь микрофон и попробуй ещё раз.";
        g_busy = false;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return 0;
    }

    SetWindowTextW(g_edit, recognized.c_str());
    if (TryFastLocal(recognized)) {
        SetWindowTextW(g_edit, L"");
        g_busy = false;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return 0;
    }

    g_reply = L"Голос: «" + recognized + L"» — отправка в Gemini...";
    InvalidateRect(g_hwnd, nullptr, FALSE);
    CreateThread(nullptr, 0, QueryThread, new QueryArgs{ recognized }, 0, nullptr);
    SetWindowTextW(g_edit, L"");
    return 0;
}

static void StartMic() {
    if (g_busy) return;
    g_busy = true;
    g_reply = L"🎤 Слушаю микрофон (до 7 сек)...";
    InvalidateRect(g_hwnd, nullptr, FALSE);
    CreateThread(nullptr, 0, MicThread, nullptr, 0, nullptr);
}

static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) {
            SubmitQuery();
            return 0;
        }
        if (wp == VK_ESCAPE) {
            ToggleOverlay();
            return 0;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_bgBrush = CreateSolidBrush(RGB(18, 19, 22));
        g_font = CreateFontW(-20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_fontSmall = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            24, 22, WIN_W - 104, 34, hwnd, (HMENU)(INT_PTR)EDIT_ID, nullptr, nullptr);
        SendMessageW(g_edit, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_edit, 0x1501 /*EM_SETCUEBANNER*/, TRUE, (LPARAM)L"Спроси JARVIS или нажми 🎤...");
        SetWindowSubclass(g_edit, EditProc, 1, 0);
        g_micBtn = CreateWindowExW(0, L"BUTTON", L"🎤", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            WIN_W - 68, 20, 44, 36, hwnd, (HMENU)(INT_PTR)MIC_ID, nullptr, nullptr);
        SendMessageW(g_micBtn, WM_SETFONT, (WPARAM)g_font, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == MIC_ID) StartMic();
        return 0;
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, RGB(244, 244, 245));
        SetBkColor(hdc, RGB(18, 19, 22));
        return (LRESULT)g_bgBrush;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        Graphics g(hdc);
        SolidBrush bg(Color(255, 18, 19, 22));
        g.FillRectangle(&bg, 0, 0, WIN_W, WIN_H);
        Pen div(Color(255, 42, 44, 52), 1.f);
        g.DrawLine(&div, 20, 68, WIN_W - 20, 68);
        Pen bdr(Color(255, 72, 76, 88), 1.f);
        g.DrawRectangle(&bdr, 0, 0, WIN_W - 1, WIN_H - 1);

        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_fontSmall);
        SetTextColor(hdc, RGB(161, 161, 170));
        RECT rc = { 24, 78, WIN_W - 24, WIN_H - 12 };
        DrawTextW(hdc, g_reply.c_str(), -1, &rc, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_HOTKEY:
        if (wp == HOTKEY_ID) ToggleOverlay();
        return 0;
    case WM_DESTROY:
        UnregisterHotKey(hwnd, HOTKEY_ID);
        if (g_bgBrush) DeleteObject(g_bgBrush);
        if (g_font) DeleteObject(g_font);
        if (g_fontSmall) DeleteObject(g_fontSmall);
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
    int sy = 120;

    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"JARVIS Overlay",
        WS_POPUP | WS_VISIBLE,
        sx, sy, WIN_W, WIN_H,
        nullptr, nullptr, hInst, nullptr
    );

    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof(dark));
    DWORD corner = 2; // DWMWCP_ROUND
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
