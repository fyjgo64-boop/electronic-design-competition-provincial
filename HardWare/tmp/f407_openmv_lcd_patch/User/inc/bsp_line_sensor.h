#ifndef BSP_LINE_SENSOR_H
#define BSP_LINE_SENSOR_H

#include <stdint.h>

void BSP_LineSensor_Init(void);
uint8_t BSP_LineSensor_ReadRaw(void);
uint8_t BSP_LineSensor_HasLine(void);
uint8_t BSP_LineSensor_IsStopLine(void);
int16_t BSP_LineSensor_GetError(void);

#endif
