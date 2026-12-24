use std::env;
use std::path::PathBuf;
use std::process::Command;

pub const CURRENT_VERSION: &str = env!("CARGO_PKG_VERSION");
pub const REPO: &str = "speed43347/VymiOS";
pub const MANIFEST_URL: &str =
    "https://github.com/speed43347/VymiOS/releases/latest/download/YumiUpdate.json";

fn detect_install_dir() -> PathBuf {
    let exe_dir = env::current_exe()
        .ok()
        .and_then(|p| p.parent().map(|d| d.to_path_buf()))
        .unwrap_or_else(|| env::current_dir().unwrap_or_else(|_| PathBuf::from(".")));
    if exe_dir.ends_with("release") || exe_dir.ends_with("debug") {
        if let Some(p) = exe_dir.parent().and_then(|d| d.parent()) {
            return p.to_path_buf();
        }
    }
    exe_dir
}

pub fn check_for_updates() {
    let install_dir = detect_install_dir();
    println!("\n  Текущая версия: v{}", CURRENT_VERSION);
    println!("  Загрузка манифеста YumiUpdate.json ...");

    let ps = format!(
        r#"$ErrorActionPreference='Stop';
$m = Invoke-RestMethod -Uri '{url}' -Headers @{{'User-Agent'='VymiOS'}};
$ver = ($m.version -replace '^v','');
if ($ver -eq '{cur}') {{
  Write-Output "UP_TO_DATE:$ver";
  exit 0;
}}
Write-Output "NEW:$ver|$($m.notes)";
$dir = '{dir}';
foreach ($f in $m.files) {{
  $dest = Join-Path $dir $f.dest;
  $parent = Split-Path -Parent $dest;
  if (-not (Test-Path $parent)) {{ New-Item -ItemType Directory -Force -Path $parent | Out-Null }}
  $tmp = Join-Path $env:TEMP ("yumi_upd_" + $f.name);
  Invoke-WebRequest -Uri $f.url -OutFile $tmp -Headers @{{'User-Agent'='VymiOS'}};
  try {{
    Copy-Item -Path $tmp -Destination $dest -Force -ErrorAction Stop;
    Write-Output "UPDATED:$($f.dest)";
  }} catch {{
    $bat = Join-Path $env:TEMP 'yumi_swap.cmd';
    $swap = "@echo off`r`ntimeout /t 2 /nobreak >nul`r`ncopy /y `"$tmp`" `"$dest`" >nul`r`ndel /q `"$tmp`"`r`n";
    [System.IO.File]::WriteAllText($bat, $swap, [System.Text.Encoding]::ASCII);
    Start-Process cmd.exe -ArgumentList "/c `"$bat`"" -WindowStyle Hidden;
    Write-Output "QUEUED:$($f.dest)";
  }}
}}"#,
        url = MANIFEST_URL,
        cur = CURRENT_VERSION,
        dir = install_dir.to_string_lossy().replace('\'', "''")
    );

    let out = Command::new("powershell")
        .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", &ps])
        .output();

    let Ok(o) = out else {
        println!("  ✗ Не удалось запустить проверку YumiUpdate.json.\n");
        return;
    };

    if !o.status.success() {
        let err = String::from_utf8_lossy(&o.stderr);
        println!("  ℹ Не удалось получить YumiUpdate.json: {}\n", err.lines().next().unwrap_or("нет сети"));
        return;
    }

    let text = String::from_utf8_lossy(&o.stdout);
    for line in text.lines() {
        if let Some(v) = line.strip_prefix("UP_TO_DATE:") {
            println!("  ✓ У вас установлена последняя версия (v{}).\n", v.trim());
        } else if let Some(rest) = line.strip_prefix("NEW:") {
            let (v, notes) = rest.split_once('|').unwrap_or((rest, ""));
            println!("  → Найдено обновление: v{} ({})", v.trim(), notes.trim());
        } else if let Some(p) = line.strip_prefix("UPDATED:") {
            println!("  ✓ Обновлён файл: {}", p.trim());
        } else if let Some(p) = line.strip_prefix("QUEUED:") {
            println!("  ↻ Файл занят, обновится после выхода: {}", p.trim());
        }
    }
    println!();
}
