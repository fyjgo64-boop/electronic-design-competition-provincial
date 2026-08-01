# 构建验证状态

## TM1637数码管替换

- 活动Keil目标已移除0.96英寸SPI OLED。
- `bsp_tm1637.c`使用PC10（CLK）和PC12（DIO）开漏方式驱动四位TM1637模块。
- 运行时间按`SS:CC`显示，并在结束或故障时冻结。
- `stm32f4xx_spi.c`不再加入活动目标。

## H题完整应用构建

2026-07-31已在原标准库工程上加入：

- T2-T6五种赛题测试状态机；
- 轮趣MG513X GMR按500 PPR、1:28、正交四倍频标定为56000 counts/输出轴一圈；
- 四路TIM2/3/4/5硬件编码器100 Hz速度PI内环；
- LF04生成期望偏航角，HWT101偏航角与Z轴角速度构成姿态外环；
- 姿态外环输出左右轮速度差，并带A点横线识别、丢线保持和超时保护；
- MaixCAM2 `$BALL` 协议解析与钢球位置-速度闭环；
- HWT101 0x55/0x52/0x53帧解析；
- TM1637四位数码管模式提示与百分之一秒计时；
- MODE、目标-/+、START/急停四按键；
- T6未手动输入目标时自动锁定钢球起始位置；
- 运行起止录像控制消息 `$REC,START*` / `$REC,STOP*`。

本机Keil真实Build结果：

```text
Compiler: ARMCC V5.06 update 7 (build 960)
Program Size: Code=8724 RO-data=508 RW-data=116 ZI-data=1724
0 Error(s), 0 Warning(s)
```

输出文件：

- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.axf`
- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.hex`
- `Project/MDK-ARM/build_cascade.log`

工程完整性检查：

```text
PROJECT VERIFICATION PASSED
Target: STM32F407VET6_H_Car
Device: STM32F407VE
Build files: 22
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
