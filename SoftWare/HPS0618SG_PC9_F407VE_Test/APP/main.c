#include "stm32f4xx.h"
#include "delay.h"
#include "servo_hps0618sg.h"
#include "timebase.h"
#include "maixcam_uart.h"
#include "ball_servo_control.h"

int main(void)
{
    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init(168);

    Timebase_Init();
    Servo_HPS0618SG_Init();
    Servo_HPS0618SG_SetPulseUs(SERVO_HPS0618SG_CENTER_US);
    MaixCam_UART_Init();
    BallServoControl_Init();

    while (1)
    {
        MaixCam_UART_Process();
        BallServoControl_Process();
    }
}
