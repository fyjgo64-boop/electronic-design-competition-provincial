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

## OpenMV LCD Shield Rev 2（替换TM1637）

| 屏幕丝印 | STM32/电源 | 模式与说明 |
|---|---:|---|
| SDA | PC12 | SPI3_MOSI，AF6；该屏只写，不接MISO |
| SCK | PC10 | SPI3_SCK，AF6 |
| CS | PC11 | 推挽GPIO片选 |
| LED | PC8 | 推挽GPIO背光控制 |
| RS | PD2 | 推挽GPIO，数据/命令选择（DC） |
| RST | PD3 | 推挽GPIO，屏幕硬复位 |
| VCC | 3.3V | 禁止接12V或电机5V输出 |
| GND | 系统GND | 必须与STM32共地 |

屏幕控制器为ST7735R，配置为160×128横屏、RGB565、SPI模式0。SPI3位于APB1，
42 MHz外设时钟经4分频后SCK约10.5 MHz。待机显示`0002`至`0006`，开始后显示
`SS.hh`（秒.百分之一秒），结束后冻结；视觉未就绪时显示四条红色横线。
超过99.99 s钳位为`99.99`。

移植时没有搬入F103示例的TIM2计时器：TIM2必须继续供1号电机编码器PA15/PB3使用。
计时仍由整车工程已有SysTick完成，显示驱动本身不占任何定时器或DMA通道。

## 按键

| 功能 | STM32引脚 | 电气方式 |
|---|---:|---|
| MODE | PE2 | 按下接GND，内部上拉 |
| 目标位置 - | PE3 | 按下接GND，内部上拉 |
| 目标位置 + | PE5 | 按下接GND，内部上拉 |
| START/急停 | PE4 | 按下接GND，内部上拉 |

所有按键均有30 ms软件消抖。赛题要求的启动计时由PE4完成。

## 无冲突结论

这些复用功能在 STM32F407VET6 上可以同时使用：

- TIM1、TIM8 位于 APB2；
- TIM2、TIM3、TIM4、TIM5 位于 APB1；
- USART1 位于 APB2，USART2 位于 APB1；
- OpenMV LCD使用SPI3的PC10/PC12及PC8、PC11、PD2、PD3 GPIO；不占用TIM2或其他定时器；
- PB6–PB9 只作为 GPIO，不占用 TIM4，因为 TIM4 已映射到 PD12/PD13。

已逐项检查：上述六根屏幕信号线均不与四路电机PWM/方向、四路编码器、舵机、
USART1/USART2、LF04或四按键重叠。SPI3当前仅由屏幕使用，因此无需DMA即可满足10 ms
界面刷新；驱动只重绘发生变化的数码段，不会整帧反复刷新。
