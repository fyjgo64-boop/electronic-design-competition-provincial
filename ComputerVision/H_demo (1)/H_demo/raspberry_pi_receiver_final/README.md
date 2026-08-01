# H题第一问：树莓派5图传、录像与回放接收端

本目录是 2026 河北省电赛 H 题第一问的最终接收端。MaixCAM2 在车上通过
`rtsp://<MaixCAM2>:8554/live` 发送完整摆杆画面，树莓派5在环形线路外负责：

- PySide6 全屏显示实时画面；
- FFmpeg 建立独立 RTSP 连接并将 H.264 无转码写入 MPEG-TS；
- 每次测试停止后执行文件同步、文件大小与时长校验；
- 回放最新录像或从录像列表选择回放；
- mDNS 失败时自动扫描当前 `/24` 局域网的 8554 端口；
- 桌面登录后自动启动；比赛时由树莓派独立建立 `H-VIDEO` 热点。

## 安装

首次完整安装需要 sudo 密码：

```bash
cd ~/hvideo-deploy
chmod +x *.sh
sudo ./install_receiver.sh --full
```

系统依赖已安装、只更新程序时：

```bash
./install_receiver.sh --user-only
```

程序安装在 `~/.local/share/h-video-receiver/app`，录像保存在
`~/H_Video/recordings`，日志保存在 `~/H_Video/logs`。

## 开发与比赛网络

开发时让电脑、MaixCAM2 和树莓派连接同一个手机热点，不要激活比赛热点。

比赛前准备热点配置但不切换：

```bash
sudo ./hotspot_setup.sh --prepare-only
```

封存前切换为最终离线热点：

```bash
sudo ./hotspot_setup.sh --activate
```

- SSID：`H-VIDEO`
- 密码：`Hvideo2026`
- 树莓派地址：`192.168.50.1`
- 2.4 GHz、信道 6

MaixCAM2 已在 `/boot/wpa_supplicant.conf` 预存 `H-VIDEO`（优先级 100），
树莓派热点出现后会优先自动加入。接收程序会自动发现其地址，不依赖赛场互联网
或固定 DHCP 地址。若更换系统镜像，再在 MaixCAM2 设置中重新保存该网络一次。

## 每次测试操作

1. 确认右上角为绿色“视频正常”，画面覆盖完整 25 cm 摆杆。
2. 点击“开始录像”，确认出现红色 `REC mm:ss`。
3. 测试结束点击“停止保存”，确认界面显示文件大小和时长。
4. 点击“回放”或“录像列表”完成裁判要求的回放。
5. 点击“实时”恢复预览。

实测记录（2026-08-02）：保存并回放
`H_TEST_003_20260802_022837.ts`，大小 32.9 MB、时长 87.9 s，FFprobe
校验通过。

## 自检

```bash
~/.local/share/h-video-receiver/app/self_test.sh --full
```

自检会验证 PySide6、libVLC、FFmpeg、RTSP 解码和 7 秒无转码录像文件。
