#ifndef __TIMEBASE_H
#define __TIMEBASE_H

#include "stm32f4xx.h"

/* Independent 1 ms clock based on TIM6. It does not disturb delay.c/SysTick. */
void Timebase_Init(void);
uint32_t Timebase_Millis(void);

#endif
