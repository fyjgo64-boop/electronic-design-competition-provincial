# STM32F407VET6 H 题小车——Keil MDK5 + SPL 工程

这是一个独立、可移植的 STM32F407VET6 标准外设库（SPL）工程，目标 IDE 为
Keil µVision5。工程内已经包含 CMSIS、启动文件和完整的
`STM32F4xx_StdPeriph_Driver`，不会依赖本机某个绝对路径。

## 官方底座

- ST 固件：`STSW-STM32065 / STM32F4xx_DSP_StdPeriph_Lib V1.8.0`
- 固件文件：`stm32f4_dsp_stdperiph_lib_v180.zip`
- 校验：
  - MD5：`C876E4A7FE8E499A47D3854FB86305F4`
  - SHA-256：`6C215F9847C2D7229EA6EEEB545AD27437FCC0D8C0D5A0E5D792C4ABA08CBBB0`
- Keil 器件支持：当前工程由 µVision5 迁移并绑定到
  `Keil::STM32F4xx_DFP@3.0.0`。

源码包中的 `MCD-ST Liberty SW License Agreement V2.pdf` 已复制到
`Documentation`。请保留库文件中的 ST 版权头。

## 目录

```text
STM32F407VET6_H_Car_SPL/
├─ Project/MDK-ARM/
│  └─ STM32F407VET6_H_Car.uvprojx
├─ User/inc/                 板级配置与头文件
├─ User/src/                 主程序、中断、时钟、BSP
├─ Startup/                  ARM/Keil 启动文件
├─ Libraries/CMSIS/
├─ Libraries/STM32F4xx_StdPeriph_Driver/
├─ Documentation/
├─ Tools/generate_keil_project.ps1
├─ PINOUT.md
└─ README.md
```

## 在 Keil µVision5 中使用

1. 安装 Keil MDK5。
2. 在 Pack Installer 中安装 `STM32F4xx_DFP 3.0.0`。若使用命令行 Pack 工具：

   ```powershell
   cpackget add Keil::STM32F4xx_DFP@3.0.0
   ```

   DFP 3.x 不再自带 Device Startup/编译头文件，但本工程已经把匹配的 CMSIS 设备头、
   `system_stm32f4xx.c` 和启动文件放在本地，因此不影响编译；安装 DFP 的主要作用是
   提供器件数据库、SVD 和 `STM32F4xx_512.FLM` 下载算法。

3. 打开 `Project/MDK-ARM/STM32F407VET6_H_Car.uvprojx`。
4. 确认 Target 为 `STM32F407VET6_H_Car`，器件显示 `STM32F407VE`。
5. `Options for Target → Target` 中确认：
   - IROM1：起始 `0x08000000`，大小 `0x00080000`
   - IRAM1：起始 `0x20000000`，大小 `0x00020000`
   - Use MicroLIB：已启用
6. `C/C++ → Define` 应包含：

   ```text
   USE_STDPERIPH_DRIVER,STM32F40_41xxx,HSE_VALUE=8000000
   ```

7. Build 后生成 `Objects/STM32F407VET6_H_Car.hex`。
8. 使用 CMSIS-DAP/DAPLink，`Debug` 和 `Utilities` 均选择
   `CMSIS-DAP Debugger`，接口选择 SWD。因为 PA15/PB3 用作 TIM2 编码器，
   不能使用完整 JTAG。
9. `Options for Target → Utilities → Settings → Flash Download` 中确认存在
   `STM32F4xx 512KB Flash`；它对应器件包里的 `STM32F4xx_512.FLM`。

工程按经典 ARM Compiler 5 工程格式生成。若电脑只安装了 Arm Compiler 6，可在
`Manage Project Items → Folders/Extensions` 或 Target 的 Compiler 选项中切换到 AC6；
所有用户代码均为 C99，未使用 ARMCC 私有扩展。

## 时钟前提

当前 `User/src/system_stm32f4xx.c` 以常见系统板的 **8 MHz HSE 晶振**配置：

