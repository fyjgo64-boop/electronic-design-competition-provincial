# 构建验证状态

## H题完整应用构建

2026-07-31已在原标准库工程上加入：

- T2-T6五种赛题测试状态机；
- 四路编码器100 Hz速度PI闭环；
- LF04差速巡线、A点横线识别和丢线保护；
- MaixCAM2 `$BALL` 协议解析与钢球位置-速度闭环；
- HWT101 0x55/0x52/0x53帧解析；
- SSD1306 128x64 SPI OLED计时与状态显示；
- MODE、目标-/+、START/急停四按键；
- T6未手动输入目标时自动锁定钢球起始位置；
- 运行起止录像控制消息 `$REC,START*` / `$REC,STOP*`。

本机Keil真实Build结果：

```text
Compiler: ARMCC V5.06 update 7 (build 960)
Program Size: Code=9528 RO-data=676 RW-data=112 ZI-data=2728
0 Error(s), 0 Warning(s)
```

输出文件：

- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.axf`
- `Project/MDK-ARM/Objects/STM32F407VET6_H_Car.hex`
- `Project/MDK-ARM/build_h.log`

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
