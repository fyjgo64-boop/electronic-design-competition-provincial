#ifndef __SERVO_HPS0618SG_H
#define __SERVO_HPS0618SG_H

#include "stm32f4xx.h"

/* Hiwonder HPS-0618SG three-wire PWM servo: PC9 / TIM8_CH4, 50 Hz. */
#define SERVO_HPS_PWM_PERIOD_US          20000U
#define SERVO_HPS_ABSOLUTE_MIN_US          500U
#define SERVO_HPS_ABSOLUTE_MAX_US         2500U
#define SERVO_HPS_NEUTRAL_US              1500U

/* The mechanism already approaches its height limit in the test project. */
#define SERVO_HPS_CONTROL_MIN_US           1080U
#define SERVO_HPS_CONTROL_MAX_US           1920U
#define SERVO_HPS_MAX_STEP_PER_10MS_US       14U

/* Set to -1 if positive pulse makes the ball move toward negative x. */
#define SERVO_HPS_DIRECTION                    1

typedef struct
{
    volatile uint16_t current_pulse_us;
    volatile uint16_t target_pulse_us;
    volatile uint8_t output_enabled;
} ServoHpsState_t;

extern volatile ServoHpsState_t g_servo_hps_state;

void ServoHps_Init(void);
void ServoHps_SetTargetPulseUs(uint16_t pulse_us);
void ServoHps_SetControlUs(int16_t offset_us);
void ServoHps_GoNeutral(void);
void ServoHps_Update10ms(void);
void ServoHps_OutputEnable(uint8_t enable);

#endif