- HSE = 8 MHz
- PLLM = 8
- PLLN = 336
- PLLP = 2
- SYSCLK = 168 MHz
- APB1 = 42 MHz，APB1 定时器时钟 = 84 MHz
- APB2 = 84 MHz，APB2 定时器时钟 = 168 MHz

如果你的系统板不是 8 MHz 晶振，不要直接下载运行。25 MHz 晶振板需要把
`HSE_VALUE` 改成 `25000000`，并把 `PLLM` 改回 `25`。

用户给出的 USART1 描述中只清楚出现了 PA10；这里按 STM32F407 的标准成对映射补全为
**PA9=TX、PA10=RX**。如果你的底板已经把 USART1 映射到其他接插件，请以原理图为准。

## 已初始化的板级接口

- `BSP_Motor_*`：四路 TIM1 20 kHz PWM + 8 个方向 GPIO；
- `BSP_Servo_*`：PC9/TIM8_CH4，50 Hz；
- `BSP_Encoder_*`：TIM2/3/4/5 正交编码器；
- `BSP_UART_*`：USART1/USART2 中断接收环形缓冲区；
- `BSP_LineSensor_*`：LF04 四路数字巡线和加权误差；
- `BSP_Time_*`：1 ms SysTick。

`main.c` 完成安全初始化后运行 `app_h_control.c` 中的H题状态机。MG513X GMR按
500 PPR、1:28减速比和定时器四倍频标定为56000 counts/输出轴一圈。四路电机使用
100 Hz编码器速度PI内环；LF04误差生成期望偏航角，HWT101偏航角和Z轴角速度构成姿态
外环，外环输出左右轮速度差。钢球采用MaixCAM2位置反馈的位置-速度闭环。全部关键参数
集中在 `User/inc/board_config.h`。

```c
BSP_Motor_Set(MOTOR_1, 500);   /* 正转 50% */
BSP_Motor_Set(MOTOR_2, -300);  /* 反转 30% */
BSP_Motor_CoastAll();          /* PWM=0，A=B=0 */
```

## H题操作

- `MODE`：待机时在赛题第2至第6项之间循环；
- `-` / `+`：第6项待机时，以1 cm步进选择任意目标位置；若不按这两个键，
  START时自动锁定钢球当前所在位置；
- `START`：启动并同时开始计时；运行中再次按下立即急停；
- 完成或故障后按一次 `START` 返回待机，再按一次重新开始。

OpenMV LCD Shield Rev 2（ST7735R，160×128横屏）替代原TM1637数码管。待机时显示
四位模式号（`0002`至`0006`），开始后显示`SS.hh`格式的运行时间
（秒.百分之一秒），结束后冻结计时；视觉未就绪而拒绝启动时显示四条红色横线。
屏幕使用SPI3：PC10→SCK、PC12→SDA/MOSI、PC11→CS、PC8→LED、PD2→RS/DC、
PD3→RST、3.3V→VCC并与STM32共地。MaixCAM2串口须输出：

```text
$BALL,1,position_cm,velocity_px_s,confidence,time_ms*
$BALL,0,0,0,0,time_ms*
```

当前H_demo已经使用这个协议。STM32自行用厘米位置差分计算速度，不把摄像头像素速度直接
混入物理量闭环。启动和停止时STM32还会发送 `$REC,START*` 与 `$REC,STOP*`，供后续在
MaixCAM2端接入自动录像；若相机程序暂未处理这两条命令，不影响位置接收。

详细调试顺序、五种模式对应关系和验收清单见 `H_CONTROL_TUNING.md`。

## 上电前检查

- MCU、MaixCAM2、HWT101、LF04、驱动器必须共地；
- MCU GPIO 只能承受符合数据手册的逻辑电平，优先统一为 3.3 V；
- 四个GMR编码器使用3.3 V供电；其A/B高电平跟随编码器供电，不要以5 V供电后直连MCU；
- 舵机 5 V 电源不要从 STM32 板载 5 V 小电流路径硬带，单独降压供电并共地；
- 电机电源与逻辑电源分支布线，驱动器附近加足够的储能和去耦；
- 第一次测试将车轮架空，先验证编码器符号、方向 GPIO 和急停逻辑。
