#ifndef __ENCODER_H
#define __ENCODER_H

#include "stm32f4xx.h"

#define ENCODER_COUNT_PERIOD          0xFFFF
#define ENCODER_INPUT_FILTER          6

/*
 * Spin every wheel by hand in the vehicle-forward direction.
 * If its total count decreases, change the corresponding value to 1.
 */
#define ENCODER1_DIRECTION_REVERSED   1
#define ENCODER2_DIRECTION_REVERSED   0
#define ENCODER3_DIRECTION_REVERSED   1
#define ENCODER4_DIRECTION_REVERSED   0

typedef struct
{
    volatile int16_t delta_10ms;
    volatile int32_t total_count;
} Encoder_State_t;

/*
 * These variables are intentionally global so they can be added directly to
 * the Keil Watch window:
 *   g_encoder_state[0] = motor 1, ... g_encoder_state[3] = motor 4
 */
extern volatile Encoder_State_t g_encoder_state[4];

void Encoder_Init(void);
void Encoder_Update10ms(void);
void Encoder_ResetTotals(void);
int16_t Encoder_GetDelta(uint8_t motor_id);
int32_t Encoder_GetTotal(uint8_t motor_id);

#endif
