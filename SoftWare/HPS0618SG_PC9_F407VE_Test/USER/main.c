#include "system.h"
#include "motor.h"
#include "delay.h"  // 如果没有延时函数，用while循环代替即可

// 设定PWM占空比（最大值 999）
#define PWM_MAX 999

int main(void)
{
	uint8_t cycle_count;
    // PWM初始化：频率 84MHz / (83+1) / (999+1) = 1kHz
    TIM1_PWM_Init(999, 83);

    // 电机方向引脚初始化4
    Motor_GPIO_Init();
	
	delay_init(168);
        // ====================== 测试示例 ======================
        // 电机1~4 正转，速度 50%
		for(cycle_count = 0; cycle_count < 2; cycle_count++)
		{ 
		Motor1_Forward();
        Motor2_Forward();
        Motor3_Forward();
        Motor4_Forward();

        TIM_SetCompare1(TIM1, 800);  // PE9  电机1
        TIM_SetCompare2(TIM1, 800);  // PE11 电机2
        TIM_SetCompare3(TIM1,800);  // PE13 电机3
        TIM_SetCompare4(TIM1, 800);  // PE14 电机4
		
		delay_ms(5000);  // 正转5秒
		
		Motor1_Stop();
        Motor2_Stop();
        Motor3_Stop();
        Motor4_Stop();
		delay_ms(5000);
		TIM_SetCompare1(TIM1, 0);
        TIM_SetCompare2(TIM1, 0);
        TIM_SetCompare3(TIM1, 0);
        TIM_SetCompare4(TIM1, 0);
		

        // 电机1~4 反转
        Motor1_Backward();
        Motor2_Backward();
        Motor3_Backward();
        Motor4_Backward();
       
		TIM_SetCompare1(TIM1, 250);
        TIM_SetCompare2(TIM1, 250);
        TIM_SetCompare3(TIM1, 250);
        TIM_SetCompare4(TIM1, 250);
        delay_ms(5000);

       }
        // 停止
        Motor1_Stop();
        Motor2_Stop();
        Motor3_Stop();
        Motor4_Stop();
		delay_ms(5000);
		TIM_SetCompare1(TIM1, 0);
        TIM_SetCompare2(TIM1, 0);
        TIM_SetCompare3(TIM1, 0);
        TIM_SetCompare4(TIM1, 0);
        
    while(1);
       
}
 


