#ifndef __LINE_TRACKING_H
#define __LINE_TRACKING_H

#include "stm32f4xx.h"

#define TRACK_CONTROL_PERIOD_MS              10

/* 65mm wheel: base target 600 is about 0.40m/s. */
#define TRACK_BASE_TARGET                   600
#define TRACK_MIN_BASE_TARGET              400
#define TRACK_TARGET_MAX                   800
#define TRACK_CROSS_TARGET                 500
#define TRACK_SEARCH_TARGET                350

/* Lost-line handling. */
#define TRACK_FORWARD_GRACE_CYCLES           30
#define TRACK_SEARCH_STOP_CYCLES             100

/* Stronger skid-steer PD: correction = 1.0*error + 0.25*delta_error. */
#define TRACK_KP_NUM                          1
#define TRACK_KP_DEN                          1
#define TRACK_KD_NUM                          1
#define TRACK_KD_DEN                          4
#define TRACK_CORRECTION_MAX                400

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
    volatile int16_t sensor_error;
    volatile int16_t last_error;
    volatile int16_t last_nonzero_error;
    volatile int16_t correction;
    volatile int16_t left_target;
    volatile int16_t right_target;
    volatile uint16_t lost_cycles;
} Tracking_State_t;

extern volatile Tracking_State_t g_tracking_state;

void Tracking_Init(void);
void Tracking_Enable(uint8_t enable);
void Tracking_Update10ms(void);
void Tracking_Stop(void);

#endif
