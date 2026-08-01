#include "h_mission.h"

#include "ball_servo_control.h"
#include "encoder.h"
#include "h_mission_config.h"
#include "hwt101.h"
#include "lf04.h"
#include "line_tracking.h"
#include "maixcam_uart.h"
#include "speed_control.h"
#include "timebase.h"

volatile HMission_State_t g_h_mission_state;

/* Kept for the existing line_tracking module and Keil Watch compatibility. */
const Tracking_UserConfig_t g_tracking_user_config =
{
    HCFG_LINE_STRAIGHT_SPEED,
    HCFG_LINE_CORNER_SPEED,
    0,
    HCFG_LINE_SEARCH_SPEED,
    HCFG_LINE_CORRECTION,
    0,
    HCFG_LINE_SEARCH_CORRECTION,
    0U,
    0U,
    3,
    1,
    1,
    80
};

static uint16_t s_status_cycles;
static uint8_t s_middle_lost_cycles;

static int32_t AbsI32(int32_t value)
{
    return (value < 0L) ? -value : value;
}

static int16_t ClampTarget(int32_t value)
{
    if (value > SPEED_TARGET_MAX) return SPEED_TARGET_MAX;
    if (value < -SPEED_TARGET_MAX) return -SPEED_TARGET_MAX;
    return (int16_t)value;
}

static int16_t GyroDamping(void)
{
    int16_t yaw_rate;

    if (g_hwt101_data.online == 0U) return 0;
    yaw_rate = (int16_t)g_hwt101_data.gyro_z_dps;
    if ((yaw_rate >= -3) && (yaw_rate <= 3)) return 0;
    if (yaw_rate > 80) return 80;
    if (yaw_rate < -80) return -80;
    return yaw_rate;
}

static void StopDrive(void)
{
    g_h_mission_state.left_target = 0;
    g_h_mission_state.right_target = 0;
    SpeedControl_StopImmediate();
}

static void StopMission(HMission_Mode_t new_mode, uint8_t neutral_servo)
{
    StopDrive();
    g_h_mission_state.mode = new_mode;
    g_h_mission_state.armed = 0U;
    if (neutral_servo != 0U) BallServoControl_SetNeutral();
}

static uint8_t BallRequired(uint8_t task)
{
    return ((task >= 3U) && (task <= 6U)) ? 1U : 0U;
}

#if !(HCFG_BENCH_MOTOR_LOCKOUT && HCFG_BENCH_BALL_ONLY)
static int32_t AverageEncoderDistance(void)
{
    int32_t sum;

    sum = AbsI32(Encoder_GetTotal(1U));
    sum += AbsI32(Encoder_GetTotal(2U));
    sum += AbsI32(Encoder_GetTotal(3U));
    sum += AbsI32(Encoder_GetTotal(4U));
    return sum / 4L;
}
#endif

static void UpdateFinishDetector(const LF04_Data_t *sensor)
{
    uint32_t minimum_ms;

    if (sensor->active_count <= 2U)
    {
        if (g_h_mission_state.leave_cycles < 0xFFFFU)
            g_h_mission_state.leave_cycles++;
        if (g_h_mission_state.leave_cycles >= HCFG_START_LEAVE_CONFIRM_CYCLES)
            g_h_mission_state.start_zone_left = 1U;
    }
    else if (g_h_mission_state.start_zone_left == 0U)
    {
        g_h_mission_state.leave_cycles = 0U;
    }

    minimum_ms = (g_h_mission_state.selected_task == 2U) ?
        HCFG_TASK2_MIN_FINISH_MS : HCFG_TASK5_6_MIN_FINISH_MS;
    if ((g_h_mission_state.start_zone_left != 0U) &&
        (g_h_mission_state.elapsed_ms >= minimum_ms) &&
        (sensor->active_count >= 3U))
    {
        if (g_h_mission_state.finish_cycles < 0xFFFFU)
            g_h_mission_state.finish_cycles++;
        if (g_h_mission_state.finish_cycles >= HCFG_FINISH_CONFIRM_CYCLES)
            g_h_mission_state.finish_detected = 1U;
    }
    else
    {
        g_h_mission_state.finish_cycles = 0U;
    }
}

