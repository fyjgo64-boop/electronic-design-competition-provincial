#!/usr/bin/env python3
"""H题第一问：树莓派5实时图传、完整录像与回放一体化接收端。

显示由 libVLC 完成，录像由独立 FFmpeg 进程无转码写入 MPEG-TS。
二者使用独立 RTSP 连接，避免显示窗口异常导致录像同时丢失。
"""

from __future__ import annotations

import argparse
import datetime as dt
import ipaddress
import json
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import time
import urllib.parse
from concurrent.futures import ThreadPoolExecutor, as_completed
from typing import Optional

import vlc
from PySide6.QtCore import QLockFile, QStandardPaths, QTimer, Qt
from PySide6.QtGui import QColor, QFont, QPalette
from PySide6.QtWidgets import (
    QApplication,
    QDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QPushButton,
    QSizePolicy,
    QVBoxLayout,
    QWidget,
)


DEFAULT_URL = "auto"
KNOWN_MAIX_HOSTS = ("maixcam2-9d05.local", "maixcam2.local")
RTSP_PORT = 8554
APP_DIR = pathlib.Path.home() / ".local" / "share" / "h-video-receiver"
CONFIG_PATH = pathlib.Path.home() / ".config" / "h-video-receiver" / "config.json"
RECORD_DIR = pathlib.Path.home() / "H_Video" / "recordings"
LOG_DIR = pathlib.Path.home() / "H_Video" / "logs"
MIN_VALID_BYTES = 64 * 1024


def tcp_open(host: str, port: int = RTSP_PORT, timeout: float = 0.8) -> bool:
    try:
        with socket.create_connection((host, port), timeout=timeout):
            return True
    except OSError:
        return False


def active_ipv4_networks() -> list[ipaddress.IPv4Network]:
    """Read active /24-or-smaller LANs without requiring netifaces."""
    try:
        data = json.loads(
            subprocess.check_output(
                ["ip", "-j", "-4", "address", "show", "up"], text=True
            )
        )
    except (OSError, ValueError, subprocess.CalledProcessError):
        return []
    networks: list[ipaddress.IPv4Network] = []
    for interface in data:
        if interface.get("ifname") == "lo":
            continue
        for address in interface.get("addr_info", []):
            if address.get("scope") != "global":
                continue
            try:
                network = ipaddress.ip_network(
                    f"{address['local']}/{address['prefixlen']}", strict=False
                )
            except (KeyError, ValueError):
                continue
            if network.num_addresses <= 256 and network not in networks:
                networks.append(network)
    return networks


def discover_rtsp_url(requested: str) -> Optional[str]:
    """Resolve a configured URL, then mDNS, then scan the directly attached LAN."""
    candidates: list[str] = []
    if requested and requested != "auto":
        candidates.append(requested)
    candidates.extend(f"rtsp://{host}:{RTSP_PORT}/live" for host in KNOWN_MAIX_HOSTS)
    for url in candidates:
        host = urllib.parse.urlparse(url).hostname
        if host and tcp_open(host, RTSP_PORT, 1.5):
            return url

    hosts: list[str] = []
    for network in active_ipv4_networks():
        hosts.extend(str(host) for host in network.hosts())
    with ThreadPoolExecutor(max_workers=48) as pool:
        probes = {pool.submit(tcp_open, host): host for host in hosts}
        for probe in as_completed(probes):
            if probe.result():
                return f"rtsp://{probes[probe]}:{RTSP_PORT}/live"
    return None


def load_config() -> dict:
    defaults = {
        "rtsp_url": DEFAULT_URL,
        "auto_record": True,
        "network_cache_ms": 250,
        "record_dir": str(RECORD_DIR),
    }
    try:
        loaded = json.loads(CONFIG_PATH.read_text(encoding="utf-8"))
        if isinstance(loaded, dict):
            defaults.update(loaded)
    except (FileNotFoundError, OSError, ValueError):
        pass
    return defaults


def safe_sync() -> None:
    try:
        os.sync()
    except (AttributeError, OSError):
        pass


