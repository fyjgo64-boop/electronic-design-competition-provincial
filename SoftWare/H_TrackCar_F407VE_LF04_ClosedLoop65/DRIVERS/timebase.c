#include "timebase.h"

volatile uint32_t g_timebase_ms = 0UL;
volatile uint32_t g_system_time_ms = 0UL;
static volatile uint8_t s_timebase_running = 0U;

void Timebase_Init(void)
{
    TIM_TimeBaseInitTypeDef timer;
    NVIC_InitTypeDef nvic;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM6, ENABLE);

    /*
     * TIM6 clock is 84MHz with the project's 168MHz system clock.
     * 84MHz / 84 / 1000 = 1kHz, so one interrupt equals 1ms.
     */
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = 84U - 1U;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = 1000U - 1U;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM6, &timer);
    TIM_ClearITPendingBit(TIM6, TIM_IT_Update);
    TIM_ITConfig(TIM6, TIM_IT_Update, ENABLE);

    nvic.NVIC_IRQChannel = TIM6_DAC_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 2U;
    nvic.NVIC_IRQChannelSubPriority = 0U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    g_timebase_ms = 0UL;
    g_system_time_ms = 0UL;
    s_timebase_running = 0U;
    TIM_Cmd(TIM6, ENABLE);
}

void Timebase_Reset(void)
{
    uint32_t primask;

    primask = __get_PRIMASK();
    __disable_irq();
    g_timebase_ms = 0UL;
    if (primask == 0U)
    {
        __enable_irq();
    }
}

void Timebase_Start(void)
{
    Timebase_Reset();
    s_timebase_running = 1U;
}

void Timebase_Stop(void)
{
    s_timebase_running = 0U;
}

uint32_t Timebase_GetMilliseconds(void)
{
    return g_timebase_ms;
}

uint32_t Timebase_GetSystemMilliseconds(void)
{
    return g_system_time_ms;
}

void TIM6_DAC_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM6, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM6, TIM_IT_Update);
        g_system_time_ms++;
        if (s_timebase_running != 0U)
        {
            g_timebase_ms++;
        }
    }
}