static void UpdateLineDrive(void)
{
    LF04_Data_t sensor = LF04_Read();
    uint8_t middle_black = (uint8_t)(sensor.black_bits & 0x06U);
    int16_t base_speed;
    int16_t correction;
    int16_t gyro;
    int16_t total;

    g_h_mission_state.sensor_black_bits = sensor.black_bits;
    g_h_mission_state.sensor_active_count = sensor.active_count;
    if (g_h_mission_state.selected_task != 4U)
        UpdateFinishDetector(&sensor);
    if ((g_h_mission_state.selected_task != 4U) &&
        (g_h_mission_state.finish_detected != 0U))
    {
        StopMission(H_MISSION_COMPLETE, 0U);
        return;
    }

    /* Steering uses D2/D3 only. Never keep searching forward if both are lost. */
    if (middle_black == 0U)
    {
        if (s_middle_lost_cycles < HCFG_LINE_LOST_STOP_CYCLES)
            s_middle_lost_cycles++;
        g_h_mission_state.line_correction = 0;
        g_h_mission_state.gyro_correction = 0;
        g_h_mission_state.left_target = 0;
        g_h_mission_state.right_target = 0;
        SpeedControl_SetSideTargets(0, 0);
        if (s_middle_lost_cycles >= HCFG_LINE_LOST_STOP_CYCLES)
            StopMission(H_MISSION_FAULT_LINE, 1U);
        return;
    }
    s_middle_lost_cycles = 0U;

    if (middle_black == 0x06U)
    {
        base_speed = HCFG_LINE_STRAIGHT_SPEED;
        correction = 0;
    }
    else if (middle_black == 0x04U)
    {
        base_speed = HCFG_LINE_CORNER_SPEED;
        correction = HCFG_LINE_CORRECTION;
    }
    else if (middle_black == 0x02U)
    {
        base_speed = HCFG_LINE_CORNER_SPEED;
        correction = -HCFG_LINE_CORRECTION;
    }
    else return; /* middle_black==0 is handled by the fail-safe above. */

    gyro = GyroDamping();
    total = ClampTarget((int32_t)correction - gyro);
    g_h_mission_state.line_correction = correction;
    g_h_mission_state.gyro_correction = gyro;
    g_h_mission_state.left_target = ClampTarget((int32_t)base_speed - total);
    g_h_mission_state.right_target = ClampTarget((int32_t)base_speed + total);
    SpeedControl_SetSideTargets(g_h_mission_state.left_target,
                                g_h_mission_state.right_target);
}

static void UpdateTask3(void)
{
    int32_t target = (g_h_mission_state.task3_phase == 0U) ?
        HCFG_TASK3_POSITIVE_TARGET_CENTI_CM :
        HCFG_TASK3_NEGATIVE_TARGET_CENTI_CM;

    BallServoControl_SetAutomaticTarget(target);
    if ((g_ball_servo_state.vision_ready != 0U) &&
        (g_ball_servo_state.vision_validity == 1U) &&
        (AbsI32(g_ball_servo_state.position_centi_cm - target) <=
            HCFG_BALL_SETTLE_ERROR_CENTI_CM) &&
        (AbsI32(g_ball_servo_state.velocity_centi_cm_s) <=
            HCFG_BALL_SETTLE_SPEED_CENTI_CM_S))
    {
        if (g_h_mission_state.settle_cycles < 0xFFFFU)
            g_h_mission_state.settle_cycles++;
    }
    else
    {
        g_h_mission_state.settle_cycles = 0U;
    }

    if (g_h_mission_state.settle_cycles >= HCFG_BALL_SETTLE_CONFIRM_CYCLES)
    {
        g_h_mission_state.settle_cycles = 0U;
        if (g_h_mission_state.task3_phase == 0U)
        {
            g_h_mission_state.task3_phase = 1U;
            BallServoControl_SetAutomaticTarget(
                HCFG_TASK3_NEGATIVE_TARGET_CENTI_CM);
        }
        else
        {
            StopMission(H_MISSION_COMPLETE, 0U);
        }
    }
}

#if HCFG_BENCH_MOTOR_LOCKOUT && HCFG_BENCH_BALL_ONLY
/*
 * Stationary bench validation for the ball-control portion of tasks 4~6.
 * This path is compiled out of the competition firmware and never represents
 * completion of the corresponding line-following/lap requirement.
 */
