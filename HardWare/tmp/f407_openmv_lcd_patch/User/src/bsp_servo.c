#include "bsp_servo.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_tim.h"

void BSP_Servo_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef base;
    TIM_OCInitTypeDef oc;

    RCC_AHB1PeriphClockCmd(SERVO_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM8, ENABLE);

    GPIO_PinAFConfig(SERVO_GPIO, SERVO_PIN_SOURCE, GPIO_AF_TIM8);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = SERVO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(SERVO_GPIO, &gpio);

    /* TIM8 clock 168 MHz; 168-1 prescaler produces 1 us timer ticks. */
    TIM_TimeBaseStructInit(&base);
    base.TIM_Prescaler = 168U - 1U;
    base.TIM_CounterMode = TIM_CounterMode_Up;
    base.TIM_Period = 20000U - 1U;
    base.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM8, &base);

    TIM_OCStructInit(&oc);
    oc.TIM_OCMode = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse = SERVO_CENTER_PULSE_US;
    oc.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC4Init(TIM8, &oc);
    TIM_OC4PreloadConfig(TIM8, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM8, ENABLE);
    TIM_CtrlPWMOutputs(TIM8, ENABLE);
    TIM_Cmd(TIM8, ENABLE);
}

void BSP_Servo_SetPulseUs(uint16_t pulse_us)
{
    if (pulse_us < SERVO_MIN_PULSE_US) {
        pulse_us = SERVO_MIN_PULSE_US;
    } else if (pulse_us > SERVO_MAX_PULSE_US) {
        pulse_us = SERVO_MAX_PULSE_US;
    }
    TIM_SetCompare4(TIM8, pulse_us);
}

void BSP_Servo_SetAngleDeg(int16_t angle_deg)
{
    uint32_t pulse;
    if (angle_deg < -90) {
        angle_deg = -90;
    } else if (angle_deg > 90) {
        angle_deg = 90;
    }
    pulse = SERVO_CENTER_PULSE_US +
            ((int32_t)angle_deg *
             (int32_t)(SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US)) / 180;
    BSP_Servo_SetPulseUs((uint16_t)pulse);
}
