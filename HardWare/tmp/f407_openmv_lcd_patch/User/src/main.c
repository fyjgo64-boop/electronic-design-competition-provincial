#include "main.h"
#include "app_h_control.h"
#include "board_config.h"
#include "bsp_buttons.h"
#include "bsp_encoder.h"
#include "bsp_line_sensor.h"
#include "bsp_motor.h"
#include "bsp_openmv_lcd.h"
#include "bsp_servo.h"
#include "bsp_time.h"
#include "bsp_uart.h"

int main(void)
{
    BSP_Time_Init();
    BSP_Motor_Init();
    BSP_Motor_CoastAll();
    BSP_Encoder_Init();
    BSP_Servo_Init();
    BSP_LineSensor_Init();
    BSP_UART_Init();
    BSP_Buttons_Init();
    BSP_OpenMV_LCD_Init();

    BSP_Servo_SetPulseUs(SERVO_CENTER_PULSE_US);
    HControl_Init();

    while (1) {
        HControl_Process();
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    BSP_Motor_CoastAll();
    while (1) {
    }
}
#endif
