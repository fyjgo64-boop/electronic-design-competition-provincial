#include "line_tracking.h"
#include "lf04.h"
#include "speed_control.h"

volatile Tracking_State_t g_tracking_state;
static uint8_t s_speed_percent = 100U;

static int16_t Tracking_Clamp(int32_t value,
                              int16_t minimum,
                              int16_t maximum)
{
    if (value > maximum) return maximum;
    if (value < minimum) return minimum;
    return (int16_t)value;
}

static int16_t Tracking_Abs(int16_t value)
{
    return (value >= 0) ? value : (int16_t)(-value);
}

static int16_t Tracking_ScaleTarget(int16_t target)
{
    return (int16_t)(((int32_t)target * s_speed_percent) / 100);
}

static void Tracking_SetTargets(int16_t left, int16_t right)
{
    left = Tracking_ScaleTarget(left);
    right = Tracking_ScaleTarget(right);
    g_tracking_state.left_target = left;
    g_tracking_state.right_target = right;
    SpeedControl_SetSideTargets(left, right);
}

void Tracking_Init(void)
{
    g_tracking_state.enabled = 0;
    g_tracking_state.has_seen_line = 0;
    g_tracking_state.mode = TRACK_STATE_DISABLED;
    g_tracking_state.sensor_raw = 0;
    g_tracking_state.sensor_black_bits = 0;
    g_tracking_state.sensor_active_count = 0;
    g_tracking_state.raw_error = 0;
    g_tracking_state.filtered_error = 0;
    g_tracking_state.sensor_error = 0;
    g_tracking_state.last_error = 0;
    g_tracking_state.last_nonzero_error = 0;
    g_tracking_state.correction = 0;
    g_tracking_state.left_target = 0;
    g_tracking_state.right_target = 0;
    g_tracking_state.lost_cycles = 0;
    g_tracking_state.filter_initialized = 0;
    s_speed_percent = 100U;
    SpeedControl_StopImmediate();
}

void Tracking_Enable(uint8_t enable)
{
    if (enable != 0)
    {
        g_tracking_state.enabled = 1;
        g_tracking_state.mode = TRACK_STATE_WAIT_LINE;
        g_tracking_state.filter_initialized = 0;
    }
    else
    {
        g_tracking_state.enabled = 0;
        g_tracking_state.mode = TRACK_STATE_DISABLED;
        Tracking_SetTargets(0, 0);
    }
}

