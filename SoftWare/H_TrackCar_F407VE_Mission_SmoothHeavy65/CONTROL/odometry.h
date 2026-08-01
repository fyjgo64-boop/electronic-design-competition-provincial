#ifndef __ODOMETRY_H
#define __ODOMETRY_H

#include "stm32f4xx.h"

typedef struct
{
    volatile float wheel_distance_mm[4];
    volatile float left_distance_mm;
    volatile float right_distance_mm;
    volatile float center_distance_mm;
    volatile float center_speed_mm_s;
} VehicleOdometry_t;

extern volatile VehicleOdometry_t g_vehicle_odometry;

void Odometry_Init(void);
void Odometry_Reset(void);
void Odometry_Update10ms(void);

#endif
