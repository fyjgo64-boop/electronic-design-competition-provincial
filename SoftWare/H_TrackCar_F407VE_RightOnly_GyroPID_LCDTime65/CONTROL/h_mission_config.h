#ifndef __H_MISSION_CONFIG_H
#define __H_MISSION_CONFIG_H

/*
 * H题上车标定集中区。算法代码不应再散落修改常数。
 * 单位：速度=编码器计数/10 ms，位置=0.01 cm，脉宽=us，时间=ms。
 */

/* 台架调试硬锁：1 时主循环不调用速度环，四路 PWM 始终保持 0。装车后改为 0。 */
#define HCFG_BENCH_MOTOR_LOCKOUT                  1U
#define HCFG_BENCH_UART_AUTO_START                 1U
#define HCFG_BENCH_BALL_ONLY                       1U
#define HCFG_BENCH_SERVO_CALIBRATION_LOCK          0U
#define HCFG_BENCH_STARTUP_SERVO_ANGLE_DEG        103L

/* LF04 中间 D2/D3 巡线。 */
#define HCFG_LINE_STRAIGHT_SPEED             950
#define HCFG_LINE_CORNER_SPEED               800
#define HCFG_LINE_SEARCH_SPEED               620
#define HCFG_LINE_CORRECTION                  450
#define HCFG_LINE_SEARCH_CORRECTION           300
#define HCFG_LINE_LOST_STOP_CYCLES              3U

/* 起点 A 为约 5 cm 横线：先确认离开，再允许重返 A 停车。 */
#define HCFG_START_LEAVE_CONFIRM_CYCLES         5U
#define HCFG_FINISH_CONFIRM_CYCLES               3U
#define HCFG_TASK2_MIN_FINISH_MS              3000UL
#define HCFG_TASK5_6_MIN_FINISH_MS            8000UL

/*
 * 第4问 B 点没有电气标记。默认按时间到 B；实测编码器里程后，把下面
 * counts 改为正数即可优先按四轮平均绝对累计计数判断，重复性会更好。
 */
#define HCFG_TASK4_AB_ENCODER_COUNTS             0L
#define HCFG_TASK4_AB_FALLBACK_MS              7000UL

/* 视觉与滚球。 */
#define HCFG_VISION_FRESH_MS                    250UL
#define HCFG_VISION_ABORT_MS                    800UL
#define HCFG_BALL_SETTLE_ERROR_CENTI_CM          100L
#define HCFG_BALL_SETTLE_SPEED_CENTI_CM_S         80L
#define HCFG_BALL_SETTLE_CONFIRM_CYCLES           20U
#define HCFG_TASK3_POSITIVE_TARGET_CENTI_CM       500L
#define HCFG_TASK3_NEGATIVE_TARGET_CENTI_CM      -500L
#define HCFG_TASK3_TIME_LIMIT_MS                 5000UL

/*
 * 实测机构安全范围为 70~170 度；MaixCAM2 双向滚球标定得到水平角
 * 103 度（1644 us）。小角度为快速下降方向，上升保持柔和限速。
 */
#define HCFG_SERVO_SAFE_MIN_US                  1278U
#define HCFG_SERVO_NEUTRAL_US                   1644U
#define HCFG_SERVO_SAFE_MAX_US                  2388U
#define HCFG_SERVO_CONTROL_LIMIT_US              744L
#define HCFG_SERVO_RISE_SLEW_US_PER_10MS          25U
#define HCFG_SERVO_FALL_SLEW_US_PER_10MS         180U
#define HCFG_SERVO_DIRECTION                       -1L

/* 目标切换时短时打到安全端点，克服 PPR 槽和钢球的静摩擦。 */
#define HCFG_SERVO_BREAKAWAY_MIN_ERROR_CENTI_CM   250L
#define HCFG_SERVO_BREAKAWAY_DOWN_CYCLES           12U
#define HCFG_SERVO_BREAKAWAY_UP_CYCLES             28U

/* 初始滚球 PD 参数；必须在装车后从小 Kp 开始复核。 */
#define HCFG_BALL_KP_NUM                           58L
#define HCFG_BALL_KP_DEN                          100L
#define HCFG_BALL_KD_NUM                            4L
#define HCFG_BALL_KD_DEN                          100L
#define HCFG_PREDICTED_AUTHORITY_PERCENT           65L

#endif
