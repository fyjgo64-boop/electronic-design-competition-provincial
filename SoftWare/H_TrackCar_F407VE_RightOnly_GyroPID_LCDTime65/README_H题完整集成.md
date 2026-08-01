# H题主车统一工程（STM32F407VET6 + MaixCAM2）

本目录现在是主车端唯一集成基线。Keil 入口：

`USER/H_TrackCar_RightOnly_GyroPID_LCDTime65.uvprojx`

原 `HPS0618SG_PC9_F407VE_Test` 只作为已经验证过 PC9/TIM8_CH4 舵机输出的来源；
它的阻塞往复测试没有并入主循环。主工程保留原四电机、四编码器、LF04、HWT101、
OpenMV LCD 驱动，并加入非阻塞舵机、MaixCAM2 串口和 H1~H6 任务状态机。

## 最终接线与外设分配

| 功能 | STM32F407VET6 | 对端 | 外设 |
|---|---|---|---|
| 电机1 PWM | PE9 | D50A PWM1 | TIM1_CH1 |
| 电机1方向 | PB12、PB13 | D50A IN1/IN2 | GPIO |
| 电机2 PWM | PE11 | D50A PWM2 | TIM1_CH2 |
| 电机2方向 | PB14、PB15 | D50A IN1/IN2 | GPIO |
| 电机3 PWM | PE13 | D50A PWM3 | TIM1_CH3 |
| 电机3方向 | PD8、PD9 | D50A IN1/IN2 | GPIO |
| 电机4 PWM | PE14 | D50A PWM4 | TIM1_CH4 |
| 电机4方向 | PD10、PD11 | D50A IN1/IN2 | GPIO |
| 编码器1 A/B | PA15、PB3 | MG513X GMR | TIM2_CH1/CH2 |
| 编码器2 A/B | PC6、PC7 | MG513X GMR | TIM3_CH1/CH2 |
| 编码器3 A/B | PD12、PD13 | MG513X GMR | TIM4_CH1/CH2 |
| 编码器4 A/B | PA0、PA1 | MG513X GMR | TIM5_CH1/CH2 |
| LF04 D1~D4 | PB6、PB7、PB8、PB9 | 四路红外 | GPIO输入 |
| HWT101 TX | PA3 | USART2_RX | USART2，9600 8N1 |
| HWT101 RX | PA2 | USART2_TX | USART2，9600 8N1 |
| 舵机 PWM | PC9 | HPS-0618SG PWM | TIM8_CH4，50 Hz |
| MaixCAM2 A21/TX | PA10 | USART1_RX | USART1，115200 8N1 |
| MaixCAM2 A22/RX | PA9 | USART1_TX | USART1，115200 8N1 |
| 启动按键 | PE4 | 按下接 GND | 上拉输入 |
| LCD SCK/MOSI/CS | PC10/PC12/PC11 | OpenMV LCD Shield | SPI3 |
| LCD BL/DC/RST | PC8/PD2/PD3 | OpenMV LCD Shield | GPIO |
| 系统 1 ms 时基 | - | - | TIM6 |

MaixCAM2 与 STM32 的 TX/RX 必须交叉，且必须共地。A21/A22 是 3.3 V 逻辑，禁止接
5 V。参考 Sipeed 官方 UART 文档：
https://wiki.sipeed.com/maixpy/doc/en/peripheral/uart.html

STM32 引脚复用以 ST 官方 STM32F407VE 数据手册为准：
https://www.st.com/resource/en/datasheet/stm32f407ve.pdf

## 供电边界

- MaixCAM2 按自身合格 5 V 电源供电；UART 只接 A21、A22、GND，不从 STM32 3.3 V
  引脚取电。
- HPS-0618SG 使用独立、足额电流的 5 V 降压支路，不能由 MCU 板载 5 V 小电流路径
  供电；舵机地、STM32 地、MaixCAM2 地必须共地。
- 电机 12 V 功率地与逻辑地单点汇接，舵机和视觉支路就近加电解与 0.1 uF 去耦。

## 串口协议

MaixCAM2 当前 `ComputerVision/H_demo (1)/H_demo/main.py` 已与本工程一致：

