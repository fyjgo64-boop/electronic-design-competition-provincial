# 构建验证状态

## OpenMV LCD Shield替换TM1637

- 活动Keil目标已移除`bsp_tm1637.c`，加入`bsp_openmv_lcd.c`。
- ST7735R通过SPI3驱动：PC10=SCK、PC12=MOSI、PC11=CS、PC8=LED、PD2=DC、PD3=RST。
- 运行时间按`SS.hh`显示，并在结束或故障时冻结；仅重绘变化的数码段。
- `stm32f4xx_spi.c`已重新加入活动目标。
- F103示例的TIM2计时器没有迁移，避免与1号电机编码器TIM2冲突；继续使用SysTick计时。

## H题完整应用构建

2026-07-31已在原标准库工程上加入：

- T2-T6五种赛题测试状态机；
- 轮趣MG513X GMR按500 PPR、1:28、正交四倍频标定为56000 counts/输出轴一圈；
- 四路TIM2/3/4/5硬件编码器100 Hz速度PI内环；
- LF04生成期望偏航角，HWT101偏航角与Z轴角速度构成姿态外环；
- 姿态外环输出左右轮速度差，并带A点横线识别、丢线保持和超时保护；
- MaixCAM2 `$BALL` 协议解析与钢球位置-速度闭环；
- HWT101 0x55/0x52/0x53帧解析；
- OpenMV LCD四位大数字模式提示与百分之一秒计时；
- MODE、目标-/+、START/急停四按键；
- T6未手动输入目标时自动锁定钢球起始位置；
- 运行起止录像控制消息 `$REC,START*` / `$REC,STOP*`。

本机Keil真实Build结果：

```text
Compiler: ARMCC V5.06 update 7 (build 960)
Program Size: Code=9908 RO-data=556 RW-data=120 ZI-data=1728
0 Error(s), 0 Warning(s)
```

输出文件：

- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.axf`
- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.hex`
- `Project/MDK-ARM/build_openmv_lcd.log`

工程完整性检查：

```text
PROJECT VERIFICATION PASSED
Target: STM32F407VET6_H_Car
Device: STM32F407VE
Build files: 23
Complete SPL source files: 43
Complete SPL headers: 38
```

## 工程基础

- Keil `.uvprojx` XML可解析；
- 目标器件为 `STM32F407VE`；
- IROM1为512 KB，IRAM1为128 KB；
- 8 MHz HSE、PLLM=8、168 MHz SYSCLK配置一致；
- 用户代码没有混入 `stm32f4xx_hal_*`；
- 完整SPL包含43个 `.c` 和38个 `.h`；
- µVision：`D:\English Install\MDK\UV4\UV4.exe`。

编译通过只证明程序接口和链接正确。电机方向、编码器每圈计数、车轮有效直径、
LF04有效电平、舵机中心和控制增益必须按 `H_CONTROL_TUNING.md` 在实车上依次校准。
