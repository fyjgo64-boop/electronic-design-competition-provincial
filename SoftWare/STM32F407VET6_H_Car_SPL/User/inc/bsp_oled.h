#ifndef BSP_OLED_H
#define BSP_OLED_H

#include <stdint.h>

void BSP_OLED_Init(void);
void BSP_OLED_Clear(void);
void BSP_OLED_DrawText(uint8_t x, uint8_t y, const char *text, uint8_t scale);
void BSP_OLED_Update(void);

#endif
