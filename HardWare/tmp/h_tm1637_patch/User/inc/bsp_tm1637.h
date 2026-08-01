#ifndef BSP_TM1637_H
#define BSP_TM1637_H

#include <stdint.h>

/*
 * Four-digit TM1637 display.
 *
 * Elapsed time is shown as SS:CC (seconds and centiseconds).  On modules
 * equipped with decimal points instead of a colon, the separator appears
 * after the second digit.
 */
void BSP_TM1637_Init(void);
void BSP_TM1637_SetBrightness(uint8_t brightness);
void BSP_TM1637_ShowElapsedMs(uint32_t elapsed_ms);
void BSP_TM1637_ShowMode(uint8_t mode);
void BSP_TM1637_ShowError(void);
void BSP_TM1637_Clear(void);
uint8_t BSP_TM1637_IsPresent(void);

#endif
