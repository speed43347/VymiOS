use std::env;
use std::fs;
use std::io::{self, Write};
use std::path::Path;
use std::process::Command;

use crate::donut_v;
use crate::theme::{ACCENT2, BOLD, DIM, MUTED, OK, RESET, WARN, WHITE};
use crate::updater;

const GEMINI_ENDPOINT: &str = "https://generativelanguage.googleapis.com/v1beta/interactions";
const GEMINI_MODEL: &str = "gemini-3-flash-preview";

fn reply(msg: &str) {
    println!("  {BOLD}{WHITE}JARVIS{RESET}{MUTED}:{RESET} {msg}");
}

fn spawn_open(target: &str, args: &[&str]) -> bool {
    let mut c = Command::new(target);
    c.args(args);
    c.spawn().is_ok()
}

fn read_api_key() -> Option<String> {
    if let Ok(k) = env::var("GEMINI_API_KEY") {
        let t = k.trim().to_string();
        if !t.is_empty() {
            return Some(t);
        }
    }
    for p in [r"V:\home\.gemini_key", r"D:\Остальное\VumiOS\vumi_space\home\.gemini_key"] {
        if let Ok(k) = fs::read_to_string(p) {
            let t = k.trim().to_string();
            if !t.is_empty() {
                return Some(t);
            }
        }
    }
    None
}

fn ask_gemini(user_query: &str, key: &str, projects_dir: &Path) -> Option<String> {
    let prompt = format!(
        "Ты JARVIS — встроенный ассистент Vymi OS на Windows 11. \
         Рабочая папка: {}. \
         Если пользователь просит выполнить действие/команду/открыть приложение, \
         ответь ТОЛЬКО одной строкой в формате:\n\
         ACTION: <команда на русском из списка: открой калькулятор | открой блокнот | открой проводник | открой диск v | открой vs code | открой браузер | открой ютуб | открой гитхаб | запусти песочницу | запусти welcome | запусти настройки | который час | проверь обновления | крутись | файлы | создай файл ИМЯ>\n\
         либо, если нужна команда cmd:\n\
         CMD: <точная команда cmd>\n\
         Если это просто вопрос — ответь кратко по-русски (1-2 предложения).\n\
         Запрос пользователя: {}",
        projects_dir.display(),
        user_query
    );

    let safe_prompt = prompt.replace('\'', "''");
    let safe_key = key.replace('\'', "''");

    let ps = format!(
        r#"$ErrorActionPreference='Stop';
$body = @{{ model = '{model}'; input = '{prompt}' }} | ConvertTo-Json -Compress;
$wr = Invoke-WebRequest -UseBasicParsing -Uri '{url}' -Method Post -ContentType 'application/json; charset=utf-8' -Headers @{{ 'x-goog-api-key' = '{key}' }} -Body ([System.Text.Encoding]::UTF8.GetBytes($body));
$sr = New-Object System.IO.StreamReader($wr.RawContentStream, [System.Text.Encoding]::UTF8);
$resp = $sr.ReadToEnd() | ConvertFrom-Json; $sr.Dispose();
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8;
$m = $resp.steps | Where-Object {{ $_.type -eq 'model_output' }} | Select-Object -Last 1;
if ($m) {{
  $txt = ($m.content | ForEach-Object {{ $_.text }}) -join '';
  Write-Output $txt.Trim();
}} else {{
  Write-Output '';
}}"#,
        model = GEMINI_MODEL,
        prompt = safe_prompt,
        url = GEMINI_ENDPOINT,
        key = safe_key
    );

    let out = Command::new("powershell")
        .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", &ps])
        .output()
        .ok()?;
    if !out.status.success() {
        return None;
    }
    let text = String::from_utf8_lossy(&out.stdout).trim().to_string();
    if text.is_empty() { None } else { Some(text) }
}

fn confirm(prompt: &str) -> bool {
    print!("  {WARN}{prompt} [Y/n]: {RESET}");
    let _ = io::stdout().flush();
    let mut s = String::new();
    let _ = io::stdin().read_line(&mut s);
    let t = s.trim().to_lowercase();
    t.is_empty() || t == "y" || t == "yes" || t == "д" || t == "да"
}

