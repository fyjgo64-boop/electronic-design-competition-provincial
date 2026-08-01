#include "servo.h"

volatile Servo_State_t g_servo_state;

static uint16_t Servo_ClampPulse(uint16_t pulse_us)
{
    if (pulse_us < SERVO_ABSOLUTE_MIN_US)
    {
        return SERVO_ABSOLUTE_MIN_US;
    }
    if (pulse_us > SERVO_ABSOLUTE_MAX_US)
    {
        return SERVO_ABSOLUTE_MAX_US;
    }
    return pulse_us;
}

void Servo_SetPulseUs(uint16_t pulse_us)
{
    pulse_us = Servo_ClampPulse(pulse_us);
    g_servo_state.pulse_us = pulse_us;
    TIM_SetCompare4(TIM8, pulse_us);
}

void Servo_GoZero(void)
{
    g_servo_state.sweeping = 0U;
    g_servo_state.direction = 1;
    g_servo_state.update_divider = 0U;
    Servo_SetPulseUs(SERVO_ZERO_US);
}

void Servo_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef timer;
    TIM_OCInitTypeDef channel;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM8, ENABLE);

    GPIO_PinAFConfig(GPIOC, GPIO_PinSource9, GPIO_AF_TIM8);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &gpio);

    /* TIM8 clock is 168 MHz in this project's 168 MHz clock tree. */
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = 168U - 1U;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = SERVO_PWM_PERIOD_US - 1U;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM8, &timer);

    TIM_OCStructInit(&channel);
    channel.TIM_OCMode = TIM_OCMode_PWM1;
    channel.TIM_OutputState = TIM_OutputState_Enable;
    channel.TIM_OutputNState = TIM_OutputNState_Disable;
    channel.TIM_Pulse = SERVO_ZERO_US;
    channel.TIM_OCPolarity = TIM_OCPolarity_High;
    channel.TIM_OCIdleState = TIM_OCIdleState_Reset;
    TIM_OC4Init(TIM8, &channel);

    TIM_OC4PreloadConfig(TIM8, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM8, ENABLE);
    TIM_CtrlPWMOutputs(TIM8, ENABLE);
    TIM_Cmd(TIM8, ENABLE);

    Servo_GoZero();
}

void Servo_StartSweep(void)
{
    g_servo_state.direction = 1;
    g_servo_state.update_divider = 0U;
    g_servo_state.sweeping = 1U;
}

void Servo_StopSweep(void)
{
    Servo_GoZero();
}

void Servo_Update10ms(void)
{
    int32_t next_pulse;

    if (g_servo_state.sweeping == 0U)
    {
        return;
    }

    g_servo_state.update_divider++;
    if (g_servo_state.update_divider < SERVO_UPDATE_DIVIDER_10MS)
    {
        return;
    }
    g_servo_state.update_divider = 0U;

    next_pulse = (int32_t)g_servo_state.pulse_us +
                 ((int32_t)g_servo_state.direction *
                  (int32_t)SERVO_SWEEP_STEP_US);

    if (next_pulse >= (int32_t)SERVO_SWEEP_MAX_US)
    {
        next_pulse = SERVO_SWEEP_MAX_US;
        g_servo_state.direction = -1;
    }
    else if (next_pulse <= (int32_t)SERVO_SWEEP_MIN_US)
    {
        next_pulse = SERVO_SWEEP_MIN_US;
        g_servo_state.direction = 1;
    }

    Servo_SetPulseUs((uint16_t)next_pulse);
}
