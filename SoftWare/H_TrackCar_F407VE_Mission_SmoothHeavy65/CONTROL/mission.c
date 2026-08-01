#include "mission.h"

#include "mission_config.h"
#include "start_button.h"
#include "timebase.h"
#include "line_tracking.h"
#include "speed_control.h"
#include "odometry.h"
#include "lf04.h"
#include "maixcam_uart.h"
#include "ball_control.h"

volatile MissionStatus_t g_mission_status;

static uint8_t Mission_IsStoppedState(MissionState_t state)
{
    return ((state == MISSION_WAIT_START) ||
            (state == MISSION_FINISHED) ||
            (state == MISSION_FALLBACK_FINISHED) ||
            (state == MISSION_ABORTED) ||
            (state == MISSION_FAULT_ENCODER) ||
            (state == MISSION_FAULT_VISION) ||
            (state == MISSION_FAULT_TIMEOUT)) ? 1U : 0U;
}

static uint8_t Mission_TaskNeedsVision(uint8_t task)
{
    return ((task >= 3U) && (task <= 6U)) ? 1U : 0U;
}

static void Mission_Stop(MissionState_t final_state)
{
    Tracking_Stop();
    BallControl_Enable(0U);
    Timebase_Stop();
    g_mission_status.elapsed_ms = Timebase_GetMilliseconds();
    g_mission_status.final_time_ms = g_mission_status.elapsed_ms;
    g_mission_status.state = final_state;
}

static void Mission_ResetRunData(void)
{
    g_mission_status.elapsed_ms = 0UL;
    g_mission_status.final_time_ms = 0UL;
    g_mission_status.distance_mm = 0.0f;
    g_mission_status.finish_armed = 0U;
    g_mission_status.finish_pattern_samples = 0U;
    g_mission_status.lf04_black_bits = 0U;
    g_mission_status.lf04_active_count = 0U;
    g_mission_status.speed_fault_mask = 0U;
    g_mission_status.ball_phase = 0U;
}

static void Mission_Start(void)
{
    uint8_t task = g_mission_status.selected_task;

    Odometry_Reset();
    SpeedControl_ClearFaults();
    Tracking_Init();
    Tracking_Stop();
    BallControl_Enable(0U);
    Mission_ResetRunData();

    if ((task == 2U) || (task == 4U) || (task == 5U) || (task == 6U))
    {
        Tracking_SetSpeedPercent(100U);
        Tracking_Enable(1U);
    }
    if (task == 3U)
    {
        BallControl_SetTargetCentiCm(MISSION_BALL_FIRST_TARGET_CENTI_CM);
        BallControl_Enable(1U);
        g_mission_status.ball_phase = 1U;
    }
    else if ((task == 4U) || (task == 5U))
    {
        BallControl_SetTargetCentiCm(0);
        BallControl_Enable(1U);
    }
    else if (task == 6U)
    {
        BallControl_SetTargetCentiCm(
            g_maixcam_state.target_position_centi_cm);
        BallControl_Enable(1U);
    }

    g_mission_status.state = MISSION_RUNNING;
    Timebase_Start();
}

static void Mission_HandleRemoteCommand(void)
{
    uint8_t task;
    MaixCam_Command_t command = MaixCam_UART_TakeCommand(&task);

    /* TASK and TARGET can arrive in the same 10 ms period.  selected_task is
       state, not an edge-triggered command, so always synchronize it while
       stopped even if TARGET is the last queued command. */
    if ((Mission_IsStoppedState(g_mission_status.state) != 0U) &&
        (g_maixcam_state.selected_task >= 1U) &&
        (g_maixcam_state.selected_task <= 6U))
    {
        g_mission_status.selected_task = g_maixcam_state.selected_task;
    }

    if (command == MAIXCAM_CMD_STOP)
    {
        if (Mission_IsStoppedState(g_mission_status.state) == 0U)
            Mission_Stop(MISSION_ABORTED);
        return;
    }
    if ((command == MAIXCAM_CMD_TASK) || (command == MAIXCAM_CMD_RUN))
    {
        /* RUN arms the selected item; the rules still require PE4 to start. */
        if (Mission_IsStoppedState(g_mission_status.state) != 0U)
            g_mission_status.selected_task = task;
        return;
    }
    if ((command == MAIXCAM_CMD_TARGET) &&
        (g_mission_status.selected_task == 6U) &&
        (Mission_IsStoppedState(g_mission_status.state) == 0U))
    {
        BallControl_SetTargetCentiCm(
            g_maixcam_state.target_position_centi_cm);
    }
}

void Mission_Init(void)
{
    g_mission_status.state = MISSION_WAIT_START;
    g_mission_status.selected_task = 1U;
    Mission_ResetRunData();
    Timebase_Stop();
    Tracking_Stop();
    BallControl_Enable(0U);
}

