#ifndef __LINE_TRACKING_H
#define __LINE_TRACKING_H

#include "stm32f4xx.h"

#define TRACK_CONTROL_PERIOD_MS 10U

/* All values in this structure are assigned together at the top of APP/main.c. */
typedef struct
{
    int16_t straight_speed;
    int16_t right_speed;
    int16_t sharp_right_speed;
    int16_t search_speed;
    int16_t right_correction;
    int16_t sharp_right_correction;
    int16_t search_right_correction;
    uint16_t d4_enable_ms;
    uint16_t d1_finish_enable_ms;
    int16_t gyro_deadband_dps;
    int16_t gyro_gain_num;
    int16_t gyro_gain_den;
    int16_t gyro_correction_max;
} Tracking_UserConfig_t;

extern const Tracking_UserConfig_t g_tracking_user_config;

typedef enum
{
    TRACK_STATE_DISABLED = 0,
    TRACK_STATE_WAIT_BUTTON,
    TRACK_STATE_STRAIGHT,
    TRACK_STATE_RIGHT,
    TRACK_STATE_SHARP_RIGHT,
    TRACK_STATE_SEARCH_RIGHT,
    TRACK_STATE_FINISHED
} Tracking_Mode_t;

typedef struct
{
    volatile uint8_t enabled;
    volatile Tracking_Mode_t mode;
    volatile uint8_t sensor_raw;
    volatile uint8_t sensor_black_bits;
    volatile uint8_t sensor_active_count;
    volatile int16_t sensor_error;
    volatile int16_t correction;
    volatile int16_t gyro_correction;
    volatile int16_t total_correction;
    volatile uint8_t gyro_online;
    volatile int16_t left_target;
    volatile int16_t right_target;
    volatile uint16_t run_cycles;
    volatile uint8_t d4_armed;
    volatile uint8_t d1_finish_armed;
} Tracking_State_t;

extern volatile Tracking_State_t g_tracking_state;

void Tracking_Init(void);
void Tracking_Enable(uint8_t enable);
void Tracking_Update10ms(void);
void Tracking_Stop(void);

#endif
