#include "timebase.h"
#include "h_mission_config.h"

static volatile uint32_t s_timebase_ms;

void Timebase_Init(void)
{
    TIM_TimeBaseInitTypeDef timer;
    NVIC_InitTypeDef nvic;

    /* APB1=42 MHz, therefore TIM6 runs at 84 MHz. 84 / 84 / 1000 = 1 kHz. */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM6, ENABLE);
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = 83U;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = 999U;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM6, &timer);

    nvic.NVIC_IRQChannel = TIM6_DAC_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 3U;
    nvic.NVIC_IRQChannelSubPriority = 0U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    s_timebase_ms = 0UL;
    TIM_SetCounter(TIM6, 0U);
    TIM_ClearITPendingBit(TIM6, TIM_IT_Update);
    TIM_ITConfig(TIM6, TIM_IT_Update, ENABLE);
    TIM_Cmd(TIM6, ENABLE);
}

uint32_t Timebase_Millis(void)
{
    return s_timebase_ms;
}

void TIM6_DAC_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM6, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM6, TIM_IT_Update);
        s_timebase_ms++;

#if HCFG_BENCH_MOTOR_LOCKOUT
        /*
         * Bench-safety interlock: the vehicle wiring is currently loose on a
         * desk.  Reassert zero PWM and coast direction outputs every 1 ms so
         * no higher-level state-machine or stale register value can energise
         * a DC motor while camera/UART/servo integration is being tested.
         */
        TIM1->CCR1 = 0U;
        TIM1->CCR2 = 0U;
        TIM1->CCR3 = 0U;
        TIM1->CCR4 = 0U;
        GPIOB->BSRRH = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 | GPIO_Pin_15;
        GPIOD->BSRRH = GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 | GPIO_Pin_11;
#endif
    }
}
