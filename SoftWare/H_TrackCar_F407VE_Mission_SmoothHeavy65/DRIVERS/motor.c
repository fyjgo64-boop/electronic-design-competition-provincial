#include "motor.h"

/* Motor 1/2 direction pins */
#define M1_IN1_PIN    GPIO_Pin_12
#define M1_IN2_PIN    GPIO_Pin_13
#define M2_IN1_PIN    GPIO_Pin_14
#define M2_IN2_PIN    GPIO_Pin_15

/* Motor 3/4 direction pins */
#define M3_IN1_PIN    GPIO_Pin_8
#define M3_IN2_PIN    GPIO_Pin_9
#define M4_IN1_PIN    GPIO_Pin_10
#define M4_IN2_PIN    GPIO_Pin_11

static int16_t Motor_Clamp(int32_t value)//只供本函数使用//PWM限幅保护
{
    if (value > MOTOR_PWM_MAX)//ARR
    {
        return MOTOR_PWM_MAX;
    }
    if (value < -MOTOR_PWM_MAX)
    {
        return -MOTOR_PWM_MAX;
    }
    return (int16_t)value;
}

static void Motor_SetCompare(uint8_t motor_id, uint16_t compare)//修改TIM的CCR值（1，50）//改转速
{
    switch (motor_id)
    {
        case 1: TIM_SetCompare1(TIM1, compare); break;
        case 2: TIM_SetCompare2(TIM1, compare); break;
        case 3: TIM_SetCompare3(TIM1, compare); break;
        case 4: TIM_SetCompare4(TIM1, compare); break;
        default: break;
    }
}

static void Motor_SetDirection(GPIO_TypeDef *port,
                               uint16_t in1_pin,
                               uint16_t in2_pin,
                               int8_t direction)//统一控制电机转向（GPIOB/GPIOD,宏,宏,0/1/-1）
{
    if (direction > 0)
    {
        GPIO_SetBits(port, in1_pin);
        GPIO_ResetBits(port, in2_pin);
    }
    else if (direction < 0)
    {
        GPIO_ResetBits(port, in1_pin);
        GPIO_SetBits(port, in2_pin);
    }
    else
    {
        GPIO_ResetBits(port, in1_pin | in2_pin);
    }
}

static void Motor_GPIO_Init(void)//方向引脚GPIO初始化//初始化所有 IN1/IN2 方向引脚（PB、PD），配置为推挽下拉输出，上电全部引脚拉低保证电机不乱飞
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB |
                           RCC_AHB1Periph_GPIOD, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    gpio.GPIO_Speed = GPIO_Speed_100MHz;

    gpio.GPIO_Pin = M1_IN1_PIN | M1_IN2_PIN | M2_IN1_PIN | M2_IN2_PIN;
    GPIO_Init(GPIOB, &gpio);

    gpio.GPIO_Pin = M3_IN1_PIN | M3_IN2_PIN | M4_IN1_PIN | M4_IN2_PIN;
    GPIO_Init(GPIOD, &gpio);

    GPIO_ResetBits(GPIOB, M1_IN1_PIN | M1_IN2_PIN | M2_IN1_PIN | M2_IN2_PIN);
    GPIO_ResetBits(GPIOD, M3_IN1_PIN | M3_IN2_PIN | M4_IN1_PIN | M4_IN2_PIN);
}

