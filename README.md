<div align="center">
  <img src="assets/vumios_logo.svg" width="110" alt="Vymi OS Logo" />
  <h1>VYMI OS</h1>
  <p><strong>Изолированное пространство разработки для Windows 11</strong></p>
  <p>Все языки программирования, виртуальный диск <code>V:\</code>, аппаратная песочница и нативный установщик — в одном лёгком пакете.</p>

  <p>
    <a href="https://github.com/speed43347/VymiOS/releases/latest">
      <img src="https://img.shields.io/github/v/release/speed43347/VymiOS?style=flat-square&color=18181b&label=release" alt="Latest Release" />
    </a>
    <img src="https://img.shields.io/badge/platform-Windows%2011-27272a?style=flat-square" alt="Windows 11" />
    <img src="https://img.shields.io/badge/stack-Rust%20%2B%20C%2B%2B17-3f3f46?style=flat-square" alt="Rust + C++17" />
    <img src="https://img.shields.io/badge/updates-.vymi%20package-52525b?style=flat-square" alt=".vymi updates" />
  </p>

  <p>
    <a href="https://github.com/speed43347/VymiOS/releases/latest/download/VymiSetup.exe">
      <strong>⬇ Скачать VymiSetup.exe (v0.98.5)</strong>
    </a>
    &nbsp;•&nbsp;
    <a href="https://github.com/speed43347/VymiOS/releases">Все релизы</a>
  </p>
</div>

<p align="center">
  <img src="assets/vymi_banner.png" alt="Vymi OS Banner" width="100%" />
</p>

---

## ✨ Возможности

| Компонент | Описание |
| --- | --- |
| **`VymiSetup.exe`** | Автономный нативный C++17 установщик (в стиле Millennium Installer). Включает внутри себя `VymiOS.exe`, `VymiWelcome.exe` и встроенную иконку `V/`. Поддерживает установку, обслуживание, удаление, выбор диска/папки для `.VHDX` и выделенное окно обновления `-update`. |
| **`VymiWelcome.exe`** | Нативное Windows 11 Fluent UI / WinUI 3 приложение («Добро пожаловать в Vymi OS») с Mica-фоном, чёрным баннером, плавно вращающимся 3D ASCII-логотипом `V/` и быстрыми действиями. |
| **`VymiOS.exe`** | Терминальная оболочка на чистом Rust (`vymi@os`) с анимацией загрузки `V/`, поддержкой Windows Terminal **`+`**, приоритетным поиском портативных языков в `V:\toolchains\` и автообновлением через `.vymi`. |
| **`Vymi Sandbox`** | Профиль настоящей аппаратно-изолированной **Windows Sandbox** (`.wsb`): сеть, буфер обмена, камера, микрофон и принтеры отключены, папка `vumi_space` доступна только на чтение (`ReadOnly`). |
| **Диск `V:\` (`.VHDX`)** | Отдельный динамический виртуальный диск на 16 ГБ (расширяется без потери данных), с автоподключением при запуске Windows (`VumiOS_AutoMount`). |

---

## 🚀 Быстрый старт

1. Скачай один файл **[`VymiSetup.exe`](https://github.com/speed43347/VymiOS/releases/latest/download/VymiSetup.exe)** со страницы релизов.
2. Запусти и выбери **«Установить»**:
   - **Windows Terminal (+)** — добавит профиль `Vymi OS` рядом с PowerShell, CMD и Ubuntu (стартовая папка `V:\`).
   - **Vymi Welcome + Поиск** — распакует `VymiWelcome.exe` и `VymiOS.exe` и добавит все ярлыки в меню **Пуск / Поиск Windows**.
   - **Песочница Vymi OS** — создаст ярлык `Vymi Sandbox` с отдельной иконкой.
   - **Диск `V:\` (.VHDX)** — выбери любой диск/папку для создания виртуального тома.

---

## ⌨️ Команды внутри `Vymi OS`

| Команда | Действие |
| --- | --- |
| `/python`, `/node` (`/js`), `/rust`, `/go`, `/java`, `/php`, `/c`, `/cpp`, `/ruby`, `/lua` | Запуск интерпретатора/компилятора (приоритет `V:\toolchains\`, затем системный `PATH`) |
| `/langs` | Показать доступные языки, версии и источник (`[V:\]` или `[система]`) |
| `/install <язык>` | Установить недостающий язык через `winget` |
| `/run <файл>` | Запустить файл по расширению |
| `/app <имя> [арг]` | Открыть приложение в отдельном окне с окружением на `V:\` |
| `/apps` | Показать приложения из `vumi_space/apps` |
| `/ls`, `/new <файл>`, `/cat <файл>` | Работа с файлами в `V:\projects` |
| `/sandbox` | Запустить аппаратно-изолированную песочницу (`Windows Sandbox`) |
| `/spin` (`/donut`) | Запустить 3D-вращающийся ASCII-логотип `V/` |
| `/mount` / `/unmount` | Подключить или отключить виртуальный диск `V:\` |
| `/update` | Проверить `VymiUpdate.vymi` и обновиться через `VymiSetup.exe -update` |
| `/status`, `/wt-install`, `/setup`, `/clear`, `/help`, `/exit` | Системные команды |

---

## 🔄 Система обновлений (`.vymi`)

Каждое обновление публикуется на GitHub Releases с двумя файлами:
- **`VymiSetup.exe`** — автономный установщик новой версии.
- **`VymiUpdate.vymi`** — бинарный пакет-манифест с сигнатурой `VYMI\x01`, версией и списком файлов.

При запуске (или по команде `/update`) `VymiOS.exe` проверяет свежий `VymiUpdate.vymi` (с защитой от кэша CDN) и предлагает:
1. **Обновить** — скачивает новый `VymiSetup.exe` и открывает отдельное окно **`VymiSetup.exe -update`** с автоперезапуском.
2. **Попозже** — пропускает проверку до следующего раза.
3. **На другую версию** — позволяет выбрать и установить любую версию из GitHub Releases.

---

## 🛡️ О безопасности

- **Диск `V:\` (`.VHDX`)** перенаправляет `HOME`, `USERPROFILE`, `APPDATA`, `LOCALAPPDATA`, `TEMP`, `TMP` и рабочую папку внутрь `V:\` — это удобно для разработки и порядка, но **не защищает от вирусов**.
- Для запуска подозрительных файлов используйте только **`Vymi Sandbox`** (`/sandbox` или ярлык `Vymi Sandbox`), работающий поверх гипервизора **Windows Sandbox**.

---

## 📁 Структура репозитория

```text
VymiOS/
├── src/                      # Rust: терминальная оболочка vymi@os, 3D V/, автообновление
├── native_setup/             # C++17 Win32: автономный установщик VymiSetup.exe
├── native_welcome/           # C++17 Win32: Fluent UI центр VymiWelcome.exe
├── assets/                   # Логотип V/, иконки (.ico/.png/.svg), баннер, обои, .rc
├── create_vumi_disk.ps1      # Создание динамического V:\ (.VHDX)
├── mount_vumi_disk.ps1       # Подключение V:\ и задача автозапуска VumiOS_AutoMount
├── expand_vumi_disk.ps1      # Расширение .VHDX без потери данных
├── set_drive_icon_all_users.ps1 # Установка иконки V:\ в HKLM + autorun.inf
├── VymiOS_Sandbox.wsb        # Конфиг песочницы (без сети, ReadOnly)
├── VymiOS_Sandbox_Net.wsb    # Конфиг песочницы (с сетью, ReadOnly)
└── vymi.cmd                  # Консольный лаунчер
```
