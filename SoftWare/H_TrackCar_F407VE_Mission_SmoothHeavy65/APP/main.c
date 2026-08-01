#include "stm32f4xx.h"
#include "delay.h"
#include "motor.h"
#include "encoder.h"
#include "lf04.h"
#include "speed_control.h"
#include "line_tracking.h"
#include "odometry.h"
#include "start_button.h"
#include "timebase.h"
#include "tm1637.h"
#include "openmv_lcd.h"
#include "mission.h"
#include "maixcam_uart.h"
#include "servo_hps0618sg.h"
#include "ball_control.h"

volatile uint32_t g_main_loop_count = 0;
volatile uint32_t g_control_loop_overrun_count = 0;
volatile uint32_t g_control_loop_max_late_ms = 0;

static void DiagnosticDisplay_Update(void)
{
    int16_t target[4];
    int16_t measured[4];
    int16_t pwm[4];
    uint8_t i;
    uint8_t running;

    for (i = 0U; i < 4U; ++i)
    {
        target[i] = g_speed_control_state[i].ramped_target;
        measured[i] = g_speed_control_state[i].measured_speed;
        pwm[i] = g_speed_control_state[i].pwm_output;
    }
    running = ((g_mission_status.state == MISSION_RUNNING) ||
               (g_mission_status.state == MISSION_APPROACH)) ? 1U : 0U;
    OpenMV_LCD_ShowSpeedDiagnostics(
        target, measured, pwm,
        g_speed_target_reached_mask, g_speed_fault_mask,
        Mission_GetDisplayTimeMs(), running,
        g_mission_status.selected_task,
        g_ball_control_state.position_centi_cm,
        g_ball_control_state.target_centi_cm,
        g_servo_hps_state.current_pulse_us,
        g_ball_control_state.vision_validity);
}

/*
 * H-task requirement 2:
 *   1. Wait at A with the motors stopped and the display at 00:00.
 *   2. Press the PE4 button: start TIM6 timing and clockwise tracking.
 *   3. Arm finish detection after most of one lap.
 *   4. Detect A's perpendicular marker, stop, and freeze the total time.
 *
 * TM1637 displays SS:CC (seconds and centiseconds).
 */
int main(void)
{
    uint8_t display_divider = 0U;
    uint8_t lcd_divider = 0U;
    uint32_t next_control_ms;
    uint32_t now_ms;
    uint32_t late_ms;

    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init(168);

    /* Bring the LCD up first so its RGB self-test also proves main() runs. */
    OpenMV_LCD_Init();

    Motor_Init();
    Encoder_Init();
    LF04_Init();
    SpeedControl_Init();
    Tracking_Init();
    Odometry_Init();
    StartButton_Init();
    Timebase_Init();
    MaixCam_UART_Init();
    ServoHps_Init();
    BallControl_Init();
    TM1637_Init();
    Mission_Init();

    Motor_StopAll();
    TM1637_ShowTimeMs(0UL);
    DiagnosticDisplay_Update();
    next_control_ms =
        Timebase_GetSystemMilliseconds() + TRACK_CONTROL_PERIOD_MS;

    while (1)
    {
        now_ms = Timebase_GetSystemMilliseconds();
        if ((int32_t)(now_ms - next_control_ms) < 0)
        {
            __WFI();
            continue;
        }

        late_ms = now_ms - next_control_ms;
        if (late_ms > 1UL)
        {
            g_control_loop_overrun_count++;
            if (late_ms > g_control_loop_max_late_ms)
            {
                g_control_loop_max_late_ms = late_ms;
            }
            /* Never take two encoder samples back-to-back to catch up. */
            next_control_ms = now_ms + TRACK_CONTROL_PERIOD_MS;
        }
        else
        {
            next_control_ms += TRACK_CONTROL_PERIOD_MS;
        }

        StartButton_Update10ms();
        MaixCam_UART_Process();
        Encoder_Update10ms();
        Odometry_Update10ms();
        BallControl_Update10ms(now_ms);
        Mission_Update10ms();
        ServoHps_Update10ms();
        SpeedControl_Update10ms();

        display_divider++;
        if (display_divider >= 5U)
        {
            display_divider = 0U;
            TM1637_ShowTimeMs(Mission_GetDisplayTimeMs());
        }

        lcd_divider++;
        if (lcd_divider >= 10U)
        {
            lcd_divider = 0U;
            DiagnosticDisplay_Update();
        }

        g_main_loop_count++;
    }
}
