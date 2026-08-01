#include "line_tracking.h"
#include "lf04.h"
#include "speed_control.h"

volatile Tracking_State_t g_tracking_state;

static void Tracking_SetTargets(int16_t left, int16_t right)
{
    g_tracking_state.left_target = left;
    g_tracking_state.right_target = right;
    SpeedControl_SetSideTargets(left, right);
}

static void Tracking_EnterLostStop(void)
{
    g_tracking_state.stop_latched = 1U;
    g_tracking_state.mode = TRACK_STATE_LOST_STOP;
    g_tracking_state.correction = 0;
    Tracking_SetTargets(0, 0);

    /* Clear PI state and PWM now, rather than waiting for a speed ramp-down. */
    SpeedControl_StopImmediate();
}

void Tracking_Init(void)
{
    g_tracking_state.enabled = 0;
    g_tracking_state.has_seen_line = 0;
    g_tracking_state.stop_latched = 0;
    g_tracking_state.mode = TRACK_STATE_DISABLED;
    g_tracking_state.sensor_raw = 0;
    g_tracking_state.sensor_black_bits = 0;
    g_tracking_state.sensor_middle_bits = 0;
    g_tracking_state.sensor_active_count = 0;
    g_tracking_state.sensor_error = 0;
    g_tracking_state.last_error = 0;
    g_tracking_state.last_nonzero_error = 0;
    g_tracking_state.correction = 0;
    g_tracking_state.left_target = 0;
    g_tracking_state.right_target = 0;
    g_tracking_state.lost_cycles = 0;
    SpeedControl_StopImmediate();
}

void Tracking_Enable(uint8_t enable)
{
    if (enable != 0U)
    {
        /* A deliberate re-enable is the only way to release a finish stop. */
        g_tracking_state.enabled = 1U;
        g_tracking_state.has_seen_line = 0U;
        g_tracking_state.stop_latched = 0U;
        g_tracking_state.mode = TRACK_STATE_WAIT_LINE;
        g_tracking_state.last_error = 0;
        g_tracking_state.last_nonzero_error = 0;
        g_tracking_state.correction = 0;
        g_tracking_state.lost_cycles = 0U;
        Tracking_SetTargets(0, 0);
    }
    else
    {
        g_tracking_state.enabled = 0U;
        g_tracking_state.stop_latched = 0U;
        g_tracking_state.mode = TRACK_STATE_DISABLED;
        Tracking_SetTargets(0, 0);
        SpeedControl_StopImmediate();
    }
}

void Tracking_Stop(void)
{
    g_tracking_state.enabled = 0U;
    g_tracking_state.stop_latched = 0U;
    g_tracking_state.mode = TRACK_STATE_DISABLED;
    Tracking_SetTargets(0, 0);
    SpeedControl_StopImmediate();
}

void Tracking_Update10ms(void)
{
    LF04_Data_t sensor;
    uint8_t middle_bits;
    uint8_t middle_count;
    int16_t middle_error;

    sensor = LF04_Read();
    middle_bits = (uint8_t)(sensor.black_bits & LF04_MIDDLE_MASK);

    if (middle_bits == LF04_MIDDLE_MASK)
    {
        middle_count = 2U;
        middle_error = 0;
    }
    else if (middle_bits == LF04_MIDDLE_LEFT_BIT)
    {
        middle_count = 1U;
        middle_error = TRACK_MIDDLE_ERROR;
    }
    else if (middle_bits == LF04_MIDDLE_RIGHT_BIT)
    {
        middle_count = 1U;
        middle_error = -TRACK_MIDDLE_ERROR;
    }
    else
    {
        middle_count = 0U;
        middle_error = 0;
    }

    /* D1/D4 remain visible in sensor_black_bits for wiring diagnostics only. */
    g_tracking_state.sensor_raw = sensor.raw;
    g_tracking_state.sensor_black_bits = sensor.black_bits;
    g_tracking_state.sensor_middle_bits = middle_bits;
    g_tracking_state.sensor_active_count = middle_count;
    g_tracking_state.sensor_error = middle_error;

    if (g_speed_fault_mask != 0U)
    {
        g_tracking_state.mode = TRACK_STATE_SPEED_FAULT;
        Tracking_SetTargets(0, 0);
        SpeedControl_StopImmediate();
        return;
    }

    if (g_tracking_state.enabled == 0U)
    {
        g_tracking_state.mode = TRACK_STATE_DISABLED;
        Tracking_SetTargets(0, 0);
        return;
    }

    if (g_tracking_state.stop_latched != 0U)
    {
        Tracking_EnterLostStop();
        return;
    }

    if (middle_count == 0U)
    {
        if (g_tracking_state.has_seen_line == 0U)
        {
            /* Safe arming: do not move before D2 or D3 first sees the track. */
            g_tracking_state.mode = TRACK_STATE_WAIT_LINE;
            g_tracking_state.lost_cycles = 0U;
            Tracking_SetTargets(0, 0);
            return;
        }

        if (g_tracking_state.lost_cycles < 0xFFFFU)
        {
            g_tracking_state.lost_cycles++;
        }

        if (g_tracking_state.lost_cycles >= TRACK_MIDDLE_LOST_CONFIRM_CYCLES)
        {
            Tracking_EnterLostStop();
        }
        else
        {
            Tracking_SetTargets(0, 0);
            SpeedControl_StopImmediate();
        }
        return;
    }

    g_tracking_state.has_seen_line = 1U;
    g_tracking_state.lost_cycles = 0U;
    g_tracking_state.mode = TRACK_STATE_FOLLOW;
    g_tracking_state.last_error = middle_error;
    if (middle_error != 0)
    {
        g_tracking_state.last_nonzero_error = middle_error;
    }

    if (middle_bits == LF04_MIDDLE_MASK)
    {
        g_tracking_state.correction = 0;
        Tracking_SetTargets(TRACK_STRAIGHT_TARGET,
                            TRACK_STRAIGHT_TARGET);
    }
    else if (middle_bits == LF04_MIDDLE_LEFT_BIT)
    {
        g_tracking_state.correction = TRACK_TURN_OUTER_TARGET -
                                      TRACK_TURN_INNER_TARGET;
        Tracking_SetTargets(TRACK_TURN_INNER_TARGET,
                            TRACK_TURN_OUTER_TARGET);
    }
    else
    {
        g_tracking_state.correction = TRACK_TURN_INNER_TARGET -
                                      TRACK_TURN_OUTER_TARGET;
        Tracking_SetTargets(TRACK_TURN_OUTER_TARGET,
                            TRACK_TURN_INNER_TARGET);
    }
}
