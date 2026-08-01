#ifndef __MOTOR_H
#define __MOTOR_H

#include "stm32f4xx.h"

/* TIM1 PWM: 168MHz / (15 + 1) / (999 + 1) = 10.5kHz */
#define MOTOR_PWM_PERIOD             999
#define MOTOR_PWM_PRESCALER          15
#define MOTOR_PWM_MAX                999

/*
 * Motor placement used by Tracking_Update():
 *   Motor1 = left front,  Motor2 = right front
 *   Motor3 = left rear,   Motor4 = right rear
 *
 * If a wheel rotates backwards when given a positive speed, change its
 * corresponding macro from 0 to 1. Do not change the tracking algorithm.
 */
#define MOTOR1_DIRECTION_REVERSED    0
#define MOTOR2_DIRECTION_REVERSED    0
#define MOTOR3_DIRECTION_REVERSED    0
#define MOTOR4_DIRECTION_REVERSED    0

/* Per-wheel open-loop trim in percent. Tune after all wheels rotate correctly. */
#define MOTOR1_TRIM_PERCENT          100
#define MOTOR2_TRIM_PERCENT          100
#define MOTOR3_TRIM_PERCENT          100
#define MOTOR4_TRIM_PERCENT          100

void Motor_Init(void);
void Motor_SetSpeed(uint8_t motor_id, int16_t pwm);
void Motor_SetFourSpeeds(int16_t motor1, int16_t motor2,
                         int16_t motor3, int16_t motor4);
void Motor_SetSideSpeeds(int16_t left_pwm, int16_t right_pwm);
void Motor_StopAll(void);

#endif
