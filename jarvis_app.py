import base64
import io
import json
import os
import subprocess
import sys
import threading
import urllib.request
from pathlib import Path

from PIL import ImageGrab
from PyQt6.QtCore import Qt, QTimer, pyqtSignal, QObject
from PyQt6.QtGui import QColor, QFont, QIcon, QPainter, QRadialGradient
from PyQt6.QtWidgets import (
    QApplication,
    QCheckBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QTextEdit,
    QVBoxLayout,
    QWidget,
)

BASE_DIR = Path(__file__).resolve().parent
ICON_PATH = BASE_DIR / "assets" / "vumios_icon.ico"
GEMINI_URL = "https://generativelanguage.googleapis.com/v1beta/interactions"
GEMINI_MODEL = "gemini-3-flash-preview"


def key_file_path() -> Path:
    v_home = Path(r"V:\home")
    if v_home.exists():
        return v_home / ".gemini_key"
    return BASE_DIR / "vumi_space" / "home" / ".gemini_key"


def read_api_key() -> str:
    env_k = os.environ.get("GEMINI_API_KEY", "").strip()
    if env_k:
        return env_k
    kp = key_file_path()
    if kp.exists():
        return kp.read_text(encoding="utf-8", errors="ignore").strip()
    return ""


def save_api_key(key: str) -> None:
    kp = key_file_path()
    kp.parent.mkdir(parents=True, exist_ok=True)
    kp.write_text(key.strip(), encoding="utf-8")


def capture_screen_b64() -> str:
    img = ImageGrab.grab()
    w, h = img.size
    nw = 1024
    nh = int(h * (nw / max(1, w)))
    img = img.resize((nw, nh))
    buf = io.BytesIO()
    img.convert("RGB").save(buf, format="JPEG", quality=70)
    return base64.b64encode(buf.getvalue()).decode("ascii")


def ask_gemini(prompt: str, api_key: str, with_screen: bool) -> str:
    content = []
    if with_screen:
        try:
            content.append({
                "type": "image",
                "mime_type": "image/jpeg",
                "data": capture_screen_b64(),
            })
        except Exception:
            pass
    sys_note = (
        "Ты JARVIS — стильный умный ассистент внутри Vymi OS (Windows 11). "
        "Отвечай кратко, по делу и дружелюбно на русском языке (1-3 предложения). "
        "Если пользователь прикрепил экран — учитывай то, что видишь на нём.\n\n"
    )
    content.append({"type": "text", "text": sys_note + prompt})

    payload = json.dumps({"model": GEMINI_MODEL, "input": content}).encode("utf-8")
    req = urllib.request.Request(
        GEMINI_URL,
        data=payload,
        method="POST",
        headers={
            "Content-Type": "application/json; charset=utf-8",
            "x-goog-api-key": api_key,
        },
    )
    with urllib.request.urlopen(req, timeout=20) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    for step in reversed(data.get("steps", [])):
        if step.get("type") == "model_output":
            parts = [c.get("text", "") for c in step.get("content", []) if c.get("text")]
            if parts:
                return "".join(parts).strip()
    return "Ответ получен, но текст пуст."


def try_local_action(text: str) -> str | None:
    low = text.lower().strip()
    if low in ("калькулятор", "открой калькулятор", "calc"):
        subprocess.Popen(["calc.exe"])
        return "Открываю калькулятор."
    if low in ("блокнот", "открой блокнот", "notepad"):
        subprocess.Popen(["notepad.exe"])
        return "Открываю блокнот."
    if "песочниц" in low or "sandbox" in low:
        wsb = BASE_DIR / "VymiOS_Sandbox.wsb"
        if wsb.exists():
            subprocess.Popen([r"C:\Windows\System32\WindowsSandbox.exe", str(wsb)])
            return "Запускаю изолированную песочницу Vymi Sandbox."
    if "диск v" in low or low == "v:":
        target = r"V:\\" if Path(r"V:\\").exists() else str(BASE_DIR / "vumi_space")
        subprocess.Popen(["explorer.exe", target])
        return f"Открываю {target}."
    if "welcome" in low:
        subprocess.Popen([str(BASE_DIR / "VymiWelcome.exe")])
        return "Открываю Vymi Welcome."
    if "setup" in low or "настройк" in low:
        subprocess.Popen([str(BASE_DIR / "VymiSetup.exe")])
        return "Открываю Vymi Setup."
    if "vs code" in low or "vscode" in low:
        subprocess.Popen(["cmd", "/C", "code", r"V:\projects"])
        return "Открываю V:\\projects в VS Code."
    return None


def speak_async(text: str) -> None:
    def _run():
        safe = text.replace("'", "''")
        ps = (
            "Add-Type -AssemblyName System.Speech;"
            "$s=New-Object System.Speech.Synthesis.SpeechSynthesizer;"
            f"$s.Rate=1;$s.Speak('{safe}');$s.Dispose()"
        )
        try:
            subprocess.run(
                ["powershell", "-NoProfile", "-Command", ps],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0,
            )
        except Exception:
            pass

    threading.Thread(target=_run, daemon=True).start()


