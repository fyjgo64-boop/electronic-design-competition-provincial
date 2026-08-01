#ifndef __TRACKING_H
#define __TRACKING_H

#include "stm32f4xx.h"

#define TRACK_CONTROL_PERIOD_MS       5

/* Initial safe values for bench/track tuning. PWM range is 0..999. */
#define TRACK_BASE_PWM                430//黑线居中的正常直行基础速度
#define TRACK_MIN_BASE_PWM            280//弯道最低限速，不会无限减速
#define TRACK_OUTPUT_MAX              820//单次最大转弯修正上限，限制最大拐弯幅度
#define TRACK_CROSS_PWM               300//四路全黑过十字线的直行速度
#define TRACK_SEARCH_PWM              240//丢线时原地找线的转动速度
#define TRACK_LOST_STOP_CYCLES        200  /* 200 * 5ms = 1 second */

/* Integer PD controller gains: correction = KP*error + KD*delta_error. */
#define TRACK_KP_NUM                  11//P 比例系数 = 分子 / 分母，越大拐弯越猛
#define TRACK_KP_DEN                  10//P 比例系数 = 分子 / 分母，越大拐弯越猛
#define TRACK_KD_NUM                  8//D 微分系数，越大防抖越强，过大容易卡顿
#define TRACK_KD_DEN                  10//D 微分系数，越大防抖越强，过大容易卡顿
#define TRACK_CORRECTION_MAX          460//单次最大转弯修正上限，限制最大拐弯幅度

void Tracking_Init(void);
void Tracking_Update(void);
void Tracking_Stop(void);

#endif
