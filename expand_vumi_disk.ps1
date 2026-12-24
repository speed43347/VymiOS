param(
    [string]$VhdxPath = "T:\VumiOS\vumi_disk.vhdx",
    [int]$NewSizeGB = 0
)

$ErrorActionPreference = "Stop"

$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator
)
if (-not $isAdmin) {
    $argList = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -VhdxPath `"$VhdxPath`""
    if ($NewSizeGB -gt 0) { $argList += " -NewSizeGB $NewSizeGB" }
    Start-Process powershell -Verb RunAs -ArgumentList $argList
    exit
}

if (-not (Test-Path $VhdxPath)) {
    Write-Host "Файл диска не найден: $VhdxPath" -ForegroundColor Red
    Read-Host "Нажми Enter для выхода"
    exit 1
}

if ($NewSizeGB -le 0) {
    $inputStr = Read-Host "Введите новый размер диска Vumi OS (V:) в ГБ [Enter = 64 ГБ]"
    if ([string]::IsNullOrWhiteSpace($inputStr)) {
        $NewSizeGB = 64
    } else {
        $NewSizeGB = [int]$inputStr
    }
}

if ($NewSizeGB -lt 16 -or $NewSizeGB -gt 240) {
    Write-Host "Укажите размер от 16 до 240 ГБ (на диске T: свободно 267 ГБ)." -ForegroundColor Yellow
    Read-Host "Нажми Enter для выхода"
    exit 1
}

$sizeMB = $NewSizeGB * 1024
Write-Host "`nУвеличение $VhdxPath до $NewSizeGB ГБ ($sizeMB МБ)..." -ForegroundColor Cyan

# Step 1: Detach cleanly before expanding
$detachScript = "select vdisk file=`"$VhdxPath`"`r`ndetach vdisk`r`nexit`r`n"
$tmp = Join-Path $env:TEMP "vumi_expand.txt"
[System.IO.File]::WriteAllText($tmp, $detachScript, [System.Text.Encoding]::ASCII)
diskpart /s $tmp 2>$null | Out-Null

# Step 2: Expand VHDX, re-attach, and extend NTFS partition (data preserved!)
$expandScript = @"
select vdisk file="$VhdxPath"
expand vdisk maximum=$sizeMB
attach vdisk
select partition 2
extend
assign letter=V
exit
"@
[System.IO.File]::WriteAllText($tmp, $expandScript, [System.Text.Encoding]::ASCII)
diskpart /s $tmp
Remove-Item $tmp -Force -ErrorAction SilentlyContinue

Start-Sleep -Seconds 2
$drive = Get-PSDrive -Name V -ErrorAction SilentlyContinue
if ($drive) {
    $free = [math]::Round($drive.Free / 1GB, 1)
    $total = [math]::Round(($drive.Free + $drive.Used) / 1GB, 1)
    Write-Host "`nГотово! Теперь Vumi OS (V:) — $free ГБ свободно из $total ГБ." -ForegroundColor Green
} else {
    Write-Host "`nДиск увеличен. Если буква V: не появилась, запусти Подключить_диск_и_автозапуск.bat." -ForegroundColor Yellow
}
Read-Host "Нажми Enter для выхода"
