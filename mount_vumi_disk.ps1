$ErrorActionPreference = "Stop"

$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator
)
if (-not $isAdmin) {
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit
}

$vhdx = "T:\VumiOS\vumi_disk.vhdx"
if (-not (Test-Path $vhdx)) {
    Write-Host "Файл диска не найден: $vhdx" -ForegroundColor Red
    Read-Host "Нажми Enter для выхода"
    exit 1
}

# Mount right now
Write-Host "Подключение диска Vumi OS ($vhdx)..." -ForegroundColor Cyan
Mount-DiskImage -ImagePath $vhdx -ErrorAction SilentlyContinue | Out-Null

# Wait briefly and verify letter V:
Start-Sleep -Seconds 2
if (-not (Test-Path "V:\")) {
    $dp = "select vdisk file=`"$vhdx`"`r`nattach vdisk`r`nselect partition 2`r`nassign letter=V`r`nexit`r`n"
    $tmp = Join-Path $env:TEMP "vumi_attach.txt"
    [System.IO.File]::WriteAllText($tmp, $dp, [System.Text.Encoding]::ASCII)
    diskpart /s $tmp | Out-Null
    Remove-Item $tmp -Force -ErrorAction SilentlyContinue
}

# Register automatic mount on every Windows startup (as SYSTEM)
$taskName = "VumiOS_AutoMount"
$action = New-ScheduledTaskAction -Execute "powershell.exe" -Argument "-NoProfile -WindowStyle Hidden -Command `"Mount-DiskImage -ImagePath '$vhdx'`""
$trigger = New-ScheduledTaskTrigger -AtStartup
$principal = New-ScheduledTaskPrincipal -UserId "SYSTEM" -LogonType ServiceAccount -RunLevel Highest
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable

Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Force | Out-Null

Write-Host "`nГотово!" -ForegroundColor Green
Write-Host "  • Диск V: подключён: $(Test-Path 'V:\')"
Write-Host "  • Задача автозапуска '$taskName' создана (будет подключаться при каждом запуске ПК)."
Read-Host "Нажми Enter для выхода"
