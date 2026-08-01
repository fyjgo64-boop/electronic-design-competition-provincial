#include "servo_hps0618sg.h"

volatile ServoHpsState_t g_servo_hps_state;

static uint16_t ServoHps_ClampAbsolute(uint16_t pulse_us)
{
    if (pulse_us < SERVO_HPS_ABSOLUTE_MIN_US) return SERVO_HPS_ABSOLUTE_MIN_US;
    if (pulse_us > SERVO_HPS_ABSOLUTE_MAX_US) return SERVO_HPS_ABSOLUTE_MAX_US;
    return pulse_us;
}

static uint16_t ServoHps_ClampControl(int32_t pulse_us)
{
    if (pulse_us < (int32_t)SERVO_HPS_CONTROL_MIN_US)
        return SERVO_HPS_CONTROL_MIN_US;
    if (pulse_us > (int32_t)SERVO_HPS_CONTROL_MAX_US)
        return SERVO_HPS_CONTROL_MAX_US;
    return (uint16_t)pulse_us;
}

void ServoHps_Init(void)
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

    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = 168U - 1U;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = SERVO_HPS_PWM_PERIOD_US - 1U;
    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM8, &timer);

    TIM_OCStructInit(&channel);
    channel.TIM_OCMode = TIM_OCMode_PWM1;
    channel.TIM_OutputState = TIM_OutputState_Enable;
    channel.TIM_OutputNState = TIM_OutputNState_Disable;
    channel.TIM_Pulse = SERVO_HPS_NEUTRAL_US;
    channel.TIM_OCPolarity = TIM_OCPolarity_High;
    channel.TIM_OCIdleState = TIM_OCIdleState_Reset;
    TIM_OC4Init(TIM8, &channel);
    TIM_OC4PreloadConfig(TIM8, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM8, ENABLE);
    TIM_CtrlPWMOutputs(TIM8, ENABLE);
    TIM_Cmd(TIM8, ENABLE);

    g_servo_hps_state.current_pulse_us = SERVO_HPS_NEUTRAL_US;
    g_servo_hps_state.target_pulse_us = SERVO_HPS_NEUTRAL_US;
    g_servo_hps_state.output_enabled = 1U;
}

void ServoHps_SetTargetPulseUs(uint16_t pulse_us)
{
    g_servo_hps_state.target_pulse_us = ServoHps_ClampAbsolute(pulse_us);
}

void ServoHps_SetControlUs(int16_t offset_us)
{
    int32_t pulse;
    pulse = (int32_t)SERVO_HPS_NEUTRAL_US +
            (int32_t)SERVO_HPS_DIRECTION * (int32_t)offset_us;
    g_servo_hps_state.target_pulse_us = ServoHps_ClampControl(pulse);
}

void ServoHps_GoNeutral(void)
{
    g_servo_hps_state.target_pulse_us = SERVO_HPS_NEUTRAL_US;
}

void ServoHps_Update10ms(void)
{
    uint16_t current;
    uint16_t target;

    current = g_servo_hps_state.current_pulse_us;
    target = g_servo_hps_state.target_pulse_us;
    if (current < target)
    {
        uint16_t delta = (uint16_t)(target - current);
        current += (delta > SERVO_HPS_MAX_STEP_PER_10MS_US) ?
                   SERVO_HPS_MAX_STEP_PER_10MS_US : delta;
    }
    else if (current > target)
    {
        uint16_t delta = (uint16_t)(current - target);
        current -= (delta > SERVO_HPS_MAX_STEP_PER_10MS_US) ?
                   SERVO_HPS_MAX_STEP_PER_10MS_US : delta;
    }
    g_servo_hps_state.current_pulse_us = current;
    TIM_SetCompare4(TIM8, current);
}

void ServoHps_OutputEnable(uint8_t enable)
{
    if (enable != 0U)
    {
        TIM_CtrlPWMOutputs(TIM8, ENABLE);
        TIM_Cmd(TIM8, ENABLE);
        g_servo_hps_state.output_enabled = 1U;
    }
    else
    {
        TIM_Cmd(TIM8, DISABLE);
        TIM_CtrlPWMOutputs(TIM8, DISABLE);
        g_servo_hps_state.output_enabled = 0U;
    }
}