class VideoSurface(QFrame):
    def __init__(self) -> None:
        super().__init__()
        self.setAttribute(Qt.WidgetAttribute.WA_NativeWindow, True)
        self.setAttribute(Qt.WidgetAttribute.WA_OpaquePaintEvent, True)
        self.setStyleSheet("background:#000000; border:2px solid #303640;")
        self.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding)


class RecordingsDialog(QDialog):
    def __init__(self, parent: "ReceiverWindow") -> None:
        super().__init__(parent)
        self.receiver = parent
        self.setWindowTitle("录像列表")
        self.resize(760, 520)
        layout = QVBoxLayout(self)
        title = QLabel("已保存录像（双击回放）")
        title.setFont(QFont("Sans", 18, QFont.Weight.Bold))
        layout.addWidget(title)
        self.list = QListWidget()
        self.list.setFont(QFont("Monospace", 13))
        layout.addWidget(self.list)
        buttons = QHBoxLayout()
        replay = QPushButton("回放所选")
        replay.clicked.connect(self.replay_selected)
        close = QPushButton("关闭")
        close.clicked.connect(self.accept)
        buttons.addWidget(replay)
        buttons.addStretch(1)
        buttons.addWidget(close)
        layout.addLayout(buttons)
        self.list.itemDoubleClicked.connect(lambda _item: self.replay_selected())
        self.refresh()

    def refresh(self) -> None:
        self.list.clear()
        for path in self.receiver.record_files(newest_first=True):
            size_mb = path.stat().st_size / 1024 / 1024
            item = QListWidgetItem(f"{path.name}    {size_mb:.1f} MB")
            item.setData(Qt.ItemDataRole.UserRole, str(path))
            self.list.addItem(item)

    def replay_selected(self) -> None:
        item = self.list.currentItem()
        if item is None:
            return
        self.receiver.replay(pathlib.Path(item.data(Qt.ItemDataRole.UserRole)))
        self.accept()