fn handle_local(raw: &str, projects_dir: &Path) -> bool {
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
        reply("Привет! Я JARVIS внутри Vymi OS. Напиши любую команду или «помощь».");
        return true;
    }
    if low.contains("кто ты") || low.contains("как тебя зовут") {
        let ai_state = if read_api_key().is_some() {
            "подключён Gemini AI"
        } else {
            "локальный режим (без API-ключа)"
        };
        reply(&format!("Я JARVIS — ассистент Vymi OS ({ai_state})."));
        return true;
    }
    if low.contains("помощ") || low == "help" || low == "?" {
        reply("Примеры команд:");
        println!("    {WHITE}• открой калькулятор / блокнот / проводник / диск v / vs code{RESET}");
        println!("    {WHITE}• открой браузер / ютуб / гитхаб{RESET}");
        println!("    {WHITE}• запусти песочницу / welcome / настройки{RESET}");
        println!("    {WHITE}• который час / проверь обновления / крутись{RESET}");
        println!("    {WHITE}• файлы / создай файл test.py / выполни <cmd>{RESET}");
        println!("    {WHITE}• выход{RESET}");
        return true;
    }
    if low.contains("час") || low.contains("врем") || low.contains("дата") {
        if let Ok(o) = Command::new("powershell")
            .args(["-NoProfile", "-Command", "Get-Date -Format 'dd.MM.yyyy HH:mm:ss'"])
            .output()
        {
            reply(&format!("Сейчас {WHITE}{}{RESET}.", String::from_utf8_lossy(&o.stdout).trim()));
        }
        return true;
    }
    if low.contains("обнов") || low.contains("update") {
        updater::check_for_updates();
        return true;
    }
    if low.contains("крути") || low.contains("бублик") || low.contains("spin") || low.contains("donut") {
        donut_v::play_spin(120, 28, true);
        return true;
    }
    if low.contains("песочниц") || low.contains("sandbox") {
        let _ = spawn_open(r"C:\Windows\System32\WindowsSandbox.exe", &[r"D:\Остальное\VumiOS\VymiOS_Sandbox.wsb"]);
        reply("Открываю изолированную песочницу Vymi Sandbox.");
        return true;
    }
    if low.contains("welcome") || low.contains("документац") {
        let _ = spawn_open(r"D:\Остальное\VumiOS\VymiWelcome.exe", &[]);
        reply("Открываю Vymi Welcome.");
        return true;
    }
    if low.contains("настройк") || low.contains("setup") {
        let _ = spawn_open(r"D:\Остальное\VumiOS\VymiSetup.exe", &[]);
        reply("Открываю VymiSetup.exe.");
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
    if low.contains("vs code") || low.contains("vscode") {
        let target = projects_dir.to_string_lossy().to_string();
        let _ = spawn_open("cmd", &["/C", "code", &target]);
        reply("Открываю проекты в VS Code.");
        return true;
    }
    if low.contains("ютуб") || low.contains("youtube") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://www.youtube.com"]);
        reply("Открываю YouTube.");
        return true;
    }
    if low.contains("гитхаб") || low.contains("github") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://github.com/speed43347/VymiOS"]);
        reply("Открываю GitHub репозиторий Vymi OS.");
        return true;
    }
    if low.contains("браузер") || low.contains("browser") {
        let _ = spawn_open("cmd", &["/C", "start", "", "https://www.google.com"]);
        reply("Открываю браузер.");
        return true;
    }
    if low == "файлы" || (low.contains("файл") && low.contains("список")) {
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
            if fs::write(projects_dir.join(name), "").is_ok() {
                reply(&format!("Создал файл {WHITE}{name}{RESET}."));
                return true;
            }
        }
    }
    if let Some(cmd_raw) = q.strip_prefix("выполни ").or_else(|| q.strip_prefix("Выполни ")) {
        if confirm(&format!("Выполнить команду «{cmd_raw}»?")) {
            let _ = Command::new("cmd").args(["/C", cmd_raw]).current_dir(projects_dir).status();
        }
        return true;
    }

    reply(&format!("{WARN}Не понял «{q}».{RESET} Напиши «помощь» или подключи Gemini API."));
    true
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

    if let Some(key) = read_api_key() {
        if let Some(resp) = ask_gemini(q, &key, projects_dir) {
            let trimmed = resp.trim();
            if let Some(act) = trimmed.strip_prefix("ACTION:") {
                return handle_local(act.trim(), projects_dir);
            }
            if let Some(cmd) = trimmed.strip_prefix("CMD:") {
                let c = cmd.trim();
                reply(&format!("Предлагаю выполнить: {WHITE}{c}{RESET}"));
                if confirm("Запустить?") {
                    let _ = Command::new("cmd").args(["/C", c]).current_dir(projects_dir).status();
                }
                return true;
            }
            reply(trimmed);
            return true;
        }
    }

    handle_local(q, projects_dir)
}

pub fn interactive_loop(projects_dir: &Path) {
    let ai_badge = if read_api_key().is_some() {
        format!("{OK}Gemini AI подключён{RESET}")
    } else {
        format!("{WARN}локальный режим{RESET}")
    };
    println!("\n  {BOLD}{WHITE}JARVIS{RESET} [{ai_badge}] {MUTED}— «выход» для возврата{RESET}");
    println!("  {DIM}Пиши любой запрос обычным языком (даже с опечатками){RESET}\n");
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
