#!/usr/bin/env bash
set -Eeuo pipefail

MODE="${1:---full}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PYTHON="$APP_ROOT/venv/bin/python"
URL="${H_VIDEO_URL:-auto}"

if [[ ! -x "$PYTHON" ]]; then
    PYTHON="$(command -v python3)"
fi

echo "Python: $($PYTHON --version 2>&1)"
"$PYTHON" - <<'PY'
import PySide6, vlc
print("PySide6:", PySide6.__version__)
print("libVLC:", vlc.libvlc_get_version().decode())
PY

command -v ffmpeg >/dev/null
command -v ffprobe >/dev/null
command -v vlc >/dev/null
echo "FFmpeg: $(ffmpeg -version | head -1)"

if [[ "$MODE" == "--install-check" ]]; then
    echo "安装依赖检查通过。相机上线后运行 $0 --full 完成流与录像检查。"
    exit 0
fi

if [[ "$URL" == "auto" ]]; then
    URL="$($PYTHON - "$SCRIPT_DIR" <<'PY'
import pathlib, sys
sys.path.insert(0, str(pathlib.Path(sys.argv[1])))
from h_video_receiver import discover_rtsp_url
print(discover_rtsp_url("auto") or "")
PY
)"
fi
if [[ -z "$URL" ]]; then
    echo "没有发现 MaixCAM2 RTSP 8554。" >&2
    exit 1
fi

echo "探测：$URL"
ffprobe -v error -rtsp_transport tcp -timeout 5000000 \
    -show_entries stream=codec_name,width,height,r_frame_rate \
    -of default=noprint_wrappers=1 "$URL"

TMP="$(mktemp --suffix=.ts)"
trap 'rm -f "$TMP"' EXIT
timeout 7 ffmpeg -hide_banner -loglevel error -rtsp_transport tcp \
    -timeout 5000000 -i "$URL" -map 0:v:0 -an -c:v copy -f mpegts -y "$TMP" || true
test -s "$TMP"
ffprobe -v error -show_entries format=duration,size \
    -of default=noprint_wrappers=1 "$TMP"
echo "RTSP 实时接收、无转码录像和回放文件检查通过。"