static void Mission_UpdateBallTransfer(void)
{
    if (BallControl_VisionReady(Timebase_GetSystemMilliseconds()) == 0U)
    {
        Mission_Stop(MISSION_FAULT_VISION);
        return;
    }
    if (g_mission_status.elapsed_ms >= MISSION_BALL_TRANSFER_TIMEOUT_MS)
    {
        Mission_Stop(MISSION_FAULT_TIMEOUT);
        return;
    }

    if ((g_mission_status.ball_phase == 1U) &&
        (g_ball_control_state.position_centi_cm >=
         MISSION_BALL_TURN_POSITION_CENTI_CM))
    {
        BallControl_SetTargetCentiCm(MISSION_BALL_SECOND_TARGET_CENTI_CM);
        g_mission_status.ball_phase = 2U;
    }
    else if ((g_mission_status.ball_phase == 2U) &&
             (BallControl_IsSettled(
                 MISSION_BALL_FINAL_TOLERANCE_CENTI_CM,
                 MISSION_BALL_FINAL_SETTLE_SAMPLES) != 0U))
    {
        Mission_Stop(MISSION_FINISHED);
    }
}

static void Mission_UpdateTrackTask(void)
{
    LF04_Data_t sensor;
    float arm_distance;
    float decel_distance;
    float fallback_distance;
    uint32_t safety_timeout;

    if (g_mission_status.selected_task == 4U)
    {
        arm_distance = MISSION_B_FINISH_ARM_DISTANCE_MM;
        decel_distance = MISSION_B_DECEL_START_DISTANCE_MM;
        fallback_distance = MISSION_B_FALLBACK_STOP_DISTANCE_MM;
        safety_timeout = MISSION_B_SAFETY_TIMEOUT_MS;
    }
    else
    {
        arm_distance = MISSION_FINISH_ARM_DISTANCE_MM;
        decel_distance = MISSION_DECEL_START_DISTANCE_MM;
        fallback_distance = MISSION_FALLBACK_STOP_DISTANCE_MM;
        safety_timeout = MISSION_SAFETY_TIMEOUT_MS;
    }

    if ((Mission_TaskNeedsVision(g_mission_status.selected_task) != 0U) &&
        (BallControl_VisionReady(Timebase_GetSystemMilliseconds()) == 0U))
    {
        Mission_Stop(MISSION_FAULT_VISION);
        return;
    }
    if (g_speed_fault_mask != 0U)
    {
        Mission_Stop(MISSION_FAULT_ENCODER);
        return;
    }
    if (g_mission_status.elapsed_ms >= safety_timeout)
    {
        Mission_Stop(MISSION_FAULT_TIMEOUT);
        return;
    }
    if ((g_mission_status.finish_armed == 0U) &&
        (g_mission_status.distance_mm >= arm_distance))
        g_mission_status.finish_armed = 1U;

    if ((g_mission_status.state == MISSION_RUNNING) &&
        (g_mission_status.distance_mm >= decel_distance))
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
            g_mission_status.finish_pattern_samples++;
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
    if (g_mission_status.distance_mm >= fallback_distance)
    {
        Mission_Stop(MISSION_FALLBACK_FINISHED);
        return;
    }
    Tracking_Update10ms();
}

void Mission_Update10ms(void)
{
    Mission_HandleRemoteCommand();

    if (Mission_IsStoppedState(g_mission_status.state) != 0U)
    {
        Tracking_Stop();
        if (StartButton_ConsumePress() != 0U)
        {
            if ((Mission_TaskNeedsVision(g_mission_status.selected_task) != 0U) &&
                (BallControl_VisionReady(Timebase_GetSystemMilliseconds()) == 0U))
            {
                g_mission_status.final_time_ms = 0UL;
                g_mission_status.state = MISSION_FAULT_VISION;
            }
            else
            {
                Mission_Start();
            }
        }
        return;
    }

    g_mission_status.elapsed_ms = Timebase_GetMilliseconds();
    g_mission_status.distance_mm = g_vehicle_odometry.center_distance_mm;
    g_mission_status.speed_fault_mask = g_speed_fault_mask;

    if (g_mission_status.selected_task == 3U)
    {
        Mission_UpdateBallTransfer();
        return;
    }
    if (g_mission_status.selected_task == 1U)
    {
        if (g_mission_status.elapsed_ms >= 60000UL)
            Mission_Stop(MISSION_FINISHED);
        return;
    }
    Mission_UpdateTrackTask();
}

uint32_t Mission_GetDisplayTimeMs(void)
{
    if (Mission_IsStoppedState(g_mission_status.state) != 0U)
        return g_mission_status.final_time_ms;
    return g_mission_status.elapsed_ms;
}
