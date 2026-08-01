#ifndef __OPENMV_TIMER_LCD_H
#define __OPENMV_TIMER_LCD_H

#include <stdint.h>

#define OPENMV_LCD_WIDTH       160U
#define OPENMV_LCD_HEIGHT      128U

#define OPENMV_LCD_BLACK       0x0000U
#define OPENMV_LCD_WHITE       0xFFFFU
#define OPENMV_LCD_CYAN        0x07FFU
#define OPENMV_LCD_RED         0xF800U
#define OPENMV_LCD_GREEN       0x07E0U
#define OPENMV_LCD_BLUE        0x001FU

void OpenMV_LCD_Init(void);
void OpenMV_LCD_Fill(uint16_t color);
void OpenMV_LCD_FillRect(uint16_t x, uint16_t y,
						 uint16_t width, uint16_t height,
						 uint16_t color);
void OpenMV_LCD_ShowFourDigits(uint16_t value);
void OpenMV_LCD_ShowTimer(uint16_t centiseconds);

#endif