- `$TASK,1*` ~ `$TASK,6*`：选择题号，不启动。
- `$RUN,n*`：进入预备状态；STM32 回复 `$ACK,RUN,WAIT_PE4*`，仍必须按车上 PE4。
- `$TARGET,+3.5*`：第6问任意目标，单位 cm，范围 ±11.5 cm。
- `$BALL,1,+3.25,-4.50,0.913,123456*`：实测球位置、速度、质量、相机时间戳。
- `$BALL,2,...*`：短时光流/预测值，STM32 将控制权降为 65%。
- `$BALL,0,0,0,0,...*`：失效；250 ms 后舵机回中，连续 800 ms 后任务保护停车。
- `$STOP*`：最高优先级停车并让舵机缓回中位。
- STM32 每 200 ms 回传 `$STATE,题号,状态,耗时,视觉有效,位置*`。

USART1 采用 RXNE 中断 + 256 字节环形缓冲。视觉以 20 Hz 发送时，带宽不足
1 kB/s，远低于 115200 bit/s 的能力，当前不需要 DMA；DMA 应留给更高码率二进制
遥测，而不能用来掩盖接线或协议问题。

## 1~6 问实现关系

| 题号 | STM32 行为 | MaixCAM2/树莓派行为 |
|---|---|---|
| 1 | 电机停止、舵机回中 | RTSP 推流；树莓派实时显示、录像、保存、回放 |
| 2 | PE4 启动；中间两路巡线；离开后重返 A 横线停车；LCD 显示 SS.CC | 选题与状态显示 |
| 3 | 小车静止；球先稳定到 +5 cm，再反向稳定到 -5 cm | 连续发送球位置/速度 |
| 4 | 球目标 0；巡线到 B；LCD 计时 | 连续发送球位置/速度 |
| 5 | 球目标 0；巡线一圈，重返 A 停车 | 连续发送球位置/速度 |
| 6 | 球保持触屏设定的任意目标；巡线一圈，重返 A 停车 | T-/T+ 设置目标并发送 |

实体 PE4 的“消抖后释放沿”同时启动任务与计时。MaixCAM2 的 ARM 只能预备，不能
替代赛规要求的车载启动按键。

## 必须上车完成的四项标定

没有整车时无法负责任地写死以下机械量，全部集中在
`CONTROL/h_mission_config.h`，不需要再改业务代码。

1. **舵机方向与中位**：当前采用实测 75~179 度有效机械范围，安全脉宽
   1340~2480 us，中位 1910 us。若控制方向相反，只改 `HCFG_SERVO_DIRECTION` 为
   `-1`；再微调 `HCFG_SERVO_NEUTRAL_US`，使管道静态水平。
2. **滚球 PD**：先架空小车并限制舵机供电电流，从较小 Kp 开始。出现持续振荡先减
   `HCFG_BALL_KP_NUM`，再增加少量 `HCFG_BALL_KD_NUM`。禁止直接扩大机械脉宽。
3. **第4问 B 点里程**：B 无红外横线标志。实测 A→B 时四个
   `g_encoder_state[].total_count`，取平均绝对值写入
   `HCFG_TASK4_AB_ENCODER_COUNTS`。当前为 0 时仅使用 7000 ms 临时值，不能视为正式
   标定。
4. **重返 A 判定**：程序需先连续 5 个控制周期离开三/四路黑线，再连续 3 个周期
   检到三路及以上黑线才停车。若实际 A 横线与传感器安装不同，只调整两个 confirm
   参数，不改巡线逻辑。

## 上车测试顺序

1. 先断开电机和舵机功率，只接逻辑电源；确认 LCD 显示题号 2。
2. 接 MaixCAM2 后观察其界面由 `UART WAIT` 变为 `UART LINK`；Keil Watch 中
   `g_maixcam_state.received_frames` 应持续增加，错误/溢出计数保持 0。
3. 选第3问但不按 PE4，发送 `$ANGLE,75*`、`$ANGLE,179*` 检查机构方向和边界；确认
   无碰撞后才进入自动模式。
4. 架空四轮测试第2问；检查四个 `measured_speed` 是否追随各自
   `ramped_target`，且 `g_speed_fault_mask==0`。
5. 落地低速完成 A→B 里程标定，再测试重返 A；最后才提高速度并联调滚球。
6. 视觉断开 800 ms、按 STOP、电机堵转三种故障均必须使四电机立即停止。

## 编译结果

已使用 Keil MDK ARM Compiler 5.06u7 对本 uvprojx 完整重编译：

`Code=12578, RO-data=498, RW-data=76, ZI-data=2388；0 Error(s), 0 Warning(s)`

生成 HEX 位于 `OBJ/H_TrackCar_RightOnly_GyroPID_LCDTime65.hex`（构建产物受
`.gitignore` 管理，不作为源码提交）。
