#include "bsp_line_sensor.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"

static int16_t s_last_error;

void BSP_LineSensor_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_AHB1PeriphClockCmd(LF04_GPIO_CLK, ENABLE);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = LF04_PIN_MASK;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(LF04_GPIO, &gpio);
    s_last_error = 0;
}

uint8_t BSP_LineSensor_ReadRaw(void)
{
    uint16_t pins = GPIO_ReadInputData(LF04_GPIO);
    uint8_t raw = 0U;
    uint8_t i;
    static const uint16_t map[4] = {
        GPIO_Pin_6, GPIO_Pin_7, GPIO_Pin_8, GPIO_Pin_9
    };

    for (i = 0U; i < 4U; ++i) {
        uint8_t level = ((pins & map[i]) != 0U) ? 1U : 0U;
#if LF04_ACTIVE_LOW
        level = (uint8_t)!level;
#endif
        raw |= (uint8_t)(level << i);
    }
    return raw;
}

uint8_t BSP_LineSensor_HasLine(void)
{
    return (BSP_LineSensor_ReadRaw() != 0U) ? 1U : 0U;
}

uint8_t BSP_LineSensor_IsStopLine(void)
{
    uint8_t raw = BSP_LineSensor_ReadRaw();
    uint8_t count = 0U;
    uint8_t i;

    for (i = 0U; i < 4U; ++i) {
        if ((raw & (1U << i)) != 0U) {
            ++count;
        }
    }
    /* Three or four sensors suppress a single dirty/weak channel at line A. */
    return (count >= 3U) ? 1U : 0U;
}

int16_t BSP_LineSensor_GetError(void)
{
    static const int16_t weights[4] = {-3000, -1000, 1000, 3000};
    uint8_t raw = BSP_LineSensor_ReadRaw();
    int32_t sum = 0;
    int16_t count = 0;
    uint8_t i;

    for (i = 0U; i < 4U; ++i) {
        if ((raw & (1U << i)) != 0U) {
            sum += weights[i];
            ++count;
        }
    }
    if (count != 0) {
        s_last_error = (int16_t)(sum / count);
    }
    /*
     * On line loss return the last direction, not zero. Returning zero would
     * incorrectly command straight travel exactly when recovery is required.
     */
    return s_last_error;
}
