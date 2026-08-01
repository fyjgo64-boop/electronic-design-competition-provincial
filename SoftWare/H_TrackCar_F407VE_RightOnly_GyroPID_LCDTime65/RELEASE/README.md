# H题 STM32F407VET6 固件交付说明

## BENCH_SAFE

- `HCFG_BENCH_MOTOR_LOCKOUT=1`：TIM1 四路电机 PWM 和方向输出被持续硬清零。
- `HCFG_BENCH_UART_AUTO_START=1`：允许 MaixCAM2 串口命令在台架上直接启动任务状态机。
- 用途：视觉、UART、舵机、LCD 和任务状态机联调；适用于当前桌面散线状态。
- 已通过 CMSIS-DAP 实际烧录并确认四路电机 PWM 为 0。

## COMPETITION

- `HCFG_BENCH_MOTOR_LOCKOUT=0`：解除电机硬锁，速度环和巡线控制可工作。
- `HCFG_BENCH_UART_AUTO_START=0`：串口只选题/预置，必须按 PE4 实体启动键开始测试。
- 用途：车体装配完成、架空轮胎检查无误并完成场地标定后使用。
- 当前桌面散线状态严禁烧录或运行该版本。

两套目录均保存 HEX、AXF、MAP 和构建日志。烧录前必须核对目录名，禁止把
`COMPETITION` 误烧到未装配完成的车辆。

## SHA-256

- `BENCH_SAFE/H_TrackCar_BENCH_SAFE.hex`：`7498EF2CCBA6D6F58BEF3ADBB3BBF24C198C7F207BE1DC1DA49166555CB5B55A`
- `COMPETITION/H_TrackCar_COMPETITION.hex`：`63575F1283BBD7A78315BD634227F1B3DAB7798C6553F32DC43163800E5B6C8A`
