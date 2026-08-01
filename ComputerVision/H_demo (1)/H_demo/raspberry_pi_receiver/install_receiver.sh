#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
AUTOSTART_DIR="$HOME/.config/autostart"
AUTOSTART_FILE="$AUTOSTART_DIR/h-video-receiver.desktop"

sudo apt-get update
sudo apt-get install -y vlc python3-vlc python3-tk avahi-daemon
mkdir -p "$HOME/H_Video/recordings" "$AUTOSTART_DIR"
chmod +x "$SCRIPT_DIR/start_receiver.sh" "$SCRIPT_DIR/hotspot_setup.sh"

python3 - "$AUTOSTART_FILE" "$SCRIPT_DIR/start_receiver.sh" <<'PY'
import pathlib
import sys

target = pathlib.Path(sys.argv[1])
launcher = sys.argv[2]
target.write_text(
    "[Desktop Entry]\n"
    "Type=Application\n"
    "Name=H Video Receiver\n"
    "Comment=H task RTSP receiver and recorder\n"
    "Exec={}\n".format(launcher)
    + "Terminal=false\n"
    "X-GNOME-Autostart-enabled=true\n",
    encoding="utf-8",
)
PY

echo "接收端安装完成。录像目录：$HOME/H_Video/recordings"
echo "开发阶段直接运行：$SCRIPT_DIR/start_receiver.sh"
echo "最终方案再运行：$SCRIPT_DIR/hotspot_setup.sh"
