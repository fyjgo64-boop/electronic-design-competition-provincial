#ifndef BSP_TIME_H
#define BSP_TIME_H

#include <stdint.h>

void BSP_Time_Init(void);
uint32_t BSP_Time_Millis(void);
void BSP_Time_DelayMs(uint32_t ms);
void BSP_Time_IncTick(void);

#endif
