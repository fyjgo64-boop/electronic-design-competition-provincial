#!/bin/bash
set -euo pipefail

CONNECTION_NAME="H-VIDEO"
SSID="H-VIDEO"
PASSWORD="Hvideo2026"
ADDRESS="192.168.50.1/24"

WIFI_IFACE="$(nmcli -t -f DEVICE,TYPE device status | awk -F: '$2=="wifi" {print $1; exit}')"
if [ -z "$WIFI_IFACE" ]; then
    echo "未找到 Wi-Fi 网卡。请先确认树莓派 5 无线网卡未被 rfkill 禁用。" >&2
    exit 1
fi

if ! nmcli -t -f NAME connection show | grep -Fxq "$CONNECTION_NAME"; then
    sudo nmcli connection add \
        type wifi \
        ifname "$WIFI_IFACE" \
        con-name "$CONNECTION_NAME" \
        ssid "$SSID"
fi

sudo nmcli connection modify "$CONNECTION_NAME" \
    connection.autoconnect yes \
    802-11-wireless.mode ap \
    802-11-wireless.band bg \
    802-11-wireless.channel 6 \
    wifi-sec.key-mgmt wpa-psk \
    wifi-sec.psk "$PASSWORD" \
    ipv4.method shared \
    ipv4.addresses "$ADDRESS" \
    ipv6.method disabled

sudo nmcli connection up "$CONNECTION_NAME"
echo "热点已启动：SSID=$SSID，密码=$PASSWORD，树莓派地址=192.168.50.1"
