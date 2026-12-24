use std::fs;
use std::io::{self, Write};
use std::path::Path;
use std::process::Command;

use crate::donut_v;
use crate::theme::{ACCENT2, BOLD, DIM, MUTED, OK, RESET, WARN, WHITE};
use crate::updater;

fn reply(msg: &str) {
    println!("  {BOLD}{WHITE}JARVIS{RESET}{MUTED}:{RESET} {msg}");
}

fn spawn_open(target: &str, args: &[&str]) -> bool {
    let mut c = Command::new(target);
    c.args(args);
    c.spawn().is_ok()
}

pub fn handle_command(raw: &str, projects_dir: &Path) -> bool {
    let q = raw.trim();
    if q.is_empty() {
        return true;
    }
    let low = q.to_lowercase();

    if low == "выход" || low == "exit" || low == "quit" || low == "пока" || low == "стоп" {
        reply("До связи, сэр.");
        return false;
    }

    if low.contains("привет") || low.contains("здравств") || low == "hi" || low == "hello" {
        reply("Привет! Я JARVIS внутри Vymi OS. Напиши «помощь», чтобы увидеть, что я умею.");
        return true;
    }

    if low.contains("кто ты") || low.contains("как тебя зовут") {
        reply("Я JARVIS — встроенный командный ассистент Vymi OS v0.97+. Выполняю команды локально и без интернета.");
        return true;
    }

    if low.contains("помощ") || low == "help" || low == "?" || low.contains("что ты умеешь") {
        reply("Вот примеры команд:");
        println!("    {WHITE}• открой калькулятор / блокнот / проводник / диск v / vs code{RESET}");
        println!("    {WHITE}• открой браузер / ютуб / гитхаб{RESET}");
        println!("    {WHITE}• запусти песочницу / welcome / настройки{RESET}");
        println!("    {WHITE}• который час / дата{RESET}");
        println!("    {WHITE}• файлы / создай файл test.py{RESET}");
        println!("    {WHITE}• проверь обновления / крутись{RESET}");
        println!("    {WHITE}• выполни <cmd команда>{RESET}");
        println!("    {WHITE}• выход{RESET}");
        return true;
    }

    if low.contains("час") || low.contains("врем") || low.contains("дата") || low == "time" || low == "date" {
        let out = Command::new("powershell")
            .args(["-NoProfile", "-Command", "Get-Date -Format 'dd.MM.yyyy HH:mm:ss'"])
            .output();
        match out {
            Ok(o) => {
                let s = String::from_utf8_lossy(&o.stdout).trim().to_string();
                reply(&format!("Сейчас {WHITE}{s}{RESET}."));
            }
            Err(_) => reply("Не удалось получить время."),
        }
        return true;
    }

    if low.contains("обнов") || low.contains("update") {
        reply("Проверяю обновления Vymi OS...");
        updater::check_for_updates();
        return true;
    }

    if low.contains("крути") || low.contains("бублик") || low.contains("spin") || low.contains("donut") {
        donut_v::play_spin(120, 28, true);
        return true;
    }

    if low.contains("песочниц") || low.contains("sandbox") {
        let wsb = r"D:\Остальное\VumiOS\VymiOS_Sandbox.wsb";
        if Path::new(wsb).exists() {
            let _ = spawn_open(r"C:\Windows\System32\WindowsSandbox.exe", &[wsb]);
            reply("Открываю изолированную песочницу Vymi Sandbox.");
        } else {
            reply("Файл VymiOS_Sandbox.wsb не найден.");
        }
        return true;
    }

    if low.contains("welcome") || low.contains("документац") || low.contains("обучен") {
        let exe = r"D:\Остальное\VumiOS\VymiWelcome.exe";
        if Path::new(exe).exists() {
            let _ = spawn_open(exe, &[]);
            reply("Открываю Vymi Welcome.");
        } else {
            reply("VymiWelcome.exe не найден.");
        }
        return true;
    }

    if low.contains("настройк") || low.contains("установщик") || low.contains("setup") {
        let exe = r"D:\Остальное\VumiOS\VymiSetup.exe";
        if Path::new(exe).exists() {
            let _ = spawn_open(exe, &[]);
            reply("Открываю VymiSetup.exe.");
        } else {
            reply("VymiSetup.exe не найден.");
        }
        return true;
    }

    if low.contains("калькулятор") || low.contains("calc") {
        let _ = spawn_open("calc.exe", &[]);
        reply("Открываю калькулятор.");
        return true;
    }

    if low.contains("блокнот") || low.contains("notepad") {
        let _ = spawn_open("notepad.exe", &[]);
        reply("Открываю блокнот.");
        return true;
    }

    if low.contains("диск v") || low.contains("диск в") {
        let target = if Path::new(r"V:\").exists() { r"V:\" } else { r"D:\Остальное\VumiOS\vumi_space" };
        let _ = spawn_open("explorer.exe", &[target]);
        reply(&format!("Открываю {target}."));
        return true;
    }

    if low.contains("проводник") || low.contains("explorer") {
        let _ = spawn_open("explorer.exe", &[]);
        reply("Открываю проводник.");
        return true;
    }

    if low.contains("vs code") || low.contains("vscode") || low.contains("код") {
        let target = projects_dir.to_string_lossy().to_string();
        let _ = spawn_open("cmd", &["/C", "code", &target]);
        reply("Открываю папку проектов в VS Code.");
        return true;
    }

    if low.contains("ютуб") || low.contains("youtube") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://www.youtube.com"]);
        reply("Открываю YouTube.");
        return true;
    }

    if low.contains("гитхаб") || low.contains("github") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://github.com/speed43347/VymiOS"]);
        reply("Открываю репозиторий Vymi OS на GitHub.");
        return true;
    }

    if low.contains("браузер") || low.contains("browser") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://www.google.com"]);
        reply("Открываю браузер.");
        return true;
    }

    if low.contains("файл") && (low.contains("покажи") || low.contains("список") || low == "файлы") {
        reply(&format!("Файлы в {}:", projects_dir.display()));
        if let Ok(rd) = fs::read_dir(projects_dir) {
            for e in rd.flatten() {
                if let Some(n) = e.file_name().to_str() {
                    println!("    {OK}• {n}{RESET}");
                }
            }
        }
        return true;
    }

    if let Some(rest) = low.strip_prefix("создай файл ") {
        let name = rest.trim();
        if !name.is_empty() && !name.contains('\\') && !name.contains('/') && !name.contains("..") {
            let p = projects_dir.join(name);
            if fs::write(&p, "").is_ok() {
                reply(&format!("Создал файл {WHITE}{name}{RESET} в {}.", projects_dir.display()));
            } else {
                reply("Не удалось создать файл.");
            }
        } else {
            reply("Укажи простое имя файла (например: создай файл test.py).");
        }
        return true;
    }

    if let Some(cmd_raw) = q
        .strip_prefix("выполни ")
        .or_else(|| q.strip_prefix("Выполни "))
        .or_else(|| q.strip_prefix("run "))
    {
        reply(&format!("Выполняю: {DIM}{cmd_raw}{RESET}"));
        let _ = Command::new("cmd")
            .args(["/C", cmd_raw])
            .current_dir(projects_dir)
            .status();
        return true;
    }

    reply(&format!(
        "{WARN}Не понял команду «{q}».{RESET} Напиши «помощь» или «выполни <команда>»."
    ));
    true
}

pub fn interactive_loop(projects_dir: &Path) {
    println!("\n  {BOLD}{WHITE}JARVIS{RESET} {MUTED}— командный ассистент Vymi OS (введите «выход», чтобы вернуться){RESET}");
    println!("  {DIM}Пример: открой калькулятор · который час · запусти песочницу · помощь{RESET}\n");
    loop {
        print!("  {BOLD}{ACCENT2}jarvis{RESET} {WHITE}❯{RESET} ");
        let _ = io::stdout().flush();
        let mut line = String::new();
        if io::stdin().read_line(&mut line).is_err() {
            break;
        }
        if !handle_command(&line, projects_dir) {
            break;
        }
    }
    println!();
}
