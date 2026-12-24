mod donut_v;
mod jarvis;
mod langs;
mod theme;
mod updater;
mod wt;

use langs::{find_binary, find_lang, find_lang_by_ext, install_via_winget, version_of, LangSpec, LANGUAGES};
use std::env;
use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::thread;
use std::time::Duration;
use theme::{ACCENT, ACCENT2, BOLD, DIM, ERR, LOGO, MUTED, OK, RESET, WARN, WHITE};

#[cfg(windows)]
extern "system" {
    fn SetConsoleOutputCP(w_code_page_id: u32) -> i32;
    fn SetConsoleCP(w_code_page_id: u32) -> i32;
    fn GetStdHandle(n_std_handle: u32) -> isize;
    fn GetConsoleMode(h_console_handle: isize, lp_mode: *mut u32) -> i32;
    fn SetConsoleMode(h_console_handle: isize, dw_mode: u32) -> i32;
}

#[cfg(windows)]
fn enable_ansi_and_utf8() {
    unsafe {
        SetConsoleOutputCP(65001);
        SetConsoleCP(65001);
        let h_out = GetStdHandle((-11i32) as u32); // STD_OUTPUT_HANDLE
        if h_out != 0 && h_out != -1 {
            let mut mode: u32 = 0;
            if GetConsoleMode(h_out, &mut mode) != 0 {
                SetConsoleMode(h_out, mode | 0x0004); // ENABLE_VIRTUAL_TERMINAL_PROCESSING
            }
        }
    }
}

#[cfg(not(windows))]
fn enable_ansi_and_utf8() {}

struct VumiSpace {
    root: PathBuf,
    home: PathBuf,
    projects: PathBuf,
    apps: PathBuf,
    appdata: PathBuf,
    tmp: PathBuf,
    config_file: PathBuf,
    drive_letter: &'static str,
    enabled_langs: Vec<String>,
}

impl VumiSpace {
    fn init() -> Self {
        let exe_dir = env::current_exe()
            .ok()
            .and_then(|p| p.parent().map(|d| d.to_path_buf()))
            .unwrap_or_else(|| env::current_dir().unwrap_or_else(|_| PathBuf::from(".")));

        let base_dir = if exe_dir.ends_with("release") || exe_dir.ends_with("debug") {
            exe_dir
                .parent()
                .and_then(|p| p.parent())
                .map(|p| p.to_path_buf())
                .unwrap_or(exe_dir)
        } else {
            exe_dir
        };

        let root = base_dir.join("vumi_space");
        let home = root.join("home");
        let projects = root.join("projects");
        let apps = root.join("apps");
        let appdata = root.join("appdata");
        let tmp = root.join("tmp");
        let config_file = root.join("vumi.conf");

        let _ = fs::create_dir_all(&home);
        let _ = fs::create_dir_all(&projects);
        let _ = fs::create_dir_all(&apps);
        let _ = fs::create_dir_all(&appdata);
        let _ = fs::create_dir_all(&tmp);

        let enabled_langs = fs::read_to_string(&config_file)
            .map(|c| {
                c.lines()
                    .map(|l| l.trim().to_string())
                    .filter(|l| !l.is_empty() && !l.starts_with('#'))
                    .collect()
            })
            .unwrap_or_default();

        Self {
            root,
            home,
            projects,
            apps,
            appdata,
            tmp,
            config_file,
            drive_letter: "V:",
            enabled_langs,
        }
    }

    fn mount_drive(&self) -> bool {
        let drive_root = format!("{}\\", self.drive_letter);
        if Path::new(&drive_root).exists() {
            return true;
        }
        let status = Command::new("subst")
            .arg(self.drive_letter)
            .arg(&self.root)
            .status();
        matches!(status, Ok(s) if s.success()) && Path::new(&drive_root).exists()
    }

    fn unmount_drive(&self) -> bool {
        let status = Command::new("subst")
            .args([self.drive_letter, "/D"])
            .status();
        matches!(status, Ok(s) if s.success())
    }

    fn drive_mounted(&self) -> bool {
        Path::new(&format!("{}\\", self.drive_letter)).exists()
    }

    fn effective_projects(&self) -> PathBuf {
        if self.drive_mounted() {
            PathBuf::from(format!("{}\\projects", self.drive_letter))
        } else {
            self.projects.clone()
        }
    }

    fn is_first_run(&self) -> bool {
        !self.config_file.exists()
    }

    fn save_config(&self) {
        let mut body = String::from("# Vymi OS — подключённые языки\n");
        for id in &self.enabled_langs {
            body.push_str(id);
            body.push('\n');
        }
        let _ = fs::write(&self.config_file, body);
    }

