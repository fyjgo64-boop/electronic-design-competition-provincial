#include "speed_control.h"
#include "vehicle_speed_config.h"
#include "encoder.h"
#include "motor.h"

volatile SpeedControl_State_t g_speed_control_state[4];
volatile uint8_t g_speed_fault_mask = 0;

static const int16_t g_reference_counts[4] =
{
    VEHICLE_M1_REFERENCE_COUNTS,
    VEHICLE_M2_REFERENCE_COUNTS,
    VEHICLE_M3_REFERENCE_COUNTS,
    VEHICLE_M4_REFERENCE_COUNTS
};

static int16_t SpeedControl_Clamp16(int32_t value,
                                    int16_t min_value,
                                    int16_t max_value)
{
    if (value > max_value) return max_value;
    if (value < min_value) return min_value;
    return (int16_t)value;
}

static int16_t SpeedControl_Abs16(int16_t value)
{
    return (value >= 0) ? value : (int16_t)(-value);
}

static int16_t SpeedControl_Ramp(int16_t current, int16_t target)
{
    if (current < target)
    {
        current += SPEED_TARGET_RAMP_STEP;
        if (current > target) current = target;
    }
    else if (current > target)
    {
        current -= SPEED_TARGET_RAMP_STEP;
        if (current < target) current = target;
    }
    return current;
}

static int16_t SpeedControl_FeedForward(uint8_t index, int16_t target)
{
    int32_t magnitude;
    int32_t pwm;

    magnitude = (target >= 0) ? target : -(int32_t)target;
    pwm = (magnitude * VEHICLE_REFERENCE_PWM +
           (g_reference_counts[index] / 2)) /
          g_reference_counts[index];

    if (target > 0)
    {
        pwm += SPEED_LOAD_PWM_BOOST;
        return (int16_t)pwm;
    }
    if (target < 0)
    {
        pwm += SPEED_LOAD_PWM_BOOST;
        return (int16_t)(-pwm);
    }
    return 0;
}

static void SpeedControl_SetFault(uint8_t index)
{
    g_speed_fault_mask |= (uint8_t)(1U << index);
    g_speed_control_state[index].pwm_output = 0;
    Motor_StopAll();
}

static void SpeedControl_UpdateOne(uint8_t index)
{
    volatile SpeedControl_State_t *state;
    int32_t pwm_calculation;
    int16_t measured_abs;
    int16_t target_abs;
    int16_t pwm_abs;

    state = &g_speed_control_state[index];

    if (g_speed_fault_mask != 0)
    {
        Motor_StopAll();
        return;
    }

    state->ramped_target =
        SpeedControl_Ramp(state->ramped_target, state->requested_target);
    state->measured_speed = Encoder_GetDelta((uint8_t)(index + 1));

    if ((state->requested_target == 0) && (state->ramped_target == 0))
    {
        state->error = 0;
        state->feedforward_pwm = 0;
        state->integral_accumulator = 0;
        state->pwm_output = 0;
        state->stall_cycles = 0;
        state->direction_fault_cycles = 0;
        Motor_SetSpeed((uint8_t)(index + 1), 0);
        return;
    }

    state->error = (int16_t)(state->ramped_target - state->measured_speed);
    state->integral_accumulator += state->error;

    if (state->integral_accumulator > SPEED_INTEGRAL_ACC_LIMIT)
    {
        state->integral_accumulator = SPEED_INTEGRAL_ACC_LIMIT;
    }
    else if (state->integral_accumulator < -SPEED_INTEGRAL_ACC_LIMIT)
    {
        state->integral_accumulator = -SPEED_INTEGRAL_ACC_LIMIT;
    }

    state->feedforward_pwm =
        SpeedControl_FeedForward(index, state->ramped_target);

    pwm_calculation = state->feedforward_pwm;
    pwm_calculation +=
        ((int32_t)SPEED_KP_NUM * state->error) / SPEED_KP_DEN;
    pwm_calculation +=
        ((int32_t)SPEED_KI_NUM * state->integral_accumulator) / SPEED_KI_DEN;

    state->pwm_output =
        SpeedControl_Clamp16(pwm_calculation,
                             -SPEED_PWM_OUTPUT_MAX,
                             SPEED_PWM_OUTPUT_MAX);

    measured_abs = SpeedControl_Abs16(state->measured_speed);
    target_abs = SpeedControl_Abs16(state->ramped_target);
    pwm_abs = SpeedControl_Abs16(state->pwm_output);

    if ((target_abs >= SPEED_STALL_TARGET_MIN) &&
        (pwm_abs >= SPEED_STALL_PWM_MIN) &&
        (measured_abs <= SPEED_STALL_MEASURED_MAX))
    {
        if (state->stall_cycles < SPEED_STALL_FAULT_CYCLES)
        {
            state->stall_cycles++;
        }
        else
        {
            SpeedControl_SetFault(index);
            return;
        }
    }
    else
    {
        state->stall_cycles = 0;
    }

    if (((state->ramped_target >= SPEED_DIRECTION_CHECK_TARGET_MIN) &&
         (state->measured_speed <= -SPEED_DIRECTION_MEASURED_MIN)) ||
        ((state->ramped_target <= -SPEED_DIRECTION_CHECK_TARGET_MIN) &&
         (state->measured_speed >= SPEED_DIRECTION_MEASURED_MIN)))
    {
        if (state->direction_fault_cycles < SPEED_DIRECTION_FAULT_CYCLES)
        {
            state->direction_fault_cycles++;
        }
        else
        {
            SpeedControl_SetFault(index);
            return;
        }
    }
    else
    {
        state->direction_fault_cycles = 0;
    }

    Motor_SetSpeed((uint8_t)(index + 1), state->pwm_output);
}