static void UpdateBenchBallOnly(int32_t target_centi_cm)
{
    StopDrive();
    BallServoControl_SetAutomaticTarget(target_centi_cm);
    if ((g_ball_servo_state.vision_ready != 0U) &&
        (g_ball_servo_state.vision_validity == 1U) &&
        (AbsI32(g_ball_servo_state.position_centi_cm - target_centi_cm) <=
            HCFG_BALL_SETTLE_ERROR_CENTI_CM) &&
        (AbsI32(g_ball_servo_state.velocity_centi_cm_s) <=
            HCFG_BALL_SETTLE_SPEED_CENTI_CM_S))
    {
        if (g_h_mission_state.settle_cycles < 0xFFFFU)
            g_h_mission_state.settle_cycles++;
    }
    else
    {
        g_h_mission_state.settle_cycles = 0U;
    }
    if (g_h_mission_state.settle_cycles >= HCFG_BALL_SETTLE_CONFIRM_CYCLES)
        StopMission(H_MISSION_COMPLETE, 0U);
}
#endif

void HMission_Init(void)
{
    g_h_mission_state.selected_task = 2U;
    g_h_mission_state.mode = H_MISSION_READY;
    g_h_mission_state.armed = 0U;
    g_h_mission_state.task3_phase = 0U;
    g_h_mission_state.start_zone_left = 0U;
    g_h_mission_state.finish_detected = 0U;
    g_h_mission_state.sensor_black_bits = 0U;
    g_h_mission_state.sensor_active_count = 0U;
    g_h_mission_state.line_correction = 0;
    g_h_mission_state.gyro_correction = 0;
    g_h_mission_state.left_target = 0;
    g_h_mission_state.right_target = 0;
    g_h_mission_state.task6_target_centi_cm = 0L;
    g_h_mission_state.start_ms = 0UL;
    g_h_mission_state.elapsed_ms = 0UL;
    g_h_mission_state.settle_cycles = 0U;
    g_h_mission_state.leave_cycles = 0U;
    g_h_mission_state.finish_cycles = 0U;
    s_status_cycles = 0U;
    s_middle_lost_cycles = 0U;
    StopDrive();
    BallServoControl_SetNeutral();
}

void HMission_ProcessCommands(void)
{
    MaixCam_Command_t command;
    uint8_t task;
    int32_t value;

    do
    {
        command = MaixCam_UART_TakeCommand(&task, &value);
        switch (command)
        {
        case MAIXCAM_CMD_TASK:
            if (g_h_mission_state.mode != H_MISSION_RUNNING)
            {
                g_h_mission_state.selected_task = task;
                g_h_mission_state.mode = H_MISSION_READY;
                g_h_mission_state.armed = 0U;
                StopDrive();
                BallServoControl_SetNeutral();
            }
            break;
        case MAIXCAM_CMD_RUN:
            if (g_h_mission_state.mode != H_MISSION_RUNNING)
            {
                g_h_mission_state.selected_task = task;
                g_h_mission_state.mode = H_MISSION_ARMED;
                g_h_mission_state.armed = 1U;
#if HCFG_BENCH_MOTOR_LOCKOUT && HCFG_BENCH_UART_AUTO_START
                /* No physical PE4 press is needed while the drive is hard-locked. */
                HMission_PhysicalStart();
#endif
            }
            break;
        case MAIXCAM_CMD_STOP:
            StopMission(H_MISSION_STOPPED, 1U);
            break;
        case MAIXCAM_CMD_TARGET:
            if (value < -1150L) value = -1150L;
            if (value > 1150L) value = 1150L;
            g_h_mission_state.task6_target_centi_cm = value;
            if ((g_h_mission_state.selected_task == 6U) &&
                (g_h_mission_state.mode == H_MISSION_RUNNING))
                BallServoControl_SetAutomaticTarget(value);
            break;
        case MAIXCAM_CMD_SERVO_US:
            if (g_h_mission_state.mode != H_MISSION_RUNNING)
                BallServoControl_SetManualPulse(value);
            break;
        case MAIXCAM_CMD_SERVO_ANGLE:
            if (g_h_mission_state.mode != H_MISSION_RUNNING)
                BallServoControl_SetManualAngle(value);
            break;
        default:
            break;
        }
    } while (command != MAIXCAM_CMD_NONE);
}

void HMission_PhysicalStart(void)
{
    uint8_t task = g_h_mission_state.selected_task;

    if ((task < 1U) || (task > 6U)) task = 2U;
    SpeedControl_ClearFaults();
    Encoder_ResetTotals();
    g_h_mission_state.mode = H_MISSION_RUNNING;
    g_h_mission_state.armed = 0U;
    g_h_mission_state.task3_phase = 0U;
    g_h_mission_state.start_zone_left = 0U;
    g_h_mission_state.finish_detected = 0U;
    g_h_mission_state.start_ms = Timebase_Millis();
    g_h_mission_state.elapsed_ms = 0UL;
    g_h_mission_state.settle_cycles = 0U;
    g_h_mission_state.leave_cycles = 0U;
    g_h_mission_state.finish_cycles = 0U;
    s_middle_lost_cycles = 0U;

    if ((task == 1U) || (task == 2U)) BallServoControl_SetNeutral();
    else if (task == 3U)
        BallServoControl_SetAutomaticTarget(HCFG_TASK3_POSITIVE_TARGET_CENTI_CM);
    else if ((task == 4U) || (task == 5U))
        BallServoControl_SetAutomaticTarget(0L);
    else BallServoControl_SetAutomaticTarget(
        g_h_mission_state.task6_target_centi_cm);

    if (task == 1U) StopMission(H_MISSION_COMPLETE, 1U);
}

