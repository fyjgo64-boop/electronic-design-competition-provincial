#!/usr/bin/env bash
set -Eeuo pipefail

# 复用前期调试时已经建立的连接配置名；实际广播的 SSID 仍为 H-VIDEO。
CONNECTION_NAME="h-video"
SSID="H-VIDEO"
PASSWORD="Hvideo2026"
ADDRESS="192.168.50.1/24"
MODE="${1:---prepare-only}"

if [[ "$MODE" != "--prepare-only" && "$MODE" != "--activate" ]]; then
    echo "用法：$0 [--prepare-only|--activate]" >&2
    exit 2
fi

if ! command -v nmcli >/dev/null 2>&1; then
    echo "未找到 nmcli；请先安装并启用 NetworkManager。" >&2
    exit 1
fi

WIFI_IFACE="$(nmcli -t -f DEVICE,TYPE device status | awk -F: '$2=="wifi" {print $1; exit}')"
if [[ -z "$WIFI_IFACE" ]]; then
    echo "未找到 Wi-Fi 网卡。请检查 rfkill 和 NetworkManager 管理状态。" >&2
    exit 1
fi

AP_CAPABLE="$(nmcli -g WIFI-PROPERTIES.AP device show "$WIFI_IFACE" 2>/dev/null || true)"
if [[ "$AP_CAPABLE" != "yes" ]]; then
    echo "警告：NetworkManager 未报告 AP 能力；仍继续写入配置，激活时再验证。" >&2
fi

if ! nmcli -t -f NAME connection show | grep -Fxq "$CONNECTION_NAME"; then
    sudo nmcli connection add \
        type wifi ifname "$WIFI_IFACE" con-name "$CONNECTION_NAME" ssid "$SSID"
fi

sudo nmcli connection modify "$CONNECTION_NAME" \
    connection.interface-name "$WIFI_IFACE" \
    connection.autoconnect yes \
    connection.autoconnect-priority 100 \
    802-11-wireless.mode ap \
    802-11-wireless.band bg \
    802-11-wireless.channel 6 \
    802-11-wireless.powersave 2 \
    802-11-wireless-security.key-mgmt wpa-psk \
    802-11-wireless-security.psk "$PASSWORD" \
    ipv4.method shared \
    ipv4.addresses "$ADDRESS" \
    ipv6.method disabled

if [[ "$MODE" == "--activate" ]]; then
    echo "即将切换到离线热点；当前 Wi-Fi/Connect 会断开。"
    sudo nmcli connection up "$CONNECTION_NAME" ifname "$WIFI_IFACE"
    echo "热点已启动：SSID=$SSID，树莓派地址=192.168.50.1"
else
    echo "热点配置已准备：SSID=$SSID；重启或 --activate 后启用。"
fi
