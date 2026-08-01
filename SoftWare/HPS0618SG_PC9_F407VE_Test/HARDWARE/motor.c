
#include "motor.h"

/************************************************
函数名称：Motor_GPIO_Init
功能    ：初始化电机方向控制引脚
引脚    ：PB12/13/14/15  PD8/9/10/11
************************************************/
void Motor_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    // 使能时钟
    RCC_AHB1PeriphClockCmd(DIR_GPIO_CLK | DIR_GPIO_CLKD, ENABLE);

    // PB12~15 初始化
    GPIO_InitStructure.GPIO_Pin = AIN1_PIN | AIN2_PIN | BIN1_PIN | BIN2_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;     // 推挽输出
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(DIR_GPIO_PORT, &GPIO_InitStructure);

    // PD8~11 初始化
    GPIO_InitStructure.GPIO_Pin = CIN1_PIN | CIN2_PIN | DIN1_PIN | DIN2_PIN;
    GPIO_Init(DIR_GPIO_PORTD, &GPIO_InitStructure);

    // 初始状态：全部低电平
    GPIO_ResetBits(DIR_GPIO_PORT, AIN1_PIN | AIN2_PIN | BIN1_PIN | BIN2_PIN);
    GPIO_ResetBits(DIR_GPIO_PORTD, CIN1_PIN | CIN2_PIN | DIN1_PIN | DIN2_PIN);
}

/************************************************
函数名称：TIM1_PWM_Init
功能    ：初始化4路PWM输出
引脚    ：PE9(CH1) PE11(CH2) PE13(CH3) PE14(CH4)
************************************************/
void TIM1_PWM_Init(u16 arr, u16 psc)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_OCInitTypeDef TIM_OCInitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE);
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);

    // 复用映射
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource9, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource11, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource13, GPIO_AF_TIM1);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource14, GPIO_AF_TIM1);

    // GPIO初始化
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_11 | GPIO_Pin_13 | GPIO_Pin_14;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOE, &GPIO_InitStructure);

    // 时基配置
    TIM_TimeBaseStructure.TIM_Prescaler = psc;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseStructure.TIM_Period = arr;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM1, &TIM_TimeBaseStructure);

    // PWM模式配置
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;

    TIM_OC1Init(TIM1, &TIM_OCInitStructure);
    TIM_OC2Init(TIM1, &TIM_OCInitStructure);
    TIM_OC3Init(TIM1, &TIM_OCInitStructure);
    TIM_OC4Init(TIM1, &TIM_OCInitStructure);

    // 高级定时器必须开启输出
    TIM_CtrlPWMOutputs(TIM1, ENABLE);

    // 预装载使能
    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC4PreloadConfig(TIM1, TIM_OCPreload_Enable);

    TIM_ARRPreloadConfig(TIM1, ENABLE);
    TIM_Cmd(TIM1, ENABLE);
}

/************************************************
 4路电机 正转 / 反转 / 停止 控制函数
************************************************/
void Motor1_Forward(void) 
{ 	
	GPIO_ResetBits(GPIOB,GPIO_Pin_12|GPIO_Pin_13);
	GPIO_SetBits(GPIOB, GPIO_Pin_12);
	GPIO_ResetBits(GPIOB, GPIO_Pin_13); 
}
void Motor1_Backward(void)
{ 	
	GPIO_ResetBits(GPIOB,GPIO_Pin_12|GPIO_Pin_13);
	GPIO_ResetBits(GPIOB, GPIO_Pin_12); 
	GPIO_SetBits(GPIOB, GPIO_Pin_13); 
}
void Motor1_Stop(void)   
{ 
	GPIO_ResetBits(GPIOB, GPIO_Pin_12 | GPIO_Pin_13); 
}

void Motor2_Forward(void) 
{
	GPIO_ResetBits(GPIOB,GPIO_Pin_14|GPIO_Pin_15);
	GPIO_SetBits(GPIOB, GPIO_Pin_14); 
	GPIO_ResetBits(GPIOB, GPIO_Pin_15);
}
void Motor2_Backward(void)
{
	GPIO_ResetBits(GPIOB,GPIO_Pin_14|GPIO_Pin_15);
	GPIO_ResetBits(GPIOB, GPIO_Pin_14);
	GPIO_SetBits(GPIOB, GPIO_Pin_15); 
}
void Motor2_Stop(void)  
{ 
	GPIO_ResetBits(GPIOB, GPIO_Pin_14 | GPIO_Pin_15); 
}

void Motor3_Forward(void)
{
	GPIO_ResetBits(GPIOD,GPIO_Pin_8|GPIO_Pin_9);
	GPIO_SetBits(GPIOD, GPIO_Pin_8); 
	GPIO_ResetBits(GPIOD, GPIO_Pin_9);
}
void Motor3_Backward(void)
{ 	
	GPIO_ResetBits(GPIOD,GPIO_Pin_8|GPIO_Pin_9);
	GPIO_ResetBits(GPIOD, GPIO_Pin_8);
	GPIO_SetBits(GPIOD, GPIO_Pin_9);
}
void Motor3_Stop(void)    
{ 
	GPIO_ResetBits(GPIOD, GPIO_Pin_8 | GPIO_Pin_9);
}

void Motor4_Forward(void) 
{ 
	GPIO_ResetBits(GPIOD,GPIO_Pin_10|GPIO_Pin_11);
	GPIO_SetBits(GPIOD, GPIO_Pin_10);
	GPIO_ResetBits(GPIOD, GPIO_Pin_11);
}
void Motor4_Backward(void)
{
	GPIO_ResetBits(GPIOD,GPIO_Pin_10|GPIO_Pin_11);
	GPIO_ResetBits(GPIOD, GPIO_Pin_10); 
	GPIO_SetBits(GPIOD, GPIO_Pin_11); 
}
void Motor4_Stop(void)  
{ 
	GPIO_ResetBits(GPIOD, GPIO_Pin_10 | GPIO_Pin_11);
}





