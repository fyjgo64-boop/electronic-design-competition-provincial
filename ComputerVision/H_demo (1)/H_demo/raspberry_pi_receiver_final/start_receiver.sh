#!/usr/bin/env bash
set -Eeuo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PYTHON="$APP_ROOT/venv/bin/python"

if [[ ! -x "$PYTHON" ]]; then
    PYTHON="$(command -v python3)"
fi

# Raspberry Pi OS 的 Bookworm/Trixie 桌面默认使用 Wayland；强制 xcb/XWayland 可让 libVLC
# 将视频稳定嵌入 PySide6 的原生窗口句柄。
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"
export DISPLAY="${DISPLAY:-:0}"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
export PYTHONUNBUFFERED=1

mkdir -p "$HOME/H_Video/logs" "$HOME/H_Video/recordings"
exec "$PYTHON" "$SCRIPT_DIR/h_video_receiver.py" "$@" \
    >>"$HOME/H_Video/logs/receiver.log" 2>&1
