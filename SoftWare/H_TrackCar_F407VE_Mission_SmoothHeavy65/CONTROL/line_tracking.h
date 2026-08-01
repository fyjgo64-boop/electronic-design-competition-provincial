#ifndef __LINE_TRACKING_H
#define __LINE_TRACKING_H

#include "stm32f4xx.h"

#define TRACK_CONTROL_PERIOD_MS              10

/* 65mm wheel, heavy chassis: 700 counts/10ms is about 0.46m/s. */
#define TRACK_BASE_TARGET                   700
#define TRACK_MIN_BASE_TARGET              450
#define TRACK_TARGET_MAX                   900
#define TRACK_CROSS_TARGET                 600
#define TRACK_SEARCH_TARGET                400

/* Reduce the forward target progressively as the filtered error grows. */
#define TRACK_CURVE_SLOW_NUM                  1
#define TRACK_CURVE_SLOW_DEN                  2

/* Lost-line handling. */
#define TRACK_FORWARD_GRACE_CYCLES           30
#define TRACK_SEARCH_STOP_CYCLES             100

/* Heavy skid-steer PD. A smaller D term avoids kicks from discrete sensors. */
#define TRACK_KP_NUM                          5
#define TRACK_KP_DEN                          4
#define TRACK_KD_NUM                          1
#define TRACK_KD_DEN                          8
#define TRACK_CORRECTION_MAX                550

typedef enum
{
    TRACK_STATE_DISABLED = 0,
    TRACK_STATE_WAIT_LINE,
    TRACK_STATE_FOLLOW,
    TRACK_STATE_CROSS,
    TRACK_STATE_SEARCH,
    TRACK_STATE_LOST_STOP,
    TRACK_STATE_SPEED_FAULT
} Tracking_Mode_t;

typedef struct
{
    volatile uint8_t enabled;
    volatile uint8_t has_seen_line;
    volatile Tracking_Mode_t mode;
    volatile uint8_t sensor_raw;
    volatile uint8_t sensor_black_bits;
    volatile uint8_t sensor_active_count;
    volatile int16_t raw_error;
    volatile int16_t filtered_error;
    volatile int16_t sensor_error;
    volatile int16_t last_error;
    volatile int16_t last_nonzero_error;
    volatile int16_t correction;
    volatile int16_t left_target;
    volatile int16_t right_target;
    volatile uint16_t lost_cycles;
    volatile uint8_t filter_initialized;
} Tracking_State_t;

extern volatile Tracking_State_t g_tracking_state;

void Tracking_Init(void);
void Tracking_Enable(uint8_t enable);
void Tracking_SetSpeedPercent(uint8_t percent);
void Tracking_Update10ms(void);
void Tracking_Stop(void);

#endif
