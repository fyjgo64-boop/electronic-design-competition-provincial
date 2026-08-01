# 树莓派 5：H题图传、录像和回放接收端

## 一次安装

把本目录复制到树莓派，例如 `/home/raspberry/H_demo/raspberry_pi_receiver`，在终端运行：

```bash
cd /home/raspberry/H_demo/raspberry_pi_receiver
chmod +x *.sh
./install_receiver.sh
```

安装完成后接收界面会随桌面登录自动启动。录像保存在：

```text
/home/raspberry/H_Video/recordings
```

## 当前手机热点开发方案

1. 手机热点同时连接 MaixCAM2 和树莓派。
2. MaixCAM2 启动 H_demo，屏幕应出现 `H DEMO / RTSP :8554/live`。
3. 树莓派运行 `./start_receiver.sh`。
4. 若主机名不能解析，使用 MaixCAM2 设置页显示的 IP：

```bash
./start_receiver.sh --url rtsp://10.211.208.114:8554/live
```

## 最终比赛独立热点方案

先运行一次：

```bash
./hotspot_setup.sh
```

热点参数：

- SSID：`H-VIDEO`
- 密码：`Hvideo2026`
- 树莓派地址：`192.168.50.1`
- 频段：2.4 GHz，信道 6

然后在 MaixCAM2 网络设置中连接 `H-VIDEO`。该方案是局域网直连，不需要赛场提供
Wi-Fi，也不需要互联网。建议赛前给树莓派、MaixCAM2 和显示器同时上电，确认实时画面后
再封存接收端。

## 每次测试的标准操作

1. 点“实时预览”，确认整个 25 cm 摆杆和钢球清晰可见。
2. 测试开始前点“开始测试 + REC”，画面上方必须出现红色 `REC 00:00`。
3. 测试结束立即点“停止 + 保存”，等待“已保存”和文件大小出现。
4. 裁判要求回放时点“回放最新录像”。
5. 需要恢复实时画面时点“实时预览”。

录像使用 MPEG-TS 容器；VLC 可直接回放，而且意外断电时比尚未写完索引的 MP4 更容易恢复。