class OrbWidget(QWidget):
    """Sleek animated glowing JARVIS orb."""

    def __init__(self):
        super().__init__()
        self.setFixedSize(56, 56)
        self.phase = 0.0
        self.active = False
        self.timer = QTimer(self)
        self.timer.timeout.connect(self._tick)
        self.timer.start(35)

    def _tick(self):
        self.phase += 0.14 if self.active else 0.05
        self.update()

    def paintEvent(self, _):
        import math

        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        pulse = 0.5 + 0.5 * math.sin(self.phase)
        cx, cy = self.width() / 2, self.height() / 2
        r = 18 + pulse * (5.5 if self.active else 2.5)
        grad = QRadialGradient(cx, cy, r + 8)
        if self.active:
            grad.setColorAt(0.0, QColor(224, 242, 254, 255))
            grad.setColorAt(0.45, QColor(96, 205, 255, 220))
            grad.setColorAt(1.0, QColor(59, 130, 246, 0))
        else:
            grad.setColorAt(0.0, QColor(244, 244, 245, 235))
            grad.setColorAt(0.45, QColor(148, 163, 184, 150))
            grad.setColorAt(1.0, QColor(39, 39, 42, 0))
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(grad)
        p.drawEllipse(int(cx - r - 6), int(cy - r - 6), int((r + 6) * 2), int((r + 6) * 2))


class Signals(QObject):
    reply = pyqtSignal(str)
    mic_text = pyqtSignal(str)
    busy = pyqtSignal(bool)


