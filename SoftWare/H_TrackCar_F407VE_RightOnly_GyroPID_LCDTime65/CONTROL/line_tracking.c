#include "line_tracking.h"
#include "lf04.h"
#include "speed_control.h"
#include "hwt101.h"

volatile Tracking_State_t g_tracking_state;

static int16_t Tracking_Clamp(int32_t value, int16_t minimum, int16_t maximum)
{
    if (value > maximum) return maximum;
    if (value < minimum) return minimum;
    return (int16_t)value;
}

static int16_t Tracking_Abs(int16_t value)
{
    return (value >= 0) ? value : (int16_t)(-value);
}

static int16_t Tracking_GetGyroDamping(void)
{
    int16_t yaw_rate;
    int32_t correction;

    if (g_hwt101_data.online == 0U) return 0;
    yaw_rate = (int16_t)g_hwt101_data.gyro_z_dps;
    if (Tracking_Abs(yaw_rate) <= g_tracking_user_config.gyro_deadband_dps) return 0;

    correction = ((int32_t)g_tracking_user_config.gyro_gain_num * yaw_rate) /
                 g_tracking_user_config.gyro_gain_den;
    return Tracking_Clamp(correction,
                          -g_tracking_user_config.gyro_correction_max,
                           g_tracking_user_config.gyro_correction_max);
}

static void Tracking_SetTargets(int16_t left, int16_t right)
{
    g_tracking_state.left_target = left;
    g_tracking_state.right_target = right;
    SpeedControl_SetSideTargets(left, right);
}

static void Tracking_Run(int16_t base_speed, int16_t line_correction,
                         Tracking_Mode_t mode)
{
    int16_t gyro_correction = Tracking_GetGyroDamping();
    int16_t total_correction;
    int16_t left_target;
    int16_t right_target;

    total_correction = Tracking_Clamp((int32_t)line_correction - gyro_correction,
                                      -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    left_target = Tracking_Clamp((int32_t)base_speed - total_correction,
                                 -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    right_target = Tracking_Clamp((int32_t)base_speed + total_correction,
                                  -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    g_tracking_state.mode = mode;
    g_tracking_state.correction = line_correction;
    g_tracking_state.gyro_correction = gyro_correction;
    g_tracking_state.total_correction = total_correction;
    Tracking_SetTargets(left_target, right_target);
}

void Tracking_Init(void)
{
    g_tracking_state.enabled = 0;
    g_tracking_state.mode = TRACK_STATE_WAIT_BUTTON;
    g_tracking_state.sensor_raw = 0;
    g_tracking_state.sensor_black_bits = 0;
    g_tracking_state.sensor_active_count = 0;
    g_tracking_state.sensor_error = 0;
    g_tracking_state.correction = 0;
    g_tracking_state.gyro_correction = 0;
    g_tracking_state.total_correction = 0;
    g_tracking_state.gyro_online = 0;
    g_tracking_state.left_target = 0;
    g_tracking_state.right_target = 0;
    g_tracking_state.run_cycles = 0;
    g_tracking_state.d4_armed = 0;
    g_tracking_state.d1_finish_armed = 0;
    SpeedControl_StopImmediate();
}

void Tracking_Enable(uint8_t enable)
{
    if (enable != 0U)
    {
        g_tracking_state.enabled = 1;
        g_tracking_state.run_cycles = 0;
        g_tracking_state.d4_armed = 0;
        g_tracking_state.d1_finish_armed = 0;
    }
    else
    {
        Tracking_Stop();
    }
}

void Tracking_Stop(void)
{
    g_tracking_state.enabled = 0;
    g_tracking_state.mode = TRACK_STATE_DISABLED;
    Tracking_SetTargets(0, 0);
    SpeedControl_StopImmediate();
}

void Tracking_Update10ms(void)
{
    LF04_Data_t sensor = LF04_Read();
    uint8_t black = sensor.black_bits;
    uint32_t elapsed_ms;

    g_tracking_state.sensor_raw = sensor.raw;
    g_tracking_state.sensor_black_bits = black;
    g_tracking_state.sensor_active_count = sensor.active_count;
    g_tracking_state.sensor_error = sensor.error;
    g_tracking_state.gyro_online = g_hwt101_data.online;

    if (g_tracking_state.enabled == 0U)
    {
        if (g_tracking_state.mode != TRACK_STATE_FINISHED)
        {
            g_tracking_state.mode = TRACK_STATE_WAIT_BUTTON;
        }
        Tracking_SetTargets(0, 0);
        return;
    }

    if (g_tracking_state.run_cycles < 0xFFFFU) g_tracking_state.run_cycles++;
    elapsed_ms = (uint32_t)g_tracking_state.run_cycles * TRACK_CONTROL_PERIOD_MS;
    if (elapsed_ms >= g_tracking_user_config.d4_enable_ms) g_tracking_state.d4_armed = 1;
    if (elapsed_ms >= g_tracking_user_config.d1_finish_enable_ms) g_tracking_state.d1_finish_armed = 1;

    if ((black == 0x08U) && (g_tracking_state.d1_finish_armed != 0U))
    {
        g_tracking_state.enabled = 0;
        g_tracking_state.mode = TRACK_STATE_FINISHED;
        g_tracking_state.correction = 0;
        g_tracking_state.gyro_correction = 0;
        g_tracking_state.total_correction = 0;
        Tracking_SetTargets(0, 0);
        SpeedControl_StopImmediate();
        return;
    }

    if (black == 0x06U)
    {
        Tracking_Run(g_tracking_user_config.straight_speed, 0, TRACK_STATE_STRAIGHT);
    }
    else if (black == 0x02U)
    {
        Tracking_Run(g_tracking_user_config.right_speed,
                     -g_tracking_user_config.right_correction, TRACK_STATE_RIGHT);
    }
    else if ((black == 0x01U) && (g_tracking_state.d4_armed != 0U))
    {
        Tracking_Run(g_tracking_user_config.sharp_right_speed,
                     -g_tracking_user_config.sharp_right_correction,
                     TRACK_STATE_SHARP_RIGHT);
    }
    else if (black == 0x00U)
    {
        Tracking_Run(g_tracking_user_config.search_speed,
                     -g_tracking_user_config.search_right_correction,
                     TRACK_STATE_SEARCH_RIGHT);
    }
    else
    {
        Tracking_Run(g_tracking_user_config.straight_speed, 0, TRACK_STATE_STRAIGHT);
    }
}
