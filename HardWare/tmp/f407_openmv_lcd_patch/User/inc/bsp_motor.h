#ifndef BSP_MOTOR_H
#define BSP_MOTOR_H

#include <stdint.h>

typedef enum {
    MOTOR_1 = 0,
    MOTOR_2,
    MOTOR_3,
    MOTOR_4,
    MOTOR_COUNT
} MotorId;

void BSP_Motor_Init(void);
void BSP_Motor_Set(MotorId motor, int16_t command_permille);
void BSP_Motor_Coast(MotorId motor);
void BSP_Motor_CoastAll(void);

#endif
