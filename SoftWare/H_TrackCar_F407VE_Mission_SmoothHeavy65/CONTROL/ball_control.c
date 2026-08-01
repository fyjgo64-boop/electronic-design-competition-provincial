#include "ball_control.h"

#include "maixcam_uart.h"
#include "servo_hps0618sg.h"

#define BALL_VISION_TIMEOUT_MS              220UL
#define BALL_TARGET_LIMIT_CENTI_CM           1150
#define BALL_POSITION_KP_NUM                   58
#define BALL_POSITION_KP_DEN                  100
#define BALL_VELOCITY_KD_NUM                    4
#define BALL_VELOCITY_KD_DEN                  100
#define BALL_CONTROL_LIMIT_US                 400
#define BALL_PREDICTED_AUTHORITY_PERCENT       65
#define BALL_SETTLE_VELOCITY_CENTI_CM_S       250

volatile BallControlState_t g_ball_control_state;

static int32_t BallControl_Abs(int32_t value)
{
    return (value >= 0) ? value : -value;
}

static int32_t BallControl_Clamp(int32_t value, int32_t low, int32_t high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

void BallControl_Init(void)
{
    g_ball_control_state.enabled = 0U;
    g_ball_control_state.vision_ready = 0U;
    g_ball_control_state.vision_validity = 0U;
    g_ball_control_state.settled_samples = 0U;
    g_ball_control_state.target_centi_cm = 0;
    g_ball_control_state.position_centi_cm = 0;
    g_ball_control_state.velocity_centi_cm_s = 0;
    g_ball_control_state.error_centi_cm = 0;
    g_ball_control_state.control_offset_us = 0;
    g_ball_control_state.score_milli = 0U;
    g_ball_control_state.vision_age_ms = 0xFFFFFFFFUL;
    ServoHps_GoNeutral();
}

void BallControl_Enable(uint8_t enable)
{
    g_ball_control_state.enabled = (enable != 0U) ? 1U : 0U;
    g_ball_control_state.settled_samples = 0U;
    if (enable == 0U)
    {
        g_ball_control_state.control_offset_us = 0;
        ServoHps_GoNeutral();
    }
}

void BallControl_SetTargetCentiCm(int32_t target_centi_cm)
{
    target_centi_cm = BallControl_Clamp(
        target_centi_cm,
        -BALL_TARGET_LIMIT_CENTI_CM,
        BALL_TARGET_LIMIT_CENTI_CM);
    if (target_centi_cm != g_ball_control_state.target_centi_cm)
        g_ball_control_state.settled_samples = 0U;
    g_ball_control_state.target_centi_cm = target_centi_cm;
}

uint8_t BallControl_VisionReady(uint32_t now_ms)
{
    return MaixCam_UART_BallFresh(now_ms, BALL_VISION_TIMEOUT_MS);
}

void BallControl_Update10ms(uint32_t now_ms)
{
    int32_t control;
    int32_t age;

    age = (int32_t)(now_ms - g_maixcam_state.last_ball_rx_local_ms);
    if (age < 0) age = 0;
    g_ball_control_state.vision_age_ms = (uint32_t)age;
    g_ball_control_state.vision_ready = BallControl_VisionReady(now_ms);
    g_ball_control_state.vision_validity = g_maixcam_state.ball_validity;
    g_ball_control_state.position_centi_cm =
        g_maixcam_state.ball_position_centi_cm;
    g_ball_control_state.velocity_centi_cm_s =
        g_maixcam_state.ball_velocity_centi_cm_s;
    g_ball_control_state.score_milli = g_maixcam_state.ball_score_milli;

    if ((g_ball_control_state.enabled == 0U) ||
        (g_ball_control_state.vision_ready == 0U))
    {
        g_ball_control_state.error_centi_cm = 0;
        g_ball_control_state.control_offset_us = 0;
        g_ball_control_state.settled_samples = 0U;
        ServoHps_GoNeutral();
        return;
    }

    g_ball_control_state.error_centi_cm =
        g_ball_control_state.target_centi_cm -
        g_ball_control_state.position_centi_cm;
    control =
        (BALL_POSITION_KP_NUM * g_ball_control_state.error_centi_cm) /
        BALL_POSITION_KP_DEN;
    control -=
        (BALL_VELOCITY_KD_NUM * g_ball_control_state.velocity_centi_cm_s) /
        BALL_VELOCITY_KD_DEN;
    if (g_ball_control_state.vision_validity == 2U)
    {
        control = (control * BALL_PREDICTED_AUTHORITY_PERCENT) / 100;
    }
    control = BallControl_Clamp(
        control, -BALL_CONTROL_LIMIT_US, BALL_CONTROL_LIMIT_US);
    g_ball_control_state.control_offset_us = (int16_t)control;
    ServoHps_SetControlUs((int16_t)control);

    if ((BallControl_Abs(g_ball_control_state.error_centi_cm) <= 100) &&
        (BallControl_Abs(g_ball_control_state.velocity_centi_cm_s) <=
         BALL_SETTLE_VELOCITY_CENTI_CM_S) &&
        (g_ball_control_state.vision_validity == 1U))
    {
        if (g_ball_control_state.settled_samples < 255U)
            g_ball_control_state.settled_samples++;
    }
    else
    {
        g_ball_control_state.settled_samples = 0U;
    }
}

uint8_t BallControl_IsSettled(int32_t tolerance_centi_cm,
                              uint8_t required_samples)
{
    if (BallControl_Abs(g_ball_control_state.error_centi_cm) >
        tolerance_centi_cm)
        return 0U;
    return (g_ball_control_state.settled_samples >= required_samples) ? 1U : 0U;
}
