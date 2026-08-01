#include "servo_hps0618sg.h"

/*
 * STM32F407 clock configuration used by this project:
 * TIM8 clock = 168 MHz. PSC=167 gives a 1 MHz timer tick (1 us).
 * ARR=19999 gives a 20 ms period (50 Hz).
 */
#define SERVO_TIMER_PRESCALER       167U
#define SERVO_TIMER_PERIOD        19999U

volatile uint16_t g_servo_pulse_us = SERVO_HPS0618SG_CENTER_US;
volatile uint16_t g_servo_angle_deg = 90U;

static uint16_t Servo_ClampPulse(uint16_t pulse_us)
{
    if (pulse_us < SERVO_HPS0618SG_MIN_US)
        return SERVO_HPS0618SG_MIN_US;
    if (pulse_us > SERVO_HPS0618SG_MAX_US)
        return SERVO_HPS0618SG_MAX_US;
    return pulse_us;
}

void Servo_HPS0618SG_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef timer;
    TIM_OCInitTypeDef output_compare;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM8, ENABLE);

    GPIO_PinAFConfig(GPIOC, GPIO_PinSource9, GPIO_AF_TIM8);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(GPIOC, &gpio);

    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = SERVO_TIMER_PRESCALER;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = SERVO_TIMER_PERIOD;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM8, &timer);

    TIM_OCStructInit(&output_compare);
    output_compare.TIM_OCMode = TIM_OCMode_PWM1;
    output_compare.TIM_OutputState = TIM_OutputState_Enable;
    output_compare.TIM_OutputNState = TIM_OutputNState_Disable;
    output_compare.TIM_Pulse = SERVO_HPS0618SG_CENTER_US;
    output_compare.TIM_OCPolarity = TIM_OCPolarity_High;
    output_compare.TIM_OCIdleState = TIM_OCIdleState_Reset;
    TIM_OC4Init(TIM8, &output_compare);
    TIM_OC4PreloadConfig(TIM8, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM8, ENABLE);

    TIM_CtrlPWMOutputs(TIM8, ENABLE);
    TIM_Cmd(TIM8, ENABLE);
}

void Servo_HPS0618SG_SetPulseUs(uint16_t pulse_us)
{
    pulse_us = Servo_ClampPulse(pulse_us);
    TIM_SetCompare4(TIM8, pulse_us);
    g_servo_pulse_us = pulse_us;
    g_servo_angle_deg =
        (uint16_t)(((uint32_t)(pulse_us - SERVO_HPS0618SG_MIN_US) * 180U) /
                   (SERVO_HPS0618SG_MAX_US - SERVO_HPS0618SG_MIN_US));
}

void Servo_HPS0618SG_SetAngle(uint16_t angle_deg)
{
    uint32_t pulse_us;

    if (angle_deg > 180U) angle_deg = 180U;
    pulse_us = SERVO_HPS0618SG_MIN_US;
    pulse_us += ((uint32_t)angle_deg *
                 (SERVO_HPS0618SG_MAX_US - SERVO_HPS0618SG_MIN_US)) / 180U;
    Servo_HPS0618SG_SetPulseUs((uint16_t)pulse_us);
}

void Servo_HPS0618SG_OutputEnable(uint8_t enable)
{
    if (enable != 0U)
    {
        TIM_CtrlPWMOutputs(TIM8, ENABLE);
        TIM_Cmd(TIM8, ENABLE);
    }
    else
    {
        TIM_Cmd(TIM8, DISABLE);
        TIM_CtrlPWMOutputs(TIM8, DISABLE);
    }
}
