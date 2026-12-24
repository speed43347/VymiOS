# JARVIS Voice Assistant for Vymi OS (Windows Speech + Gemini Interactions API)
# Uses local key from V:\home\.gemini_key or $env:GEMINI_API_KEY (never hardcoded).

$ErrorActionPreference = "Continue"
Add-Type -AssemblyName System.Speech
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
$synth.Volume = 100
$synth.Rate = 0

function Say([string]$text) {
    Write-Host "  JARVIS: $text" -ForegroundColor Cyan
    try { $synth.Speak($text) } catch {}
}

function Get-GeminiKey {
    if ($env:GEMINI_API_KEY) { return $env:GEMINI_API_KEY.Trim() }
    foreach ($p in @("V:\home\.gemini_key", "D:\Остальное\VumiOS\vumi_space\home\.gemini_key")) {
        if (Test-Path $p) {
            $k = (Get-Content -Raw -Path $p).Trim()
            if ($k) { return $k }
        }
    }
    return $null
}

function Take-Screenshot {
    $bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $bmp = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
    $dir = if (Test-Path "V:\home") { "V:\home" } else { [Environment]::GetFolderPath("Desktop") }
    $file = Join-Path $dir ("vymi_shot_" + (Get-Date -Format "yyyyMMdd_HHmmss") + ".png")
    $bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Say "Скриншот сохранён: $file"
}

function Send-MediaKey([byte]$vk) {
    Add-Type -TypeDefinition @"
using System.Runtime.InteropServices;
public class KeySim {
    [DllImport("user32.dll")] public static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, int dwExtraInfo);
}
"@ -ErrorAction SilentlyContinue
    [KeySim]::keybd_event($vk, 0, 0, 0)
    [KeySim]::keybd_event($vk, 0, 2, 0)
}

