#ifndef __BALL_SERVO_CONTROL_H
#define __BALL_SERVO_CONTROL_H

#include "stm32f4xx.h"

typedef enum
{
    BALL_SERVO_STOPPED = 0,
    BALL_SERVO_AUTOMATIC,
    BALL_SERVO_MANUAL
} BallServo_Mode_t;

typedef struct
{
    volatile BallServo_Mode_t mode;
    volatile uint8_t vision_ready;
    volatile uint8_t vision_validity;
    volatile int32_t target_centi_cm;
    volatile int32_t position_centi_cm;
    volatile int32_t velocity_centi_cm_s;
    volatile int32_t error_centi_cm;
    volatile int16_t control_offset_us;
    volatile uint16_t requested_pulse_us;
    volatile uint16_t output_pulse_us;
    volatile uint32_t vision_age_ms;
} BallServo_State_t;

extern volatile BallServo_State_t g_ball_servo_state;

void BallServoControl_Init(void);
void BallServoControl_SetNeutral(void);
void BallServoControl_SetAutomaticTarget(int32_t target_centi_cm);
void BallServoControl_SetManualPulse(int32_t pulse_us);
void BallServoControl_SetManualAngle(int32_t angle_deg);
void BallServoControl_Update10ms(void);

#endif