    fn seed_starters(&self) {
        let samples = [
            ("hello.py", "print('Привет из Vymi OS (Python)!')\n"),
            ("hello.js", "console.log('Привет из Vymi OS (Node.js)!');\n"),
            ("hello.rs", "fn main() {\n    println!(\"Привет из Vymi OS (Rust)!\");\n}\n"),
            ("hello.go", "package main\nimport \"fmt\"\nfunc main() { fmt.Println(\"Привет из Vymi OS (Go)!\") }\n"),
        ];
        let empty = fs::read_dir(&self.projects)
            .map(|mut d| d.next().is_none())
            .unwrap_or(true);
        if empty {
            for (name, code) in samples {
                let _ = fs::write(self.projects.join(name), code);
            }
        }
        let demo_app = self.apps.join("demo_app.cmd");
        if !demo_app.exists() {
            let _ = fs::write(
                demo_app,
                "@echo off\r\nchcp 65001 >nul\r\necho [Vymi OS] Приложение запущено в закрытом пространстве!\r\necho HOME=%USERPROFILE%\r\necho APPDATA=%APPDATA%\r\necho TEMP=%TEMP%\r\n",
            );
        }
    }

    fn apply_env(&self, cmd: &mut Command, cwd: &Path) {
        let use_drive = self.drive_mounted();
        let (home_p, appdata_p, tmp_p, root_p, work_p) = if use_drive {
            (
                PathBuf::from(format!("{}\\home", self.drive_letter)),
                PathBuf::from(format!("{}\\appdata", self.drive_letter)),
                PathBuf::from(format!("{}\\tmp", self.drive_letter)),
                PathBuf::from(format!("{}\\", self.drive_letter)),
                PathBuf::from(format!("{}\\projects", self.drive_letter)),
            )
        } else {
            (
                self.home.clone(),
                self.appdata.clone(),
                self.tmp.clone(),
                self.root.clone(),
                cwd.to_path_buf(),
            )
        };
        let _ = cwd;
        cmd.current_dir(work_p);
        cmd.env("HOME", &home_p);
        cmd.env("USERPROFILE", &home_p);
        cmd.env("APPDATA", &appdata_p);
        cmd.env("LOCALAPPDATA", &appdata_p);
        cmd.env("TEMP", &tmp_p);
        cmd.env("TMP", &tmp_p);
        cmd.env("TMPDIR", &tmp_p);
        cmd.env("VUMI_OS", "1");
        cmd.env("VUMI_ISOLATED", "1");
        cmd.env("VUMI_DRIVE", if use_drive { self.drive_letter } else { "" });
        cmd.env("VUMI_ROOT", &root_p);
        // Prepend V:\toolchains\* to PATH so portable languages on V:\ always win over C:\
        if use_drive {
            let v_bins = [
                r"V:\toolchains\python",
                r"V:\toolchains\python\Scripts",
                r"V:\toolchains\node",
                r"V:\toolchains\go\bin",
                r"V:\toolchains\rust\cargo\bin",
                r"V:\toolchains\mingw\bin",
                r"V:\toolchains\java\bin",
                r"V:\toolchains\php",
                r"V:\toolchains\ruby\bin",
                r"V:\toolchains\lua",
            ];
            let mut prefix = String::new();
            for d in v_bins {
                if Path::new(d).exists() {
                    prefix.push_str(d);
                    prefix.push(';');
                }
            }
            if !prefix.is_empty() {
                let sys_path = env::var("PATH").unwrap_or_default();
                cmd.env("PATH", format!("{}{}", prefix, sys_path));
            }
            cmd.env("RUSTUP_HOME", r"V:\toolchains\rust\rustup");
            cmd.env("CARGO_HOME", r"V:\toolchains\rust\cargo");
            cmd.env("GOPATH", r"V:\toolchains\go\gopath");
        }
    }
}

fn read_line() -> String {
    let mut s = String::new();
    let _ = io::stdin().read_line(&mut s);
    s.trim().to_string()
}

