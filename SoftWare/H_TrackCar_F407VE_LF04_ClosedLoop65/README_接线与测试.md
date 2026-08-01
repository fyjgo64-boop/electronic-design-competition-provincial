# STM32F407VET6 LF04循迹＋四轮速度闭环（65 mm轮）

## 为什么换轮后不必从零开始

只更换85 mm轮为65 mm轮时，下列内容不变：

- 电机、驱动板和STM32引脚
- 编码器A/B接线及方向
- 编码器每圈约31008 counts
- 四轮速度PI结构
- LF04接线和黑白极性

变化的是轮子周长和地面扭矩：

- 相同编码器转速下，65 mm轮线速度是85 mm轮的约76.5%。
- 相同电机轴扭矩下，理论地面驱动力提高约30.8%。

因此65 mm轮更适合当前偏重的四轮滑移转向底盘。

## 本版本相对85 mm工程的调整

- 轮径记录改为65 mm。
- 基础速度目标600 counts/10ms，约0.40 m/s、116 RPM。
- PWM闭环输出上限由500提高到700。
- 加入80 PWM的地面负载/静摩擦补偿。
- 速度积分范围扩大，允许重载时继续增加动力。
- 循迹只使用中左 D2（PB7）和中右 D3（PB8），外侧 D1/D4 不参与控制。
- D2、D3 同时见黑线时直行；仅 D2 见线时左转；仅 D3 见线时右转。
- 已经见线后，只要 D2、D3 同时丢线一个 10 ms 控制周期，就立即清除 PWM 并锁定停车。
- 停车后即使重新见线也不会自行启动，必须复位或再次调用 `Tracking_Enable(1)`。

## 当前主要参数

```c
TRACK_STRAIGHT_TARGET                 = 520
TRACK_TURN_INNER_TARGET               = 360
TRACK_TURN_OUTER_TARGET               = 620
TRACK_MIDDLE_LOST_CONFIRM_CYCLES      = 1
SPEED_PWM_OUTPUT_MAX       = 700
SPEED_LOAD_PWM_BOOST       = 80
```

## 接线

| 功能 | STM32引脚 |
|---|---|
| 电机1 PWM / A1 / B1 | PE9 / PB12 / PB13 |
| 电机2 PWM / A2 / B2 | PE11 / PB14 / PB15 |
| 电机3 PWM / A3 / B3 | PE13 / PD8 / PD9 |
| 电机4 PWM / A4 / B4 | PE14 / PD10 / PD11 |
| 电机1编码器A/B | PA15 / PB3 |
| 电机2编码器A/B | PC6 / PC7 |
| 电机3编码器A/B | PD12 / PD13 |
| 电机4编码器A/B | PA0 / PA1 |
| LF04 D1（最左） | PB6 |
| LF04 D2 | PB7 |
| LF04 D3 | PB8 |
| LF04 D4（最右） | PB9 |
| 幻尔PWM舵机信号 | PC9 / TIM8_CH4 |

### OpenMV LCD Shield Rev 2计时屏

| 屏幕信号 | STM32引脚 |
|---|---|
| P0 / SDI | PC12（SPI3 MOSI） |
| P2 / SCK | PC10（SPI3 SCK） |
| P3 / CS | PC11 |
| P6 / LED | PC8 |
| P7 / LCD RESET | PD3 |
| P8 / RS/DC | PD2 |
| 3.3V / GND | 3.3V / GND |

注意：右排顶部的`RST`以及倒数第二针`VIN`在该Shield上均为NC；
真正的液晶复位必须接`P7`，RS/DC必须接`P8`。

计时显示格式为`SS.CC`：等待黑线时保持`00.00`，D2 或 D3 第一次检测到
黑线、车辆开始闭环运动时清零启动；中间两路同时丢线并进入锁定停车，
或发生速度故障后冻结。TIM6提供独立1ms时基，最大显示`99.99`。

所有逻辑地必须共地。12V只接电机驱动电源端。

## 第0步：机械复检

队友更换轮子后，烧录前检查：

1. 四个65 mm轮均已锁紧，没有蹭到底板、电机支架或线束。
2. 左右轮没有装歪，四轮都能接触地面。
3. 断开12V后，用相近力度转动四轮，阻力应大致接近。
4. 没有改变电机两根动力线和编码器插头。

