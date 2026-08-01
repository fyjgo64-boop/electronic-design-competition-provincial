#include "encoder.h"

volatile Encoder_State_t g_encoder_state[4];//强制每次读硬件最新值，防止编译器优化，中断 / 定时读取必加

static void Encoder_TimerInit(TIM_TypeDef *timer)//把任意 TIM 定时器配置成正交编码器计数模式，AB 相双沿计数，轮子正转计数器往上加、反转往下减
//（TIM2/3/4/5）
{
    TIM_TimeBaseInitTypeDef time_base;
    TIM_ICInitTypeDef input_capture;

    TIM_TimeBaseStructInit(&time_base);
    time_base.TIM_Prescaler = 0;
    time_base.TIM_Period = ENCODER_COUNT_PERIOD;
    time_base.TIM_ClockDivision = TIM_CKD_DIV1;
    time_base.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(timer, &time_base);

    TIM_EncoderInterfaceConfig(timer,
                               TIM_EncoderMode_TI12,
                               TIM_ICPolarity_Rising,
                               TIM_ICPolarity_Rising);

    TIM_ICStructInit(&input_capture);
    input_capture.TIM_ICSelection = TIM_ICSelection_DirectTI;
    input_capture.TIM_ICPrescaler = TIM_ICPSC_DIV1;
    input_capture.TIM_ICFilter = ENCODER_INPUT_FILTER;

    input_capture.TIM_Channel = TIM_Channel_1;
    TIM_ICInit(timer, &input_capture);
    input_capture.TIM_Channel = TIM_Channel_2;
    TIM_ICInit(timer, &input_capture);

    TIM_SetCounter(timer, 0);
    TIM_ClearFlag(timer, TIM_FLAG_Update);
    TIM_Cmd(timer, ENABLE);
}

static void Encoder_GPIO_Init(void)//编码器GPIO初始化
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA |
                           RCC_AHB1Periph_GPIOB |
                           RCC_AHB1Periph_GPIOC |
                           RCC_AHB1Periph_GPIOD, ENABLE);

    /* Motor 1 encoder: TIM2_CH1 PA15, TIM2_CH2 PB3 (AF1). */
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource15, GPIO_AF_TIM2);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource3, GPIO_AF_TIM2);

    /* Motor 2 encoder: TIM3_CH1 PC6, TIM3_CH2 PC7 (AF2). */
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource6, GPIO_AF_TIM3);
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource7, GPIO_AF_TIM3);

    /* Motor 3 encoder: TIM4_CH1 PD12, TIM4_CH2 PD13 (AF2). */
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource12, GPIO_AF_TIM4);
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource13, GPIO_AF_TIM4);

    /* Motor 4 encoder: TIM5_CH1 PA0, TIM5_CH2 PA1 (AF2). */
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource0, GPIO_AF_TIM5);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource1, GPIO_AF_TIM5);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    gpio.GPIO_Pin = GPIO_Pin_15;
    GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_3;
    GPIO_Init(GPIOB, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    GPIO_Init(GPIOC, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_12 | GPIO_Pin_13;
    GPIO_Init(GPIOD, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
    GPIO_Init(GPIOA, &gpio);
}

static int16_t Encoder_ReadAndReset(TIM_TypeDef *timer)//全部编码器计数清0
{
    int16_t count;

    /* All four timers are limited to 16-bit period for identical handling. */
    count = (int16_t)TIM_GetCounter(timer);
    TIM_SetCounter(timer, 0);
    return count;
}

static int16_t Encoder_ApplyDirection(uint8_t index, int16_t count)//获取某电机最近 10ms 脉冲增量（测速用）
{
    static const uint8_t reversed[4] =
    {
        ENCODER1_DIRECTION_REVERSED,
        ENCODER2_DIRECTION_REVERSED,
        ENCODER3_DIRECTION_REVERSED,
        ENCODER4_DIRECTION_REVERSED
    };

    return (reversed[index] != 0) ? (int16_t)(-count) : count;
}

void Encoder_Init(void)
{
    uint8_t i;

    Encoder_GPIO_Init();

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 |
                           RCC_APB1Periph_TIM3 |
                           RCC_APB1Periph_TIM4 |
                           RCC_APB1Periph_TIM5, ENABLE);

    Encoder_TimerInit(TIM2);
    Encoder_TimerInit(TIM3);
    Encoder_TimerInit(TIM4);
    Encoder_TimerInit(TIM5);

    for (i = 0; i < 4; i++)
    {
        g_encoder_state[i].delta_10ms = 0;
        g_encoder_state[i].total_count = 0;
    }
}

void Encoder_Update10ms(void)
{
    int16_t count[4];
    uint8_t i;

    count[0] = Encoder_ReadAndReset(TIM2);
    count[1] = Encoder_ReadAndReset(TIM3);
    count[2] = Encoder_ReadAndReset(TIM4);
    count[3] = Encoder_ReadAndReset(TIM5);

    for (i = 0; i < 4; i++)
    {
        count[i] = Encoder_ApplyDirection(i, count[i]);
        g_encoder_state[i].delta_10ms = count[i];
        g_encoder_state[i].total_count += count[i];
    }
}

void Encoder_ResetTotals(void)
{
    uint8_t i;

    for (i = 0; i < 4; i++)
    {
        g_encoder_state[i].delta_10ms = 0;
        g_encoder_state[i].total_count = 0;
    }

    TIM_SetCounter(TIM2, 0);
    TIM_SetCounter(TIM3, 0);
    TIM_SetCounter(TIM4, 0);
    TIM_SetCounter(TIM5, 0);
}

int16_t Encoder_GetDelta(uint8_t motor_id)
{
    if ((motor_id < 1) || (motor_id > 4))
    {
        return 0;
    }
    return g_encoder_state[motor_id - 1].delta_10ms;
}

int32_t Encoder_GetTotal(uint8_t motor_id)
{
    if ((motor_id < 1) || (motor_id > 4))
    {
        return 0;
    }
    return g_encoder_state[motor_id - 1].total_count;
}
