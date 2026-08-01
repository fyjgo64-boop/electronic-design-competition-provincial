#ifndef __LINE_TRACKING_H
#define __LINE_TRACKING_H

#include "stm32f4xx.h"

#define TRACK_CONTROL_PERIOD_MS                  10U

/* LF04 D1..D4 are packed as bits 3..0; only middle D2/D3 control the car. */
#define LF04_MIDDLE_LEFT_BIT                    0x04U
#define LF04_MIDDLE_RIGHT_BIT                   0x02U
#define LF04_MIDDLE_MASK                        0x06U

/* Closed-loop encoder targets for the simple H-track curve. */
#define TRACK_STRAIGHT_TARGET                     520
#define TRACK_TURN_INNER_TARGET                   360
#define TRACK_TURN_OUTER_TARGET                   620
#define TRACK_MIDDLE_ERROR                        100

/* One 10 ms missing sample stops and latches the car immediately. */
#define TRACK_MIDDLE_LOST_CONFIRM_CYCLES            1U

typedef enum
{
    TRACK_STATE_DISABLED = 0,
    TRACK_STATE_WAIT_LINE,
    TRACK_STATE_FOLLOW,
    TRACK_STATE_CROSS,      /* Kept for debugger compatibility; unused here. */
    TRACK_STATE_SEARCH,     /* Kept for debugger compatibility; unused here. */
    TRACK_STATE_LOST_STOP,
    TRACK_STATE_SPEED_FAULT
} Tracking_Mode_t;

typedef struct
{
    volatile uint8_t enabled;
    volatile uint8_t has_seen_line;
    volatile uint8_t stop_latched;
    volatile Tracking_Mode_t mode;
    volatile uint8_t sensor_raw;
    volatile uint8_t sensor_black_bits;
    volatile uint8_t sensor_middle_bits;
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