fn animate_boot(fast: bool) {
    theme::clear_screen();
    print!("\x1b[?25l");
    let _ = io::stdout().flush();

    let bar_w = 34usize;
    let stages = [
        "Запуск ядра оболочки...",
        "Подключение vumi_space...",
        "Проверка языков...",
        "Загрузка Vymi OS...",
        "Готово",
    ];

    // Phase 1: bottom-to-top liquid fill inside the V/ icon itself
    let steps = 36usize;
    let delay_fill = if fast { 4 } else { 26 };
    for i in 0..=steps {
        let t = i as f32 / steps as f32;
        // Smooth ease-in-out
        let eased = t * t * (3.0 - 2.0 * t);
        print!("{}", theme::render_fill_frame(eased, None));

        let pct = (eased * 100.0).round() as usize;
        let filled = (eased * bar_w as f32).round() as usize;
        let stage_idx = ((i * stages.len()) / (steps + 1)).min(stages.len() - 1);
        let line = format!(
            "{WHITE}{}{MUTED}{}{RESET}",
            "━".repeat(filled),
            "─".repeat(bar_w.saturating_sub(filled))
        );
        print!(
            "\n  {line}\n  {BOLD}{WHITE}{pct:3}%{RESET}  {DIM}{}{RESET}\x1b[K",
            stages[stage_idx]
        );
        let _ = io::stdout().flush();
        thread::sleep(Duration::from_millis(delay_fill));
    }

    // Phase 2: crisp diagonal shimmer glint across the completed V/ icon
    let delay_sweep = if fast { 3 } else { 18 };
    for sw in -4..=46 {
        print!("{}", theme::render_fill_frame(1.0, Some(sw)));
        let line = format!("{WHITE}{}{RESET}", "━".repeat(bar_w));
        print!(
            "\n  {line}\n  {BOLD}{WHITE}100%{RESET}  {DIM}Готово{RESET}\x1b[K"
        );
        let _ = io::stdout().flush();
        thread::sleep(Duration::from_millis(delay_sweep));
    }

    print!("\x1b[?25h\n\n");
    let _ = io::stdout().flush();
}

fn first_run_wizard(space: &mut VumiSpace) {
    println!(
        "{ACCENT2}╭{}╮{RESET}",
        theme::box_line(60)
    );
    println!(
        "{ACCENT2}│{RESET}  {BOLD}{WHITE}Добро пожаловать в первую настройку Vymi OS!{RESET}              {ACCENT2}│{RESET}"
    );
    println!(
        "{ACCENT2}│{RESET}  {MUTED}Выберите языки для вашего закрытого пространства.{RESET}         {ACCENT2}│{RESET}"
    );
    println!(
        "{ACCENT2}╰{}╯{RESET}\n",
        theme::box_line(60)
    );

    let mut selected: Vec<bool> = LANGUAGES.iter().map(|l| find_binary(l).is_some()).collect();

    loop {
        for (i, lang) in LANGUAGES.iter().enumerate() {
            let mark = if selected[i] {
                format!("{OK}[x]{RESET}")
            } else {
                format!("{MUTED}[ ]{RESET}")
            };
            let status = if find_binary(lang).is_some() {
                format!("{OK}установлен{RESET}")
            } else {
                format!("{WARN}скачать через winget{RESET}")
            };
            println!(
                "  {WHITE}{:2}.{RESET} {} {BOLD}{:<14}{RESET} {ACCENT}{:<9}{RESET} ({}) {DIM}— {}{RESET}",
                i + 1,
                mark,
                lang.label,
                lang.slash,
                status,
                lang.desc
            );
        }
        println!(
            "\n  {MUTED}Введите номер (1-{}) для переключения, 'all' — все, или Enter — готово:{RESET}",
            LANGUAGES.len()
        );
        print!("  {ACCENT}выбор ❯{RESET} ");
        let _ = io::stdout().flush();
        let input = read_line().to_lowercase();
        if input.is_empty() {
            break;
        }
        if input == "all" {
            for s in &mut selected {
                *s = true;
            }
            println!();
            continue;
        }
        if let Ok(n) = input.parse::<usize>() {
            if n >= 1 && n <= LANGUAGES.len() {
                selected[n - 1] = !selected[n - 1];
            }
        }
        println!();
    }

    space.enabled_langs.clear();
    for (i, lang) in LANGUAGES.iter().enumerate() {
        if !selected[i] {
            continue;
        }
        space.enabled_langs.push(lang.id.to_string());
        if find_binary(lang).is_none() {
            println!(
                "\n  {WARN}→{RESET} Установка {BOLD}{}{RESET} через winget...",
                lang.label
            );
            match install_via_winget(lang) {
                Ok(()) => println!("  {OK}✓{} установлен!", lang.label),
                Err(e) => println!("  {ERR}✗ Пропущено ({}): {}{RESET}", lang.label, e),
            }
        }
    }

    space.save_config();
    space.seed_starters();
    let _ = space.mount_drive();

    println!(
        "\n  {OK}✓ Закрытое пространство создано:{RESET} {}",
        space.root.display()
    );

    print!("\n  Добавить профиль «Vymi OS» в меню «+» Windows Terminal? [Y/n]: ");
    let _ = io::stdout().flush();
    let ans = read_line().to_lowercase();
    if ans.is_empty() || ans == "y" || ans == "yes" || ans == "д" || ans == "да" {
        if let Ok(exe) = env::current_exe() {
            match wt::install_wt_profile(&exe, &space.projects) {
                Ok(msg) => println!("  {OK}✓ {msg}{RESET}"),
                Err(e) => println!("  {ERR}✗ {e}{RESET}"),
            }
        }
    }

    println!("\n  {MUTED}Опционально: Gemini API ключ для нейросети JARVIS (Enter — пропустить){RESET}");
    print!("  {ACCENT}API-ключ ❯{RESET} ");
    let _ = io::stdout().flush();
    let api_key = read_line();
    if !api_key.is_empty() {
        let key_path = if Path::new(r"V:\home").exists() {
            PathBuf::from(r"V:\home\.gemini_key")
        } else {
            space.home.join(".gemini_key")
        };
        if let Some(parent) = key_path.parent() {
            let _ = fs::create_dir_all(parent);
        }
        match fs::write(&key_path, api_key) {
            Ok(_) => println!("  {OK}✓ Ключ сохранён локально: {}{RESET}", key_path.display()),
            Err(e) => println!("  {ERR}✗ Не удалось сохранить ключ: {e}{RESET}"),
        }
    }

    println!("\n  {MUTED}Нажмите Enter, чтобы открыть Vymi OS...{RESET}");
    let _ = read_line();
}

