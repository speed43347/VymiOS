$ErrorActionPreference = "SilentlyContinue"

$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator
)
if (-not $isAdmin) {
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$src = "D:\Остальное\VumiOS\assets\vumios_icon.ico"
$asciiIco = "T:\VumiOS\vumios_icon.ico"

New-Item -ItemType Directory -Force -Path "T:\VumiOS" | Out-Null
Copy-Item $src $asciiIco -Force

# Update V:\autorun.inf cleanly
if (Test-Path "V:\") {
    attrib -h -r -s "V:\autorun.inf"
    attrib -h -r -s "V:\vumios_icon.ico"
    Copy-Item $src "V:\vumios_icon.ico" -Force
    [System.IO.File]::WriteAllText("V:\autorun.inf", "[autorun]`r`nicon=vumios_icon.ico,0`r`nlabel=Vumi OS`r`n", (New-Object System.Text.UTF8Encoding($false)))
    attrib +h "V:\autorun.inf"
    attrib +h "V:\vumios_icon.ico"
}

# Set BOTH HKLM (all users / Windows 11 reliable) and HKCU
foreach ($root in @(
    "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\DriveIcons\V",
    "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\DriveIcons\V"
)) {
    New-Item -Path "$root\DefaultIcon" -Force | Out-Null
    New-Item -Path "$root\DefaultLabel" -Force | Out-Null
    Set-ItemProperty -Path "$root\DefaultIcon" -Name "(Default)" -Value "$asciiIco,0"
    Set-ItemProperty -Path "$root\DefaultLabel" -Name "(Default)" -Value "Vumi OS"
}

# Clear Explorer icon cache & restart Explorer
Stop-Process -Name explorer -Force
Start-Sleep -Milliseconds 700
Remove-Item "$env:LOCALAPPDATA\Microsoft\Windows\Explorer\iconcache_*.db" -Force
Start-Process explorer.exe

Write-Host "Готово! Иконка диска V: установлена для всех пользователей." -ForegroundColor Green
Start-Sleep -Seconds 2
