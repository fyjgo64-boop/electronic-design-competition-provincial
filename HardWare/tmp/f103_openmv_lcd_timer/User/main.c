#include "stm32f10x.h"
#include "OpenMV_LCD.h"
#include "Timer.h"

int main(void)
{
	uint16_t displayed_time = 0xFFFFU;

	/*
	 * OpenMV LCD Shield: ST7735R, 128 x 160, RGB565.
	 * The driver rotates it to 160 x 128 landscape mode.
	 */
	OpenMV_LCD_Init();
	OpenMV_LCD_ShowTimer(0U);

	/* TIM2 generates one interrupt every 10 ms (one centisecond). */
	Timer_Init();

	while (1)
	{
		uint16_t current_time = Timer_GetCentiseconds();

		/* Only redraw when the four-digit value changes. */
		if (current_time != displayed_time)
		{
			displayed_time = current_time;
			OpenMV_LCD_ShowTimer(current_time);
		}
	}
}
