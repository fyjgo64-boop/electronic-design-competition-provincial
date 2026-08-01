#ifndef __SERVO_H
#define __SERVO_H

#include "stm32f4xx.h"

/*
 * Hiwonder three-wire PWM servo on PC9 / TIM8_CH4.
 * The software zero is the mechanical centre (1500 us), not an end stop.
 */
#define SERVO_PWM_PERIOD_US          20000U
#define SERVO_ABSOLUTE_MIN_US          500U
#define SERVO_ABSOLUTE_MAX_US         2500U
#define SERVO_ZERO_US                 1500U

/* Conservative first-test sweep. Expand only after checking the mechanism. */
#define SERVO_SWEEP_MIN_US            1100U
#define SERVO_SWEEP_MAX_US            1900U
#define SERVO_SWEEP_STEP_US              5U
#define SERVO_UPDATE_DIVIDER_10MS        2U

typedef struct
{
    volatile uint16_t pulse_us;
    volatile int8_t direction;
    volatile uint8_t sweeping;
    volatile uint8_t update_divider;
} Servo_State_t;

extern volatile Servo_State_t g_servo_state;

void Servo_Init(void);
void Servo_SetPulseUs(uint16_t pulse_us);
void Servo_GoZero(void);
void Servo_StartSweep(void);
void Servo_StopSweep(void);
void Servo_Update10ms(void);

#endif
