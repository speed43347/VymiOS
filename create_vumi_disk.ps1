param(
    [string]$VhdxPath = "T:\VumiOS\vumi_disk.vhdx",
    [int]$SizeMB = 16384,
    [string]$DriveLetter = "V"
)

$ErrorActionPreference = "Stop"

# Ensure running as Administrator
$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator
)
if (-not $isAdmin) {
    Write-Host "Запуск от имени администратора..." -ForegroundColor Yellow
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -VhdxPath `"$VhdxPath`" -SizeMB $SizeMB -DriveLetter $DriveLetter"
    exit
}

Write-Host "=== Создание реального виртуального диска Vumi OS (.VHDX) ===" -ForegroundColor Cyan
Write-Host "Файл диска: $VhdxPath"
Write-Host "Макс. размер: $([math]::Round($SizeMB / 1024, 1)) ГБ (динамический — растёт по мере заполнения)"
Write-Host "Буква диска: ${DriveLetter}:"

# Unmount old subst V: if present
subst "${DriveLetter}:" /D 2>$null | Out-Null

# Ensure parent folder exists
$parent = Split-Path -Parent $VhdxPath
New-Item -ItemType Directory -Force -Path $parent | Out-Null

if (-not (Test-Path $VhdxPath)) {
    $dpScript = @"
create vdisk file="$VhdxPath" maximum=$SizeMB type=expandable
select vdisk file="$VhdxPath"
attach vdisk
convert gpt
create partition primary
format fs=ntfs label="Vumi OS" quick
assign letter=$DriveLetter
exit
"@
} else {
    Write-Host "Файл диска уже существует — просто подключаю..." -ForegroundColor Green
    $dpScript = @"
select vdisk file="$VhdxPath"
attach vdisk
select partition 2
assign letter=$DriveLetter
exit
"@
}

$tmpDp = Join-Path $env:TEMP "vumi_diskpart.txt"
[System.IO.File]::WriteAllText($tmpDp, $dpScript, [System.Text.Encoding]::ASCII)
diskpart /s $tmpDp
Remove-Item $tmpDp -Force -ErrorAction SilentlyContinue

Start-Sleep -Seconds 2

$src = "D:\Остальное\VumiOS\vumi_space"
$dst = "${DriveLetter}:\"
if ((Test-Path $dst) -and (Test-Path $src)) {
    Write-Host "Копирование файлов Vumi OS на диск ${DriveLetter}:\ ..." -ForegroundColor Cyan
    robocopy $src $dst /E /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null
    attrib +h "${DriveLetter}:\autorun.inf" 2>$null
    attrib +h "${DriveLetter}:\vumios_icon.ico" 2>$null
}

# Re-apply icon & label in Explorer
$reg = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\DriveIcons\$DriveLetter"
New-Item -Path "$reg\DefaultIcon" -Force | Out-Null
New-Item -Path "$reg\DefaultLabel" -Force | Out-Null
Set-ItemProperty -Path "$reg\DefaultIcon" -Name "(Default)" -Value "D:\Остальное\VumiOS\assets\vumios_icon.ico"
Set-ItemProperty -Path "$reg\DefaultLabel" -Name "(Default)" -Value "Vumi OS"
ie4uinit.exe -show

Write-Host "`nГотово! Открой 'Этот компьютер' — теперь у Vumi OS (V:) свой отдельный объём в ГБ!" -ForegroundColor Green
Read-Host "Нажми Enter для выхода"
