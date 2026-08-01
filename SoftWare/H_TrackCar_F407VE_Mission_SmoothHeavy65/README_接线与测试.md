# STM32F407VET6 LF04循迹＋四轮速度闭环（65 mm轮）

## H题最终集成（新增）

本工程现在同时包含四轮速度闭环、LF04 巡线、OpenMV LCD、TM1637 计时、
MaixCAM2 串口、HPS-0618SG 舵机和滚球位置控制。工程已用 ARMCC 5.06u7 编译，
结果为 0 Error / 0 Warning。

新增接口：

| 功能 | STM32F407VET6 | 对端 |
|---|---|---|
| MaixCAM2 串口 TX/RX | PA9 / PA10（USART1） | A22 / A21，交叉连接 |
| HPS-0618SG PWM | PC9（TIM8_CH4） | 舵机信号线，50 Hz |
| 实体启动键 | PE4 | 按下接 GND |
| OpenMV LCD | PC10 SCK、PC12 MOSI、PC11 CS、PC8 LED、PD2 RS、PD3 RST | 只用 3.3 V 逻辑 |
| TM1637 | PC4 CLK、PC5 DIO | 模块 5 V 供电 |

MaixCAM2、STM32、舵机电源负极必须共地。舵机单独使用足够电流的 5 V 降压输出，
不能从系统板 5 V 小电流引脚直接供电。

### 启动逻辑

1. 在 MaixCAM2 选择第 1~6 问；第 6 问用 T-/T+ 设置目标。
2. 触屏 ARM 只完成预备，不启动车辆。
3. 按车身 PE4 后，TIM6 清零并开始计时，符合题目实体按键要求。
4. 视觉数据超过 220 ms 未更新时，舵机目标自动回到 1500 µs；第 3~6 问进入视觉故障。

第 3 问采用非阻塞状态机：目标先置 `+5.00 cm`，球到达 `+4.50 cm` 后立即反向到
`-5.00 cm`，最终连续 200 ms 满足位置误差不超过 1 cm 且速度较低后停车计时。

### 舵机安全范围与方向

- 上电中位：1500 µs。
- 控制范围：1080~1920 µs；绝不会采用旧测试程序的阻塞 20 s 延时。
- 每 10 ms 最多变化 14 µs，避免机械冲击。
- 如果正控制量使钢球向负坐标移动，只改
  `DRIVERS/servo_hps0618sg.h` 中的 `SERVO_HPS_DIRECTION` 为 `-1`。

滚球初始 PD 参数位于 `CONTROL/ball_control.c`。STM32 尚未连接时只能完成编译和静态
检查；上车后必须先架空车轮、拆下滚球，再确认舵机方向和中位，不能直接进行全任务测试。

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
- 循迹比例修正由0.5倍提高到1.0倍。
- 最大转向修正由240提高到400。
- 丢线搜索目标提高到350。
- 单独保存最近一次非零偏移方向；车辆在直线居中后突然丢线，也不会立即忘记应向哪侧找线。

## 当前主要参数

```c
TRACK_BASE_TARGET          = 600
TRACK_MIN_BASE_TARGET      = 400
TRACK_TARGET_MAX           = 800
TRACK_CROSS_TARGET         = 500
TRACK_SEARCH_TARGET        = 350
TRACK_KP                   = 1.0
TRACK_KD                   = 0.25
TRACK_CORRECTION_MAX       = 400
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
- 左右目标接近600
- 四路测量速度接近各自目标
- `g_speed_fault_mask=0`

## 第2步：手动移动黑线验证转弯

- 黑线偏左：`left_target < right_target`
- 黑线偏右：`left_target > right_target`
- 拿走黑线：`mode=4`，车辆按最近一次偏移方向搜索
- 丢线超过1秒：`mode=5`，车辆停车

转向目标会比85 mm版本变化更明显，这是为四轮滑移转向底盘增加的修正。

## 第3步：低速落地

1. 在空旷区域准备直接切断12V。
2. LF04中间对准黑线。
3. 复位，等待3秒启动。
4. 第一轮只测试一个弯道加一段直线。
5. 如果自行停车，保持现场状态并暂停调试，记录下面变量。

```c
g_tracking_state.mode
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

- `mode=5`：LF04丢线超时。
- `mode=6`：某个轮子速度故障，故障位1/2/4/8对应电机1/2/3/4。
- PWM接近700而速度明显低：检查电池压降、驱动板、轮子摩擦和机械负载，不要继续提高软件目标。

Keil暂停CPU后PWM可能保持原值，不能把Debug Stop当作紧急停车。紧急情况直接切断12V。

## 参数文件

- 65 mm轮径和电机前馈：`CONTROL/vehicle_speed_config.h`
- 速度PI、负载补偿和保护：`CONTROL/speed_control.h`
- 循迹速度、转向PD和丢线策略：`CONTROL/line_tracking.h`
- LF04极性：`DRIVERS/lf04.h`
