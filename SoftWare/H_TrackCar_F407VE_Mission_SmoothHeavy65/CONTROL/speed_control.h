#ifndef __SPEED_CONTROL_H
#define __SPEED_CONTROL_H

#include "stm32f4xx.h"

/* Controller runs once after every Encoder_Update10ms(). */
#define SPEED_CONTROL_PERIOD_MS              10
#define SPEED_TARGET_MAX                    900
#define SPEED_TARGET_RAMP_STEP               40

/*
 * Conservative fixed-point PI values for the first raised-wheel test.
 * P = error / 8
 * I = accumulated_error / 256
 */
#define SPEED_KP_NUM                           1
#define SPEED_KP_DEN                           8
#define SPEED_KI_NUM                           1
#define SPEED_KI_DEN                         256
#define SPEED_INTEGRAL_ACC_LIMIT          102400L
#define SPEED_PWM_OUTPUT_MAX                 850

/*
 * A wheel is reported as having reached its target only after the ramp has
 * finished and the error has remained inside this band for 200 ms.  The
 * OpenMV LCD shows the resulting four-bit mask so floor testing is objective.
 */
#define SPEED_TRACK_TARGET_MIN               100
#define SPEED_TRACK_ERROR_TOLERANCE           60
#define SPEED_TRACK_CONFIRM_CYCLES            20

/*
 * Extra PWM over the raised-wheel feed-forward value. This compensates for
 * tyre/ground friction and the weight of the four-wheel skid-steer chassis.
 */
#define SPEED_LOAD_PWM_BOOST                  100

/* Protection: any detected motor fault stops all four motors. */
#define SPEED_STALL_TARGET_MIN               300
#define SPEED_STALL_PWM_MIN                  300
#define SPEED_STALL_MEASURED_MAX               5
#define SPEED_STALL_FAULT_CYCLES             100
#define SPEED_DIRECTION_CHECK_TARGET_MIN     100
#define SPEED_DIRECTION_MEASURED_MIN          10
#define SPEED_DIRECTION_FAULT_CYCLES          10

typedef struct
{
    volatile int16_t requested_target;
    volatile int16_t ramped_target;
    volatile int16_t measured_speed;
    volatile int16_t error;
    volatile int16_t feedforward_pwm;
    volatile int32_t integral_accumulator;
    volatile int16_t pwm_output;
    volatile uint16_t stall_cycles;
    volatile uint8_t direction_fault_cycles;
    volatile uint8_t in_tolerance_cycles;
    volatile uint8_t target_reached;
} SpeedControl_State_t;

/*
 * Keil Watch:
 *   g_speed_control_state[0] = motor 1
 *   g_speed_control_state[1] = motor 2
 *   g_speed_control_state[2] = motor 3
 *   g_speed_control_state[3] = motor 4
 */
extern volatile SpeedControl_State_t g_speed_control_state[4];
extern volatile uint8_t g_speed_fault_mask;
extern volatile uint8_t g_speed_target_reached_mask;

void SpeedControl_Init(void);
void SpeedControl_Update10ms(void);
void SpeedControl_SetFourTargets(int16_t motor1, int16_t motor2,
                                 int16_t motor3, int16_t motor4);
void SpeedControl_SetSideTargets(int16_t left, int16_t right);
void SpeedControl_StopImmediate(void);
void SpeedControl_ClearFaults(void);

#endif
