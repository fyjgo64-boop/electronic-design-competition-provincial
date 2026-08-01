#include "ball_servo_control.h"

#include "maixcam_uart.h"
#include "servo_hps0618sg.h"
#include "timebase.h"

#define BALL_SERVO_UPDATE_MS                    10UL
#define BALL_VISION_TIMEOUT_MS                 250UL
#define BALL_TARGET_LIMIT_CENTI_CM              1150

/* PD output is expressed directly in PWM microseconds. */
#define BALL_POSITION_KP_NUM                      58
#define BALL_POSITION_KP_DEN                     100
#define BALL_VELOCITY_KD_NUM                       4
#define BALL_VELOCITY_KD_DEN                     100
#define BALL_PREDICTED_AUTHORITY_PERCENT          65

/* Mechanical limits for the installed linkage, narrower than servo ratings. */
#define BALL_SERVO_SAFE_MIN_US                  1080U
#define BALL_SERVO_NEUTRAL_US                   1500U
#define BALL_SERVO_SAFE_MAX_US                  1920U
#define BALL_SERVO_CONTROL_LIMIT_US              400
#define BALL_SERVO_SLEW_US_PER_10MS               30U

/* Change to -1 only if the installed mechanism moves the ball away from target. */
#define BALL_SERVO_DIRECTION                       1

volatile BallServo_State_t g_ball_servo_state;

static uint32_t s_last_update_ms;

static int32_t ClampI32(int32_t value, int32_t low, int32_t high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static uint16_t ClampPulse(int32_t pulse_us)
{
    if (pulse_us < (int32_t)BALL_SERVO_SAFE_MIN_US)
        return BALL_SERVO_SAFE_MIN_US;
    if (pulse_us > (int32_t)BALL_SERVO_SAFE_MAX_US)
        return BALL_SERVO_SAFE_MAX_US;
    return (uint16_t)pulse_us;
}

static uint16_t AngleToSafePulse(int32_t angle_deg)
{
    int32_t pulse;

    angle_deg = ClampI32(angle_deg, 0, 180);
    pulse = (int32_t)SERVO_HPS0618SG_MIN_US;
    pulse += (angle_deg *
              (int32_t)(SERVO_HPS0618SG_MAX_US - SERVO_HPS0618SG_MIN_US)) /
             180;
    return ClampPulse(pulse);
}

static void StopAtNeutral(void)
{
    g_ball_servo_state.mode = BALL_SERVO_STOPPED;
    g_ball_servo_state.control_offset_us = 0;
    g_ball_servo_state.requested_pulse_us = BALL_SERVO_NEUTRAL_US;
    g_ball_servo_state.output_pulse_us = BALL_SERVO_NEUTRAL_US;
    Servo_HPS0618SG_SetPulseUs(BALL_SERVO_NEUTRAL_US);
}

static void ApplySlewLimitedPulse(uint16_t requested)
{
    uint16_t current = g_ball_servo_state.output_pulse_us;

    requested = ClampPulse(requested);
    if (requested > current)
    {
        if ((uint16_t)(requested - current) > BALL_SERVO_SLEW_US_PER_10MS)
            current = (uint16_t)(current + BALL_SERVO_SLEW_US_PER_10MS);
        else
            current = requested;
    }
    else if (current > requested)
    {
        if ((uint16_t)(current - requested) > BALL_SERVO_SLEW_US_PER_10MS)
            current = (uint16_t)(current - BALL_SERVO_SLEW_US_PER_10MS);
        else
            current = requested;
    }
    g_ball_servo_state.requested_pulse_us = requested;
    g_ball_servo_state.output_pulse_us = current;
    Servo_HPS0618SG_SetPulseUs(current);
}

static void HandleCommands(void)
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
            g_ball_servo_state.selected_task = task;
            StopAtNeutral();
            break;

        case MAIXCAM_CMD_RUN:
            g_ball_servo_state.selected_task = task;
            g_ball_servo_state.mode = BALL_SERVO_AUTOMATIC;
            break;

        case MAIXCAM_CMD_STOP:
            StopAtNeutral();
            break;

        case MAIXCAM_CMD_TARGET:
            g_ball_servo_state.target_centi_cm =
                ClampI32(value, -BALL_TARGET_LIMIT_CENTI_CM,
                          BALL_TARGET_LIMIT_CENTI_CM);
            break;

        case MAIXCAM_CMD_SERVO_US:
            g_ball_servo_state.mode = BALL_SERVO_MANUAL;
            g_ball_servo_state.requested_pulse_us = ClampPulse(value);
            break;

        case MAIXCAM_CMD_SERVO_ANGLE:
            g_ball_servo_state.mode = BALL_SERVO_MANUAL;
            g_ball_servo_state.requested_pulse_us = AngleToSafePulse(value);
            break;

        default:
            break;
        }
    } while (command != MAIXCAM_CMD_NONE);
}

