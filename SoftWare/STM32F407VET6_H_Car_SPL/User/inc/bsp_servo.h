#ifndef BSP_SERVO_H
#define BSP_SERVO_H

#include <stdint.h>

void BSP_Servo_Init(void);
void BSP_Servo_SetPulseUs(uint16_t pulse_us);
void BSP_Servo_SetAngleDeg(int16_t angle_deg);

#endif
