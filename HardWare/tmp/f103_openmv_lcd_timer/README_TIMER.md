# STM32F103C8T6 + OpenMV LCD Shield 四位计时器

## 功能

- 使用STM32F103C8T6标准外设库工程；
- 驱动OpenMV LCD Shield的ST7735R 1.8英寸、128×160、RGB565屏；
- 屏幕旋转为160×128横屏；
- 以七段数码管样式显示四位十进制计时，格式为`SS.hh`；
- TIM2每10 ms产生一次中断，显示从`00.00`计到`99.99`后自动回零；
- 只重绘发生变化的七段，避免软件SPI每10 ms刷新整屏。

## 接线

| OpenMV LCD Shield | 功能 | STM32F103C8T6 |
|---|---|---|
| P0 | MOSI | PA7 |
| P2 | SCLK | PA5 |
| P3 | CS | PA4 |
| P6 | 背光 | PB10 |
| P7 | RESET | PB1 |
| P8 | D/C、RS | PB0 |
| 3.3V | 屏幕电源 | 3.3V |
| GND | 共地 | GND |

屏幕必须使用3.3V供电和3.3V逻辑。SPI为Mode 0、只写模式，不需要MISO。

## 使用

用Keil MDK5打开`Project.uvprojx`，选择`STM32F103C8T6_OpenMV_LCD_Timer`目标后编译。
下载到STM32F103C8T6，复位后立即从`00.00`开始计时。

`Hardware/OpenMV_LCD.c`顶部集中定义了全部引脚。若实际转接板引脚不同，只修改这些宏和
`LCD_GPIO_Init()`即可。若画面方向反了，修改ST7735R的`MADCTL`参数`0xA8`。

## 编译验证

已使用Keil ARMCC V5.06 update 7全量编译：

```text
Program Size: Code=3154 RO-data=330 RW-data=8 ZI-data=1632
0 Error(s), 0 Warning(s)
```

可直接烧录文件：`Objects/STM32F103C8T6_OpenMV_LCD_Timer.hex`。
