#include "start_button.h"

#define START_BUTTON_PIN    GPIO_Pin_4

static uint8_t s_stable_pressed = 0U;
static uint8_t s_candidate_pressed = 0U;
static uint8_t s_candidate_samples = 0U;
static uint8_t s_press_event = 0U;

static uint8_t StartButton_ReadHardware(void)
{
    return (GPIO_ReadInputDataBit(GPIOE, START_BUTTON_PIN) == Bit_RESET) ?
           1U : 0U;
}

void StartButton_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = START_BUTTON_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOE, &gpio);

    s_stable_pressed = 0U;
    s_candidate_pressed = 0U;
    s_candidate_samples = 0U;
    s_press_event = 0U;
}

void StartButton_Update10ms(void)
{
    uint8_t sample;

    sample = StartButton_ReadHardware();
    if (sample != s_candidate_pressed)
    {
        s_candidate_pressed = sample;
        s_candidate_samples = 1U;
        return;
    }

    if (s_candidate_samples < START_BUTTON_DEBOUNCE_SAMPLES)
    {
        s_candidate_samples++;
    }

    if ((s_candidate_samples >= START_BUTTON_DEBOUNCE_SAMPLES) &&
        (s_stable_pressed != s_candidate_pressed))
    {
        s_stable_pressed = s_candidate_pressed;
        if (s_stable_pressed != 0U)
        {
            s_press_event = 1U;
        }
    }
}

uint8_t StartButton_ConsumePress(void)
{
    uint8_t event;

    event = s_press_event;
    s_press_event = 0U;
    return event;
}

uint8_t StartButton_IsPressed(void)
{
    return s_stable_pressed;
}
