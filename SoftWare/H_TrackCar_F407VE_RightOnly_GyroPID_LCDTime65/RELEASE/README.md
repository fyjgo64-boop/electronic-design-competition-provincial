# H题 STM32F407VET6 固件交付说明

## BENCH_SAFE

- `HCFG_BENCH_MOTOR_LOCKOUT=1`：TIM1 四路电机 PWM 和方向输出被持续硬清零。
- `HCFG_BENCH_UART_AUTO_START=1`：允许 MaixCAM2 串口命令在台架上直接启动任务状态机。
- `HCFG_BENCH_BALL_ONLY=1`：第4~6问仅验证静止滚球控制，不读取巡线或里程；
  该模式的 COMPLETE 只代表滚球子系统通过，不代表整题跑圈完成。
- `HCFG_BENCH_STARTUP_SERVO_ANGLE_DEG=70`：软件 70°/1278 us 对应当前机构
  已实机确认的“完全降下、机构标记约 179°”姿态；复位和重新上电后持续保持。
- 用途：视觉、UART、舵机、LCD 和任务状态机联调；适用于当前桌面散线状态。
- 已通过 CMSIS-DAP 实际烧录并确认四路电机 PWM 为 0。

## COMPETITION

- `HCFG_BENCH_MOTOR_LOCKOUT=0`：解除电机硬锁，速度环和巡线控制可工作。
- `HCFG_BENCH_UART_AUTO_START=0`：串口只选题/预置，必须按 PE4 实体启动键开始测试。
- `HCFG_BENCH_BALL_ONLY=0`：使用赛题规定的完整行驶和滚球联合状态机。
- 用途：车体装配完成、架空轮胎检查无误并完成场地标定后使用。
- 当前桌面散线状态严禁烧录或运行该版本。

两套目录均保存 HEX、AXF、MAP 和构建日志。烧录前必须核对目录名，禁止把
`COMPETITION` 误烧到未装配完成的车辆。

## SHA-256

- `BENCH_SAFE/H_TrackCar_BENCH_SAFE.hex`：`5C0E4C715FACD3A2AAC5F38E7EFA23EFC7A61F2FD05AC2174044F6C85B1B1E37`
- `COMPETITION/H_TrackCar_COMPETITION.hex`：`C95A41724C586F5628066EC1211D6233B45EECB0B91B6513BBE91C3DFC29E06C`