class JarvisWindow(QWidget):
    def __init__(self):
        super().__init__()
        self.signals = Signals()
        self.signals.reply.connect(self._on_reply)
        self.signals.mic_text.connect(self._on_mic_text)
        self.signals.busy.connect(self._on_busy)

        self.setWindowTitle("JARVIS — Vymi OS")
        if ICON_PATH.exists():
            self.setWindowIcon(QIcon(str(ICON_PATH)))
        self.resize(520, 620)
        self.setWindowFlags(self.windowFlags() | Qt.WindowType.WindowStaysOnTopHint)
        self.setStyleSheet("""
            QWidget {
                background-color: #0e1015;
                color: #f4f4f5;
                font-family: "Segoe UI", sans-serif;
            }
            QTextEdit {
                background-color: #14171f;
                border: 1px solid #262b38;
                border-radius: 14px;
                padding: 14px;
                font-size: 13.5px;
                line-height: 1.45;
                color: #e4e4e7;
            }
            QLineEdit {
                background-color: #171a24;
                border: 1px solid #2d3344;
                border-radius: 12px;
                padding: 11px 14px;
                font-size: 14px;
                color: #f4f4f5;
            }
            QLineEdit:focus { border-color: #60cdff; }
            QPushButton {
                background-color: #1e2230;
                border: 1px solid #30364a;
                border-radius: 12px;
                padding: 10px 15px;
                font-size: 13px;
                font-weight: 600;
                color: #f4f4f5;
            }
            QPushButton:hover { background-color: #282d3f; border-color: #60cdff; }
            QPushButton#primary {
                background-color: #f4f4f5;
                color: #0b0c10;
                border: none;
            }
            QPushButton#primary:hover { background-color: #ffffff; }
            QCheckBox { color: #a1a1aa; font-size: 12.5px; spacing: 7px; }
        """)

        root = QVBoxLayout(self)
        root.setContentsMargins(20, 18, 20, 18)
        root.setSpacing(12)

        # Header with animated orb + title
        hdr = QHBoxLayout()
        self.orb = OrbWidget()
        hdr.addWidget(self.orb)
        tbox = QVBoxLayout()
        tbox.setSpacing(2)
        title = QLabel("JARVIS")
        title.setFont(QFont("Segoe UI", 17, QFont.Weight.Bold))
        self.subtitle = QLabel("Vymi OS  ·  Gemini AI  ·  Готов")
        self.subtitle.setStyleSheet("color: #8b93a7; font-size: 12px;")
        tbox.addWidget(title)
        tbox.addWidget(self.subtitle)
        hdr.addLayout(tbox)
        hdr.addStretch()
        self.chk_screen = QCheckBox("Видеть экран")
        self.chk_screen.setChecked(True)
        hdr.addWidget(self.chk_screen)
        root.addLayout(hdr)

        # Optional first-run API key bar (only shown if no key is configured)
        self.key_bar = QWidget()
        krow = QHBoxLayout(self.key_bar)
        krow.setContentsMargins(0, 0, 0, 0)
        self.key_input = QLineEdit()
        self.key_input.setPlaceholderText("Вставьте Gemini API ключ для настройки...")
        self.key_input.setEchoMode(QLineEdit.EchoMode.Password)
        btn_save_k = QPushButton("Сохранить")
        btn_save_k.setObjectName("primary")
        btn_save_k.clicked.connect(self._save_key)
        krow.addWidget(self.key_input)
        krow.addWidget(btn_save_k)
        self.key_bar.setVisible(not bool(read_api_key()))
        root.addWidget(self.key_bar)

        # Chat history
        self.chat = QTextEdit()
        self.chat.setReadOnly(True)
        root.addWidget(self.chat, 1)

        # Options row
        opt = QHBoxLayout()
        self.chk_voice = QCheckBox("Озвучивать ответы")
        self.chk_voice.setChecked(True)
        opt.addWidget(self.chk_voice)
        opt.addStretch()
        btn_clear = QPushButton("Очистить")
        btn_clear.clicked.connect(self.chat.clear)
        opt.addWidget(btn_clear)
        root.addLayout(opt)

        # Input row
        row = QHBoxLayout()
        row.setSpacing(8)
        self.input = QLineEdit()
        self.input.setPlaceholderText("Спросите что угодно или скажите команду...")
        self.input.returnPressed.connect(self._send)
        self.btn_mic = QPushButton("Голос")
        self.btn_mic.clicked.connect(self._start_mic)
        self.btn_send = QPushButton("Отправить")
        self.btn_send.setObjectName("primary")
        self.btn_send.clicked.connect(self._send)
        row.addWidget(self.input, 1)
        row.addWidget(self.btn_mic)
        row.addWidget(self.btn_send)
        root.addLayout(row)

        self._append("JARVIS", "Привет! Я готов. Могу отвечать голосом, видеть экран и запускать приложения Vymi OS.")

    def _save_key(self):
        k = self.key_input.text().strip()
        if not k:
            return
        save_api_key(k)
        self.key_bar.setVisible(False)
        self._append("Система", "Gemini API ключ сохранён локально.")

    def _append(self, who: str, text: str):
        color = "#60cdff" if who == "JARVIS" else ("#a1a1aa" if who == "Система" else "#f4f4f5")
        safe = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace("\n", "<br>")
        self.chat.append(f'<div style="margin-bottom:8px;"><b style="color:{color};">{who}</b><br>{safe}</div>')

    def _on_busy(self, busy: bool):
        self.orb.active = busy
        self.btn_send.setEnabled(not busy)
        self.btn_mic.setEnabled(not busy)
        self.subtitle.setText("Думаю / слушаю..." if busy else "Vymi OS  ·  Gemini AI  ·  Готов")

    def _on_reply(self, text: str):
        self._append("JARVIS", text)
        if self.chk_voice.isChecked():
            speak_async(text)

    def _on_mic_text(self, text: str):
        if not text:
            self._append("Система", "Речь не распознана. Проверьте микрофон.")
            return
        self.input.setText(text)
        self._send()

    def _start_mic(self):
        self.signals.busy.emit(True)

        def _listen():
            ps = (
                "Add-Type -AssemblyName System.Speech;"
                "$r=New-Object System.Speech.Recognition.SpeechRecognitionEngine;"
                "$r.LoadGrammar((New-Object System.Speech.Recognition.DictationGrammar));"
                "$r.SetInputToDefaultAudioDevice();"
                "$res=$r.Recognize([TimeSpan]::FromSeconds(7));"
                "[Console]::OutputEncoding=[System.Text.Encoding]::UTF8;"
                "if($res){Write-Output $res.Text};$r.Dispose()"
            )
            txt = ""
            try:
                p = subprocess.run(
                    ["powershell", "-NoProfile", "-Command", ps],
                    capture_output=True,
                    text=True,
                    encoding="utf-8",
                    timeout=12,
                    creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0,
                )
                txt = (p.stdout or "").strip()
            except Exception:
                pass
            self.signals.busy.emit(False)
            self.signals.mic_text.emit(txt)

        threading.Thread(target=_listen, daemon=True).start()

    def _send(self):
        q = self.input.text().strip()
        if not q:
            return
        self.input.clear()
        self._append("Вы", q)

        local = try_local_action(q)
        if local:
            self._on_reply(local)
            return

        key = read_api_key()
        if not key:
            self.key_bar.setVisible(True)
            self._append("Система", "Введите Gemini API ключ сверху.")
            return

        with_screen = self.chk_screen.isChecked()
        self.signals.busy.emit(True)

        def _work():
            try:
                ans = ask_gemini(q, key, with_screen)
            except Exception as e:
                ans = f"Ошибка Gemini API: {e}"
            self.signals.busy.emit(False)
            self.signals.reply.emit(ans)

        threading.Thread(target=_work, daemon=True).start()


def main():
    app = QApplication(sys.argv)
    if ICON_PATH.exists():
        app.setWindowIcon(QIcon(str(ICON_PATH)))
    w = JarvisWindow()
    w.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
