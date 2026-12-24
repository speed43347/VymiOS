use std::process::{Command, Stdio};

#[derive(Clone, Debug)]
pub struct LangSpec {
    pub id: &'static str,
    pub slash: &'static str,
    pub label: &'static str,
    pub ext: &'static str,
    pub check_bins: &'static [&'static str],
    pub winget_id: Option<&'static str>,
    pub desc: &'static str,
}

pub const LANGUAGES: &[LangSpec] = &[
    LangSpec {
        id: "python",
        slash: "/python",
        label: "Python",
        ext: "py",
        check_bins: &["py", "python"],
        winget_id: Some("Python.Python.3.13"),
        desc: "Скрипты, ИИ, автоматизация",
    },
    LangSpec {
        id: "node",
        slash: "/node",
        label: "Node.js / JS",
        ext: "js",
        check_bins: &["node"],
        winget_id: Some("OpenJS.NodeJS.LTS"),
        desc: "JavaScript рантайм (алиас: /js)",
    },
    LangSpec {
        id: "rust",
        slash: "/rust",
        label: "Rust",
        ext: "rs",
        check_bins: &["rustc"],
        winget_id: Some("Rustlang.Rustup"),
        desc: "Системное программирование",
    },
    LangSpec {
        id: "go",
        slash: "/go",
        label: "Go",
        ext: "go",
        check_bins: &["go"],
        winget_id: Some("GoLang.Go"),
        desc: "Быстрые сервисы и CLI",
    },
    LangSpec {
        id: "java",
        slash: "/java",
        label: "Java",
        ext: "java",
        check_bins: &["java"],
        winget_id: Some("EclipseAdoptium.Temurin.21.JDK"),
        desc: "JDK / JVM",
    },
    LangSpec {
        id: "php",
        slash: "/php",
        label: "PHP",
        ext: "php",
        check_bins: &["php"],
        winget_id: Some("PHP.PHP.8.3"),
        desc: "Веб-скрипты и CLI",
    },
    LangSpec {
        id: "c",
        slash: "/c",
        label: "C (GCC)",
        ext: "c",
        check_bins: &["gcc"],
        winget_id: Some("BrechtSanders.WinLibs.POSIX.UCRT"),
        desc: "Низкоуровневая разработка",
    },
    LangSpec {
        id: "cpp",
        slash: "/cpp",
        label: "C++ (G++)",
        ext: "cpp",
        check_bins: &["g++"],
        winget_id: Some("BrechtSanders.WinLibs.POSIX.UCRT"),
        desc: "Игры, движки, производительность",
    },
    LangSpec {
        id: "ruby",
        slash: "/ruby",
        label: "Ruby",
        ext: "rb",
        check_bins: &["ruby"],
        winget_id: Some("RubyInstallerTeam.Ruby.3.3"),
        desc: "Скрипты и автоматизация",
    },
    LangSpec {
        id: "lua",
        slash: "/lua",
        label: "Lua",
        ext: "lua",
        check_bins: &["lua"],
        winget_id: Some("DEVCOM.Lua"),
        desc: "Лёгкий встраиваемый язык",
    },
];

pub fn command_exists(name: &str) -> bool {
    Command::new("where")
        .arg(name)
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
}

pub fn portable_candidates(lang: &LangSpec) -> &'static [&'static str] {
    match lang.id {
        "python" => &[r"V:\toolchains\python\python.exe"],
        "node" => &[r"V:\toolchains\node\node.exe"],
        "rust" => &[r"V:\toolchains\rust\cargo\bin\rustc.exe", r"V:\toolchains\rust\bin\rustc.exe"],
        "go" => &[r"V:\toolchains\go\bin\go.exe"],
        "java" => &[r"V:\toolchains\java\bin\java.exe"],
        "php" => &[r"V:\toolchains\php\php.exe"],
        "c" => &[r"V:\toolchains\mingw\bin\gcc.exe"],
        "cpp" => &[r"V:\toolchains\mingw\bin\g++.exe"],
        "ruby" => &[r"V:\toolchains\ruby\bin\ruby.exe"],
        "lua" => &[r"V:\toolchains\lua\lua.exe"],
        _ => &[],
    }
}

pub fn find_binary_string(lang: &LangSpec) -> Option<(String, bool)> {
    // 1. Always prefer portable runtime on V:\toolchains\
    for &p in portable_candidates(lang) {
        if std::path::Path::new(p).exists() {
            return Some((p.to_string(), true));
        }
    }
    // 2. Fallback to system PATH
    find_binary(lang).map(|b| (b.to_string(), false))
}

pub fn find_binary(lang: &LangSpec) -> Option<&'static str> {
    for &bin in lang.check_bins {
        if command_exists(bin) {
            // Avoid broken Windows Store python alias
            if bin == "python" {
                let ok = Command::new("python")
                    .args(["-c", "print(1)"])
                    .stdout(Stdio::null())
                    .stderr(Stdio::null())
                    .status()
                    .map(|s| s.success())
                    .unwrap_or(false);
                if !ok {
                    continue;
                }
            }
            return Some(bin);
        }
    }
    None
}

pub fn find_lang(id_or_alias: &str) -> Option<&'static LangSpec> {
    let key = id_or_alias.trim().trim_start_matches('/').to_lowercase();
    let normalized = match key.as_str() {
        "js" | "javascript" | "nodejs" => "node",
        "py" => "python",
        "rs" => "rust",
        "c++" => "cpp",
        "rb" => "ruby",
        other => other,
    };
    LANGUAGES.iter().find(|l| l.id == normalized)
}

pub fn find_lang_by_ext(ext: &str) -> Option<&'static LangSpec> {
    let e = ext.to_lowercase();
    LANGUAGES.iter().find(|l| l.ext == e)
}

pub fn version_of(lang: &LangSpec) -> Option<(String, bool)> {
    let (bin, on_v) = find_binary_string(lang)?;
    let arg = match lang.id {
        "go" => "version",
        "java" => "-version",
        "php" | "ruby" => "-v",
        "lua" => "-v",
        _ => "--version",
    };
    let out = Command::new(&bin).arg(arg).output().ok()?;
    let text = if !out.stdout.is_empty() {
        String::from_utf8_lossy(&out.stdout).to_string()
    } else {
        String::from_utf8_lossy(&out.stderr).to_string()
    };
    text.lines().next().map(|l| (l.trim().to_string(), on_v))
}

pub fn install_via_winget(lang: &LangSpec) -> Result<(), String> {
    let Some(pkg) = lang.winget_id else {
        return Err("Для этого языка нет автоматического пакета winget.".to_string());
    };
    if !command_exists("winget") {
        return Err("winget не найден в Windows.".to_string());
    }
    let status = Command::new("winget")
        .args([
            "install",
            "--id",
            pkg,
            "-e",
            "--accept-package-agreements",
            "--accept-source-agreements",
        ])
        .status()
        .map_err(|e| format!("Не удалось запустить winget: {}", e))?;
    if status.success() {
        Ok(())
    } else {
        Err(format!("winget завершился с кодом {:?}", status.code()))
    }
}
