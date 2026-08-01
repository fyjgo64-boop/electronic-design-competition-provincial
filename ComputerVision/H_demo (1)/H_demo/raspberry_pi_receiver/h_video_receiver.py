#!/usr/bin/env python3
"""Raspberry Pi 5 competition receiver: live RTSP, record every test, replay."""

import argparse
import datetime as dt
import os
import pathlib
import tkinter as tk
from tkinter import messagebox

import vlc


DEFAULT_URL = "rtsp://maixcam2-9d05.local:8554/live"
RECORD_DIR = pathlib.Path.home() / "H_Video" / "recordings"


class HVideoReceiver:
    def __init__(self, root, url):
        self.root = root
        self.url = url
        self.recording = False
        self.record_path = None
        self.record_started = None

        root.title("H题摆球位置监测 / 接收、录像、回放")
        root.configure(bg="#111111")
        root.attributes("-fullscreen", True)
        root.protocol("WM_DELETE_WINDOW", self.close)

        self.status = tk.StringVar(value="正在连接 MaixCAM2……")
        self.clock = tk.StringVar(value="READY")

        header = tk.Frame(root, bg="#111111", height=58)
        header.pack(side=tk.TOP, fill=tk.X)
        tk.Label(
            header,
            text="H题钢球实时画面",
            fg="white",
            bg="#111111",
            font=("Sans", 22, "bold"),
        ).pack(side=tk.LEFT, padx=18, pady=9)
        tk.Label(
            header,
            textvariable=self.clock,
            fg="#35dc66",
            bg="#111111",
            font=("Monospace", 20, "bold"),
        ).pack(side=tk.RIGHT, padx=18)

        self.video_panel = tk.Frame(root, bg="black")
        self.video_panel.pack(side=tk.TOP, fill=tk.BOTH, expand=True)

        footer = tk.Frame(root, bg="#1b1b1b", height=88)
        footer.pack(side=tk.BOTTOM, fill=tk.X)
        tk.Label(
            footer,
            textvariable=self.status,
            fg="white",
            bg="#1b1b1b",
            font=("Sans", 13),
            anchor="w",
        ).pack(side=tk.TOP, fill=tk.X, padx=12, pady=(5, 2))
        controls = tk.Frame(footer, bg="#1b1b1b")
        controls.pack(side=tk.TOP, fill=tk.X, padx=8, pady=(0, 7))

        self._button(controls, "实时预览", self.live, "#2768c7").pack(side=tk.LEFT, padx=4)
        self._button(controls, "开始测试 + REC", self.start_recording, "#cf2020").pack(side=tk.LEFT, padx=4)
        self._button(controls, "停止 + 保存", self.stop_and_save, "#bd6b00").pack(side=tk.LEFT, padx=4)
        self._button(controls, "回放最新录像", self.replay_latest, "#178a45").pack(side=tk.LEFT, padx=4)
        self._button(controls, "打开录像目录", self.open_record_dir, "#555555").pack(side=tk.LEFT, padx=4)
        self._button(controls, "退出", self.close, "#555555").pack(side=tk.RIGHT, padx=4)

        RECORD_DIR.mkdir(parents=True, exist_ok=True)
        self.instance = vlc.Instance(
            "--no-video-title-show",
            "--rtsp-tcp",
            "--network-caching=180",
            "--clock-jitter=0",
        )
        self.player = self.instance.media_player_new()
        self.root.update_idletasks()
        self._bind_video_output()
        self.root.bind("<Escape>", lambda _event: self.close())
        self.root.after(300, self.live)
        self.root.after(250, self._tick)

    @staticmethod
    def _button(parent, text, command, color):
        return tk.Button(
            parent,
            text=text,
            command=command,
            bg=color,
            fg="white",
            activebackground=color,
            activeforeground="white",
            font=("Sans", 13, "bold"),
            padx=13,
            pady=7,
            relief=tk.FLAT,
        )

    def _bind_video_output(self):
        window_id = self.video_panel.winfo_id()
        self.player.set_xwindow(window_id)

    def _set_media(self, source, record_to=None):
        self.player.stop()
        media = self.instance.media_new(source)
        media.add_option(":network-caching=180")
        if record_to is not None:
            # One RTSP connection is duplicated to the screen and an MPEG-TS file.
            # TS remains more recoverable than MP4 if power is interrupted.
            target = str(record_to).replace("\\", "/")
            media.add_option(
                ":sout=#duplicate{dst=display,dst=std{access=file,mux=ts,dst=%s}}" % target
            )
            media.add_option(":sout-keep")
        self.player.set_media(media)
        self._bind_video_output()
        self.player.play()

    def live(self):
        if self.recording:
            self.stop_and_save(return_to_live=False)
        self.recording = False
        self.record_path = None
        self.record_started = None
        self._set_media(self.url)
        self.status.set("LIVE：{}（尚未录像）".format(self.url))
        self.clock.set("LIVE")

    def _next_record_path(self):
        existing = sorted(RECORD_DIR.glob("H_TEST_*.ts"))
        test_number = len(existing) + 1
        stamp = dt.datetime.now().strftime("%Y%m%d_%H%M%S")
        return RECORD_DIR / "H_TEST_{:03d}_{}.ts".format(test_number, stamp)

    def start_recording(self):
        if self.recording:
            return
        self.record_path = self._next_record_path()
        self.record_started = dt.datetime.now()
        self._set_media(self.url, self.record_path)
        self.recording = True
        self.status.set("● REC：{}".format(self.record_path.name))
        self.clock.set("REC 00:00")

    def stop_and_save(self, return_to_live=True):
        if not self.recording:
            self.status.set("当前没有正在进行的录像")
            return
        saved_path = self.record_path
        self.player.stop()
        self.recording = False
        self.record_started = None
        self.record_path = None
        try:
            os.sync()
        except AttributeError:
            pass
        if saved_path.exists() and saved_path.stat().st_size > 0:
            self.status.set(
                "已保存：{}（{:.1f} MB）".format(
                    saved_path.name, saved_path.stat().st_size / 1024 / 1024
                )
            )
        else:
            self.status.set("录像失败或为空；请检查 RTSP 连接后重试")
        self.clock.set("SAVED")
        if return_to_live:
            self.root.after(800, self.live)

    def replay_latest(self):
        if self.recording:
            self.stop_and_save(return_to_live=False)
        files = sorted(RECORD_DIR.glob("H_TEST_*.ts"), key=lambda p: p.stat().st_mtime)
        if not files:
            messagebox.showwarning("没有录像", "录像目录中还没有可回放文件。")
            return
        latest = files[-1]
        self._set_media(str(latest))
        self.status.set("REPLAY：{}".format(latest.name))
        self.clock.set("REPLAY")

    def open_record_dir(self):
        os.system("xdg-open '{}' >/dev/null 2>&1 &".format(RECORD_DIR))

    def _tick(self):
        if self.recording and self.record_started is not None:
            seconds = int((dt.datetime.now() - self.record_started).total_seconds())
            self.clock.set("REC {:02d}:{:02d}".format(seconds // 60, seconds % 60))
        self.root.after(250, self._tick)

    def close(self):
        if self.recording:
            self.stop_and_save(return_to_live=False)
        self.player.stop()
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--url", default=DEFAULT_URL, help="MaixCAM2 RTSP URL")
    args = parser.parse_args()
    root = tk.Tk()
    HVideoReceiver(root, args.url)
    root.mainloop()


if __name__ == "__main__":
    main()
