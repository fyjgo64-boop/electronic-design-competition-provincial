#include "stm32f4xx.h"

#include "ball_servo_control.h"
#include "delay.h"
#include "encoder.h"
#include "h_mission.h"
#include "h_mission_config.h"
#include "hwt101.h"
#include "lf04.h"
#include "maixcam_uart.h"
#include "motor.h"
#include "openmv_lcd.h"
#include "servo_hps0618sg.h"
#include "speed_control.h"
#include "timebase.h"

#define USER_BUTTON_DEBOUNCE_MS      20UL
#define USER_CONTROL_PERIOD_MS       10UL
#define USER_LCD_REFRESH_MS          20UL

volatile uint32_t g_main_loop_count;
volatile uint32_t g_lcd_elapsed_ms;
volatile uint8_t g_lcd_timing_running;
#if HCFG_BENCH_SERVO_CALIBRATION_LOCK
volatile int32_t g_bench_servo_calibration_angle_deg =
    HCFG_BENCH_STARTUP_SERVO_ANGLE_DEG;
#endif

static void StartButton_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_4;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOE, &gpio);
}

static uint8_t StartButton_RawPressed(void)
{
    return (GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4) == Bit_RESET) ? 1U : 0U;
}

/* Return one event on a debounced press-and-release, matching the old program. */
static uint8_t StartButton_TakeReleaseEvent(uint32_t now_ms)
{
    static uint8_t initialized;
    static uint8_t raw_previous;
    static uint8_t stable_state;
    static uint8_t pressed_seen;
    static uint32_t changed_ms;
    uint8_t raw = StartButton_RawPressed();

    if (initialized == 0U)
    {
        initialized = 1U;
        raw_previous = raw;
        stable_state = raw;
        pressed_seen = raw;
        changed_ms = now_ms;
        return 0U;
    }
    if (raw != raw_previous)
    {
        raw_previous = raw;
        changed_ms = now_ms;
    }
    if ((raw != stable_state) &&
        ((uint32_t)(now_ms - changed_ms) >= USER_BUTTON_DEBOUNCE_MS))
    {
        stable_state = raw;
        if (stable_state != 0U)
        {
            pressed_seen = 1U;
        }
        else if (pressed_seen != 0U)
        {
            pressed_seen = 0U;
            return 1U;
        }
    }
    return 0U;
}

static void UpdateLcd(void)
{
    HMission_Mode_t mode = g_h_mission_state.mode;

    if (mode == H_MISSION_RUNNING)
    {
        g_lcd_timing_running = 1U;
        g_lcd_elapsed_ms = g_h_mission_state.elapsed_ms;
        BSP_OpenMV_LCD_ShowElapsedMs(g_lcd_elapsed_ms);
    }
    else if (mode == H_MISSION_COMPLETE)
    {
        g_lcd_timing_running = 0U;
        g_lcd_elapsed_ms = g_h_mission_state.elapsed_ms;
        BSP_OpenMV_LCD_ShowElapsedMs(g_lcd_elapsed_ms);
    }
    else if ((mode == H_MISSION_FAULT_VISION) ||
             (mode == H_MISSION_FAULT_MOTOR) ||
             (mode == H_MISSION_FAULT_TIMEOUT) ||
             (mode == H_MISSION_FAULT_LINE))
    {
        g_lcd_timing_running = 0U;
        BSP_OpenMV_LCD_ShowError();
    }
    else
    {
        g_lcd_timing_running = 0U;
        BSP_OpenMV_LCD_ShowMode(g_h_mission_state.selected_task);
    }
}

int main(void)
{
    uint32_t now_ms;
    uint32_t last_control_ms;
    uint32_t last_lcd_ms;

    SystemInit();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    delay_init(168);
    Timebase_Init();

    Motor_Init();
    Encoder_Init();
    LF04_Init();
    HWT101_Init();
    SpeedControl_Init();
    StartButton_Init();
    Servo_HPS0618SG_Init();
    MaixCam_UART_Init();
    BallServoControl_Init();
    HMission_Init();
#if HCFG_BENCH_MOTOR_LOCKOUT
    /*
     * Hold the MaixCAM2-measured horizontal pose after reset. Mission/UART
     * control may take over later; the four drive motors remain hard-locked.
     */
    BallServoControl_SetManualAngle(HCFG_BENCH_STARTUP_SERVO_ANGLE_DEG);
#endif
    BSP_OpenMV_LCD_Init();

    Motor_StopAll();
    Encoder_ResetTotals();
    g_main_loop_count = 0UL;
    g_lcd_elapsed_ms = 0UL;
    g_lcd_timing_running = 0U;
    BSP_OpenMV_LCD_ShowMode(g_h_mission_state.selected_task);

    last_control_ms = Timebase_Millis();
    last_lcd_ms = last_control_ms;

    while (1)
    {
        MaixCam_UART_Process();
        HMission_ProcessCommands();
        now_ms = Timebase_Millis();

        if ((StartButton_TakeReleaseEvent(now_ms) != 0U) &&
            (HMission_IsRunning() == 0U))
        {
            HMission_PhysicalStart();
        }

        while ((uint32_t)(now_ms - last_control_ms) >= USER_CONTROL_PERIOD_MS)
        {
            last_control_ms += USER_CONTROL_PERIOD_MS;
            Encoder_Update10ms();
            BallServoControl_Update10ms();
            HMission_Update10ms();
#if HCFG_BENCH_SERVO_CALIBRATION_LOCK
            /* Keep calibration endpoints independent of UART and mission control. */
            BallServoControl_SetManualAngle(g_bench_servo_calibration_angle_deg);
            g_ball_servo_state.output_pulse_us =
                g_ball_servo_state.requested_pulse_us;
            Servo_HPS0618SG_SetPulseUs(g_ball_servo_state.output_pulse_us);
#endif
#if HCFG_BENCH_MOTOR_LOCKOUT
            /* 台架锁止：不进入速度环，持续清零全部PWM和方向输出。 */
            SpeedControl_StopImmediate();
#else
            SpeedControl_Update10ms();
#endif
            g_main_loop_count++;
        }

        if ((uint32_t)(now_ms - last_lcd_ms) >= USER_LCD_REFRESH_MS)
        {
            last_lcd_ms = now_ms;
            UpdateLcd();
        }
        delay_ms(1U);
    }
}
