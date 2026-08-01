#include "stm32f10x.h"
#include "Timer.h"

static volatile uint16_t s_centiseconds;

void Timer_Init(void)
{
	TIM_TimeBaseInitTypeDef time_base;
	NVIC_InitTypeDef nvic;

	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

	/*
	 * SystemCoreClock = 72 MHz. TIM2 also receives 72 MHz because APB1
	 * timer clocks are doubled when the APB1 prescaler is not 1.
	 * 72 MHz / 7200 / 100 = 100 Hz -> one interrupt every 10 ms.
	 */
	TIM_TimeBaseStructInit(&time_base);
	time_base.TIM_Prescaler = 7200U - 1U;
	time_base.TIM_CounterMode = TIM_CounterMode_Up;
	time_base.TIM_Period = 100U - 1U;
	time_base.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimeBaseInit(TIM2, &time_base);

	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	nvic.NVIC_IRQChannel = TIM2_IRQn;
	nvic.NVIC_IRQChannelPreemptionPriority = 2U;
	nvic.NVIC_IRQChannelSubPriority = 0U;
	nvic.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&nvic);

	s_centiseconds = 0U;
	TIM_ClearFlag(TIM2, TIM_FLAG_Update);
	TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);
	TIM_Cmd(TIM2, ENABLE);
}

uint16_t Timer_GetCentiseconds(void)
{
	return s_centiseconds;
}

void Timer_Reset(void)
{
	s_centiseconds = 0U;
}

void TIM2_IRQHandler(void)
{
	if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
	{
		TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
		++s_centiseconds;
		if (s_centiseconds >= 10000U)
		{
			s_centiseconds = 0U;
		}
	}
}
