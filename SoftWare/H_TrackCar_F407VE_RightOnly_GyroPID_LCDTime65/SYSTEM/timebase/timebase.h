#ifndef __TIMEBASE_H
#define __TIMEBASE_H

#include "stm32f4xx.h"

/* System-wide monotonic 1 ms clock. TIM6 is owned exclusively by this module. */
void Timebase_Init(void);
uint32_t Timebase_Millis(void);

#endif
