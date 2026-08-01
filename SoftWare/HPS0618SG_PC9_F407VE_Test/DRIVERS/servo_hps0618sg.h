#ifndef __SERVO_HPS0618SG_H
#define __SERVO_HPS0618SG_H

#include "stm32f4xx.h"

#define SERVO_HPS0618SG_MIN_US       500U
#define SERVO_HPS0618SG_CENTER_US   1500U
#define SERVO_HPS0618SG_MAX_US      2500U

extern volatile uint16_t g_servo_pulse_us;
extern volatile uint16_t g_servo_angle_deg;

void Servo_HPS0618SG_Init(void);
void Servo_HPS0618SG_SetPulseUs(uint16_t pulse_us);
void Servo_HPS0618SG_SetAngle(uint16_t angle_deg);
void Servo_HPS0618SG_OutputEnable(uint8_t enable);

#endif