fn print_help() {
    println!("\n{BOLD}{ACCENT}Команды Vymi OS:{RESET}");
    println!("  {WHITE}/python [файл]{RESET}   — запустить Python REPL или скрипт");
    println!("  {WHITE}/node [файл]{RESET}     — запустить Node.js / JS (алиас: /js)");
    println!("  {WHITE}/rust [файл]{RESET}     — скомпилировать и запустить Rust");
    println!("  {WHITE}/go [файл]{RESET}       — запустить Go");
    println!("  {WHITE}/java [файл]{RESET}     — запустить Java");
    println!("  {WHITE}/c [файл]{RESET}        — скомпилировать и запустить C (GCC)");
    println!("  {WHITE}/cpp [файл]{RESET}      — скомпилировать и запустить C++ (G++)");
    println!("  {WHITE}/php, /ruby, /lua{RESET} — запустить соответствующий язык");
    println!("  {WHITE}/langs{RESET}           — список языков и их версии");
    println!("  {WHITE}/install <язык>{RESET}  — доустановить язык через winget");
    println!("  {WHITE}/run <файл>{RESET}      — запустить файл по расширению");
    println!("  {WHITE}/app <имя> [арг]{RESET} — запустить приложение в закрытом пространстве");
    println!("  {WHITE}/apps{RESET}            — список приложений в vumi_space/apps");
    println!("  {WHITE}/ls{RESET}              — файлы в vumi_space/projects");
    println!("  {WHITE}/new <файл>{RESET}      — создать пустой файл");
    println!("  {WHITE}/cat <файл>{RESET}      — показать содержимое файла");
    println!("  {WHITE}/status{RESET}          — информация о пространстве и диске V:");
    println!("  {WHITE}/sandbox{RESET}         — открыть НАСТОЯЩУЮ песочницу (Windows Sandbox, без сети)");
    println!("  {WHITE}/spin{RESET}            — 3D крутящийся ASCII-логотип V/ (как donut.c)");
    println!("  {WHITE}/jarvis{RESET}          — запустить голосового/командного ассистента JARVIS");
    println!("  {WHITE}/voice{RESET}           — голосовой режим JARVIS с микрофона (Speech + Gemini)");
    println!("  {WHITE}/j <фраза>{RESET}       — выполнить одну команду через JARVIS");
    println!("  {WHITE}/update{RESET}          — проверить и скачать обновление с GitHub Releases");
    println!("  {WHITE}/mount{RESET}           — подключить диск Vymi OS (V:\\)");
    println!("  {WHITE}/unmount{RESET}         — отключить диск Vymi OS (V:\\)");
    println!("  {WHITE}/wt-install{RESET}      — добавить «Vymi OS» в «+» Windows Terminal");
    println!("  {WHITE}/setup{RESET}           — повторно открыть мастер выбора языков");
    println!("  {WHITE}/clear{RESET}           — очистить экран");
    println!("  {WHITE}/exit{RESET}            — выйти из Vymi OS");
    println!("  {MUTED}Любая другая команда выполняется внутри изолированного окружения.{RESET}\n");
}