class ReceiverWindow(QMainWindow):
    def __init__(self, url: str, auto_record: bool, cache_ms: int, record_dir: pathlib.Path) -> None:
        super().__init__()
        self.requested_url = url
        self.url = ""
        self.cache_ms = int(cache_ms)
        self.record_dir = record_dir
        self.record_dir.mkdir(parents=True, exist_ok=True)
        LOG_DIR.mkdir(parents=True, exist_ok=True)

        self.record_process: Optional[subprocess.Popen] = None
        self.record_path: Optional[pathlib.Path] = None
        self.record_log = None
        self.record_started_monotonic = 0.0
        self.auto_record_armed = bool(auto_record)
        self.mode = "LIVE"
        self.last_player_restart = 0.0
        self.last_record_restart = 0.0

        self.setWindowTitle("H题摆球位置监测图传接收端")
        self.setMinimumSize(620, 420)
        self._build_ui()

        self.vlc_instance = vlc.Instance(
            "--no-video-title-show",
            "--rtsp-tcp",
            f"--network-caching={self.cache_ms}",
            "--avcodec-hw=none",
            "--avcodec-codec=h264",
            "--no-audio",
        )
        self.player = self.vlc_instance.media_player_new()

        self.poll_timer = QTimer(self)
        self.poll_timer.setInterval(500)
        self.poll_timer.timeout.connect(self._poll)
        self.poll_timer.start()

        QTimer.singleShot(350, self.show_live)

    def _build_ui(self) -> None:
        root = QWidget()
        root.setObjectName("root")
        self.setCentralWidget(root)
        outer = QVBoxLayout(root)
        outer.setContentsMargins(8, 6, 8, 6)
        outer.setSpacing(6)

        header = QHBoxLayout()
        title = QLabel("H题钢球图传 · 录像 · 回放")
        title.setFont(QFont("Sans", 18, QFont.Weight.Bold))
        self.link_label = QLabel("● 等待视频")
        self.link_label.setFont(QFont("Sans", 13, QFont.Weight.Bold))
        self.timer_label = QLabel("READY")
        self.timer_label.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
        self.timer_label.setFont(QFont("Monospace", 16, QFont.Weight.Bold))
        header.addWidget(title)
        header.addStretch(1)
        header.addWidget(self.link_label)
        header.addSpacing(8)
        header.addWidget(self.timer_label)
        outer.addLayout(header)

        self.video_surface = VideoSurface()
        outer.addWidget(self.video_surface, 1)

        info = QHBoxLayout()
        self.status_label = QLabel("正在启动接收端……")
        self.status_label.setFont(QFont("Sans", 13))
        self.status_label.setWordWrap(True)
        self.disk_label = QLabel("")
        self.disk_label.setFont(QFont("Monospace", 12))
        self.disk_label.setAlignment(Qt.AlignmentFlag.AlignRight)
        info.addWidget(self.status_label, 1)
        info.addWidget(self.disk_label)
        outer.addLayout(info)

        controls = QHBoxLayout()
        controls.setSpacing(8)
        controls.addWidget(self._button("实时", self.show_live, "#2867c7"))
        controls.addWidget(self._button("开始录像", self.start_test, "#c62828"))
        controls.addWidget(self._button("停止保存", self.stop_test, "#d06c00"))
        controls.addWidget(self._button("回放", self.replay_latest, "#178a45"))
        controls.addWidget(self._button("录像列表", self.show_recordings, "#4e5968"))
        controls.addStretch(1)
        controls.addWidget(self._button("退出", self.close, "#4e5968"))
        outer.addLayout(controls)

        root.setStyleSheet(
            "#root { background:#11151b; color:#f2f5f8; }"
            "QLabel { color:#f2f5f8; }"
            "QPushButton { color:white; border:0; border-radius:8px;"
            " padding:9px 10px; font-size:14px; font-weight:700; }"
            "QPushButton:pressed { padding-top:11px; padding-bottom:7px; }"
        )

    @staticmethod
    def _button(text: str, slot, color: str) -> QPushButton:
        button = QPushButton(text)
        button.setMinimumHeight(48)
        button.setStyleSheet(f"QPushButton {{ background:{color}; }}")
        button.clicked.connect(slot)
        return button

    def _bind_video_output(self) -> None:
        QApplication.processEvents()
        wid = int(self.video_surface.winId())
        if sys.platform.startswith("linux"):
            self.player.set_xwindow(wid)
        elif sys.platform.startswith("win"):
            self.player.set_hwnd(wid)
        elif sys.platform == "darwin":
            self.player.set_nsobject(wid)

    def _play_source(self, source: str, network: bool) -> None:
        self.player.stop()
        media = self.vlc_instance.media_new(source)
        if network:
            media.add_option(":rtsp-tcp")
            media.add_option(f":network-caching={self.cache_ms}")
        self.player.set_media(media)
        self._bind_video_output()
        self.player.play()
        self.last_player_restart = time.monotonic()

    def show_live(self) -> None:
        self.mode = "LIVE"
        resolved = discover_rtsp_url(self.requested_url)
        if resolved is None:
            self.player.stop()
            self.last_player_restart = time.monotonic()
            self.link_label.setText("● 等待 MaixCAM2")
            self.link_label.setStyleSheet("color:#ffb020;")
            self.status_label.setText("未发现 RTSP 8554；确认 MaixCAM2 已开机并连接同一热点")
            return
        self.url = resolved
        self._play_source(self.url, network=True)
        self.status_label.setText(f"正在连接 {self.url}")
        if self.record_process is None:
            self.timer_label.setText("LIVE")

    def start_test(self) -> None:
        self.auto_record_armed = True
        if self.mode != "LIVE":
            self.show_live()
        if self._player_is_playing():
            self._start_recording()
        else:
            self.status_label.setText("已准备录像；收到 MaixCAM2 画面后自动开始")

    def stop_test(self) -> None:
        self.auto_record_armed = False
        self._stop_recording(validate=True)
        self.timer_label.setText("SAVED")

    def record_files(self, newest_first: bool = False) -> list[pathlib.Path]:
        files = [p for p in self.record_dir.glob("H_TEST_*.ts") if p.is_file()]
        files.sort(key=lambda p: p.stat().st_mtime, reverse=newest_first)
        return files

    def _next_record_path(self) -> pathlib.Path:
        stamp = dt.datetime.now().strftime("%Y%m%d_%H%M%S")
        sequence = len(self.record_files()) + 1
        return self.record_dir / f"H_TEST_{sequence:03d}_{stamp}.ts"

    def _start_recording(self) -> None:
        if self.record_process is not None and self.record_process.poll() is None:
            return
        if time.monotonic() - self.last_record_restart < 1.0:
            return
        ffmpeg = shutil.which("ffmpeg")
        if ffmpeg is None:
            self.status_label.setText("错误：未找到 FFmpeg，无法录像")
            return
        self.record_path = self._next_record_path()
        log_path = LOG_DIR / f"{self.record_path.stem}.ffmpeg.log"
        self.record_log = log_path.open("ab", buffering=0)
        command = [
            ffmpeg,
            "-hide_banner",
            "-loglevel", "warning",
            "-rtsp_transport", "tcp",
            "-timeout", "5000000",
            "-fflags", "+genpts+discardcorrupt",
            "-i", self.url,
            "-map", "0:v:0",
            "-an",
            "-c:v", "copy",
            "-mpegts_flags", "+resend_headers",
            "-f", "mpegts",
            "-y", str(self.record_path),
        ]
        try:
            self.record_process = subprocess.Popen(
                command,
                stdin=subprocess.PIPE,
                stdout=subprocess.DEVNULL,
                stderr=self.record_log,
            )
        except OSError as exc:
            self.record_log.close()
            self.record_log = None
            self.record_process = None
            self.status_label.setText(f"启动录像失败：{exc}")
            return
        self.record_started_monotonic = time.monotonic()
        self.last_record_restart = self.record_started_monotonic
        self.status_label.setText(f"● REC  {self.record_path.name}")

    def _stop_recording(self, validate: bool) -> None:
        process = self.record_process
        saved_path = self.record_path
        self.record_process = None
        self.record_path = None
        if process is not None and process.poll() is None:
            try:
                if process.stdin is not None:
                    process.stdin.write(b"q\n")
                    process.stdin.flush()
                process.wait(timeout=6)
            except (BrokenPipeError, subprocess.TimeoutExpired):
                process.terminate()
                try:
                    process.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    process.kill()
        if self.record_log is not None:
            self.record_log.close()
            self.record_log = None
        safe_sync()
        self.record_started_monotonic = 0.0
        if validate and saved_path is not None:
            self._validate_saved(saved_path)

    def _validate_saved(self, path: pathlib.Path) -> None:
        if not path.exists() or path.stat().st_size < MIN_VALID_BYTES:
            self.status_label.setText("录像无效或过短；请检查相机连接后重新测试")
            return
        duration = ""
        ffprobe = shutil.which("ffprobe")
        if ffprobe:
            try:
                result = subprocess.run(
                    [ffprobe, "-v", "error", "-show_entries", "format=duration",
                     "-of", "default=noprint_wrappers=1:nokey=1", str(path)],
                    capture_output=True,
                    text=True,
                    timeout=8,
                    check=False,
                )
                if result.returncode == 0 and result.stdout.strip():
                    duration = f"，时长 {float(result.stdout.strip()):.1f} s"
            except (OSError, ValueError, subprocess.TimeoutExpired):
                pass
        size_mb = path.stat().st_size / 1024 / 1024
        self.status_label.setText(f"已保存并校验：{path.name}（{size_mb:.1f} MB{duration}）")

    def replay_latest(self) -> None:
        files = self.record_files(newest_first=True)
        if not files:
            QMessageBox.warning(self, "没有录像", "录像目录中还没有可回放文件。")
            return
        self.replay(files[0])

    def replay(self, path: pathlib.Path) -> None:
        self.auto_record_armed = False
        self._stop_recording(validate=True)
        self.mode = "REPLAY"
        self._play_source(str(path), network=False)
        self.timer_label.setText("REPLAY")
        self.status_label.setText(f"正在回放：{path.name}")

    def show_recordings(self) -> None:
        RecordingsDialog(self).exec()

    def _player_is_playing(self) -> bool:
        try:
            return self.player.get_state() == vlc.State.Playing
        except Exception:
            return False

    def _poll(self) -> None:
        now = time.monotonic()
        playing = self._player_is_playing()
        if self.mode == "LIVE":
            if playing:
                self.link_label.setText("● 视频正常")
                self.link_label.setStyleSheet("color:#32d66b;")
                if self.auto_record_armed and self.record_process is None:
                    self._start_recording()
            else:
                self.link_label.setText("● 正在重连")
                self.link_label.setStyleSheet("color:#ffb020;")
                if now - self.last_player_restart > 3.0:
                    self.show_live()

        if self.record_process is not None:
            return_code = self.record_process.poll()
            if return_code is not None:
                interrupted_path = self.record_path
                self._stop_recording(validate=False)
                if interrupted_path and interrupted_path.exists():
                    self.status_label.setText(
                        f"录像流中断，文件已保留：{interrupted_path.name}；正在等待重连"
                    )
            else:
                seconds = int(now - self.record_started_monotonic)
                self.timer_label.setText(f"● REC {seconds // 60:02d}:{seconds % 60:02d}")
                self.timer_label.setStyleSheet("color:#ff4040;")
        elif self.mode == "LIVE" and playing:
            self.timer_label.setText("LIVE")
            self.timer_label.setStyleSheet("color:#32d66b;")

        try:
            usage = shutil.disk_usage(self.record_dir)
            free_gb = usage.free / 1024 ** 3
            count = len(self.record_files())
            self.disk_label.setText(f"录像 {count} 个  |  剩余 {free_gb:.1f} GB")
            if free_gb < 1.0:
                self.disk_label.setStyleSheet("color:#ff4040;")
                if self.record_process is not None:
                    self.auto_record_armed = False
                    self._stop_recording(validate=True)
                    QMessageBox.critical(self, "存储空间不足", "剩余空间低于 1 GB，录像已安全停止。")
            else:
                self.disk_label.setStyleSheet("color:#d8dee8;")
        except OSError:
            pass

    def keyPressEvent(self, event) -> None:  # noqa: N802 - Qt API
        if event.key() == Qt.Key.Key_F11:
            self.showNormal() if self.isFullScreen() else self.showFullScreen()
        elif event.key() == Qt.Key.Key_Escape:
            self.close()
        else:
            super().keyPressEvent(event)

    def closeEvent(self, event) -> None:  # noqa: N802 - Qt API
        self.auto_record_armed = False
        self._stop_recording(validate=True)
        try:
            self.player.stop()
            self.player.release()
            self.vlc_instance.release()
        except Exception:
            pass
        event.accept()


