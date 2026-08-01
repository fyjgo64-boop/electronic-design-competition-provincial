#include "ball_servo_control.h"

#include "h_mission_config.h"
#include "maixcam_uart.h"
#include "servo_hps0618sg.h"
#include "timebase.h"

#define BALL_TARGET_LIMIT_CENTI_CM              1150L

volatile BallServo_State_t g_ball_servo_state;
static uint8_t s_breakaway_cycles;

static int32_t ClampI32(int32_t value, int32_t low, int32_t high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static uint16_t ClampPulse(int32_t pulse_us)
{
    if (pulse_us < (int32_t)HCFG_SERVO_SAFE_MIN_US)
        return HCFG_SERVO_SAFE_MIN_US;
    if (pulse_us > (int32_t)HCFG_SERVO_SAFE_MAX_US)
        return HCFG_SERVO_SAFE_MAX_US;
    return (uint16_t)pulse_us;
}

static uint16_t AngleToSafePulse(int32_t angle_deg)
{
    int32_t pulse;

    angle_deg = ClampI32(angle_deg, 0L, 180L);
    pulse = (int32_t)SERVO_HPS0618SG_MIN_US +
        (angle_deg *
         (int32_t)(SERVO_HPS0618SG_MAX_US - SERVO_HPS0618SG_MIN_US)) / 180L;
    return ClampPulse(pulse);
}

static void ApplySlewLimitedPulse(uint16_t requested)
{
    uint16_t current = g_ball_servo_state.output_pulse_us;

    requested = ClampPulse(requested);
    if (requested > current)
    {
        if ((uint16_t)(requested - current) > HCFG_SERVO_RISE_SLEW_US_PER_10MS)
            current = (uint16_t)(current + HCFG_SERVO_RISE_SLEW_US_PER_10MS);
        else current = requested;
    }
    else if (current > requested)
    {
        if ((uint16_t)(current - requested) > HCFG_SERVO_FALL_SLEW_US_PER_10MS)
            current = (uint16_t)(current - HCFG_SERVO_FALL_SLEW_US_PER_10MS);
        else current = requested;
    }
    g_ball_servo_state.requested_pulse_us = requested;
    g_ball_servo_state.output_pulse_us = current;
    Servo_HPS0618SG_SetPulseUs(current);
}

void BallServoControl_SetNeutral(void)
{
    g_ball_servo_state.mode = BALL_SERVO_STOPPED;
    s_breakaway_cycles = 0U;
    g_ball_servo_state.control_offset_us = 0;
    g_ball_servo_state.requested_pulse_us = HCFG_SERVO_NEUTRAL_US;
}

void BallServoControl_SetAutomaticTarget(int32_t target_centi_cm)
{
    int32_t target = ClampI32(target_centi_cm, -BALL_TARGET_LIMIT_CENTI_CM,
                              BALL_TARGET_LIMIT_CENTI_CM);

    if ((g_ball_servo_state.mode != BALL_SERVO_AUTOMATIC) ||
        (target != g_ball_servo_state.target_centi_cm))
    {
        int32_t error = target - g_ball_servo_state.position_centi_cm;
        int32_t direction = ((error >= 0L) ? 1L : -1L) * HCFG_SERVO_DIRECTION;
        s_breakaway_cycles = (direction < 0L) ?
            HCFG_SERVO_BREAKAWAY_DOWN_CYCLES :
            HCFG_SERVO_BREAKAWAY_UP_CYCLES;
    }
    g_ball_servo_state.target_centi_cm = target;
    g_ball_servo_state.mode = BALL_SERVO_AUTOMATIC;
}

void BallServoControl_SetManualPulse(int32_t pulse_us)
{
    s_breakaway_cycles = 0U;
    g_ball_servo_state.requested_pulse_us = ClampPulse(pulse_us);
    g_ball_servo_state.mode = BALL_SERVO_MANUAL;
}

void BallServoControl_SetManualAngle(int32_t angle_deg)
{
    BallServoControl_SetManualPulse(AngleToSafePulse(angle_deg));
}

void BallServoControl_Init(void)
{
    g_ball_servo_state.mode = BALL_SERVO_STOPPED;
    g_ball_servo_state.vision_ready = 0U;
    g_ball_servo_state.vision_validity = 0U;
    g_ball_servo_state.target_centi_cm = 0L;
    g_ball_servo_state.position_centi_cm = 0L;
    g_ball_servo_state.velocity_centi_cm_s = 0L;
    g_ball_servo_state.error_centi_cm = 0L;
    g_ball_servo_state.control_offset_us = 0;
    g_ball_servo_state.requested_pulse_us = HCFG_SERVO_NEUTRAL_US;
    g_ball_servo_state.output_pulse_us = HCFG_SERVO_NEUTRAL_US;
    g_ball_servo_state.vision_age_ms = 0xFFFFFFFFUL;
    s_breakaway_cycles = 0U;
    Servo_HPS0618SG_SetPulseUs(HCFG_SERVO_NEUTRAL_US);
}

void BallServoControl_Update10ms(void)
{
    uint32_t now_ms = Timebase_Millis();
    int32_t control;
    int32_t requested;

    g_ball_servo_state.vision_age_ms =
        (uint32_t)(now_ms - g_maixcam_state.last_ball_rx_local_ms);
    g_ball_servo_state.vision_ready =
        MaixCam_UART_BallFresh(now_ms, HCFG_VISION_FRESH_MS);
    g_ball_servo_state.vision_validity = g_maixcam_state.ball_validity;
    g_ball_servo_state.position_centi_cm = g_maixcam_state.ball_position_centi_cm;
    g_ball_servo_state.velocity_centi_cm_s =
        g_maixcam_state.ball_velocity_centi_cm_s;

    if (g_ball_servo_state.mode == BALL_SERVO_STOPPED)
    {
        ApplySlewLimitedPulse(HCFG_SERVO_NEUTRAL_US);
        return;
    }
    if (g_ball_servo_state.mode == BALL_SERVO_MANUAL)
    {
        ApplySlewLimitedPulse(g_ball_servo_state.requested_pulse_us);
        return;
    }
    if (g_ball_servo_state.vision_ready == 0U)
    {
        g_ball_servo_state.error_centi_cm = 0L;
        g_ball_servo_state.control_offset_us = 0;
        ApplySlewLimitedPulse(HCFG_SERVO_NEUTRAL_US);
        return;
    }

    g_ball_servo_state.error_centi_cm =
        g_ball_servo_state.target_centi_cm - g_ball_servo_state.position_centi_cm;
    control =
        (HCFG_BALL_KP_NUM * g_ball_servo_state.error_centi_cm) /
        HCFG_BALL_KP_DEN;
    control -=
        (HCFG_BALL_KD_NUM * g_ball_servo_state.velocity_centi_cm_s) /
        HCFG_BALL_KD_DEN;
    if (g_ball_servo_state.vision_validity == 2U)
        control = (control * HCFG_PREDICTED_AUTHORITY_PERCENT) / 100L;
    control = ClampI32(control, -HCFG_SERVO_CONTROL_LIMIT_US,
                       HCFG_SERVO_CONTROL_LIMIT_US);
    control *= HCFG_SERVO_DIRECTION;

    if ((s_breakaway_cycles != 0U) &&
        ((g_ball_servo_state.error_centi_cm >=
          HCFG_SERVO_BREAKAWAY_MIN_ERROR_CENTI_CM) ||
         (g_ball_servo_state.error_centi_cm <=
          -HCFG_SERVO_BREAKAWAY_MIN_ERROR_CENTI_CM)))
    {
        control = ((g_ball_servo_state.error_centi_cm >= 0L) ?
                   HCFG_SERVO_CONTROL_LIMIT_US :
                   -HCFG_SERVO_CONTROL_LIMIT_US) * HCFG_SERVO_DIRECTION;
        s_breakaway_cycles--;
    }
    else
    {
        s_breakaway_cycles = 0U;
    }
    g_ball_servo_state.control_offset_us = (int16_t)control;
    requested = (int32_t)HCFG_SERVO_NEUTRAL_US + control;
    ApplySlewLimitedPulse(ClampPulse(requested));
}
