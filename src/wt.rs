use std::env;
use std::fs;
use std::path::{Path, PathBuf};

const PROFILE_GUID: &str = "{8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}";

pub fn find_settings_path() -> Option<PathBuf> {
    let local_app = env::var_os("LOCALAPPDATA")?;
    let base = PathBuf::from(local_app);
    let candidates = [
        base.join(r"Packages\Microsoft.WindowsTerminal_8wekyb3d8bbwe\LocalState\settings.json"),
        base.join(r"Microsoft\Windows Terminal\settings.json"),
    ];
    candidates.into_iter().find(|p| p.exists())
}

pub fn install_wt_profile(exe_path: &Path, start_dir: &Path) -> Result<String, String> {
    let settings_path = find_settings_path().ok_or_else(|| {
        "Файл settings.json Windows Terminal не найден. Убедитесь, что Windows Terminal установлен."
            .to_string()
    })?;

    let content = fs::read_to_string(&settings_path)
        .map_err(|e| format!("Не удалось прочитать settings.json: {}", e))?;

    if content.contains(PROFILE_GUID) || content.contains("\"name\": \"Vymi OS\"") {
        return Ok(format!(
            "Профиль «Vymi OS» уже добавлен в меню «+» Windows Terminal ({}).",
            settings_path.display()
        ));
    }

    // Make a safety backup first
    let backup = settings_path.with_extension("json.vumi.bak");
    let _ = fs::write(&backup, &content);

    let exe_escaped = exe_path.to_string_lossy().replace('\\', "\\\\");
    let effective_dir = if Path::new(r"V:\").exists() {
        Path::new(r"V:\")
    } else {
        start_dir
    };
    let dir_escaped = effective_dir.to_string_lossy().replace('\\', "\\\\");

    // Look for assets/vumios_icon.png next to project root (parent of vumi_space/projects)
    let icon_line = start_dir
        .parent()
        .and_then(|p| p.parent())
        .map(|base| base.join("assets").join("vumios_icon.png"))
        .filter(|p| p.exists())
        .map(|p| {
            format!(
                ",\n                \"icon\": \"{}\"",
                p.to_string_lossy().replace('\\', "\\\\")
            )
        })
        .unwrap_or_default();

    let profile_entry = format!(
        r#"            {{
                "guid": "{guid}",
                "name": "Vymi OS",
                "commandline": "\"{exe}\"",
                "startingDirectory": "{dir}",
                "hidden": false,
                "useAcrylic": true,
                "acrylicOpacity": 0.9{icon}
            }},
"#,
        guid = PROFILE_GUID,
        exe = exe_escaped,
        dir = dir_escaped,
        icon = icon_line
    );

    // Find `"list": [` inside `"profiles"` and insert right after `[`
    let profiles_pos = content
        .find("\"profiles\"")
        .ok_or_else(|| "В settings.json не найдена секция \"profiles\".".to_string())?;
    let list_rel = content[profiles_pos..]
        .find("\"list\"")
        .ok_or_else(|| "В settings.json не найдена секция profiles.list.".to_string())?;
    let after_list = profiles_pos + list_rel;
    let bracket_rel = content[after_list..]
        .find('[')
        .ok_or_else(|| "В settings.json не найдена открывающая '[' у profiles.list.".to_string())?;
    let insert_at = after_list + bracket_rel + 1;

    let mut updated = String::with_capacity(content.len() + profile_entry.len() + 2);
    updated.push_str(&content[..insert_at]);
    updated.push('\n');
    updated.push_str(&profile_entry);
    updated.push_str(&content[insert_at..]);

    fs::write(&settings_path, updated)
        .map_err(|e| format!("Не удалось записать settings.json: {}", e))?;

    Ok(format!(
        "Готово! Профиль «Vymi OS» добавлен в Windows Terminal (+). Резервная копия: {}",
        backup.display()
    ))
}
