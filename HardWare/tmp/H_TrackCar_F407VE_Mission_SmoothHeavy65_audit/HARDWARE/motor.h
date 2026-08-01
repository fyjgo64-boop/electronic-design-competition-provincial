#ifndef __MOTOR_H
#define __MOTOR_H

#include "stm32f4xx.h"

// 方向控制引脚定义
#define AIN1_PIN GPIO_Pin_12
#define AIN2_PIN GPIO_Pin_13
#define BIN1_PIN GPIO_Pin_14
#define BIN2_PIN GPIO_Pin_15
#define DIR_GPIO_PORT GPIOB
#define DIR_GPIO_CLK RCC_AHB1Periph_GPIOB

#define CIN1_PIN GPIO_Pin_8
#define CIN2_PIN GPIO_Pin_9
#define DIN1_PIN GPIO_Pin_10
#define DIN2_PIN GPIO_Pin_11
#define DIR_GPIO_PORTD GPIOD
#define DIR_GPIO_CLKD RCC_AHB1Periph_GPIOD

// 函数声明
void Motor_GPIO_Init(void);
void TIM1_PWM_Init(u16 arr, u16 psc);

void Motor1_Forward(void);
void Motor1_Backward(void);
void Motor1_Stop(void);

void Motor2_Forward(void);
void Motor2_Backward(void);
void Motor2_Stop(void);

void Motor3_Forward(void);
void Motor3_Backward(void);
void Motor3_Stop(void);

void Motor4_Forward(void);
void Motor4_Backward(void);
void Motor4_Stop(void);

#endif