如果动过电机线，必须重新确认电机正转方向；只拆装轮子不需要重新修改编码器方向。

## 第1步：架空复检

打开：

`USER/H_TrackCar_LF04_ClosedLoop65.uvprojx`

把车架空，LF04中间对准黑线，接通12V并复位。3秒后四轮应同时正转。

Watch：

```c
g_tracking_state.mode
g_tracking_state.sensor_middle_bits
g_tracking_state.stop_latched
g_tracking_state.left_target
g_tracking_state.right_target
g_speed_fault_mask
g_speed_control_state[0].measured_speed
g_speed_control_state[1].measured_speed
g_speed_control_state[2].measured_speed
g_speed_control_state[3].measured_speed
g_speed_control_state[0].pwm_output
g_speed_control_state[1].pwm_output
g_speed_control_state[2].pwm_output
g_speed_control_state[3].pwm_output
```

正常直线状态：

- `mode=2`
- `sensor_middle_bits=0x06`
- 左右目标均为520
- 四路测量速度接近各自目标
- `g_speed_fault_mask=0`

## 第2步：手动移动黑线验证转弯

- 只有 D2 见黑线：`sensor_middle_bits=0x04`，目标为左360、右620。
- 只有 D3 见黑线：`sensor_middle_bits=0x02`，目标为左620、右360。
- D2、D3 都见黑线：`sensor_middle_bits=0x06`，目标为左520、右520。
- 拿走黑线：10 ms 内进入 `mode=5`，`stop_latched=1`，四路目标及 PWM 立即清零。
- 丢线停车后重新放回黑线，车辆仍应保持停车；这是终点停车锁存，不执行找线。

转向目标会比85 mm版本变化更明显，这是为四轮滑移转向底盘增加的修正。

## 第3步：低速落地

1. 在空旷区域准备直接切断12V。
2. LF04中间对准黑线。
3. 复位，等待3秒启动。
4. 第一轮只测试一个弯道加一段直线。
5. 如果自行停车，保持现场状态并暂停调试，记录下面变量。

```c
g_tracking_state.mode
g_tracking_state.sensor_middle_bits
g_tracking_state.stop_latched
g_tracking_state.sensor_active_count
g_tracking_state.lost_cycles
g_speed_fault_mask
g_speed_control_state[0].requested_target
g_speed_control_state[0].measured_speed
g_speed_control_state[0].pwm_output
g_speed_control_state[1].requested_target
g_speed_control_state[1].measured_speed
g_speed_control_state[1].pwm_output
g_speed_control_state[2].requested_target
g_speed_control_state[2].measured_speed
g_speed_control_state[2].pwm_output
g_speed_control_state[3].requested_target
g_speed_control_state[3].measured_speed
g_speed_control_state[3].pwm_output
```

- `mode=5`：中间 D2/D3 同时丢线，停车已锁存。
- `mode=6`：某个轮子速度故障，故障位1/2/4/8对应电机1/2/3/4。
- PWM接近700而速度明显低：检查电池压降、驱动板、轮子摩擦和机械负载，不要继续提高软件目标。

Keil暂停CPU后PWM可能保持原值，不能把Debug Stop当作紧急停车。紧急情况直接切断12V。

## 参数文件

- 65 mm轮径和电机前馈：`CONTROL/vehicle_speed_config.h`
- 速度PI、负载补偿和保护：`CONTROL/speed_control.h`
- 中间两路循迹速度、离散转向和停车锁存：`CONTROL/line_tracking.h`
- LF04极性：`DRIVERS/lf04.h`

## 幻尔 PWM 舵机测试（PC9 / TIM8_CH4）

本版本按三线 PWM 舵机驱动，接线如下：

| 舵机线 | 连接位置 |
|---|---|
| 信号线（常见为白/黄/橙） | STM32 PC9 |
| 电源正极（常见为红） | 独立大电流舵机电源正极 |
| GND（常见为黑/棕） | 舵机电源GND，并与STM32 GND共地 |

禁止从STM32的3.3V引脚给舵机供电。舵机应使用与铭牌一致的电压和足够电流的独立降压输出；大扭矩型号启动或堵转电流可能达到数安培。

