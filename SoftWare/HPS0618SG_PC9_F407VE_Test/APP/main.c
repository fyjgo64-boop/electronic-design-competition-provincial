#include "stm32f4xx.h"
#include "delay.h"
#include "servo_hps0618sg.h"

int main(void)
{
    uint16_t angle;

    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init(168);

    Servo_HPS0618SG_Init();
    Servo_HPS0618SG_SetAngle(75U);
    delay_ms(500U);

    while (1)
    {
        /* 75 degrees -> 120 degrees, about 2 seconds. */
        for (angle = 75U; angle <= 179U; angle++)
        {
            Servo_HPS0618SG_SetAngle(angle);
            delay_ms(22U);
        }
				delay_ms(20000U);

        /* 120 degrees -> 75 degrees, about 2 seconds. */
        for (angle = 179U; angle > 75U; angle--)
        {
            Servo_HPS0618SG_SetAngle((uint16_t)(angle - 1U));
            delay_ms(1U);
        }
				delay_ms(1000U);
    }
}
