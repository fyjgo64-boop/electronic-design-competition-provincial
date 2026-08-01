# MaixCAM2 串口与 HPS-0618SG 舵机控制

本工程只在原 `HPS0618SG_PC9_F407VE_Test` 基础上增加 MaixCAM2 串口接收和舵机控制；原电机、编码器、巡线等源文件未修改。

## 接线

| STM32F407VET6 | MaixCAM2 | 说明 |
|---|---|---|
| PA9 / USART1_TX | A22 / UART4_RX | 发送线 |
| PA10 / USART1_RX | A21 / UART4_TX | 接收线 |
| GND | GND | 必须共地 |
| PC9 / TIM8_CH4 | HPS-0618SG PWM | 50 Hz PWM 信号 |

舵机使用独立的 6～8.4 V 大电流电源，舵机电源地必须与 STM32 地连接。不要用 STM32 的 5 V/3.3 V 引脚给舵机供电。

## 串口参数与协议

USART1 使用 `115200, 8N1`，兼容 Hdemo v0.4.1：

- `$BALL,validity,position_cm,velocity_cm_s,score,timestamp*`
- `$TASK,1*` ～ `$TASK,6*`：选择任务并回中位、停止输出闭环
- `$TARGET,+0.0*`：设置目标位置，限制为 -11.5～+11.5 cm
- `$RUN,6*`：启用自动位置 PD 控制
- `$STOP*`：立即停止并回 1500 μs 中位

额外提供两条台架调试命令：

- `$SERVO,1500*`：按微秒设置舵机
- `$ANGLE,90*`：按角度设置舵机

为了保护当前机械结构，实际输出限制在 1080～1920 μs；调试命令超出范围时会自动限幅。

## 控制与安全行为

- 上电后舵机保持 1500 μs 中位，不再执行原来的阻塞往复动作。
- 串口接收使用 USART1 RXNE 中断和 256 字节环形缓冲，主循环非阻塞解析。
- TIM6 提供独立 1 ms 时基，不修改原 `delay.c` 的 SysTick 行为。
- 自动控制周期为 10 ms；视觉数据超过 250 ms 或报告丢球时，舵机平滑回中位。
- 视觉短时预测帧 `validity=2` 的控制权重降为 65%。
- 如果实机发现舵机动作使钢球远离目标，只需把 `CONTROL/ball_servo_control.c` 中 `BALL_SERVO_DIRECTION` 从 `1` 改成 `-1`。
