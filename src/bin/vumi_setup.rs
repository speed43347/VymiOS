#![windows_subsystem = "windows"]

use std::env;
use std::fs;
use std::io::{BufRead, BufReader, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::Arc;
use std::thread;
use std::time::Duration;

#[cfg(windows)]
#[link(name = "user32")]
extern "system" {
    fn SystemParametersInfoW(
        ui_action: u32,
        ui_param: u32,
        pv_param: *const u16,
        f_win_ini: u32,
    ) -> i32;
}

const DEFAULT_PORT: u16 = 18890;
const WT_GUID: &str = "{8f3a1c92-5d4e-4b7a-9e21-76a9b4c01e01}";
const CLSID: &str = "{7E5F9A21-4B83-4C1D-9E6F-8A2C5D1B3F01}";

const SETUP_HTML: &str = r#"<!doctype html>
<html lang="ru">
<head>
  <meta charset="utf-8" />
  <title>Vumi OS</title>
  <link rel="icon" type="image/png" href="/icon.png" />
  <style>
    /* Exact values from SteamClientHomebrew/Installer src/include/theme.h, home.cc, installer.cc, bottombar.cc, titlebar.cc */
    :root {
      --window-bg: #111214;      /* ImVec4(0.067, 0.071, 0.078) */
      --footer-bg: #141517;      /* ImVec4(0.078, 0.082, 0.090) */
      --surface: #191a1c;        /* ImVec4(0.098, 0.102, 0.110) */
      --surface-hover: #1f2022;  /* ImVec4(0.122, 0.125, 0.133) */
      --border-default: #2b2c2e; /* ImVec4(0.169, 0.173, 0.180) */
      --border-hover: #383838;   /* 0.22f */
      --border-selected: #ffffff;/* 1.0f */
      --text-desc: #6c6c71;      /* ImVec4(0.422, 0.425, 0.441) */
      --text-disc: #525357;      /* ImVec4(0.322, 0.325, 0.341) */
      --plot-fill: #666666;      /* ImVec4(0.4, 0.4, 0.4) */
      --btn-disabled: #808080;   /* 0.5f */
      --close-hover: #c42b1c;    /* ImVec4(0.769, 0.169, 0.110) */
      --link-blue: #6886e8;      /* ImVec4(0.408, 0.525, 0.910) */
    }
    * { box-sizing: border-box; }
    html, body {
      margin: 0; padding: 0; height: 100%; width: 100%;
      background: var(--window-bg);
      color: #ffffff;
      font-family: "Segoe UI", system-ui, -apple-system, sans-serif;
      overflow: hidden;
      user-select: none;
    }
    .app {
      position: relative;
      display: grid;
      grid-template-rows: 46px 1fr;
      height: 100vh;
      width: 100%;
      background: var(--window-bg);
    }

    /* Titlebar matching titlebar.cc */
    .titlebar {
      display: flex;
      align-items: center;
      height: 46px;
      padding: 0 0 0 12px;
      gap: 12px;
      -webkit-app-region: drag;
    }
    .back-btn {
      width: 34px; height: 32px; border-radius: 6px;
      border: 1px solid var(--border-default);
      background: transparent; color: #ffffff;
      display: grid; place-items: center;
      cursor: pointer; font-size: 14px;
      transition: opacity 0.25s ease, transform 0.25s ease, background 0.15s ease;
      -webkit-app-region: no-drag;
    }
    .back-btn:hover { background: var(--surface-hover); }
    .back-btn.hide { opacity: 0; transform: translateX(-28px); pointer-events: none; width: 0; margin-left: -12px; border: 0; overflow: hidden; }
    .title-brand {
      display: flex; align-items: center; gap: 10px;
      font-size: 13.5px; color: #ffffff; font-weight: 500;
    }
    .title-brand img { width: 18px; height: 18px; display: block; }
    .title-spacer { flex: 1; }
    .close-btn {
      width: 50px; height: 46px; border: none; background: transparent;
      color: #d4d4d8; font-size: 15px; cursor: pointer;
      transition: background 0.15s ease;
      -webkit-app-region: no-drag;
    }
    .close-btn:hover { background: var(--close-hover); color: #ffffff; }

    /* Center area */
    .content {
      display: flex;
      flex-direction: column;
      justify-content: center;
      padding: 0 30px 105px;
      min-height: 0;
    }

    /* home.cc: two side-by-side option cards */
    .choice-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 24px;
    }
    .choice-card {
      height: 132px;
      background: var(--window-bg);
      border: 1px solid var(--border-default);
      border-radius: 10px;
      padding: 22px 22px;
      cursor: pointer;
      transition: border-color 0.25s ease, background 0.15s ease;
    }
    .choice-card:hover {
      border-color: var(--border-hover);
      background: #141518;
    }
    .choice-card.selected {
      border-color: var(--border-selected);
      background: #151619;
    }
    .choice-card h2 {
      margin: 0 0 8px;
      font-size: 16px;
      font-weight: 700;
      color: #ffffff;
    }
    .choice-card p {
      margin: 0;
      font-size: 13px;
      line-height: 1.45;
      color: var(--text-desc);
    }

    /* Selective options grid */
    .step-title {
      font-size: 15px; font-weight: 600; color: #ffffff; margin: 0 0 14px;
    }
    .opt-grid {
      display: grid; grid-template-columns: 1fr 1fr; gap: 12px;
    }
    .opt {
      display: flex; align-items: flex-start; gap: 11px;
      background: var(--window-bg); border: 1px solid var(--border-default);
      border-radius: 10px; padding: 14px 16px; cursor: pointer;
      transition: border-color 0.2s ease, background 0.15s ease;
    }
    .opt:hover { border-color: var(--border-hover); }
    .opt.checked { border-color: var(--border-selected); background: #151619; }
    .chk {
      width: 16px; height: 16px; border-radius: 4px;
      border: 1.5px solid #565961; display: grid; place-items: center;
      font-size: 10px; color: #000000; margin-top: 2px; flex-shrink: 0;
    }
    .opt.checked .chk { background: #ffffff; border-color: #ffffff; font-weight: 800; }
    .opt strong { display: block; font-size: 13px; font-weight: 600; color: #ffffff; }
    .opt span { display: block; font-size: 11.5px; color: var(--text-desc); margin-top: 3px; line-height: 1.35; }

    /* installer.cc: centered spinner + status text + 300x4px progress bar */
    .installer-view {
      display: flex; flex-direction: column; align-items: center;
      justify-content: center; text-align: center; gap: 14px;
    }
    .spinner {
      width: 28px; height: 28px; border-radius: 50%;
      border: 3px solid transparent; border-top-color: #ffffff;
      border-right-color: rgba(255,255,255,0.25);
      animation: spin 0.75s linear infinite;
    }
    @keyframes spin { to { transform: rotate(360deg); } }
    .status-text { font-size: 14px; color: #ffffff; margin-top: 4px; }
    .track {
      width: 300px; height: 4px; border-radius: 999px;
      background: var(--surface); overflow: hidden; margin-top: 8px;
    }
    .fill {
      height: 100%; width: 0%;
      background: var(--plot-fill);
      transition: width 0.5s cubic-bezier(0.4, 0, 0.2, 1);
    }
    .done-title { font-size: 17px; font-weight: 700; color: #ffffff; }
    .done-desc { font-size: 13px; color: #666666; max-width: 420px; line-height: 1.45; }
    .done-link { font-size: 13px; color: var(--link-blue); cursor: pointer; }
    .done-link:hover { text-decoration: underline; }

    /* bottombar.cc: animated footer bar */
    .footer {
      position: absolute; left: 0; right: 0; bottom: 0;
      height: 86px;
      background: var(--footer-bg);
      display: flex; align-items: center; justify-content: space-between;
      padding: 0 30px; gap: 18px;
      transform: translateY(100%);
      animation: slideUp 0.35s cubic-bezier(0.34, 1.56, 0.64, 1) 0.125s forwards;
    }
    @keyframes slideUp { to { transform: translateY(0); } }
    .disclaimer {
      display: flex; align-items: center; gap: 16px;
      color: var(--text-disc); font-size: 12px; line-height: 1.45;
    }
    .info-circle {
      width: 22px; height: 22px; border-radius: 50%;
      background: var(--text-disc); color: var(--footer-bg);
      display: grid; place-items: center; font-size: 12px; font-weight: 800;
      flex-shrink: 0;
    }
    .next-btn {
      min-width: 136px; height: 42px; padding: 0 22px;
      border-radius: 10px; border: none;
      background: #ffffff; color: #000000;
      font-family: inherit; font-size: 13.5px; font-weight: 600;
      cursor: pointer; transition: background 0.25s ease;
    }
    .next-btn:hover:not(:disabled) { background: #cccccc; }
    .next-btn:disabled { background: var(--btn-disabled); cursor: not-allowed; }
    .hidden { display: none !important; }
  </style>
</head>
<body>
  <div class="app">
    <header class="titlebar">
      <button id="backBtn" class="back-btn hide" onclick="goBack()" title="Назад">←</button>
      <div class="title-brand">
        <img src="/icon.png" alt="" />
        <span>Vumi OS</span>
      </div>
      <div class="title-spacer"></div>
      <button class="close-btn" onclick="window.close()" title="Закрыть">✕</button>
    </header>

    <main class="content">
      <!-- Screen 1: home.cc -->
      <section id="step1" class="choice-grid">
        <div id="cardInstall" class="choice-card" onclick="pickMode('install')">
          <h2>Установить</h2>
          <p>Интегрировать Vumi OS в Windows Terminal, Проводник и рабочий стол.</p>
        </div>
        <div id="cardRemove" class="choice-card" onclick="pickMode('remove')">
          <h2>Удалить</h2>
          <p>Выборочно удалить компоненты и интеграцию Vumi OS.</p>
        </div>
      </section>

      <!-- Screen 2A: Install prompt -->
      <section id="stepInstall" class="hidden">
        <div class="step-title">Выберите компоненты для установки</div>
        <div class="opt-grid">
          <div class="opt checked" data-group="inst" data-key="wt" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Windows Terminal (+)</strong><span id="descWt">Профиль Vumi OS в меню «+»</span></div>
          </div>
          <div class="opt checked" data-group="inst" data-key="sidebar" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Панель Проводника</strong><span id="descSidebar">Иконка Vumi OS (как Linux)</span></div>
          </div>
          <div class="opt checked" data-group="inst" data-key="wallpaper" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Обои Vumi OS</strong><span id="descWp">Серый минимализм Win11</span></div>
          </div>
          <div class="opt" data-group="inst" data-key="vhdx" onclick="toggleOpt(this)">
            <div class="chk"></div>
            <div><strong>Диск V:\ (.VHDX)</strong><span id="descDisk">Отдельный том на 16 ГБ</span></div>
          </div>
        </div>
      </section>

      <!-- Screen 2B: uninstall_select.cc -->
      <section id="stepRemove" class="hidden">
        <div class="step-title">Выберите компоненты для удаления</div>
        <div class="opt-grid">
          <div class="opt checked" data-group="rem" data-key="rem_wt" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Профиль Terminal</strong><span>Убрать Vumi OS из меню «+»</span></div>
          </div>
          <div class="opt checked" data-group="rem" data-key="rem_sidebar" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Пункт Проводника</strong><span>Убрать Vumi OS слева</span></div>
          </div>
          <div class="opt checked" data-group="rem" data-key="rem_drive" onclick="toggleOpt(this)">
            <div class="chk">✓</div>
            <div><strong>Иконка и subst V:</strong><span>Очистить DriveIcons\V</span></div>
          </div>
          <div class="opt" data-group="rem" data-key="repair" onclick="toggleOpt(this)">
            <div class="chk"></div>
            <div><strong>Починить VumiOS.exe</strong><span>Пересобрать (Maintenance)</span></div>
          </div>
        </div>
      </section>

      <!-- Screen 3: installer.cc -->
      <section id="stepRun" class="installer-view hidden">
        <div id="spinner" class="spinner"></div>
        <div id="statusText" class="status-text">Подготовка...</div>
        <div id="track" class="track"><div id="runBar" class="fill"></div></div>
        <div id="doneBlock" class="hidden">
          <div id="doneTitle" class="done-title">Готово</div>
          <div id="doneDesc" class="done-desc" style="margin-top:8px;"></div>
          <div class="done-link" style="margin-top:14px;" onclick="show('step1')">Вернуться в начало</div>
        </div>
      </section>
    </main>

    <footer id="footer" class="footer">
      <div class="disclaimer">
        <div class="info-circle">i</div>
        <div>
          Vumi OS — локальное изолированное пространство разработки.<br/>
          Ваши проекты в vumi_space/projects сохраняются при удалении.
        </div>
      </div>
      <button id="nextBtn" class="next-btn" onclick="goNext()" disabled>Далее</button>
    </footer>
  </div>

  <script>
    const $ = (id) => document.getElementById(id);
    let mode = null;
    let screen = "step1";
    const instSel = { wt: true, sidebar: true, wallpaper: true, vhdx: false };
    const remSel = { rem_wt: true, rem_sidebar: true, rem_drive: true, repair: false };

    function pickMode(m) {
      if (mode === m) {
        mode = null;
        $("cardInstall").classList.remove("selected");
        $("cardRemove").classList.remove("selected");
        $("nextBtn").disabled = true;
        return;
      }
      mode = m;
      $("cardInstall").classList.toggle("selected", m === "install");
      $("cardRemove").classList.toggle("selected", m === "remove");
      $("nextBtn").disabled = false;
    }

    function toggleOpt(el) {
      const grp = el.dataset.group === "inst" ? instSel : remSel;
      const k = el.dataset.key;
      grp[k] = !grp[k];
      el.classList.toggle("checked", grp[k]);
      el.querySelector(".chk").textContent = grp[k] ? "✓" : "";
    }

    function show(name) {
      screen = name;
      ["step1", "stepInstall", "stepRemove", "stepRun"].forEach((s) => $(s).classList.add("hidden"));
      $(name).classList.remove("hidden");
      $("backBtn").classList.toggle("hide", name === "step1" || name === "stepRun");
      $("footer").classList.toggle("hidden", false);
      if (name === "step1") {
        $("nextBtn").textContent = "Далее";
        $("nextBtn").disabled = !mode;
      } else if (name === "stepInstall") {
        $("nextBtn").textContent = "Установить";
        $("nextBtn").disabled = false;
      } else if (name === "stepRemove") {
        $("nextBtn").textContent = "Выполнить";
        $("nextBtn").disabled = false;
      }
    }

    function goBack() {
      show("step1");
    }

    async function loadStatus() {
      try {
        const s = await (await fetch("/api/status")).json();
        $("descWt").textContent = s.wt ? "Уже добавлен в меню «+»" : "Добавить в меню «+»";
        $("descSidebar").textContent = s.sidebar ? "Уже закреплён слева" : "Закрепить как Linux";
        $("descWp").textContent = s.wallpaper ? "Готово к применению" : "Файл не найден";
        $("descDisk").textContent = s.disk ? "Диск V:\\ подключён" : "Отдельный том 16 ГБ";
      } catch (_) {}
    }

    async function goNext() {
      if (screen === "step1" && mode) {
        await loadStatus();
        show(mode === "install" ? "stepInstall" : "stepRemove");
        return;
      }
      if (screen === "stepInstall") {
        const q = Object.entries(instSel).filter(([, v]) => v).map(([k]) => k);
        if (!q.length) return;
        await executeQueue(q, "Установка Vumi OS...", "Vumi OS успешно настроен в Windows.");
        return;
      }
      if (screen === "stepRemove") {
        const q = Object.entries(remSel).filter(([, v]) => v).map(([k]) => k);
        if (!q.length) return;
        await executeQueue(q, "Применение изменений...", "Выбранные операции успешно выполнены.");
        return;
      }
      if (screen === "stepRun") {
        await fetch("/api/action?do=open", { method: "POST" });
      }
    }

    async function executeQueue(queue, startTitle, doneMsg) {
      show("stepRun");
      $("footer").classList.add("hidden");
      $("spinner").classList.remove("hidden");
      $("statusText").classList.remove("hidden");
      $("track").classList.remove("hidden");
      $("doneBlock").classList.add("hidden");
      $("statusText").textContent = startTitle;
      $("runBar").style.width = "0%";

      const results = [];
      for (let i = 0; i < queue.length; i++) {
        const k = queue[i];
        $("statusText").textContent = "Выполнение: " + k + "...";
        const data = await (await fetch("/api/action?do=" + encodeURIComponent(k), { method: "POST" })).json();
        results.push(data.message || "Готово");
        $("runBar").style.width = Math.round(((i + 1) / queue.length) * 100) + "%";
        await new Promise((r) => setTimeout(r, 250));
      }
      await new Promise((r) => setTimeout(r, 400));

      $("spinner").classList.add("hidden");
      $("statusText").classList.add("hidden");
      $("track").classList.add("hidden");
      $("doneDesc").textContent = results.join(" · ") || doneMsg;
      $("doneBlock").classList.remove("hidden");
      $("nextBtn").textContent = "Завершить";
      $("nextBtn").disabled = false;
      $("footer").classList.remove("hidden");
    }

    loadStatus();
  </script>
</body>
</html>
"#;

#[derive(Clone)]
struct SetupState {
    base_dir: PathBuf,
}

fn find_base_dir() -> PathBuf {
    let exe_dir = env::current_exe()
        .ok()
        .and_then(|p| p.parent().map(|d| d.to_path_buf()))
        .unwrap_or_else(|| env::current_dir().unwrap_or_else(|_| PathBuf::from(".")));
    if exe_dir.join("assets").exists() {
        return exe_dir;
    }
    if exe_dir.ends_with("release") || exe_dir.ends_with("debug") {
        if let Some(p) = exe_dir.parent().and_then(|d| d.parent()) {
            if p.join("assets").exists() {
                return p.to_path_buf();
            }
        }
    }
    env::current_dir().unwrap_or(exe_dir)
}

fn hidden_ps(script: &str) -> bool {
    Command::new("powershell")
        .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", script])
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
}

fn check_wt() -> bool {
    let Some(local) = env::var_os("LOCALAPPDATA") else { return false };
    let p = PathBuf::from(local)
        .join(r"Packages\Microsoft.WindowsTerminal_8wekyb3d8bbwe\LocalState\settings.json");
    fs::read_to_string(p)
        .map(|s| s.contains(WT_GUID) || s.contains("\"name\": \"Vumi OS\""))
        .unwrap_or(false)
}

fn check_sidebar() -> bool {
    hidden_ps(&format!(
        r#"if (Test-Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace\{}') {{ exit 0 }} else {{ exit 1 }}"#,
        CLSID
    ))
}

fn setup_wt(base: &Path) -> String {
    let exe = base.join("target").join("release").join("VumiOS.exe");
    if !exe.exists() {
        return "✗ Не найден VumiOS.exe".to_string();
    }
    let ok = Command::new(&exe)
        .arg("--wt-install")
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    if ok {
        "✓ Профиль Vumi OS добавлен в Windows Terminal (+)".to_string()
    } else {
        "✗ Ошибка настройки Windows Terminal".to_string()
    }
}

fn setup_sidebar(base: &Path) -> String {
    let icon = base.join("assets").join("vumios_icon.ico");
    let target = if Path::new(r"V:\").exists() {
        r"V:\".to_string()
    } else {
        base.join("vumi_space").to_string_lossy().to_string()
    };
    let ps = format!(
        r#"$clsid = '{clsid}';
$k = "HKCU:\Software\Classes\CLSID\$clsid";
New-Item -Path $k -Force | Out-Null;
Set-ItemProperty -Path $k -Name '(Default)' -Value 'Vumi OS';
Set-ItemProperty -Path $k -Name 'System.IsPinnedToNameSpaceTree' -Value 1 -Type DWord;
Set-ItemProperty -Path $k -Name 'SortOrderIndex' -Value 0x42 -Type DWord;
New-Item -Path "$k\DefaultIcon" -Force | Out-Null;
Set-ItemProperty -Path "$k\DefaultIcon" -Name '(Default)' -Value '{icon}';
New-Item -Path "$k\InProcServer32" -Force | Out-Null;
Set-ItemProperty -Path "$k\InProcServer32" -Name '(Default)' -Value '%SystemRoot%\system32\shell32.dll';
New-Item -Path "$k\Instance" -Force | Out-Null;
Set-ItemProperty -Path "$k\Instance" -Name 'CLSID' -Value '{{0E5AAE11-A475-4c5b-AB00-C66DE400274E}}';
New-Item -Path "$k\Instance\InitPropertyBag" -Force | Out-Null;
Set-ItemProperty -Path "$k\Instance\InitPropertyBag" -Name 'Attributes' -Value 0x11 -Type DWord;
Set-ItemProperty -Path "$k\Instance\InitPropertyBag" -Name 'TargetFolderPath' -Value '{target}';
New-Item -Path "$k\ShellFolder" -Force | Out-Null;
Set-ItemProperty -Path "$k\ShellFolder" -Name 'FolderValueFlags' -Value 0x28 -Type DWord;
Set-ItemProperty -Path "$k\ShellFolder" -Name 'Attributes' -Value 0xF080004D -Type DWord;
$ns = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace\$clsid";
New-Item -Path $ns -Force | Out-Null;
Set-ItemProperty -Path $ns -Name '(Default)' -Value 'Vumi OS';
$h = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\HideDesktopIcons\NewStartPanel';
New-Item -Path $h -Force | Out-Null;
Set-ItemProperty -Path $h -Name $clsid -Value 1 -Type DWord;
ie4uinit.exe -show"#,
        clsid = CLSID,
        icon = icon.to_string_lossy().replace('\'', "''"),
        target = target.replace('\'', "''")
    );
    if hidden_ps(&ps) {
        "✓ Vumi OS закреплён в левой панели Проводника".to_string()
    } else {
        "✗ Ошибка добавления в Проводник".to_string()
    }
}

fn setup_wallpaper(base: &Path) -> String {
    let wp = base.join("assets").join("vumi_wallpaper.png");
    if !wp.exists() {
        return "✗ Файл обоев не найден".to_string();
    }
    #[cfg(windows)]
    {
        use std::os::windows::ffi::OsStrExt;
        let wide: Vec<u16> = wp
            .as_os_str()
            .encode_wide()
            .chain(std::iter::once(0))
            .collect();
        let res = unsafe { SystemParametersInfoW(0x0014, 0, wide.as_ptr(), 0x01 | 0x02) };
        if res != 0 {
            return "✓ Обои Vumi OS применены на рабочий стол".to_string();
        }
    }
    "✗ Не удалось применить обои".to_string()
}

fn setup_vhdx(base: &Path) -> String {
    let script = base.join("create_vumi_disk.ps1");
    if !script.exists() {
        return "✗ create_vumi_disk.ps1 не найден".to_string();
    }
    let _ = Command::new("powershell")
        .args(["-NoProfile", "-ExecutionPolicy", "Bypass", "-File"])
        .arg(&script)
        .spawn();
    "→ Запущен мастер создания диска V:\\ (.VHDX, 16 ГБ)".to_string()
}

fn remove_wt() -> String {
    let ps = format!(
        r#"$wt = "$env:LOCALAPPDATA\Packages\Microsoft.WindowsTerminal_8wekyb3d8bbwe\LocalState\settings.json";
if (Test-Path $wt) {{
  Copy-Item $wt "$wt.vumi.uninstall.bak" -Force;
  $j = Get-Content -Raw -Encoding UTF8 $wt | ConvertFrom-Json;
  $j.profiles.list = @($j.profiles.list | Where-Object {{ $_.guid -ne '{guid}' -and $_.name -ne 'Vumi OS' }});
  $j | ConvertTo-Json -Depth 12 | Set-Content -Path $wt -Encoding UTF8;
}}"#,
        guid = WT_GUID
    );
    if hidden_ps(&ps) {
        "✓ Профиль Vumi OS удалён из Windows Terminal".to_string()
    } else {
        "✗ Ошибка удаления профиля".to_string()
    }
}

fn remove_sidebar() -> String {
    let ps = format!(
        r#"$clsid = '{clsid}';
Remove-Item -Path "HKCU:\Software\Classes\CLSID\$clsid" -Recurse -Force -ErrorAction SilentlyContinue;
Remove-Item -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Desktop\NameSpace\$clsid" -Recurse -Force -ErrorAction SilentlyContinue;
Remove-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\HideDesktopIcons\NewStartPanel' -Name $clsid -ErrorAction SilentlyContinue;
ie4uinit.exe -show"#,
        clsid = CLSID
    );
    if hidden_ps(&ps) {
        "✓ Пункт Vumi OS удалён из Проводника".to_string()
    } else {
        "✗ Ошибка удаления из Проводника".to_string()
    }
}

fn remove_drive() -> String {
    let ps = r#"Remove-Item -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\DriveIcons\V' -Recurse -Force -ErrorAction SilentlyContinue; subst V: /D 2>$null | Out-Null; ie4uinit.exe -show"#;
    if hidden_ps(ps) {
        "✓ Иконка и subst V: очищены".to_string()
    } else {
        "✗ Ошибка очистки диска V:".to_string()
    }
}

fn repair_vumi(base: &Path) -> String {
    let ok = Command::new("cargo")
        .args(["build", "--release", "--bin", "VumiOS"])
        .current_dir(base)
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    let _ = hidden_ps("ie4uinit.exe -show");
    if ok {
        "✓ VumiOS.exe пересобран".to_string()
    } else {
        "✗ Не удалось пересобрать VumiOS.exe (возможно, он запущен)".to_string()
    }
}

fn open_app_window(url: &str) {
    let candidates = [
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
        r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
    ];
    let profile_dir = env::temp_dir().join("vumi_millennium_ui");
    for browser in candidates {
        if Path::new(browser).exists() {
            let _ = Command::new(browser)
                .arg(format!("--app={}", url))
                .arg("--window-size=700,475")
                .arg(format!("--user-data-dir={}", profile_dir.display()))
                .arg("--no-first-run")
                .arg("--disable-extensions")
                .spawn();
            return;
        }
    }
    let _ = Command::new("cmd").args(["/C", "start", "", url]).spawn();
}

fn send_resp(stream: &mut TcpStream, code: u16, ctype: &str, body: &[u8]) -> std::io::Result<()> {
    let reason = if code == 200 { "OK" } else { "Not Found" };
    let head = format!(
        "HTTP/1.1 {} {}\r\nContent-Type: {}\r\nContent-Length: {}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
        code, reason, ctype, body.len()
    );
    stream.write_all(head.as_bytes())?;
    stream.write_all(body)?;
    stream.flush()
}

fn json_esc(s: &str) -> String {
    s.replace('\\', "\\\\").replace('"', "\\\"")
}

fn handle(mut stream: TcpStream, state: &SetupState) -> std::io::Result<()> {
    stream.set_read_timeout(Some(Duration::from_secs(5)))?;
    let mut reader = BufReader::new(stream.try_clone()?);
    let mut req_line = String::new();
    if reader.read_line(&mut req_line)? == 0 {
        return Ok(());
    }
    let parts: Vec<&str> = req_line.trim().split_whitespace().collect();
    if parts.len() < 2 {
        return Ok(());
    }
    let full = parts[1];
    let (path, query) = full.split_once('?').unwrap_or((full, ""));
    let mut clen = 0usize;
    loop {
        let mut line = String::new();
        if reader.read_line(&mut line)? == 0 || line == "\r\n" || line == "\n" {
            break;
        }
        if let Some((k, v)) = line.split_once(':') {
            if k.trim().eq_ignore_ascii_case("content-length") {
                clen = v.trim().parse().unwrap_or(0);
            }
        }
    }
    if clen > 0 {
        let mut discard = vec![0u8; clen.min(65536)];
        let _ = reader.read_exact(&mut discard);
    }

    match path {
        "/" => send_resp(&mut stream, 200, "text/html; charset=utf-8", SETUP_HTML.as_bytes()),
        "/icon.png" => {
            let b = fs::read(state.base_dir.join("assets").join("vumios_icon.png")).unwrap_or_default();
            send_resp(&mut stream, 200, "image/png", &b)
        }
        "/api/status" => {
            let json = format!(
                r#"{{"wt":{},"sidebar":{},"wallpaper":{},"disk":{}}}"#,
                check_wt(),
                check_sidebar(),
                state.base_dir.join("assets").join("vumi_wallpaper.png").exists(),
                Path::new(r"V:\").exists()
            );
            send_resp(&mut stream, 200, "application/json; charset=utf-8", json.as_bytes())
        }
        "/api/action" => {
            let action = query.strip_prefix("do=").unwrap_or("");
            let msg = match action {
                "wt" => setup_wt(&state.base_dir),
                "sidebar" => setup_sidebar(&state.base_dir),
                "wallpaper" => setup_wallpaper(&state.base_dir),
                "vhdx" => setup_vhdx(&state.base_dir),
                "rem_wt" => remove_wt(),
                "rem_sidebar" => remove_sidebar(),
                "rem_drive" => remove_drive(),
                "repair" => repair_vumi(&state.base_dir),
                "open" => {
                    let _ = Command::new("wt.exe").args(["-p", WT_GUID]).spawn();
                    "→ Открытие Vumi OS...".to_string()
                }
                _ => "Неизвестное действие".to_string(),
            };
            let json = format!(r#"{{"message":"{}"}}"#, json_esc(&msg));
            send_resp(&mut stream, 200, "application/json; charset=utf-8", json.as_bytes())
        }
        _ => send_resp(&mut stream, 404, "text/plain", b"Not found"),
    }
}

fn bind_server() -> (TcpListener, u16) {
    for p in DEFAULT_PORT..DEFAULT_PORT + 20 {
        if let Ok(l) = TcpListener::bind(("127.0.0.1", p)) {
            return (l, p);
        }
    }
    let l = TcpListener::bind(("127.0.0.1", 0)).expect("bind failed");
    let p = l.local_addr().unwrap().port();
    (l, p)
}

fn main() {
    let args: Vec<String> = env::args().collect();
    let state = Arc::new(SetupState {
        base_dir: find_base_dir(),
    });

    if args.iter().any(|a| a == "--self-test") {
        let _ = fs::write(state.base_dir.join("setup_ok.txt"), "OK");
        return;
    }

    let no_open = args.iter().any(|a| a == "--no-open");
    let (listener, port) = bind_server();
    let url = format!("http://127.0.0.1:{}", port);

    if !no_open {
        let u = url.clone();
        thread::spawn(move || {
            thread::sleep(Duration::from_millis(250));
            open_app_window(&u);
        });
    }

    for stream in listener.incoming().flatten() {
        let st = Arc::clone(&state);
        thread::spawn(move || {
            let _ = handle(stream, &st);
        });
    }
}