void HMission_Update10ms(void)
{
    uint8_t task = g_h_mission_state.selected_task;

    if (g_h_mission_state.mode == H_MISSION_RUNNING)
    {
        g_h_mission_state.elapsed_ms =
            (uint32_t)(Timebase_Millis() - g_h_mission_state.start_ms);

        if (g_speed_fault_mask != 0U)
        {
            StopMission(H_MISSION_FAULT_MOTOR, 1U);
        }
        else if ((BallRequired(task) != 0U) &&
                 (g_h_mission_state.elapsed_ms > HCFG_VISION_ABORT_MS) &&
                 (g_ball_servo_state.vision_age_ms > HCFG_VISION_ABORT_MS))
        {
            StopMission(H_MISSION_FAULT_VISION, 1U);
        }
        else if (task == 3U)
        {
            StopDrive();
            UpdateTask3();
            if ((g_h_mission_state.mode == H_MISSION_RUNNING) &&
                (g_h_mission_state.elapsed_ms >= HCFG_TASK3_TIME_LIMIT_MS))
                StopMission(H_MISSION_FAULT_TIMEOUT, 1U);
        }
        else if (task == 2U)
        {
            UpdateLineDrive();
            if ((g_h_mission_state.mode == H_MISSION_RUNNING) &&
                (g_h_mission_state.elapsed_ms >= 20000UL))
                StopMission(H_MISSION_FAULT_TIMEOUT, 1U);
        }
#if HCFG_BENCH_MOTOR_LOCKOUT && HCFG_BENCH_BALL_ONLY
        else if ((task >= 4U) && (task <= 6U))
        {
            int32_t target = (task == 6U) ?
                g_h_mission_state.task6_target_centi_cm : 0L;
            uint32_t limit_ms = (task == 4U) ? 8000UL : 30000UL;

            UpdateBenchBallOnly(target);
            if ((g_h_mission_state.mode == H_MISSION_RUNNING) &&
                (g_h_mission_state.elapsed_ms >= limit_ms))
                StopMission(H_MISSION_FAULT_TIMEOUT, 1U);
        }
#else
        else if ((task == 5U) || (task == 6U))
        {
            UpdateLineDrive();
            if ((g_h_mission_state.mode == H_MISSION_RUNNING) &&
                (g_h_mission_state.elapsed_ms >= 30000UL))
                StopMission(H_MISSION_FAULT_TIMEOUT, 1U);
        }
        else if (task == 4U)
        {
            if (((HCFG_TASK4_AB_ENCODER_COUNTS > 0L) &&
                 (AverageEncoderDistance() >= HCFG_TASK4_AB_ENCODER_COUNTS)) ||
                ((HCFG_TASK4_AB_ENCODER_COUNTS <= 0L) &&
                 (g_h_mission_state.elapsed_ms >= HCFG_TASK4_AB_FALLBACK_MS)))
            {
                StopMission(H_MISSION_COMPLETE, 0U);
            }
            else
            {
                UpdateLineDrive();
            }
            if ((g_h_mission_state.mode == H_MISSION_RUNNING) &&
                (g_h_mission_state.elapsed_ms >= 8000UL))
                StopMission(H_MISSION_FAULT_TIMEOUT, 1U);
        }
#endif
    }
    else
    {
        StopDrive();
    }

    s_status_cycles++;
    if (s_status_cycles >= 20U)
    {
        s_status_cycles = 0U;
        MaixCam_UART_SendMissionStatus(
            g_h_mission_state.selected_task,
            (uint8_t)g_h_mission_state.mode,
            g_h_mission_state.elapsed_ms,
            g_ball_servo_state.vision_ready,
            g_ball_servo_state.position_centi_cm);
    }
}

uint8_t HMission_IsRunning(void)
{
    return (g_h_mission_state.mode == H_MISSION_RUNNING) ? 1U : 0U;
}
