#ifndef __TIMER_H
#define __TIMER_H

#include <stdint.h>

void Timer_Init(void);
uint16_t Timer_GetCentiseconds(void);
void Timer_Reset(void);

#endif
