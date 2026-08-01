#ifndef __TM1637_H
#define __TM1637_H

#include "stm32f4xx.h"

/*
 * TM1637 four-digit display:
 *   CLK -> PC4
 *   DIO -> PC5
 *   GND -> vehicle/STM32 common GND
 *   5V  -> regulated 5V
 *
 * PC4 and PC5 are configured as open-drain outputs with no internal pull-up.
 * The module supplies the bus pull-ups.
 */
#define TM1637_BRIGHTNESS_DEFAULT    4U

extern volatile uint32_t g_tm1637_ack_error_count;

void TM1637_Init(void);
void TM1637_SetBrightness(uint8_t brightness);
void TM1637_ShowTimeMs(uint32_t time_ms);
void TM1637_ShowDashes(void);
void TM1637_Clear(void);

#endif
