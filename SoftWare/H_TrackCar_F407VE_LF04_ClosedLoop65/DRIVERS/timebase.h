#ifndef __TIMEBASE_H
#define __TIMEBASE_H

#include "stm32f4xx.h"

extern volatile uint32_t g_timebase_ms;
extern volatile uint32_t g_system_time_ms;

void Timebase_Init(void);
void Timebase_Reset(void);
void Timebase_Start(void);
void Timebase_Stop(void);
uint32_t Timebase_GetMilliseconds(void);
uint32_t Timebase_GetSystemMilliseconds(void);

#endif
