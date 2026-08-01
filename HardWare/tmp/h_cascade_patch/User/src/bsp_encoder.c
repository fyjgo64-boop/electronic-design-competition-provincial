#include "bsp_encoder.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_tim.h"

static uint32_t s_last_count[ENCODER_COUNT];

static TIM_TypeDef *encoder_timer(EncoderId encoder)
{
    static TIM_TypeDef *const timers[ENCODER_COUNT] = {
        TIM2, TIM3, TIM4, TIM5
    };
    return (encoder < ENCODER_COUNT) ? timers[encoder] : TIM2;
}

static int32_t encoder_sign(EncoderId encoder)
{
    static const int8_t signs[ENCODER_COUNT] = {
        ENCODER1_DIRECTION_SIGN, ENCODER2_DIRECTION_SIGN,
        ENCODER3_DIRECTION_SIGN, ENCODER4_DIRECTION_SIGN
    };
    return signs[encoder];
}

static void encoder_timer_init(TIM_TypeDef *timer, uint32_t period)
{
    TIM_TimeBaseInitTypeDef base;
    TIM_ICInitTypeDef input;
    TIM_TimeBaseStructInit(&base);
    base.TIM_Prescaler = 0U;
    base.TIM_CounterMode = TIM_CounterMode_Up;
    base.TIM_Period = period;
    base.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(timer, &base);
    TIM_EncoderInterfaceConfig(timer, TIM_EncoderMode_TI12,
                               TIM_ICPolarity_Rising,
                               TIM_ICPolarity_Rising);
    TIM_ICStructInit(&input);
    input.TIM_ICPolarity = TIM_ICPolarity_Rising;
    input.TIM_ICSelection = TIM_ICSelection_DirectTI;
    input.TIM_ICPrescaler = TIM_ICPSC_DIV1;
    input.TIM_ICFilter = 6U;
    input.TIM_Channel = TIM_Channel_1;
    TIM_ICInit(timer, &input);
    input.TIM_Channel = TIM_Channel_2;
    TIM_ICInit(timer, &input);
    TIM_SetCounter(timer, 0U);
    TIM_Cmd(timer, ENABLE);
}

void BSP_Encoder_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB |
                          RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOD, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 | RCC_APB1Periph_TIM3 |
                          RCC_APB1Periph_TIM4 | RCC_APB1Periph_TIM5, ENABLE);

    /*
     * PA15/PB3 are JTAG pins after reset. Selecting AF1 reclaims them for
     * TIM2 while PA13/PA14 remain available for SWD.
     */
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource15, GPIO_AF_TIM2);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource3, GPIO_AF_TIM2);
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource6, GPIO_AF_TIM3);
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource7, GPIO_AF_TIM3);
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource12, GPIO_AF_TIM4);
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource13, GPIO_AF_TIM4);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource0, GPIO_AF_TIM5);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource1, GPIO_AF_TIM5);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;

    gpio.GPIO_Pin = GPIO_Pin_15 | GPIO_Pin_0 | GPIO_Pin_1;
    GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_3;
    GPIO_Init(GPIOB, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    GPIO_Init(GPIOC, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_12 | GPIO_Pin_13;
    GPIO_Init(GPIOD, &gpio);

    encoder_timer_init(TIM2, 0xFFFFFFFFU);
    encoder_timer_init(TIM3, 0xFFFFU);
    encoder_timer_init(TIM4, 0xFFFFU);
    encoder_timer_init(TIM5, 0xFFFFFFFFU);

    s_last_count[0] = s_last_count[1] = 0U;
    s_last_count[2] = s_last_count[3] = 0U;
}

int32_t BSP_Encoder_GetCount(EncoderId encoder)
{
    uint32_t value;
    if (encoder >= ENCODER_COUNT) {
        return 0;
    }
    value = TIM_GetCounter(encoder_timer(encoder));
    if ((encoder == ENCODER_2) || (encoder == ENCODER_3)) {
        return (int32_t)((int16_t)value) * encoder_sign(encoder);
    }
    return (int32_t)value * encoder_sign(encoder);
}

int32_t BSP_Encoder_ReadDelta(EncoderId encoder)
{
    uint32_t now;
    uint32_t previous;
    int32_t delta;

    if (encoder >= ENCODER_COUNT) {
        return 0;
    }
    now = TIM_GetCounter(encoder_timer(encoder));
    previous = s_last_count[encoder];
    s_last_count[encoder] = now;
    if ((encoder == ENCODER_2) || (encoder == ENCODER_3)) {
        delta = (int32_t)((int16_t)((uint16_t)now - (uint16_t)previous));
    } else {
        delta = (int32_t)(now - previous);
    }
    return delta * encoder_sign(encoder);
}

void BSP_Encoder_Reset(EncoderId encoder)
{
    if (encoder >= ENCODER_COUNT) {
        return;
    }
    TIM_SetCounter(encoder_timer(encoder), 0U);
    s_last_count[encoder] = 0U;
}
