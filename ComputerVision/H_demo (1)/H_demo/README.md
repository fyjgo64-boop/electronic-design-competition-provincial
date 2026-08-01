# H_demo：H题视觉、图传与任务控制

## MaixCAM2 功能

- YOLO26 识别钢球并把 0~25 cm 位置以 20 Hz 发送给 STM32。
- 默认开启 RTSP：`rtsp://<MaixCAM2-IP>:8554/live`。
- 屏幕提供 1~6 任务选择、RUN 和 STOP。选题不会立即启动车辆，必须再按 RUN。
- 主动退出应用时发送 `$STOP*`，降低误动作风险。

## UART4 接线

MaixCAM2 和 STM32 都是 3.3 V TTL，必须交叉接 TX/RX，并共地：

| MaixCAM2 | STM32F407VET6 | 作用 |
|---|---|---|
| A21 / UART4_TX | PA10 / USART1_RX | CAM2 -> STM32 |
| A22 / UART4_RX | PA9 / USART1_TX | STM32 -> CAM2 |
| GND | GND | 信号参考地 |

不要把 5 V 接到 A21/A22。

屏幕由 `UART WAIT` 变为 `UART LINK`，才表示确实收到了 STM32 的 READY/ACK，不能只看
`UART4` 初始化成功就判断接线正确。

## 串口协议（115200 8N1，ASCII）

- `$TASK,1*\n` ~ `$TASK,6*\n`：选择题号，不启动车辆。
- `$RUN,3*\n`：启动当前题目。
- `$STOP*\n`：立即停车。
- `$BALL,1,12.34,52.1,0.91,123456*\n`：位置有效，依次为 cm、像素速度、置信度、时间戳。
- `$BALL,0,0,0,0,123456*\n`：当前帧丢失钢球。

屏幕 RUN 只用于联调。赛规第 2~6 项明确要求车身上的实体“启动按键”启动并同时计时，
正式测评不能用 MaixCAM2 触屏 RUN 替代实体按键。

## 第一问接收端

树莓派脚本位于 `raspberry_pi_receiver`。接收端应放在环形线路外；每次正式测试先按
`LIVE + REC`，确认画面左上角出现红色 `REC` 和计时，再示意开始。测试结束按
`STOP + SAVE`，然后用 `REPLAY LATEST` 当场回放。

开发阶段可让电脑、树莓派和 MaixCAM2 同连手机热点；最终比赛阶段由树莓派建立
`H-VIDEO` 独立热点，MaixCAM2 连接该热点，不依赖赛场网络或互联网。
