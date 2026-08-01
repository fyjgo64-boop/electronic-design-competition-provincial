#include "mission.h"
#include "mission_config.h"
#include "start_button.h"
#include "timebase.h"
#include "line_tracking.h"
#include "speed_control.h"
#include "odometry.h"
#include "lf04.h"

volatile MissionStatus_t g_mission_status;

static uint8_t Mission_IsStoppedState(MissionState_t state)
{
    return ((state == MISSION_WAIT_START) ||
            (state == MISSION_FINISHED) ||
            (state == MISSION_FALLBACK_FINISHED) ||
            (state == MISSION_FAULT_ENCODER) ||
            (state == MISSION_FAULT_TIMEOUT)) ? 1U : 0U;
}

static void Mission_Stop(MissionState_t final_state)
{
    Tracking_Stop();
    Timebase_Stop();
    g_mission_status.elapsed_ms = Timebase_GetMilliseconds();
    g_mission_status.final_time_ms = g_mission_status.elapsed_ms;
    g_mission_status.state = final_state;
}

static void Mission_Start(void)
{
    Odometry_Reset();
    SpeedControl_ClearFaults();
    Tracking_Init();
    Tracking_SetSpeedPercent(100U);
    Tracking_Enable(1U);

    g_mission_status.elapsed_ms = 0UL;
    g_mission_status.final_time_ms = 0UL;
    g_mission_status.distance_mm = 0.0f;
    g_mission_status.finish_armed = 0U;
    g_mission_status.finish_pattern_samples = 0U;
    g_mission_status.lf04_black_bits = 0U;
    g_mission_status.lf04_active_count = 0U;
    g_mission_status.speed_fault_mask = 0U;
    g_mission_status.state = MISSION_RUNNING;
    Timebase_Start();
}

void Mission_Init(void)
{
    g_mission_status.state = MISSION_WAIT_START;
    g_mission_status.elapsed_ms = 0UL;
    g_mission_status.final_time_ms = 0UL;
    g_mission_status.distance_mm = 0.0f;
    g_mission_status.finish_armed = 0U;
    g_mission_status.finish_pattern_samples = 0U;
    g_mission_status.lf04_black_bits = 0U;
    g_mission_status.lf04_active_count = 0U;
    g_mission_status.speed_fault_mask = 0U;
    Timebase_Stop();
    Tracking_Stop();
}

void Mission_Update10ms(void)
{
    LF04_Data_t sensor;

    if (Mission_IsStoppedState(g_mission_status.state) != 0U)
    {
        Tracking_Stop();
        if (StartButton_ConsumePress() != 0U)
        {
            Mission_Start();
        }
        return;
    }

    g_mission_status.elapsed_ms = Timebase_GetMilliseconds();
    g_mission_status.distance_mm =
        g_vehicle_odometry.center_distance_mm;
    g_mission_status.speed_fault_mask = g_speed_fault_mask;

    if (g_speed_fault_mask != 0U)
    {
        Mission_Stop(MISSION_FAULT_ENCODER);
        return;
    }

    if (g_mission_status.elapsed_ms >= MISSION_SAFETY_TIMEOUT_MS)
    {
        Mission_Stop(MISSION_FAULT_TIMEOUT);
        return;
    }

    if ((g_mission_status.finish_armed == 0U) &&
        ((g_mission_status.distance_mm >= MISSION_FINISH_ARM_DISTANCE_MM) ||
         (g_mission_status.elapsed_ms >= MISSION_FINISH_ARM_TIME_MS)))
    {
        g_mission_status.finish_armed = 1U;
    }

    if ((g_mission_status.state == MISSION_RUNNING) &&
        ((g_mission_status.distance_mm >= MISSION_DECEL_START_DISTANCE_MM) ||
         (g_mission_status.elapsed_ms >= MISSION_DECEL_START_TIME_MS)))
    {
        Tracking_SetSpeedPercent(MISSION_APPROACH_SPEED_PERCENT);
        g_mission_status.state = MISSION_APPROACH;
    }

    sensor = LF04_Read();
    g_mission_status.lf04_black_bits = sensor.black_bits;
    g_mission_status.lf04_active_count = sensor.active_count;

    if ((g_mission_status.finish_armed != 0U) &&
        (sensor.active_count >= MISSION_FINISH_MIN_ACTIVE_SENSORS))
    {
        if (g_mission_status.finish_pattern_samples <
            MISSION_FINISH_CONFIRM_SAMPLES)
        {
            g_mission_status.finish_pattern_samples++;
        }
    }
    else
    {
        g_mission_status.finish_pattern_samples = 0U;
    }

    if (g_mission_status.finish_pattern_samples >=
        MISSION_FINISH_CONFIRM_SAMPLES)
    {
        Mission_Stop(MISSION_FINISHED);
        return;
    }

    if (g_mission_status.distance_mm >=
        MISSION_FALLBACK_STOP_DISTANCE_MM)
    {
        Mission_Stop(MISSION_FALLBACK_FINISHED);
        return;
    }

    Tracking_Update10ms();
}

uint32_t Mission_GetDisplayTimeMs(void)
{
    if (Mission_IsStoppedState(g_mission_status.state) != 0U)
    {
        return g_mission_status.final_time_ms;
    }
    return g_mission_status.elapsed_ms;
}