程序行为：

1. `Servo_Init()`在程序开始时立即输出1500 us，将中位定义为软件零点。
2. 保持零点3秒，与小车原有安全启动时间重合。
3. `Servo_StartSweep()`启动往复测试。
4. 舵机在1100~1900 us之间平滑往复，不直接触碰500/2500 us机械端点。
5. `Servo_Update10ms()`由主循环调用，每20 ms改变5 us，单程约3.2秒。

Keil Watch可以观察：

```c
g_servo_state.pulse_us
g_servo_state.direction
g_servo_state.sweeping
```

可在`DRIVERS/servo.h`中调整`SERVO_ZERO_US`、`SERVO_SWEEP_MIN_US`、`SERVO_SWEEP_MAX_US`和`SERVO_SWEEP_STEP_US`。如果实际器件是LX/HTS等串口总线舵机，而不是三线PWM舵机，则不能使用PC9/TIM8方案，必须改成半双工UART协议。

## CMSIS-DAP 下载配置与 PDSC 报错处理

本工程的目标芯片是 `STM32F407VET6`，片内 Flash 容量为 512 KB。工程已统一为以下配置：

- Device Pack：`Keil.STM32F4xx_DFP.3.0.0`
- Flash Algorithm：`STM32F4xx_512.FLM`
- Flash 地址范围：`0x08000000`，长度 `0x00080000`
- SWD 时钟：1 MHz
- Debug Description / PDSC Flash Sequence：关闭

关闭 PDSC 序列是有意设置。DFP 3.0.0 会在下载前执行器件识别序列；当小车电机运行、供电噪声较大、NRST 未接或另一台电脑的 Pack/调试器状态不同，序列中的 SWD 读取失败会被 Keil 统一显示为 `PDSC: Sequence Execution failed`。关闭该层不会关闭 CMSIS-DAP，也不会影响 `STM32F4xx_512.FLM` 正常擦写。

CMSIS-DAP 至少连接：

```text
CMSIS-DAP  -> STM32F407VET6 系统板
SWDIO      -> PA13 / SWDIO
SWCLK      -> PA14 / SWCLK
NRST       -> NRST
GND        -> GND
VTref/3V3  -> 3.3V（仅作电平参考；不要由两路电源同时给系统板供电）
```

下载前先让电机驱动处于停机状态，并确保 CMSIS-DAP、主控、电机驱动共地。Keil 的 Flash Download 选择 `Erase Sectors` 即可，不需要每次执行整片擦除。整片擦除不会解决主机端 Pack/PDSC 配置不一致问题。

两台电脑都应安装相同的 `Keil.STM32F4xx_DFP 3.0.0`。如果某台电脑仍然连接失败，在 Debug Settings 中确认调试器为 CMSIS-DAP、Port 为 SW、Max Clock 为 1 MHz，并使用硬件复位连接；不要重新启用 `Use Debug Description`。

## MaixCAM2 UART4 任务通信

| MaixCAM2 | STM32F407VET6 | 方向 |
|---|---|---|
| A21 / UART4_TX | PA10 / USART1_RX | MaixCAM2 发给主控 |
| A22 / UART4_RX | PA9 / USART1_TX | 主控 ACK 给 MaixCAM2 |
| GND | GND | 必须共地 |

两端均使用 3.3 V TTL、115200 8N1，不加 RS232 电平芯片，也不要把 5 V 接到信号脚。
`DRIVERS/maixcam_uart.c` 使用 USART1 RXNE 中断和 256 字节环形缓冲区，主循环解析
`$TASK,n*`、`$RUN,n*`、`$STOP*` 和 `$BALL,...*`。收到任务命令后主控回传 ACK，
MaixCAM2 屏幕由 `UART WAIT` 变为 `UART LINK` 才表示双向链路真实连通。

当前映射行为：第1项只做图传检查，第3项保持底盘静止，第2/4/5/6项进入现有 LF04
底盘循迹。第4~6项所需的滚球闭环仍须在后续任务控制器中接入，不能把当前公共底盘入口
误认为这些项目已全部完成。正式测评还必须由车身实体按键调用相同启动入口，触屏 RUN
仅供台架联调。