fn print_langs(space: &VumiSpace) {
    println!("\n{BOLD}{ACCENT}Языки в Vymi OS:{RESET}");
    for lang in LANGUAGES {
        let ver = version_of(lang);
        let enabled = space.enabled_langs.iter().any(|id| id == lang.id);
        let mark = if ver.is_some() {
            format!("{OK}●{RESET}")
        } else {
            format!("{MUTED}○{RESET}")
        };
        let state = match ver {
            Some((v, on_v)) => {
                let src = if on_v {
                    format!("{WHITE}[V:\\]{RESET}")
                } else {
                    format!("{MUTED}[система]{RESET}")
                };
                format!("{OK}{}{RESET} {}", v, src)
            }
            None => format!("{MUTED}не установлен (/install {}){RESET}", lang.id),
        };
        let sel = if enabled { " [в профиле]" } else { "" };
        println!(
            "  {} {BOLD}{:<13}{RESET} {ACCENT}{:<8}{RESET} {}{DIM}{}{RESET}",
            mark, lang.label, lang.slash, state, sel
        );
    }
    println!();
}

fn run_lang(space: &VumiSpace, lang: &LangSpec, arg: Option<&str>, cwd: &Path) {
    let Some((bin, on_v)) = langs::find_binary_string(lang) else {
        println!(
            "{ERR}✗ {} не установлен.{RESET} Введите {WHITE}/install {}{RESET}, чтобы скачать.",
            lang.label, lang.id
        );
        return;
    };
    if on_v {
        println!("{MUTED}→ Запуск {} с диска V:\\ ({}){RESET}", lang.label, bin);
    }

    if let Some(file) = arg {
        let mut cmd = match lang.id {
            "rust" => {
                let out = space.tmp.join("vumi_rs.exe");
                let mut c = Command::new("cmd");
                c.args(["/C", &format!("rustc \"{}\" -o \"{}\" && \"{}\"", file, out.display(), out.display())]);
                c
            }
            "c" => {
                let out = space.tmp.join("vumi_c.exe");
                let mut c = Command::new("cmd");
                c.args(["/C", &format!("gcc \"{}\" -o \"{}\" && \"{}\"", file, out.display(), out.display())]);
                c
            }
            "cpp" => {
                let out = space.tmp.join("vumi_cpp.exe");
                let mut c = Command::new("cmd");
                c.args(["/C", &format!("g++ \"{}\" -o \"{}\" && \"{}\"", file, out.display(), out.display())]);
                c
            }
            "go" => {
                let mut c = Command::new("go");
                c.args(["run", file]);
                c
            }
            "java" => {
                let mut c = Command::new("java");
                c.arg(file);
                c
            }
            _ => {
                let mut c = Command::new(bin);
                c.arg(file);
                c
            }
        };
        space.apply_env(&mut cmd, cwd);
        let _ = cmd.status();
        return;
    }

    // No file argument → open interactive REPL where supported
    match lang.id {
        "python" | "node" | "php" | "ruby" | "lua" => {
            println!("{DIM}Запуск интерактивного {} (выход: Ctrl+C / exit())...{RESET}", lang.label);
            let mut cmd = Command::new(bin);
            if lang.id == "php" {
                cmd.arg("-a");
            }
            space.apply_env(&mut cmd, cwd);
            let _ = cmd.status();
        }
        _ => {
            if let Some((v, on_v)) = version_of(lang) {
                let tag = if on_v { "V:\\" } else { "система" };
                println!("{OK}✓ {}{RESET} ({}, {})", lang.label, v, tag);
                println!("{MUTED}Запуск файла: {} <файл>.{}{RESET}", lang.slash, lang.ext);
            }
        }
    }
}

fn run_shell_cmd(space: &VumiSpace, raw: &str, cwd: &Path) {
    let mut cmd = Command::new("cmd");
    cmd.args(["/C", raw]);
    space.apply_env(&mut cmd, cwd);
    let _ = cmd.status();
}