static void UpdateAutomatic(uint32_t now_ms)
{
    int32_t control;
    int32_t requested;

    g_ball_servo_state.vision_age_ms =
        (uint32_t)(now_ms - g_maixcam_state.last_ball_rx_local_ms);
    g_ball_servo_state.vision_ready =
        MaixCam_UART_BallFresh(now_ms, BALL_VISION_TIMEOUT_MS);
    g_ball_servo_state.vision_validity = g_maixcam_state.ball_validity;
    g_ball_servo_state.position_centi_cm =
        g_maixcam_state.ball_position_centi_cm;
    g_ball_servo_state.velocity_centi_cm_s =
        g_maixcam_state.ball_velocity_centi_cm_s;

    if (g_ball_servo_state.vision_ready == 0U)
    {
        g_ball_servo_state.error_centi_cm = 0;
        g_ball_servo_state.control_offset_us = 0;
        ApplySlewLimitedPulse(BALL_SERVO_NEUTRAL_US);
        return;
    }

    g_ball_servo_state.error_centi_cm =
        g_ball_servo_state.target_centi_cm -
        g_ball_servo_state.position_centi_cm;

    control =
        (BALL_POSITION_KP_NUM * g_ball_servo_state.error_centi_cm) /
        BALL_POSITION_KP_DEN;
    control -=
        (BALL_VELOCITY_KD_NUM * g_ball_servo_state.velocity_centi_cm_s) /
        BALL_VELOCITY_KD_DEN;

    if (g_ball_servo_state.vision_validity == 2U)
        control = (control * BALL_PREDICTED_AUTHORITY_PERCENT) / 100;

    control = ClampI32(control, -BALL_SERVO_CONTROL_LIMIT_US,
                       BALL_SERVO_CONTROL_LIMIT_US);
    control *= BALL_SERVO_DIRECTION;
    g_ball_servo_state.control_offset_us = (int16_t)control;
    requested = (int32_t)BALL_SERVO_NEUTRAL_US + control;
    ApplySlewLimitedPulse(ClampPulse(requested));
}

void BallServoControl_Init(void)
{
    g_ball_servo_state.mode = BALL_SERVO_STOPPED;
    g_ball_servo_state.selected_task = 1U;
    g_ball_servo_state.vision_ready = 0U;
    g_ball_servo_state.vision_validity = 0U;
    g_ball_servo_state.target_centi_cm = 0;
    g_ball_servo_state.position_centi_cm = 0;
    g_ball_servo_state.velocity_centi_cm_s = 0;
    g_ball_servo_state.error_centi_cm = 0;
    g_ball_servo_state.control_offset_us = 0;
    g_ball_servo_state.requested_pulse_us = BALL_SERVO_NEUTRAL_US;
    g_ball_servo_state.output_pulse_us = BALL_SERVO_NEUTRAL_US;
    g_ball_servo_state.vision_age_ms = 0xFFFFFFFFUL;
    s_last_update_ms = Timebase_Millis();
    Servo_HPS0618SG_SetPulseUs(BALL_SERVO_NEUTRAL_US);
}

void BallServoControl_Process(void)
{
    uint32_t now_ms;

    HandleCommands();
    now_ms = Timebase_Millis();
    if ((uint32_t)(now_ms - s_last_update_ms) < BALL_SERVO_UPDATE_MS) return;
    s_last_update_ms = now_ms;

    if (g_ball_servo_state.mode == BALL_SERVO_AUTOMATIC)
    {
        UpdateAutomatic(now_ms);
    }
    else if (g_ball_servo_state.mode == BALL_SERVO_MANUAL)
    {
        ApplySlewLimitedPulse(g_ball_servo_state.requested_pulse_us);
    }
}
