#!/usr/bin/env bash
set -Eeuo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_MODE="${1:---full}"
if [[ "$INSTALL_MODE" != "--full" && "$INSTALL_MODE" != "--user-only" ]]; then
    echo "用法：$0 [--full|--user-only]" >&2
    exit 2
fi
TARGET_USER="${SUDO_USER:-$USER}"
TARGET_HOME="$(getent passwd "$TARGET_USER" | cut -d: -f6)"
APP_ROOT="$TARGET_HOME/.local/share/h-video-receiver"
APP_DIR="$APP_ROOT/app"
VENV_DIR="$APP_ROOT/venv"
AUTOSTART_DIR="$TARGET_HOME/.config/autostart"
CONFIG_DIR="$TARGET_HOME/.config/h-video-receiver"
PROXY_URL="${H_VIDEO_PROXY:-http://127.0.0.1:7897}"

if [[ -z "$TARGET_HOME" ]]; then
    echo "无法确定安装用户主目录。" >&2
    exit 1
fi

run_as_target() {
    if [[ "$(id -u)" -eq 0 && "$TARGET_USER" != "root" ]]; then
        sudo -u "$TARGET_USER" "$@"
    else
        "$@"
    fi
}

proxy_reachable() {
    python3 - "$PROXY_URL" <<'PY'
import socket, sys, urllib.parse
u = urllib.parse.urlparse(sys.argv[1])
try:
    with socket.create_connection((u.hostname or "127.0.0.1", u.port or 7897), timeout=1.2):
        pass
except OSError:
    raise SystemExit(1)
PY
}

APT_PROXY=()
PIP_PROXY=()
if proxy_reachable; then
    echo "检测到系统代理：$PROXY_URL"
    APT_PROXY=(-o "Acquire::http::Proxy=$PROXY_URL" -o "Acquire::https::Proxy=$PROXY_URL")
    PIP_PROXY=(--proxy "$PROXY_URL")
else
    echo "127.0.0.1:7897 当前不可达，将尝试直连软件源。"
fi

if [[ "$INSTALL_MODE" == "--full" ]]; then
    echo "[1/7] 安装系统依赖"
    sudo apt-get "${APT_PROXY[@]}" update
    sudo DEBIAN_FRONTEND=noninteractive apt-get "${APT_PROXY[@]}" install -y \
        python3 python3-venv python3-pip \
        ffmpeg vlc libvlc5 libnss-mdns avahi-daemon \
        network-manager xdg-utils \
        libxcb-cursor0 libxkbcommon-x11-0 libxcb-xinerama0 libgl1 libegl1
else
    echo "[1/7] 用户级安装：检查已有系统依赖"
    for command_name in python3 ffmpeg ffprobe vlc nmcli; do
        command -v "$command_name" >/dev/null || {
            echo "缺少 $command_name；请改用 sudo $0 --full。" >&2
            exit 1
        }
    done
fi

echo "[2/7] 建立独立 Python 环境并安装 PySide6"
if [[ "$INSTALL_MODE" == "--full" ]]; then
    install -d -m 0755 -o "$TARGET_USER" -g "$TARGET_USER" \
        "$APP_DIR" "$AUTOSTART_DIR" "$CONFIG_DIR" \
        "$TARGET_HOME/H_Video/recordings" "$TARGET_HOME/H_Video/logs"
else
    install -d -m 0755 \
        "$APP_DIR" "$AUTOSTART_DIR" "$CONFIG_DIR" \
        "$TARGET_HOME/H_Video/recordings" "$TARGET_HOME/H_Video/logs"
fi

if [[ ! -x "$VENV_DIR/bin/python" ]]; then
    run_as_target python3 -m venv --system-site-packages "$VENV_DIR"
fi
run_as_target "$VENV_DIR/bin/python" -m pip install \
    "${PIP_PROXY[@]}" --upgrade pip wheel
if ! run_as_target "$VENV_DIR/bin/python" -m pip install \
    "${PIP_PROXY[@]}" --only-binary=:all: PySide6 python-vlc; then
    if [[ "$INSTALL_MODE" == "--user-only" ]]; then
        echo "PySide6 二进制包安装失败，用户级模式不能调用 apt。" >&2
        exit 1
    fi
    echo "PyPI 二进制包不可用，改用 Raspberry Pi OS/Debian 的 PySide6 分包。"
    sudo DEBIAN_FRONTEND=noninteractive apt-get "${APT_PROXY[@]}" install -y \
        python3-pyside6.qtcore python3-pyside6.qtgui python3-pyside6.qtwidgets
    run_as_target "$VENV_DIR/bin/python" -m pip install \
        "${PIP_PROXY[@]}" python-vlc
fi

echo "[3/7] 部署接收程序"
install -m 0755 "$SCRIPT_DIR/h_video_receiver.py" "$APP_DIR/h_video_receiver.py"
install -m 0755 "$SCRIPT_DIR/start_receiver.sh" "$APP_DIR/start_receiver.sh"
install -m 0755 "$SCRIPT_DIR/self_test.sh" "$APP_DIR/self_test.sh"
install -m 0755 "$SCRIPT_DIR/hotspot_setup.sh" "$APP_DIR/hotspot_setup.sh"
if [[ "$INSTALL_MODE" == "--full" ]]; then
    chown -R "$TARGET_USER:$TARGET_USER" "$APP_ROOT" "$TARGET_HOME/H_Video" "$CONFIG_DIR"
fi

if [[ ! -f "$CONFIG_DIR/config.json" ]]; then
    run_as_target tee "$CONFIG_DIR/config.json" >/dev/null <<'JSON'
{
  "rtsp_url": "auto",
  "auto_record": true,
  "network_cache_ms": 250,
  "record_dir": "~/H_Video/recordings"
}
JSON
fi

echo "[4/7] 配置桌面登录后自动全屏运行"
run_as_target tee "$AUTOSTART_DIR/h-video-receiver.desktop" >/dev/null <<EOF
[Desktop Entry]
Type=Application
Name=H Video Receiver
Name[zh_CN]=H题图传录像接收端
Comment=Live RTSP, lossless recording and replay for H task
Exec=$APP_DIR/start_receiver.sh
Terminal=false
StartupNotify=false
X-GNOME-Autostart-enabled=true
X-LXDE-Autostart-enabled=true
EOF

echo "[5/7] 准备 H-VIDEO 独立热点（暂不切断当前远程连接）"
if [[ "$INSTALL_MODE" == "--full" ]]; then
    "$SCRIPT_DIR/hotspot_setup.sh" --prepare-only
else
    echo "用户级模式跳过系统热点写入；接收端验证后再单独配置。"
fi

echo "[6/7] 保持 Raspberry Pi Connect 重启后可用"
if [[ "$INSTALL_MODE" == "--full" ]]; then
    sudo loginctl enable-linger "$TARGET_USER" || true
    sudo systemctl enable --now avahi-daemon NetworkManager
else
    loginctl enable-linger "$TARGET_USER" 2>/dev/null || true
fi

echo "[7/7] 自检"
run_as_target "$APP_DIR/self_test.sh" --install-check

cat <<EOF

安装完成。
  接收程序：$APP_DIR/h_video_receiver.py
  录像目录：$TARGET_HOME/H_Video/recordings
  热点名称：H-VIDEO
  热点密码：Hvideo2026

当前不会立即切换热点，避免中断 Raspberry Pi Connect。
完成现场切换时执行：
  sudo $APP_DIR/hotspot_setup.sh --activate

切换后 Raspberry Pi Connect 会因无互联网而断开，这是最终离线方案的正常现象。
EOF