static void Motor_PWM_Init(void)//四路PWM初始化
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef time_base;
    TIM_OCInitTypeDef output_compare;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE);

    GPIO_PinAFConfig(GPIOE, GPIO_PinSource9, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource11, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource13, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource14, GPIO_AF_TIM1);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_11 | GPIO_Pin_13 | GPIO_Pin_14;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    gpio.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_Init(GPIOE, &gpio);

    TIM_TimeBaseStructInit(&time_base);//时基单元
    time_base.TIM_Prescaler = MOTOR_PWM_PRESCALER;
    time_base.TIM_CounterMode = TIM_CounterMode_Up;
    time_base.TIM_Period = MOTOR_PWM_PERIOD;
    time_base.TIM_ClockDivision = TIM_CKD_DIV1;
    time_base.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM1, &time_base);

    TIM_OCStructInit(&output_compare);//PWM通道
    output_compare.TIM_OCMode = TIM_OCMode_PWM1;
    output_compare.TIM_OutputState = TIM_OutputState_Enable;
    output_compare.TIM_Pulse = 0;
    output_compare.TIM_OCPolarity = TIM_OCPolarity_High;

    TIM_OC1Init(TIM1, &output_compare);
    TIM_OC2Init(TIM1, &output_compare);
    TIM_OC3Init(TIM1, &output_compare);
    TIM_OC4Init(TIM1, &output_compare);

    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);//预装载
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC4PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM1, ENABLE);

    TIM_CtrlPWMOutputs(TIM1, ENABLE);
    TIM_Cmd(TIM1, ENABLE);
}

void Motor_Init(void)
{
    Motor_GPIO_Init();//初始化IN1,IN2方向引脚
    Motor_PWM_Init();//PWM初始化
    Motor_StopAll();//初始化完毕全部停机
}

void Motor_SetSpeed(uint8_t motor_id, int16_t pwm)//单电机调速核心Motor_SetSpeed(1, 600);
{
    GPIO_TypeDef *port;
    uint16_t in1_pin;
    uint16_t in2_pin;
    uint8_t reversed;
    uint16_t magnitude;
    int8_t direction;

    pwm = Motor_Clamp(pwm);//限幅

    switch (motor_id)
    {
        case 1:
            port = GPIOB; in1_pin = M1_IN1_PIN; in2_pin = M1_IN2_PIN;
            reversed = MOTOR1_DIRECTION_REVERSED;
            break;
        case 2:
            port = GPIOB; in1_pin = M2_IN1_PIN; in2_pin = M2_IN2_PIN;
            reversed = MOTOR2_DIRECTION_REVERSED;
            break;
        case 3:
            port = GPIOD; in1_pin = M3_IN1_PIN; in2_pin = M3_IN2_PIN;
            reversed = MOTOR3_DIRECTION_REVERSED;
            break;
        case 4:
            port = GPIOD; in1_pin = M4_IN1_PIN; in2_pin = M4_IN2_PIN;
            reversed = MOTOR4_DIRECTION_REVERSED;
            break;
        default:
            return;
    }

    /* Remove PWM before changing bridge direction. */
    Motor_SetCompare(motor_id, 0);//先把PWM清零

    if (pwm == 0)
    {
        Motor_SetDirection(port, in1_pin, in2_pin, 0);
        return;
    }//PWM 为 0 直接停机

    direction = (pwm > 0) ? 1 : -1;
    if (reversed != 0)
    {
        direction = -direction;
    }//如果宏是1，整体转向取反，不用改硬件接线
    magnitude = (uint16_t)((pwm > 0) ? pwm : -pwm);

    Motor_SetDirection(port, in1_pin, in2_pin, direction);//设正反转
    Motor_SetCompare(motor_id, magnitude);
}

void Motor_SetFourSpeeds(int16_t motor1, int16_t motor2,
                         int16_t motor3, int16_t motor4)//四轮分别设置转速，机械校准Motor_SetFourSpeeds(600,600,600,600);
{
    Motor_SetSpeed(1, (int16_t)((int32_t)motor1 * MOTOR1_TRIM_PERCENT / 100));
    Motor_SetSpeed(2, (int16_t)((int32_t)motor2 * MOTOR2_TRIM_PERCENT / 100));
    Motor_SetSpeed(3, (int16_t)((int32_t)motor3 * MOTOR3_TRIM_PERCENT / 100));
    Motor_SetSpeed(4, (int16_t)((int32_t)motor4 * MOTOR4_TRIM_PERCENT / 100));
}

void Motor_SetSideSpeeds(int16_t left_pwm, int16_t right_pwm)//左右轮统一控制Motor_SetSideSpeeds(500,500); 
{
    Motor_SetFourSpeeds(left_pwm, right_pwm, left_pwm, right_pwm);
}

void Motor_StopAll(void)//全车停机
{
    Motor_SetFourSpeeds(0, 0, 0, 0);
}
