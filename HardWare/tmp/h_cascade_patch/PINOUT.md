# STM32F407VET6 引脚分配

目标器件：STM32F407VET6（LQFP100，512 KB Flash，128 KB SRAM）。

## 电机与舵机

| 功能 | MCU 引脚 | 外设/通道 | 模式 | 备注 |
|---|---:|---|---|---|
| 电机1 PWM | PE9 | TIM1_CH1 / AF1 | 20 kHz PWM | D50A PWM/EN |
| 电机1方向 A/B | PB12 / PB13 | GPIO | 推挽输出 | 正转 A=1,B=0；反转 A=0,B=1 |
| 电机2 PWM | PE11 | TIM1_CH2 / AF1 | 20 kHz PWM | D50A PWM/EN |
| 电机2方向 A/B | PB14 / PB15 | GPIO | 推挽输出 | 同上 |
| 电机3 PWM | PE13 | TIM1_CH3 / AF1 | 20 kHz PWM | D50A PWM/EN |
| 电机3方向 A/B | PD8 / PD9 | GPIO | 推挽输出 | 同上 |
| 电机4 PWM | PE14 | TIM1_CH4 / AF1 | 20 kHz PWM | D50A PWM/EN |
| 电机4方向 A/B | PD10 / PD11 | GPIO | 推挽输出 | 同上 |
| 舵机 PWM | PC9 | TIM8_CH4 / AF3 | 50 Hz PWM | 默认 500–2500 µs，中心 1500 µs |

程序上电后将四路电机设为 PWM=0、A=B=0（滑行停止），避免上电误动作。没有根据 D50A
硬件手册确认前，不使用 A=B=1 的“刹车”组合。

## 编码器

| 电机 | A 相 | B 相 | 定时器 | 计数位宽 |
|---|---:|---:|---|---:|
| 1 | PA15 | PB3 | TIM2_CH1/CH2 / AF1 | 32 bit |
| 2 | PC6 | PC7 | TIM3_CH1/CH2 / AF2 | 16 bit |
| 3 | PD12 | PD13 | TIM4_CH1/CH2 / AF2 | 16 bit |
| 4 | PA0 | PA1 | TIM5_CH1/CH2 / AF2 | 32 bit |

PA15/PB3 上电默认属于 JTAG。工程把它们切换为 TIM2，因此调试口只保留 SWD：

- PA13：SWDIO
- PA14：SWCLK
- NRST：复位
- 不要再使用 JTAG 或 PB3/SWO 跟踪。

若某个编码器正负方向相反，修改 `User/inc/board_config.h` 中对应的
`ENCODERn_DIRECTION_SIGN` 为 `-1`，不用交换全局控制算法的符号。

轮趣MG513X GMR编码器参数为500 PPR、减速比1:28。TIM2/3/4/5使用A/B正交四倍频，
理论上每个减速箱输出轴一圈为 `500×4×28=56000 counts`。四个编码器统一由3.3 V供电
并与STM32共地；官方资料说明A/B高电平跟随编码器供电，因此禁止以5 V给编码器供电后
将A/B直接接到STM32。

## 串口

| 设备 | STM32 TX | STM32 RX | 外设 | 默认波特率 |
|---|---:|---:|---|---:|
| MaixCAM2 | PA9 | PA10 | USART1 / AF7 | 115200, 8N1 |
| HWT101TTL | PA2 | PA3 | USART2 / AF7 | 9600, 8N1 |

接线必须交叉：

- STM32 PA9(TX) → MaixCAM2 RX
- STM32 PA10(RX) ← MaixCAM2 TX
- STM32 PA2(TX) → HWT101 RX
- STM32 PA3(RX) ← HWT101 TX
- 所有模块 GND 共地

MaixCAM2 和 STM32 信号应使用 3.3 V 逻辑。HWT101TTL 的实际供电电压和串口电平以模块
铭牌/手册为准；若其 TX 为 5 V，不得直接接入 STM32。

## LF04 四路巡线

| LF04 通道（左→右） | STM32 引脚 | 模式 |
|---|---:|---|
| 1 | PB6 | GPIO 输入，上拉 |
| 2 | PB7 | GPIO 输入，上拉 |
| 3 | PB8 | GPIO 输入，上拉 |
| 4 | PB9 | GPIO 输入，上拉 |

默认 `LF04_ACTIVE_LOW=1`，即检测到线时输出低电平。如果实测逻辑相反，将其改为 `0`。
`BSP_LineSensor_GetError()` 返回约 `-3000..+3000` 的横向误差，负值表示线偏左。

## 四位 TM1637 数码管

| 数码管引脚 | STM32/电源 | 说明 |
|---|---:|---|
| CLK | PC10 | 5 V容忍GPIO，开漏输出 |
| DIO | PC12 | 5 V容忍GPIO，开漏双向数据/ACK |
| VCC | 稳压5V | 不接STM32的3.3V；手册要求5V以保证数码管压降裕量 |
| GND | 系统GND | 必须与STM32、5V降压模块共地 |

TM1637模块通常将CLK和DIO通过约10 kΩ电阻上拉到模块的5V电源，所以代码把PC10、PC12
配置为开漏且不启用内部上下拉，禁止改成推挽输出。PC10、PC12在STM32F407VET6上为
5 V容忍数字引脚。

数码管在待机时显示测试模式（`t-02`至`t-06`），开始后显示`SS:CC`（秒:百分之一秒），
完成或故障后冻结本次计时；因视觉未就绪而拒绝启动时显示`Err`。超过99.99 s时钳位为
`99:99`。

替换OLED后，PC11、PD2、PD3恢复为空闲GPIO；SPI3不再由本工程启用。

## 按键

| 功能 | STM32引脚 | 电气方式 |
|---|---:|---|
| MODE | PE2 | 按下接GND，内部上拉 |
| 目标位置 - | PE3 | 按下接GND，内部上拉 |
| 目标位置 + | PE4 | 按下接GND，内部上拉 |
| START/急停 | PE5 | 按下接GND，内部上拉 |

所有按键均有30 ms软件消抖。赛题要求的启动计时由PE5完成。

## 无冲突结论

这些复用功能在 STM32F407VET6 上可以同时使用：

- TIM1、TIM8 位于 APB2；
- TIM2、TIM3、TIM4、TIM5 位于 APB1；
- USART1 位于 APB2，USART2 位于 APB1；
- TM1637使用PC10/PC12普通开漏GPIO，不占用定时器、串口或SPI；
- PB6–PB9 只作为 GPIO，不占用 TIM4，因为 TIM4 已映射到 PD12/PD13。