function Ask-Gemini([string]$q, [string]$key) {
    $prompt = "Ты голосовой ассистент JARVIS внутри Vymi OS (Windows 11). Ответь кратко по-русски (1 предложение) или если это действие, ответь одной строкой ACTION: open_calc | open_notepad | open_explorer | open_v | open_vscode | open_browser | open_youtube | open_github | open_sandbox | open_welcome | open_setup | screenshot | vol_up | vol_down | vol_mute | media_play | media_next | media_prev | time | status. Запрос: $q"
    $body = @{ model = "gemini-3-flash-preview"; input = $prompt } | ConvertTo-Json -Compress
    try {
        $wr = Invoke-WebRequest -UseBasicParsing -Uri "https://generativelanguage.googleapis.com/v1beta/interactions" -Method Post `
            -ContentType "application/json; charset=utf-8" `
            -Headers @{ "x-goog-api-key" = $key } `
            -Body ([System.Text.Encoding]::UTF8.GetBytes($body))
        $sr = New-Object System.IO.StreamReader($wr.RawContentStream, [System.Text.Encoding]::UTF8)
        $resp = $sr.ReadToEnd() | ConvertFrom-Json; $sr.Dispose()
        $m = $resp.steps | Where-Object { $_.type -eq 'model_output' } | Select-Object -Last 1
        if ($m) {
            return (($m.content | ForEach-Object { $_.text }) -join "").Trim()
        }
    } catch {}
    return $null
}

function Run-Action([string]$act) {
    switch ($act.Trim().ToLower()) {
        "open_calc"     { Start-Process calc.exe; Say "Открываю калькулятор." }
        "open_notepad"  { Start-Process notepad.exe; Say "Открываю блокнот." }
        "open_explorer" { Start-Process explorer.exe; Say "Открываю проводник." }
        "open_v"        { Start-Process explorer.exe "V:\"; Say "Открываю диск V." }
        "open_vscode"   { Start-Process cmd.exe "/C code V:\projects"; Say "Открываю VS Code." }
        "open_browser"  { Start-Process "https://www.google.com"; Say "Открываю браузер." }
        "open_youtube"  { Start-Process "https://www.youtube.com"; Say "Открываю YouTube." }
        "open_github"   { Start-Process "https://github.com/speed43347/VymiOS"; Say "Открываю GitHub." }
        "open_sandbox"  { Start-Process "C:\Windows\System32\WindowsSandbox.exe" '"D:\Остальное\VumiOS\VymiOS_Sandbox.wsb"'; Say "Открываю песочницу." }
        "open_welcome"  { Start-Process "D:\Остальное\VumiOS\VymiWelcome.exe"; Say "Открываю Vymi Welcome." }
        "open_setup"    { Start-Process "D:\Остальное\VumiOS\VymiSetup.exe"; Say "Открываю Vymi Setup." }
        "screenshot"    { Take-Screenshot }
        "vol_up"        { 1..5 | ForEach-Object { Send-MediaKey 0xAF }; Say "Громче." }
        "vol_down"      { 1..5 | ForEach-Object { Send-MediaKey 0xAE }; Say "Тише." }
        "vol_mute"      { Send-MediaKey 0xAD; Say "Переключил звук." }
        "media_play"    { Send-MediaKey 0xB3; Say "Пауза или воспроизведение." }
        "media_next"    { Send-MediaKey 0xB0; Say "Следующий трек." }
        "media_prev"    { Send-MediaKey 0xB1; Say "Предыдущий трек." }
        "time"          { Say ("Сейчас " + (Get-Date -Format "HH:mm")) }
        "status" {
            $os = Get-CimInstance Win32_OperatingSystem
            $freeGB = [math]::Round($os.FreePhysicalMemory / 1MB, 1)
            Say "Свободно оперативной памяти: $freeGB гигабайт."
        }
        default { Say $act }
    }
}

$key = Get-GeminiKey
Write-Host "`n  === JARVIS Voice Mode (Vymi OS) ===" -ForegroundColor Cyan
Write-Host "  Микрофон: по умолчанию · Gemini API: $(if($key){'подключён'}else{'нет ключа'})" -ForegroundColor Gray
Write-Host "  Скажите «Jarvis» или введите команду (exit — выход).`n" -ForegroundColor Gray

$rec = $null
try {
    $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine
    $choices = New-Object System.Speech.Recognition.Choices
    $choices.Add(@("jarvis", "hey jarvis", "open calculator", "open notepad", "open sandbox", "screenshot", "volume up", "volume down", "mute", "play", "pause", "next track", "time", "status", "exit"))
    $gb = New-Object System.Speech.Recognition.GrammarBuilder
    $gb.Append($choices)
    $rec.LoadGrammar((New-Object System.Speech.Recognition.Grammar($gb)))
    $rec.SetInputToDefaultAudioDevice()
    Write-Host "  [Микрофон активен — жду команду или текст]" -ForegroundColor Green
} catch {
    Write-Host "  [Голосовой ввод недоступен на этом ПК — работает текстовый режим]" -ForegroundColor Yellow
    $rec = $null
}

Say "Джарвис готов к работе."

while ($true) {
    $spoken = $null
    if ($rec) {
        $res = $rec.Recognize([TimeSpan]::FromSeconds(4))
        if ($res -and $res.Confidence -ge 0.45) {
            $spoken = $res.Text
            Write-Host "  [Голос]: $spoken" -ForegroundColor White
        }
    }
    if (-not $spoken) {
        if ([Console]::KeyAvailable) {
            $spoken = Read-Host "  jarvis ❯"
        } else {
            Start-Sleep -Milliseconds 150
            continue
        }
    }
    if (-not $spoken) { continue }
    $low = $spoken.Trim().ToLower()
    if ($low -in @("exit", "quit", "выход", "стоп")) { Say "До связи."; break }
    if ($low -in @("jarvis", "hey jarvis")) { Say "Слушаю вас."; continue }

    if ($low -eq "open calculator") { Run-Action "open_calc"; continue }
    if ($low -eq "open notepad") { Run-Action "open_notepad"; continue }
    if ($low -eq "open sandbox") { Run-Action "open_sandbox"; continue }
    if ($low -eq "screenshot") { Run-Action "screenshot"; continue }
    if ($low -eq "volume up") { Run-Action "vol_up"; continue }
    if ($low -eq "volume down") { Run-Action "vol_down"; continue }
    if ($low -eq "mute") { Run-Action "vol_mute"; continue }
    if ($low -in @("play", "pause")) { Run-Action "media_play"; continue }
    if ($low -eq "next track") { Run-Action "media_next"; continue }
    if ($low -eq "time") { Run-Action "time"; continue }
    if ($low -eq "status") { Run-Action "status"; continue }

    if ($key) {
        $ans = Ask-Gemini $spoken $key
        if ($ans) {
            if ($ans -like "ACTION:*") {
                Run-Action ($ans.Substring(7).Trim())
            } else {
                Say $ans
            }
            continue
        }
    }
    Say "Команда не распознана."
}

if ($rec) { $rec.Dispose() }
$synth.Dispose()