void SpeedControl_Init(void)
{
    uint8_t i;

    g_speed_fault_mask = 0;
    for (i = 0; i < 4; i++)
    {
        g_speed_control_state[i].requested_target = 0;
        g_speed_control_state[i].ramped_target = 0;
        g_speed_control_state[i].measured_speed = 0;
        g_speed_control_state[i].error = 0;
        g_speed_control_state[i].feedforward_pwm = 0;
        g_speed_control_state[i].integral_accumulator = 0;
        g_speed_control_state[i].pwm_output = 0;
        g_speed_control_state[i].stall_cycles = 0;
        g_speed_control_state[i].direction_fault_cycles = 0;
    }
    Motor_StopAll();
}

void SpeedControl_SetFourTargets(int16_t motor1, int16_t motor2,
                                 int16_t motor3, int16_t motor4)
{
    int16_t new_target[4];
    uint8_t i;

    new_target[0] =
        SpeedControl_Clamp16(motor1, -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    new_target[1] =
        SpeedControl_Clamp16(motor2, -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    new_target[2] =
        SpeedControl_Clamp16(motor3, -SPEED_TARGET_MAX, SPEED_TARGET_MAX);
    new_target[3] =
        SpeedControl_Clamp16(motor4, -SPEED_TARGET_MAX, SPEED_TARGET_MAX);

    for (i = 0; i < 4; i++)
    {
        if (((g_speed_control_state[i].requested_target > 0) &&
             (new_target[i] < 0)) ||
            ((g_speed_control_state[i].requested_target < 0) &&
             (new_target[i] > 0)))
        {
            /* Do not carry forward-drive integral into a reversal. */
            g_speed_control_state[i].integral_accumulator = 0;
        }
        g_speed_control_state[i].requested_target = new_target[i];
    }
}

void SpeedControl_SetSideTargets(int16_t left, int16_t right)
{
    SpeedControl_SetFourTargets(left, right, left, right);
}

void SpeedControl_Update10ms(void)
{
    uint8_t i;

    if (g_speed_fault_mask != 0)
    {
        Motor_StopAll();
        return;
    }

    for (i = 0; i < 4; i++)
    {
        SpeedControl_UpdateOne(i);
        if (g_speed_fault_mask != 0)
        {
            Motor_StopAll();
            return;
        }
    }
}

void SpeedControl_StopImmediate(void)
{
    uint8_t i;

    for (i = 0; i < 4; i++)
    {
        g_speed_control_state[i].requested_target = 0;
        g_speed_control_state[i].ramped_target = 0;
        g_speed_control_state[i].error = 0;
        g_speed_control_state[i].feedforward_pwm = 0;
        g_speed_control_state[i].integral_accumulator = 0;
        g_speed_control_state[i].pwm_output = 0;
        g_speed_control_state[i].stall_cycles = 0;
        g_speed_control_state[i].direction_fault_cycles = 0;
    }
    Motor_StopAll();
}

void SpeedControl_ClearFaults(void)
{
    g_speed_fault_mask = 0;
    SpeedControl_StopImmediate();
}
