#ifndef BSP_BUTTONS_H
#define BSP_BUTTONS_H

#include <stdint.h>

#define BUTTON_EVENT_MODE    (1U << 0)
#define BUTTON_EVENT_MINUS   (1U << 1)
#define BUTTON_EVENT_PLUS    (1U << 2)
#define BUTTON_EVENT_START   (1U << 3)

void BSP_Buttons_Init(void);
uint8_t BSP_Buttons_Scan(uint32_t now_ms);

#endif