void Tracking_SetSpeedPercent(uint8_t percent)
{
    if (percent < 20U)
    {
        percent = 20U;
    }
    else if (percent > 100U)
    {
        percent = 100U;
    }
    s_speed_percent = percent;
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
    LF04_Data_t sensor;
    int16_t base_target;
    int16_t derivative;
    int16_t correction;
    int16_t left_target;
    int16_t right_target;
    int32_t correction_calculation;

    sensor = LF04_Read();
    g_tracking_state.sensor_raw = sensor.raw;
    g_tracking_state.sensor_black_bits = sensor.black_bits;
    g_tracking_state.sensor_active_count = sensor.active_count;
    g_tracking_state.raw_error = sensor.error;

    if (g_speed_fault_mask != 0)
    {
        g_tracking_state.mode = TRACK_STATE_SPEED_FAULT;
        Tracking_SetTargets(0, 0);
        return;
    }

    if (g_tracking_state.enabled == 0)
    {
        g_tracking_state.mode = TRACK_STATE_DISABLED;
        Tracking_SetTargets(0, 0);
        return;
    }

    if (sensor.active_count == 0)
    {
        if (g_tracking_state.has_seen_line == 0)
        {
            g_tracking_state.mode = TRACK_STATE_WAIT_LINE;
            g_tracking_state.lost_cycles = 0;
            Tracking_SetTargets(0, 0);
            return;
        }

        if (g_tracking_state.lost_cycles < 0xFFFF)
        {
            g_tracking_state.lost_cycles++;
        }

        if (g_tracking_state.last_nonzero_error > 0)
        {
            if (g_tracking_state.lost_cycles <= TRACK_SEARCH_STOP_CYCLES)
            {
                g_tracking_state.mode = TRACK_STATE_SEARCH;
                Tracking_SetTargets(-TRACK_SEARCH_TARGET,
                                     TRACK_SEARCH_TARGET);
            }
            else
            {
                g_tracking_state.mode = TRACK_STATE_LOST_STOP;
                Tracking_SetTargets(0, 0);
            }
        }
        else if (g_tracking_state.last_nonzero_error < 0)
        {
            if (g_tracking_state.lost_cycles <= TRACK_SEARCH_STOP_CYCLES)
            {
                g_tracking_state.mode = TRACK_STATE_SEARCH;
                Tracking_SetTargets(TRACK_SEARCH_TARGET,
                                    -TRACK_SEARCH_TARGET);
            }
            else
            {
                g_tracking_state.mode = TRACK_STATE_LOST_STOP;
                Tracking_SetTargets(0, 0);
            }
        }
        else if (g_tracking_state.lost_cycles <= TRACK_FORWARD_GRACE_CYCLES)
        {
            g_tracking_state.mode = TRACK_STATE_SEARCH;
            Tracking_SetTargets(TRACK_SEARCH_TARGET, TRACK_SEARCH_TARGET);
        }
        else
        {
            g_tracking_state.mode = TRACK_STATE_LOST_STOP;
            Tracking_SetTargets(0, 0);
        }
        return;
    }

    g_tracking_state.has_seen_line = 1;
    g_tracking_state.lost_cycles = 0;

    if (sensor.active_count == 4)
    {
        g_tracking_state.mode = TRACK_STATE_CROSS;
        g_tracking_state.filtered_error = 0;
        g_tracking_state.sensor_error = 0;
        g_tracking_state.filter_initialized = 1;
        g_tracking_state.last_error = 0;
        g_tracking_state.last_nonzero_error = 0;
        g_tracking_state.correction = 0;
        Tracking_SetTargets(TRACK_CROSS_TARGET, TRACK_CROSS_TARGET);
        return;
    }

    /*
     * LF04 error changes in large 200-count steps. Keep 75% of the newest
     * sample and 25% of the previous result: enough smoothing for the heavy
     * chassis without adding a visibly slow steering delay.
     */
    if (g_tracking_state.filter_initialized == 0)
    {
        g_tracking_state.filtered_error = sensor.error;
        g_tracking_state.filter_initialized = 1;
    }
    else
    {
        g_tracking_state.filtered_error =
            (int16_t)(((int32_t)g_tracking_state.filtered_error +
                       (int32_t)3 * sensor.error) / 4);
    }
    g_tracking_state.sensor_error = g_tracking_state.filtered_error;

    derivative = (int16_t)(g_tracking_state.filtered_error -
                           g_tracking_state.last_error);
    correction_calculation =
        ((int32_t)TRACK_KP_NUM * g_tracking_state.filtered_error) /
        TRACK_KP_DEN;
    correction_calculation +=
        ((int32_t)TRACK_KD_NUM * derivative) / TRACK_KD_DEN;
    correction = Tracking_Clamp(correction_calculation,
                                -TRACK_CORRECTION_MAX,
                                TRACK_CORRECTION_MAX);

    base_target =
        (int16_t)(TRACK_BASE_TARGET -
                  ((int32_t)Tracking_Abs(g_tracking_state.filtered_error) *
                   TRACK_CURVE_SLOW_NUM) / TRACK_CURVE_SLOW_DEN);
    if (base_target < TRACK_MIN_BASE_TARGET)
    {
        base_target = TRACK_MIN_BASE_TARGET;
    }

    left_target =
        Tracking_Clamp((int32_t)base_target - correction,
                       -TRACK_TARGET_MAX, TRACK_TARGET_MAX);
    right_target =
        Tracking_Clamp((int32_t)base_target + correction,
                       -TRACK_TARGET_MAX, TRACK_TARGET_MAX);

    g_tracking_state.mode = TRACK_STATE_FOLLOW;
    g_tracking_state.correction = correction;
    g_tracking_state.last_error = g_tracking_state.filtered_error;
    if (g_tracking_state.filtered_error != 0)
    {
        g_tracking_state.last_nonzero_error =
            g_tracking_state.filtered_error;
    }
    Tracking_SetTargets(left_target, right_target);
}