fn launch_isolated_app(
    space: &VumiSpace,
    target: &str,
    extra_args: &[&str],
    cwd: &Path,
    inline: bool,
) {
    let app_in_apps = space.apps.join(target);
    let app_in_projects = cwd.join(target);
    let resolved = if app_in_apps.exists() {
        app_in_apps
    } else if app_in_projects.exists() {
        app_in_projects
    } else {
        PathBuf::from(target)
    };

    let ext = resolved
        .extension()
        .and_then(|e| e.to_str())
        .unwrap_or("")
        .to_lowercase();

    let title = format!(
        "Vymi OS · {}",
        resolved
            .file_name()
            .and_then(|s| s.to_str())
            .unwrap_or(target)
    );

    println!(
        "{MUTED}┌─ Запуск в отдельном окне Vymi OS{RESET}\n{MUTED}│{RESET} {WHITE}{}{RESET} {DIM}(HOME/APPDATA/TEMP → vumi_space){RESET}",
        resolved.display()
    );

    if inline {
        if let Some(lang) = find_lang_by_ext(&ext) {
            if let Some(s) = resolved.to_str() {
                run_lang(space, lang, Some(s), cwd);
            }
            return;
        }
        let mut cmd = if ext == "cmd" || ext == "bat" {
            let mut c = Command::new("cmd");
            c.arg("/C").arg(&resolved);
            c.args(extra_args);
            c
        } else {
            let mut c = Command::new(&resolved);
            c.args(extra_args);
            c
        };
        space.apply_env(&mut cmd, cwd);
        match cmd.status() {
            Ok(st) => println!("{MUTED}└─ Завершено с кодом {}{RESET}", st.code().unwrap_or(0)),
            Err(e) => println!("{ERR}└─ Не удалось запустить '{target}': {e}{RESET}"),
        }
        return;
    }

    // Open in its own dedicated window inside the isolated Vymi OS environment
    let mut cmd = match ext.as_str() {
        "cmd" | "bat" => {
            let mut c = Command::new("cmd");
            c.args(["/C", "start", &title, "cmd", "/K"]);
            c.arg(&resolved);
            c.args(extra_args);
            c
        }
        "ps1" => {
            let mut c = Command::new("cmd");
            c.args([
                "/C",
                "start",
                &title,
                "powershell",
                "-NoExit",
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
            ]);
            c.arg(&resolved);
            c.args(extra_args);
            c
        }
        "py" | "js" | "mjs" | "rs" | "go" | "c" | "cpp" | "php" | "rb" | "lua" => {
            if let Ok(exe) = env::current_exe() {
                let mut c = Command::new("cmd");
                c.args(["/C", "start", &title, "cmd", "/K"]);
                c.arg(&exe);
                c.arg("--run");
                c.arg(&resolved);
                c
            } else {
                let mut c = Command::new(&resolved);
                c.args(extra_args);
                c
            }
        }
        _ => {
            // GUI or arbitrary executable (e.g., notepad, calc, custom .exe)
            let mut c = Command::new(&resolved);
            c.args(extra_args);
            c
        }
    };

    space.apply_env(&mut cmd, cwd);
    match cmd.spawn() {
        Ok(_) => println!("{OK}└─ Окно открыто в закрытом пространстве Vymi OS{RESET}"),
        Err(e) => println!("{ERR}└─ Не удалось открыть '{target}': {e}{RESET}"),
    }
}

fn print_apps(space: &VumiSpace) {
    println!("\n{BOLD}{ACCENT}Приложения в Vymi OS (vumi_space/apps):{RESET}");
    let mut found = false;
    if let Ok(rd) = fs::read_dir(&space.apps) {
        let mut names: Vec<String> = rd
            .flatten()
            .filter_map(|e| e.file_name().to_str().map(|s| s.to_string()))
            .collect();
        names.sort();
        for n in names {
            found = true;
            println!("  {WHITE}• {n}{RESET}  {MUTED}(запуск: /app {n}){RESET}");
        }
    }
    if !found {
        println!("  {MUTED}(пусто — положите .exe / .cmd / .py / .js в vumi_space/apps){RESET}");
    }
    println!("\n  {MUTED}Также можно запускать любое приложение через закрытую среду:{RESET}");
    println!("  {WHITE}/app notepad{RESET}, {WHITE}/app calc{RESET}, {WHITE}/app cmd{RESET}, {WHITE}/app demo_app.cmd{RESET}\n");
}

fn print_status(space: &VumiSpace) {
    let installed_count = LANGUAGES.iter().filter(|l| find_binary(l).is_some()).count();
    let wt_found = wt::find_settings_path().is_some();
    println!("\n{BOLD}{ACCENT}Состояние Vymi OS:{RESET}");
    println!("  Пространство:      {WHITE}{}{RESET}", space.root.display());
    println!(
        "  Виртуальный диск:  {}",
        if space.drive_mounted() {
            format!("{OK}{}\\ подключён{RESET}", space.drive_letter)
        } else {
            format!("{WARN}{}\\ не подключён (команда /mount){RESET}", space.drive_letter)
        }
    );
    println!("  Проекты:           {WHITE}{}{RESET}", space.effective_projects().display());
    println!("  Доступно языков:   {OK}{}/{}{RESET}", installed_count, LANGUAGES.len());
    println!(
        "  Windows Terminal:  {}",
        if wt_found {
            format!("{OK}найден (команда /wt-install){RESET}")
        } else {
            format!("{WARN}не найден{RESET}")
        }
    );
    println!();
}

