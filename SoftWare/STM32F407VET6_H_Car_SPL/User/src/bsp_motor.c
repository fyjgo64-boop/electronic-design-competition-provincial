#include "bsp_motor.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_tim.h"

#define MOTOR_PWM_PERIOD_TICKS  (8400U - 1U)

typedef struct {
    GPIO_TypeDef *gpio;
    uint16_t pin_a;
    uint16_t pin_b;
} MotorDirectionPins;

static const MotorDirectionPins s_direction[MOTOR_COUNT] = {
    {MOTOR1_DIR_GPIO, MOTOR1_DIR_A_PIN, MOTOR1_DIR_B_PIN},
    {MOTOR2_DIR_GPIO, MOTOR2_DIR_A_PIN, MOTOR2_DIR_B_PIN},
    {MOTOR3_DIR_GPIO, MOTOR3_DIR_A_PIN, MOTOR3_DIR_B_PIN},
    {MOTOR4_DIR_GPIO, MOTOR4_DIR_A_PIN, MOTOR4_DIR_B_PIN}
};

static const int8_t s_command_sign[MOTOR_COUNT] = {
    MOTOR1_COMMAND_SIGN, MOTOR2_COMMAND_SIGN,
    MOTOR3_COMMAND_SIGN, MOTOR4_COMMAND_SIGN
};

static void motor_set_compare(MotorId motor, uint16_t compare)
{
    switch (motor) {
    case MOTOR_1: TIM_SetCompare1(TIM1, compare); break;
    case MOTOR_2: TIM_SetCompare2(TIM1, compare); break;
    case MOTOR_3: TIM_SetCompare3(TIM1, compare); break;
    case MOTOR_4: TIM_SetCompare4(TIM1, compare); break;
    default: break;
    }
}

static void motor_set_direction(MotorId motor, int8_t direction)
{
    const MotorDirectionPins *pins = &s_direction[motor];
    GPIO_ResetBits(pins->gpio, (uint16_t)(pins->pin_a | pins->pin_b));
    if (direction > 0) {
        GPIO_SetBits(pins->gpio, pins->pin_a);
    } else if (direction < 0) {
        GPIO_SetBits(pins->gpio, pins->pin_b);
    }
}

void BSP_Motor_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef base;
    TIM_OCInitTypeDef oc;

    RCC_AHB1PeriphClockCmd(MOTOR_PWM_GPIO_CLK | MOTOR1_DIR_GPIO_CLK |
                          MOTOR3_DIR_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE);

    GPIO_PinAFConfig(GPIOE, GPIO_PinSource9, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource11, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource13, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource14, GPIO_AF_TIM1);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_11 | GPIO_Pin_13 | GPIO_Pin_14;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_100MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(MOTOR_PWM_GPIO, &gpio);

    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    gpio.GPIO_Pin = MOTOR1_DIR_A_PIN | MOTOR1_DIR_B_PIN |
                    MOTOR2_DIR_A_PIN | MOTOR2_DIR_B_PIN;
    GPIO_Init(GPIOB, &gpio);
    gpio.GPIO_Pin = MOTOR3_DIR_A_PIN | MOTOR3_DIR_B_PIN |
                    MOTOR4_DIR_A_PIN | MOTOR4_DIR_B_PIN;
    GPIO_Init(GPIOD, &gpio);
    GPIO_ResetBits(GPIOB, MOTOR1_DIR_A_PIN | MOTOR1_DIR_B_PIN |
                          MOTOR2_DIR_A_PIN | MOTOR2_DIR_B_PIN);
    GPIO_ResetBits(GPIOD, MOTOR3_DIR_A_PIN | MOTOR3_DIR_B_PIN |
                          MOTOR4_DIR_A_PIN | MOTOR4_DIR_B_PIN);

    TIM_TimeBaseStructInit(&base);
    base.TIM_Prescaler = 0U;
    base.TIM_CounterMode = TIM_CounterMode_Up;
    base.TIM_Period = MOTOR_PWM_PERIOD_TICKS;
    base.TIM_ClockDivision = TIM_CKD_DIV1;
    base.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM1, &base);

    TIM_OCStructInit(&oc);
    oc.TIM_OCMode = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse = 0U;
    oc.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC1Init(TIM1, &oc);
    TIM_OC2Init(TIM1, &oc);
    TIM_OC3Init(TIM1, &oc);
    TIM_OC4Init(TIM1, &oc);
    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC4PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM1, ENABLE);
    TIM_CtrlPWMOutputs(TIM1, ENABLE);
    TIM_Cmd(TIM1, ENABLE);
}

void BSP_Motor_Set(MotorId motor, int16_t command_permille)
{
    uint32_t magnitude;
    uint16_t compare;

    if (motor >= MOTOR_COUNT) {
        return;
    }
    command_permille = (int16_t)(command_permille * s_command_sign[motor]);
    if (command_permille > MOTOR_COMMAND_MAX) {
        command_permille = MOTOR_COMMAND_MAX;
    } else if (command_permille < -MOTOR_COMMAND_MAX) {
        command_permille = -MOTOR_COMMAND_MAX;
    }

    if (command_permille == 0) {
        BSP_Motor_Coast(motor);
        return;
    }

    magnitude = (uint32_t)((command_permille > 0) ?
                           command_permille : -command_permille);
    compare = (uint16_t)((magnitude * (MOTOR_PWM_PERIOD_TICKS + 1U)) /
                         MOTOR_COMMAND_MAX);
    motor_set_direction(motor, (command_permille > 0) ? 1 : -1);
    motor_set_compare(motor, compare);
}

void BSP_Motor_Coast(MotorId motor)
{
    if (motor >= MOTOR_COUNT) {
        return;
    }
    motor_set_compare(motor, 0U);
    motor_set_direction(motor, 0);
}

void BSP_Motor_CoastAll(void)
{
    MotorId motor;
    for (motor = MOTOR_1; motor < MOTOR_COUNT; motor = (MotorId)(motor + 1)) {
        BSP_Motor_Coast(motor);
    }
}