def main() -> int:
    config = load_config()
    parser = argparse.ArgumentParser()
    parser.add_argument("--url", default=config["rtsp_url"], help="MaixCAM2 RTSP URL")
    parser.add_argument("--no-auto-record", action="store_true", help="启动时只预览，不自动录像")
    parser.add_argument("--windowed", action="store_true", help="调试时使用窗口模式")
    args = parser.parse_args()

    QApplication.setAttribute(Qt.ApplicationAttribute.AA_ShareOpenGLContexts)
    app = QApplication(sys.argv)
    app.setApplicationName("H Video Receiver")
    app.setQuitOnLastWindowClosed(True)

    lock_path = pathlib.Path(QStandardPaths.writableLocation(QStandardPaths.StandardLocation.RuntimeLocation))
    lock_path.mkdir(parents=True, exist_ok=True)
    lock = QLockFile(str(lock_path / "h-video-receiver.lock"))
    lock.setStaleLockTime(0)
    if not lock.tryLock(100):
        QMessageBox.information(None, "接收端已运行", "H题图传接收端已经在运行。")
        return 0

    window = ReceiverWindow(
        url=args.url,
        auto_record=bool(config.get("auto_record", True)) and not args.no_auto_record,
        cache_ms=int(config.get("network_cache_ms", 160)),
        record_dir=pathlib.Path(config.get("record_dir", str(RECORD_DIR))).expanduser(),
    )
    if args.windowed:
        window.show()
    else:
        window.showFullScreen()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
