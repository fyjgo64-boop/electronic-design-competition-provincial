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

- `BENCH_SAFE/H_TrackCar_BENCH_SAFE.hex`：`3CEEC20ABBB0F52174CCBC6C1480D8717974BAF7CE0667B2516C4AC175F00062`
- `COMPETITION/H_TrackCar_COMPETITION.hex`：`5F4CBC52B33336EF6B1293F191DD78283DB341DEEB47D6072D3E610C594D9A94`
