#include "bsp_buttons.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"

static uint8_t s_stable_pressed;
static uint8_t s_sample_pressed;
static uint32_t s_changed_ms;

static uint8_t buttons_read_pressed(void)
{
    uint16_t pins = GPIO_ReadInputData(BUTTON_GPIO);
    uint8_t state = 0U;

    if ((pins & BUTTON_MODE_PIN) == 0U) {
        state |= BUTTON_EVENT_MODE;
    }
    if ((pins & BUTTON_MINUS_PIN) == 0U) {
        state |= BUTTON_EVENT_MINUS;
    }
    if ((pins & BUTTON_PLUS_PIN) == 0U) {
        state |= BUTTON_EVENT_PLUS;
    }
    if ((pins & BUTTON_START_PIN) == 0U) {
        state |= BUTTON_EVENT_START;
    }
    return state;
}

void BSP_Buttons_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(BUTTON_GPIO_CLK, ENABLE);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = BUTTON_MODE_PIN | BUTTON_MINUS_PIN |
                    BUTTON_PLUS_PIN | BUTTON_START_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(BUTTON_GPIO, &gpio);

    s_stable_pressed = buttons_read_pressed();
    s_sample_pressed = s_stable_pressed;
    s_changed_ms = 0U;
}

uint8_t BSP_Buttons_Scan(uint32_t now_ms)
{
    uint8_t sample = buttons_read_pressed();
    uint8_t pressed_edges = 0U;

    if (sample != s_sample_pressed) {
        s_sample_pressed = sample;
        s_changed_ms = now_ms;
    } else if (((uint32_t)(now_ms - s_changed_ms) >= BUTTON_DEBOUNCE_MS) &&
               (sample != s_stable_pressed)) {
        pressed_edges = (uint8_t)(sample & (uint8_t)~s_stable_pressed);
        s_stable_pressed = sample;
    }
    return pressed_edges;
}
