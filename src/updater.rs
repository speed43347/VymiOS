use std::process::Command;

pub const CURRENT_VERSION: &str = env!("CARGO_PKG_VERSION");
pub const REPO: &str = "speed43347/VymiOS";

pub fn check_for_updates() {
    println!("\n  Текущая версия: v{}", CURRENT_VERSION);
    println!("  Проверка обновлений в github.com/{} ...", REPO);

    let ps = format!(
        r#"$ErrorActionPreference='Stop';
$rel = Invoke-RestMethod -Uri 'https://api.github.com/repos/{repo}/releases/latest' -Headers @{{'User-Agent'='VymiOS'}};
$tag = ($rel.tag_name -replace '^v','');
Write-Output "LATEST:$tag";
$asset = $rel.assets | Where-Object {{ $_.name -eq 'VymiSetup.exe' -or $_.name -eq 'VymiOS.exe' }} | Select-Object -First 1;
if ($asset) {{ Write-Output "ASSET:$($asset.name)|$($asset.browser_download_url)" }}"#,
        repo = REPO
    );

    let out = Command::new("powershell")
        .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", &ps])
        .output();

    let Ok(o) = out else {
        println!("  ✗ Не удалось запустить проверку обновлений.\n");
        return;
    };

    if !o.status.success() {
        println!("  ℹ Релизы в github.com/{} пока не опубликованы или нет сети.\n", REPO);
        return;
    }

    let text = String::from_utf8_lossy(&o.stdout);
    let mut latest = String::new();
    let mut asset_name = String::new();
    let mut asset_url = String::new();

    for line in text.lines() {
        if let Some(t) = line.strip_prefix("LATEST:") {
            latest = t.trim().to_string();
        } else if let Some(a) = line.strip_prefix("ASSET:") {
            if let Some((n, u)) = a.split_once('|') {
                asset_name = n.trim().to_string();
                asset_url = u.trim().to_string();
            }
        }
    }

    if latest.is_empty() {
        println!("  ℹ Не найдено опубликованных релизов.\n");
        return;
    }

    if latest == CURRENT_VERSION {
        println!("  ✓ У вас установлена последняя версия (v{}).\n", CURRENT_VERSION);
        return;
    }

    println!("  → Доступна новая версия: v{} (у вас v{})", latest, CURRENT_VERSION);
    if !asset_url.is_empty() {
        let dl_ps = format!(
            r#"$out = Join-Path $env:TEMP '{name}'; Invoke-WebRequest -Uri '{url}' -OutFile $out -Headers @{{'User-Agent'='VymiOS'}}; Write-Output $out"#,
            name = asset_name,
            url = asset_url
        );
        println!("  → Скачивание {} ...", asset_name);
        match Command::new("powershell")
            .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", &dl_ps])
            .output()
        {
            Ok(d) if d.status.success() => {
                let path = String::from_utf8_lossy(&d.stdout).trim().to_string();
                println!("  ✓ Скачано: {}\n", path);
            }
            _ => println!("  ✗ Ошибка скачивания. Ссылка: {}\n", asset_url),
        }
    } else {
        println!("  → Страница релиза: https://github.com/{}/releases/latest\n", REPO);
    }
}