fn main() {
    enable_ansi_and_utf8();
    let args: Vec<String> = env::args().collect();
    let self_test = args.iter().any(|a| a == "--self-test");

    let mut space = VumiSpace::init();

    if self_test {
        println!("VymiOS OK | root={} | langs={}", space.root.display(), LANGUAGES.len());
        return;
    }

    if args.iter().any(|a| a == "--spin") {
        donut_v::play_spin(220, 28, true);
        return;
    }

    if args.iter().any(|a| a == "--sandbox") {
        let wsb = Path::new(r"D:\Остальное\VumiOS\VymiOS_Sandbox.wsb");
        let _ = Command::new("WindowsSandbox.exe").arg(wsb).spawn();
        return;
    }

    if args.iter().any(|a| a == "--wt-install") {
        match env::current_exe() {
            Ok(exe) => match wt::install_wt_profile(&exe, &space.projects) {
                Ok(msg) => println!("{}", msg),
                Err(e) => {
                    eprintln!("Ошибка: {}", e);
                    std::process::exit(1);
                }
            },
            Err(e) => {
                eprintln!("Ошибка определения пути к exe: {}", e);
                std::process::exit(1);
            }
        }
        return;
    }

    space.seed_starters();
    let _ = space.mount_drive();

    // Direct CLI modes (for vumi.cmd and launching apps inside the closed space)
    let inline = args.iter().any(|a| a == "--inline");
    if args.len() >= 3 && args[1] == "--app" {
        let extra: Vec<&str> = args[3..]
            .iter()
            .filter(|s| s.as_str() != "--inline")
            .map(|s| s.as_str())
            .collect();
        launch_isolated_app(&space, &args[2], &extra, &space.projects.clone(), inline);
        return;
    }
    if args.len() >= 3 && args[1] == "--run" {
        let target = &args[2];
        let ext = Path::new(target).extension().and_then(|e| e.to_str()).unwrap_or("");
        if let Some(lang) = find_lang_by_ext(ext) {
            run_lang(&space, lang, Some(target), &space.projects.clone());
        } else {
            launch_isolated_app(&space, target, &[], &space.projects.clone(), true);
        }
        return;
    }
    if args.len() >= 3 && args[1] == "--cmd" {
        let raw = args[2..].join(" ");
        run_shell_cmd(&space, &raw, &space.projects.clone());
        return;
    }

    animate_boot(false);

    if space.is_first_run() {
        first_run_wizard(&mut space);
        theme::clear_screen();
        println!("{BOLD}{ACCENT}{LOGO}{RESET}");
    } else {
        space.seed_starters();
    let _ = space.mount_drive();
    }

    println!(
        "  {OK}●{RESET} Закрытое пространство активно: {WHITE}{}{RESET}",
        space.projects.display()
    );
    println!("  {MUTED}Введите {WHITE}/help{MUTED} для команд или {WHITE}/python{MUTED}, {WHITE}/node{MUTED}, {WHITE}/rust{MUTED}...{RESET}\n");

    let cwd = space.projects.clone();

    loop {
        print!("{}", theme::prompt("projects"));
        let _ = io::stdout().flush();

        let line = read_line();
        if line.is_empty() {
            continue;
        }

        if line.starts_with('/') {
            let mut parts = line.split_whitespace();
            let cmd = parts.next().unwrap_or("").to_lowercase();
            let arg = parts.next();

            match cmd.as_str() {
                "/exit" | "/quit" => {
                    println!("{MUTED}Выход из Vymi OS...{RESET}");
                    break;
                }
                "/help" | "/?" => print_help(),
                "/clear" | "/cls" => {
                    theme::clear_screen();
                    println!("{BOLD}{ACCENT}{LOGO}{RESET}");
                }
                "/langs" => print_langs(&space),
                "/status" => print_status(&space),
                "/spin" | "/donut" => {
                    donut_v::play_spin(140, 28, true);
                }
                "/voice" => {
                    let script = r"D:\Остальное\VumiOS\jarvis_voice.ps1";
                    if Path::new(script).exists() {
                        let _ = Command::new("powershell")
                            .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script])
                            .status();
                    } else {
                        println!("{ERR}✗ Не найден jarvis_voice.ps1{RESET}");
                    }
                }
                "/jarvis" => {
                    jarvis::interactive_loop(&cwd);
                }
                "/j" => {
                    let rest = line.trim_start_matches("/j").trim();
                    if rest.is_empty() {
                        jarvis::interactive_loop(&cwd);
                    } else {
                        jarvis::handle_command(rest, &cwd);
                    }
                }
                "/update" => {
                    updater::check_for_updates();
                }
                "/sandbox" => {
                    let wsb = Path::new(r"D:\Остальное\VumiOS\VymiOS_Sandbox.wsb");
                    if wsb.exists() {
                        match Command::new("WindowsSandbox.exe").arg(wsb).spawn() {
                            Ok(_) => println!("{OK}✓ Открывается настоящая изолированная песочница (Windows Sandbox, без сети, ReadOnly).{RESET}"),
                            Err(e) => println!("{ERR}✗ Не удалось запустить Windows Sandbox: {e}{RESET}"),
                        }
                    } else {
                        println!("{ERR}✗ Не найден файл VymiOS_Sandbox.wsb{RESET}");
                    }
                }
                "/mount" => {
                    if space.mount_drive() {
                        println!("{OK}✓ Диск {}\\ подключён → {}{RESET}", space.drive_letter, space.root.display());
                    } else {
                        println!("{ERR}✗ Не удалось подключить диск {}\\ (возможно, занят){RESET}", space.drive_letter);
                    }
                }
                "/unmount" => {
                    if space.unmount_drive() {
                        println!("{OK}✓ Диск {}\\ отключён.{RESET}", space.drive_letter);
                    } else {
                        println!("{WARN}Диск {}\\ не был подключён.{RESET}", space.drive_letter);
                    }
                }
                "/setup" => first_run_wizard(&mut space),
                "/wt-install" => match env::current_exe() {
                    Ok(exe) => match wt::install_wt_profile(&exe, &space.projects) {
                        Ok(msg) => println!("{OK}✓ {msg}{RESET}"),
                        Err(e) => println!("{ERR}✗ {e}{RESET}"),
                    },
                    Err(e) => println!("{ERR}✗ Не удалось определить путь к VymiOS.exe: {e}{RESET}"),
                },
                "/ls" => {
                    if let Ok(rd) = fs::read_dir(&cwd) {
                        let mut names: Vec<String> = rd
                            .flatten()
                            .filter_map(|e| e.file_name().to_str().map(|s| s.to_string()))
                            .collect();
                        names.sort();
                        for n in names {
                            println!("  {WHITE}• {n}{RESET}");
                        }
                    }
                }
                "/new" => match arg {
                    Some(name) => {
                        let p = cwd.join(name);
                        if fs::write(&p, "").is_ok() {
                            println!("{OK}✓ Создан файл {name}{RESET}");
                        } else {
                            println!("{ERR}✗ Не удалось создать {name}{RESET}");
                        }
                    }
                    None => println!("{WARN}Использование: /new <имя_файла>{RESET}"),
                },
                "/cat" => match arg {
                    Some(name) => match fs::read_to_string(cwd.join(name)) {
                        Ok(c) => println!("{c}"),
                        Err(_) => println!("{ERR}✗ Файл '{name}' не найден.{RESET}"),
                    },
                    None => println!("{WARN}Использование: /cat <имя_файла>{RESET}"),
                },
                "/run" => match arg {
                    Some(name) => {
                        let ext = Path::new(name).extension().and_then(|e| e.to_str()).unwrap_or("");
                        if let Some(lang) = find_lang_by_ext(ext) {
                            run_lang(&space, lang, Some(name), &cwd);
                        } else {
                            launch_isolated_app(&space, name, &[], &cwd, true);
                        }
                    }
                    None => println!("{WARN}Использование: /run <файл>{RESET}"),
                },
                "/apps" => print_apps(&space),
                "/app" | "/open" | "/start" => match arg {
                    Some(target) => {
                        let rest: Vec<&str> = parts.collect();
                        launch_isolated_app(&space, target, &rest, &cwd, false);
                    }
                    None => println!("{WARN}Использование: /app <имя_или_путь> [аргументы]{RESET}"),
                },
                "/install" => match arg.and_then(find_lang) {
                    Some(lang) => {
                        println!("{WARN}→ Установка {} через winget...{RESET}", lang.label);
                        match install_via_winget(lang) {
                            Ok(()) => {
                                if !space.enabled_langs.iter().any(|x| x == lang.id) {
                                    space.enabled_langs.push(lang.id.to_string());
                                    space.save_config();
                                }
                                println!("{OK}✓ {} установлен!{RESET}", lang.label);
                            }
                            Err(e) => println!("{ERR}✗ {e}{RESET}"),
                        }
                    }
                    None => println!("{WARN}Укажите язык, например: /install lua{RESET}"),
                },
                other => {
                    if let Some(lang) = find_lang(other) {
                        run_lang(&space, lang, arg, &cwd);
                    } else {
                        println!("{ERR}Неизвестная команда: {other}. Введите /help{RESET}");
                    }
                }
            }
        } else {
            run_shell_cmd(&space, &line, &cwd);
        }
    }
}
