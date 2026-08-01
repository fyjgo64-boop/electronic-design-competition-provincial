#ifndef __START_BUTTON_H
#define __START_BUTTON_H

#include "stm32f4xx.h"

/* Connect a normally-open button between PE4 and GND. */
#define START_BUTTON_DEBOUNCE_SAMPLES    3U

void StartButton_Init(void);
void StartButton_Update10ms(void);
uint8_t StartButton_ConsumePress(void);
uint8_t StartButton_IsPressed(void);

#endif
