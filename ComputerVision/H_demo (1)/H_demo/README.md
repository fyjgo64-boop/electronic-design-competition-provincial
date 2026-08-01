# H_demo v0.4：H题视觉、图传与任务控制

## 这一版解决什么问题

旧版把 YOLO 置信度固定为 0.50，并直接采用最高分检测框。一帧没有框就立刻发送
`BALL LOST`，高速运动、反光、刻度尺和端部裁切都会造成控制输入跳变。

v0.4 使用分层方案：

1. YOLO26 以 0.03 产生原始候选，但必须通过类别、尺寸、管轴距离和预测位置门控。
2. 已跟踪时允许较低置信度续跟；未跟踪时要求较高置信度，防止刻线误触发。
3. YOLO 漏检时，用带左右反射填充的 Hough 圆检测识别完整球或端部半球。
4. 圆检测也失败时，最多使用 3 帧带前后向校验的稀疏 LK 光流。
5. 所有测量都失败时，只允许 180 ms 的限速预测；预测帧串口状态为 2，STM32 自动降低控制权重。
6. 位置坐标修正为 H 题定义：中点 O 为 `0 cm`，两端约为 `-12.5 cm` 和 `+12.5 cm`。

当前模型输入是 640×160。相机安装后，左右端必须各多看到至少一个钢球直径；钢球完全
离开画面时，任何算法都无法恢复真实位置。当前管轴像素在 `main.py` 中配置为
`(2, 89) -> (637, 89)`，相机重新安装后必须按实际画面更新。

Sipeed 官方资料：

- [YOLO 检测与 conf_th / iou_th](https://wiki.sipeed.com/maixpy/doc/zh/vision/yolov5.html)
- [dual_buff 的一帧延迟说明](https://wiki.sipeed.com/maixpy/doc/zh/vision/dual_buff.html)
- [MaixCAM2 相机帧率、曝光和缓冲](https://wiki.sipeed.com/maixpy/doc/zh/vision/camera.html)
- [MaixPy camera API](https://wiki.sipeed.com/maixpy/api/maix/camera.html)

## 运行与界面

- RTSP：`rtsp://<MaixCAM2-IP>:8554/live`
- 六个数字键：选择第 1~6 问。
- `T-` / `T+`：以 0.5 cm 步进设置第 6 问目标位置，范围 ±11.5 cm。
- `ARM / PE4 START`：只向 STM32 发送预备命令；正式计时和车辆动作必须按车身 PE4。
- `STOP`：立即发送停止命令。
- 状态源：`YOLO`、`CIRCLE` 为实测；`FLOW`、`PRED` 为降权短时结果；`LOST` 不可用于控制。

相机使用 60 fps、2 个缓冲，并在自动曝光超过 6000 µs 时把曝光限制为 6000 µs，减少
快速钢球的拖影。若赛场照明不足，应先增加固定补光，不能盲目继续缩短曝光。

## UART4 接线

MaixCAM2 和 STM32 都使用 3.3 V TTL，TX/RX 交叉并共地：

| MaixCAM2 | STM32F407VET6 | 作用 |
|---|---|---|
| A21 / UART4_TX | PA10 / USART1_RX | CAM2 -> STM32 |
| A22 / UART4_RX | PA9 / USART1_TX | STM32 -> CAM2 |
| GND | GND | 信号参考地 |

不要给 A21/A22 接 5 V。屏幕显示 `UART LINK` 才代表收到 STM32 的 READY/ACK。

## 串口协议（115200 8N1，ASCII）

- `$TASK,1*` ~ `$TASK,6*`：选题，不启动车辆。
- `$TARGET,+5.0*`：第 6 问目标位置，单位 cm。
- `$RUN,3*`：预备该题，STM32 仍等待 PE4 实体键。
- `$STOP*`：立即停止。
- `$BALL,1,+3.25,-4.50,0.913,123456*`：实测位置有效；字段为有效级别、cm、cm/s、质量、时间戳。
- `$BALL,2,+3.31,-4.20,0.700,123506*`：光流或短时预测，STM32 降权使用。
- `$BALL,0,0,0,0,123556*`：位置失效，STM32 舵机回中并进入视觉故障保护。

## 第一问图传与回放

树莓派接收端位于 `raspberry_pi_receiver`。最终比赛由树莓派建立 `H-VIDEO` 独立热点，
MaixCAM2 加入该热点，不依赖赛场网络。每次测试先 `LIVE + REC`，确认红色 REC 和计时，
结束后 `STOP + SAVE`，再用 `REPLAY LATEST` 回放最新视频。

## 调试和回退

- PC 单元测试：`py -3 -m unittest discover -s tests -v`
- 板端原始模型探针：`tools/live_detection_probe.py`
- 每秒日志：`VISION,state=..., measured=..., fallback=..., lost=...`
- 本轮调试基线 Git 标签：`h-debug-baseline-20260801`

如果实机效果不如基线，不要手工覆盖文件，直接从该标签恢复或切回 `main`。
