#ifndef BSP_OPENMV_LCD_H
#define BSP_OPENMV_LCD_H

#include <stdint.h>

/*
 * OpenMV LCD Shield Rev 2 / ST7735R, landscape 160 x 128 RGB565.
 * The shield is used as a large four-digit timer instead of the TM1637.
 */
void BSP_OpenMV_LCD_Init(void);
void BSP_OpenMV_LCD_ShowElapsedMs(uint32_t elapsed_ms);
void BSP_OpenMV_LCD_ShowMode(uint8_t mode);
void BSP_OpenMV_LCD_ShowError(void);
void BSP_OpenMV_LCD_Clear(void);

#endif
