#ifndef __BALL_CONTROL_H
#define __BALL_CONTROL_H

#include "stm32f4xx.h"

typedef struct
{
    volatile uint8_t enabled;
    volatile uint8_t vision_ready;
    volatile uint8_t vision_validity;
    volatile uint8_t settled_samples;
    volatile int32_t target_centi_cm;
    volatile int32_t position_centi_cm;
    volatile int32_t velocity_centi_cm_s;
    volatile int32_t error_centi_cm;
    volatile int16_t control_offset_us;
    volatile uint16_t score_milli;
    volatile uint32_t vision_age_ms;
} BallControlState_t;

extern volatile BallControlState_t g_ball_control_state;

void BallControl_Init(void);
void BallControl_Enable(uint8_t enable);
void BallControl_SetTargetCentiCm(int32_t target_centi_cm);
void BallControl_Update10ms(uint32_t now_ms);
uint8_t BallControl_VisionReady(uint32_t now_ms);
uint8_t BallControl_IsSettled(int32_t tolerance_centi_cm,
                              uint8_t required_samples);

#endif
