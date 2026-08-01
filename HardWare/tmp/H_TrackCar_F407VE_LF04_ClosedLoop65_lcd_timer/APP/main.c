#include "stm32f4xx.h"
#include "delay.h"
#include "motor.h"
#include "encoder.h"
#include "lf04.h"
#include "speed_control.h"
#include "line_tracking.h"
#include "timebase.h"
#include "openmv_timer_lcd.h"

#define STARTUP_DELAY_MS    3000U

volatile uint32_t g_main_loop_count = 0;

/*
 * LF04 line tracking plus four independent wheel-speed PI loops.
 *
 * Power-up sequence:
 * 1. Motors remain stopped for 3 seconds.
 * 2. Tracking is enabled, but the vehicle stays stopped until LF04 sees black.
 * 3. The 10ms loop updates line targets, encoders and four PI controllers.
 */
int main(void)
{
    uint8_t timer_started = 0U;
    uint8_t timer_stopped = 0U;
    uint8_t display_divider = 0U;
    uint32_t elapsed_centiseconds;

    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init(168);

    /* Display 00.00 immediately; the timer starts on the first detected line. */
    OpenMV_LCD_Init();
    OpenMV_LCD_ShowTimer(0U);

    Motor_Init();
    Encoder_Init();
    LF04_Init();
    SpeedControl_Init();
    Tracking_Init();
    Timebase_Init();

    Motor_StopAll();
    Encoder_ResetTotals();
    delay_ms(STARTUP_DELAY_MS);
    Tracking_Enable(1);

    while (1)
    {
        Tracking_Update10ms();

        if ((timer_started == 0U) &&
            (g_tracking_state.has_seen_line != 0U))
        {
            Timebase_Start();
            timer_started = 1U;
        }

        if ((timer_started != 0U) && (timer_stopped == 0U) &&
            ((g_tracking_state.mode == TRACK_STATE_LOST_STOP) ||
             (g_tracking_state.mode == TRACK_STATE_SPEED_FAULT)))
        {
            Timebase_Stop();
            timer_stopped = 1U;
        }

        Encoder_Update10ms();
        SpeedControl_Update10ms();

        display_divider++;
        if (display_divider >= 10U)
        {
            display_divider = 0U;
            elapsed_centiseconds = Timebase_GetMilliseconds() / 10UL;
            if (elapsed_centiseconds > 9999UL)
            {
                elapsed_centiseconds = 9999UL;
            }
            OpenMV_LCD_ShowTimer((uint16_t)elapsed_centiseconds);
        }

        g_main_loop_count++;
        delay_ms(TRACK_CONTROL_PERIOD_MS);
    }
}
