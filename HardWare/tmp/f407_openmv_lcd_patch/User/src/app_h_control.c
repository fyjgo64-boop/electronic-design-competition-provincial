#include "app_h_control.h"
#include "board_config.h"
#include "bsp_buttons.h"
#include "bsp_encoder.h"
#include "bsp_line_sensor.h"
#include "bsp_motor.h"
#include "bsp_openmv_lcd.h"
#include "bsp_servo.h"
#include "bsp_time.h"
#include "bsp_uart.h"
#include <stdint.h>
#include <string.h>

typedef enum {
    H_TEST_LAP_STOP = 2,
    H_TEST_BALL_STATIC = 3,
    H_TEST_TO_B_CENTER = 4,
    H_TEST_LAP_CENTER = 5,
    H_TEST_LAP_TARGET = 6
} HTestMode;

typedef enum {
    RUN_READY = 0,
    RUN_ACTIVE,
    RUN_DONE,
    RUN_FAULT
} HRunState;

typedef struct {
    uint8_t ready;
    uint8_t valid;
    uint8_t confidence_percent;
    int16_t position_cc;
    int16_t velocity_ccps;
    int16_t previous_position_cc;
    uint32_t previous_sample_ms;
    uint32_t last_message_ms;
} VisionState;

typedef struct {
    uint8_t gyro_valid;
    uint8_t yaw_valid;
    int32_t gyro_z_cdps;
    int16_t yaw_cdeg;
    uint32_t last_gyro_ms;
    uint32_t last_yaw_ms;
} ImuState;

static HTestMode s_mode;
static HRunState s_run_state;
static VisionState s_vision;
static ImuState s_imu;
static char s_vision_line[96];
static uint8_t s_vision_line_length;
static uint8_t s_hwt_frame[11];
static uint8_t s_hwt_length;
static uint32_t s_start_ms;
static uint32_t s_stop_ms;
static uint32_t s_next_control_ms;
static uint32_t s_next_display_ms;
static uint32_t s_line_lost_ms;
static uint32_t s_finish_line_ms;
static uint32_t s_ball_stable_ms;
static uint8_t s_departed_start_line;
static int16_t s_manual_target_cc;
static uint8_t s_manual_target_selected;
static int16_t s_ball_target_cc;
static int16_t s_servo_pulse_us;
static int32_t s_ball_integral_cc_ms;
static int32_t s_speed_integral[MOTOR_COUNT];
static int32_t s_attitude_integral_cdps_ms;
static int16_t s_heading_target_cdeg;
static int16_t s_previous_line_error;
static int32_t s_travel_counts;
static uint8_t s_start_denied;

static int32_t clamp_i32(int32_t value, int32_t minimum, int32_t maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

static int32_t absolute_i32(int32_t value)
{
    return (value < 0) ? -value : value;
}

static uint8_t vision_is_fresh(uint32_t now_ms)
{
    return (s_vision.valid != 0U &&
            (uint32_t)(now_ms - s_vision.last_message_ms) <=
                VISION_TIMEOUT_MS) ? 1U : 0U;
}

static uint8_t imu_is_fresh(uint32_t now_ms)
{
    return ((s_imu.gyro_valid != 0U) && (s_imu.yaw_valid != 0U) &&
            ((uint32_t)(now_ms - s_imu.last_gyro_ms) <=
             HWT101_TIMEOUT_MS) &&
            ((uint32_t)(now_ms - s_imu.last_yaw_ms) <=
             HWT101_TIMEOUT_MS)) ? 1U : 0U;
}

static int16_t wrap_cdeg(int32_t angle_cdeg)
{
    while (angle_cdeg > 18000L) {
        angle_cdeg -= 36000L;
    }
    while (angle_cdeg < -18000L) {
        angle_cdeg += 36000L;
    }
    return (int16_t)angle_cdeg;
}

static int16_t imu_yaw_cdeg(void)
{
    return wrap_cdeg(
        (int32_t)s_imu.yaw_cdeg * HWT101_YAW_DIRECTION_SIGN);
}

static int32_t imu_gyro_z_cdps(void)
{
    return s_imu.gyro_z_cdps * HWT101_YAW_DIRECTION_SIGN;
}

static const char *skip_field(const char *text)
{
    while ((*text != '\0') && (*text != ',')) {
        ++text;
    }
    return (*text == ',') ? text + 1 : text;
}

static int32_t parse_scaled_100(const char *text)
{
    int32_t value = 0;
    int32_t fraction = 0;
    int32_t fraction_digits = 0;
    int32_t sign = 1;

    if (*text == '-') {
        sign = -1;
        ++text;
    } else if (*text == '+') {
        ++text;
    }
    while ((*text >= '0') && (*text <= '9')) {
        value = value * 10 + (int32_t)(*text - '0');
        ++text;
    }
    if (*text == '.') {
        ++text;
        while ((*text >= '0') && (*text <= '9') &&
               (fraction_digits < 2)) {
            fraction = fraction * 10 + (int32_t)(*text - '0');
            ++fraction_digits;
            ++text;
        }
    }
    if (fraction_digits == 1) {
        fraction *= 10;
    }
    return sign * (value * 100 + fraction);
}

static uint32_t parse_unsigned(const char *text)
{
    uint32_t value = 0U;
    while ((*text >= '0') && (*text <= '9')) {
        value = value * 10U + (uint32_t)(*text - '0');
        ++text;
    }
    return value;
}

static void vision_parse_line(char *line, uint32_t now_ms)
{
    char *asterisk;
    const char *field;
    int32_t valid;
    int32_t position_cc;
    int32_t confidence_percent;

    if (strncmp(line, "$BALL,", 6U) != 0) {
        return;
    }
    asterisk = strchr(line, '*');
    if (asterisk != 0) {
        *asterisk = '\0';
    }
    field = line + 6;
    if (strncmp(field, "READY", 5U) == 0) {
        s_vision.ready = 1U;
        s_vision.last_message_ms = now_ms;
        return;
    }

    valid = parse_scaled_100(field) / 100;
    field = skip_field(field);
    position_cc = parse_scaled_100(field);
    field = skip_field(field); /* MaixCAM velocity is pixels/s: skip it. */
    field = skip_field(field);
    confidence_percent = parse_scaled_100(field);
    field = skip_field(field);
    (void)parse_unsigned(field); /* Camera timestamp is diagnostic only. */

    s_vision.last_message_ms = now_ms;
    s_vision.confidence_percent =
        (uint8_t)clamp_i32(confidence_percent, 0, 100);
    if ((valid == 0) ||
        (s_vision.confidence_percent < BALL_MIN_CONFIDENCE_PERCENT)) {
        s_vision.valid = 0U;
        return;
    }

    position_cc = clamp_i32(position_cc, -1500, 1500);
    if ((s_vision.valid != 0U) && (s_vision.previous_sample_ms != 0U)) {
        uint32_t dt_ms = now_ms - s_vision.previous_sample_ms;
        if ((dt_ms >= 5U) && (dt_ms <= 250U)) {
            int32_t raw_velocity =
                ((position_cc - s_vision.previous_position_cc) * 1000L) /
                (int32_t)dt_ms;
            raw_velocity = clamp_i32(raw_velocity, -5000, 5000);
            s_vision.velocity_ccps = (int16_t)(
                ((int32_t)s_vision.velocity_ccps * 3L + raw_velocity) / 4L);
        }
    } else {
        s_vision.velocity_ccps = 0;
    }
    s_vision.position_cc = (int16_t)position_cc;
    s_vision.previous_position_cc = (int16_t)position_cc;
    s_vision.previous_sample_ms = now_ms;
    s_vision.valid = 1U;
}

static void vision_feed(uint8_t byte, uint32_t now_ms)
{
    if (byte == '$') {
        s_vision_line_length = 0U;
        s_vision_line[s_vision_line_length++] = (char)byte;
        return;
    }
    if (s_vision_line_length == 0U) {
        return;
    }
    if ((byte == '\n') || (byte == '\r')) {
        s_vision_line[s_vision_line_length] = '\0';
        vision_parse_line(s_vision_line, now_ms);
        s_vision_line_length = 0U;
    } else if (s_vision_line_length < sizeof(s_vision_line) - 1U) {
        s_vision_line[s_vision_line_length++] = (char)byte;
    } else {
        s_vision_line_length = 0U;
    }
}

static void hwt_parse_frame(uint32_t now_ms)
{
    uint8_t checksum = 0U;
    uint8_t i;
    int16_t raw;

    for (i = 0U; i < 10U; ++i) {
        checksum = (uint8_t)(checksum + s_hwt_frame[i]);
    }
    if (checksum != s_hwt_frame[10]) {
        return;
    }
    raw = (int16_t)((uint16_t)s_hwt_frame[6] |
                    ((uint16_t)s_hwt_frame[7] << 8U));
    if (s_hwt_frame[1] == 0x52U) {
        int32_t gyro_z_cdps =
            (int32_t)(((int64_t)raw * 200000LL) / 32768LL);
        if (s_imu.gyro_valid != 0U) {
            s_imu.gyro_z_cdps =
                (s_imu.gyro_z_cdps * 3L + gyro_z_cdps) / 4L;
        } else {
            s_imu.gyro_z_cdps = gyro_z_cdps;
        }
        s_imu.gyro_valid = 1U;
        s_imu.last_gyro_ms = now_ms;
    } else if (s_hwt_frame[1] == 0x53U) {
        s_imu.yaw_cdeg =
            (int16_t)(((int32_t)raw * 18000L) / 32768L);
        s_imu.yaw_valid = 1U;
        s_imu.last_yaw_ms = now_ms;
    }
}

static void hwt_feed(uint8_t byte, uint32_t now_ms)
{
    if ((s_hwt_length == 0U) && (byte != 0x55U)) {
        return;
    }
    s_hwt_frame[s_hwt_length++] = byte;
    if (s_hwt_length == sizeof(s_hwt_frame)) {
        hwt_parse_frame(now_ms);
        s_hwt_length = 0U;
    } else if ((s_hwt_length == 1U) && (s_hwt_frame[0] != 0x55U)) {
        s_hwt_length = 0U;
    }
}

static void drain_uart(uint32_t now_ms)
{
    uint8_t byte;

    while (BSP_UART_ReadByte(MAIXCAM_UART, &byte) != 0U) {
        vision_feed(byte, now_ms);
    }
    while (BSP_UART_ReadByte(HWT101_UART, &byte) != 0U) {
        hwt_feed(byte, now_ms);
    }
}

static void reset_controllers(void)
{
    uint8_t i;

    for (i = 0U; i < MOTOR_COUNT; ++i) {
        s_speed_integral[i] = 0;
        BSP_Encoder_Reset((EncoderId)i);
    }
    s_ball_integral_cc_ms = 0;
    s_attitude_integral_cdps_ms = 0;
    s_heading_target_cdeg = imu_yaw_cdeg();
    s_previous_line_error = 0;
    s_travel_counts = 0;
    s_line_lost_ms = 0U;
    s_finish_line_ms = 0U;
    s_ball_stable_ms = 0U;
    s_departed_start_line = 0U;
    s_servo_pulse_us = SERVO_CENTER_PULSE_US;
    BSP_Servo_SetPulseUs((uint16_t)s_servo_pulse_us);
}

static uint8_t mode_needs_vision(HTestMode mode)
{
    return (mode >= H_TEST_BALL_STATIC) ? 1U : 0U;
}

static uint8_t mode_needs_imu(HTestMode mode)
{
    return (mode == H_TEST_BALL_STATIC) ? 0U : 1U;
}

static void send_record_command(uint8_t start)
{
    if (start != 0U) {
        BSP_UART_WriteString(MAIXCAM_UART, "$REC,START*\n");
    } else {
        BSP_UART_WriteString(MAIXCAM_UART, "$REC,STOP*\n");
    }
}

static void stop_run(HRunState state, uint32_t now_ms)
{
    s_stop_ms = now_ms;
    s_run_state = state;
    BSP_Motor_CoastAll();
    send_record_command(0U);
}

static void start_run(uint32_t now_ms)
{
    if ((mode_needs_vision(s_mode) != 0U) &&
        (vision_is_fresh(now_ms) == 0U)) {
        s_start_denied = 1U;
        return;
    }
    if ((mode_needs_imu(s_mode) != 0U) &&
        (imu_is_fresh(now_ms) == 0U)) {
        s_start_denied = 1U;
        return;
    }

    s_start_denied = 0U;
    reset_controllers();
    if (s_mode == H_TEST_LAP_TARGET) {
        /*
         * With no +/- input, automatically latch the ball's starting
         * position. This directly supports the "arbitrary specified
         * position" test. +/- still permits an explicit 1 cm target.
         */
        if (s_manual_target_selected == 0U) {
            s_manual_target_cc = (int16_t)clamp_i32(
                s_vision.position_cc, -1000, 1000);
        }
        s_ball_target_cc = s_manual_target_cc;
    } else {
        s_ball_target_cc = 0;
    }
    s_start_ms = now_ms;
    s_stop_ms = now_ms;
    s_run_state = RUN_ACTIVE;
    send_record_command(1U);
}

static int16_t speed_pi(MotorId motor, int16_t target, int16_t measured)
{
    int32_t error;
    int32_t output;

    if (target == 0) {
        s_speed_integral[motor] = 0;
        return 0;
    }
    error = (int32_t)target - measured;
    s_speed_integral[motor] = clamp_i32(
        s_speed_integral[motor] + error,
        -SPEED_INTEGRAL_LIMIT, SPEED_INTEGRAL_LIMIT);
    output =
             ((int32_t)target * SPEED_FEEDFORWARD_NUMERATOR) /
                 SPEED_FEEDFORWARD_DENOMINATOR +
             (error * SPEED_KP_NUMERATOR) / SPEED_KP_DENOMINATOR +
             s_speed_integral[motor] / SPEED_KI_DIVISOR;
    return (int16_t)clamp_i32(output, -MOTOR_COMMAND_MAX,
                             MOTOR_COMMAND_MAX);
}

static int32_t counts_to_mm(int32_t counts)
{
    /* pi is represented as 31416 / 10000; 64-bit prevents overflow. */
    int64_t numerator = (int64_t)counts * WHEEL_DIAMETER_MM * 31416LL;
    int64_t denominator = (int64_t)ENCODER_COUNTS_PER_WHEEL_REV * 10000LL;
    return (int32_t)(numerator / denominator);
}

static int16_t attitude_outer_loop(int16_t line_error, uint8_t has_line)
{
    int16_t line_delta;
    int32_t heading_offset_cdeg;
    int32_t heading_error_cdeg;
    int32_t desired_rate_cdps;
    int32_t rate_error_cdps;
    int32_t steer;

    if (has_line != 0U) {
        line_delta = (int16_t)(line_error - s_previous_line_error);
        s_previous_line_error = line_error;
        heading_offset_cdeg =
            ((int32_t)line_error * LINE_HEADING_KP_NUMERATOR +
             (int32_t)line_delta * LINE_HEADING_KD_NUMERATOR) /
            LINE_HEADING_GAIN_DENOMINATOR;
        heading_offset_cdeg = clamp_i32(
            heading_offset_cdeg,
            -LINE_HEADING_MAX_CDEG, LINE_HEADING_MAX_CDEG);
        s_heading_target_cdeg = wrap_cdeg(
            (int32_t)imu_yaw_cdeg() +
            LINE_HEADING_DIRECTION_SIGN * heading_offset_cdeg);
    } else {
        s_previous_line_error = 0;
    }

    heading_error_cdeg = wrap_cdeg(
        (int32_t)s_heading_target_cdeg - imu_yaw_cdeg());
    desired_rate_cdps =
        (heading_error_cdeg * ATTITUDE_HEADING_KP_NUMERATOR) /
        ATTITUDE_HEADING_KP_DENOMINATOR;
    desired_rate_cdps = clamp_i32(
        desired_rate_cdps,
        -ATTITUDE_YAW_RATE_MAX_CDPS, ATTITUDE_YAW_RATE_MAX_CDPS);
    rate_error_cdps = desired_rate_cdps - imu_gyro_z_cdps();
    s_attitude_integral_cdps_ms = clamp_i32(
        s_attitude_integral_cdps_ms +
            rate_error_cdps * (int32_t)CONTROL_PERIOD_MS,
        -ATTITUDE_RATE_INTEGRAL_LIMIT,
        ATTITUDE_RATE_INTEGRAL_LIMIT);

    steer =
        desired_rate_cdps / ATTITUDE_RATE_FF_DIVISOR +
        rate_error_cdps / ATTITUDE_RATE_KP_DIVISOR +
        s_attitude_integral_cdps_ms / ATTITUDE_RATE_KI_DIVISOR;
    steer = ATTITUDE_STEER_DIRECTION_SIGN * steer;
    return (int16_t)clamp_i32(
        steer, -ATTITUDE_STEER_LIMIT_COUNTS,
        ATTITUDE_STEER_LIMIT_COUNTS);
}

static void drive_control(uint32_t now_ms, uint32_t elapsed_ms)
{
    int32_t delta[MOTOR_COUNT];
    int32_t distance_delta = 0;
    int16_t targets[MOTOR_COUNT];
    int16_t base_speed;
    int16_t line_error;
    int16_t steer;
    uint8_t has_line;
    uint8_t i;

    for (i = 0U; i < MOTOR_COUNT; ++i) {
        delta[i] = BSP_Encoder_ReadDelta((EncoderId)i);
        distance_delta += absolute_i32(delta[i]);
    }
    s_travel_counts += distance_delta / MOTOR_COUNT;

    if (elapsed_ms < 600U) {
        base_speed = (int16_t)(
            DRIVE_START_COUNTS_PER_TICK +
            ((int32_t)(DRIVE_SPEED_COUNTS_PER_TICK -
                       DRIVE_START_COUNTS_PER_TICK) * elapsed_ms) / 600L);
    } else {
        base_speed = DRIVE_SPEED_COUNTS_PER_TICK;
    }

    has_line = BSP_LineSensor_HasLine();
    line_error = BSP_LineSensor_GetError();
    if (has_line != 0U) {
        s_line_lost_ms = 0U;
    } else {
        if (s_line_lost_ms == 0U) {
            s_line_lost_ms = now_ms;
        }
        base_speed = DRIVE_START_COUNTS_PER_TICK;
    }

    steer = attitude_outer_loop(line_error, has_line);

    targets[MOTOR_1] = (int16_t)clamp_i32(base_speed + steer, 0,
                                         DRIVE_MAX_COUNTS_PER_TICK);
    targets[MOTOR_3] = targets[MOTOR_1];
    targets[MOTOR_2] = (int16_t)clamp_i32(base_speed - steer, 0,
                                         DRIVE_MAX_COUNTS_PER_TICK);
    targets[MOTOR_4] = targets[MOTOR_2];

    for (i = 0U; i < MOTOR_COUNT; ++i) {
        BSP_Motor_Set((MotorId)i,
                      speed_pi((MotorId)i, targets[i], (int16_t)delta[i]));
    }
}

static void ball_control(uint32_t now_ms)
{
    int32_t error_cc;
    int32_t output_us;
    int32_t requested_pulse;
    int32_t pulse_step;

    if (vision_is_fresh(now_ms) == 0U) {
        s_ball_integral_cc_ms = 0;
        s_servo_pulse_us = SERVO_CENTER_PULSE_US;
        BSP_Servo_SetPulseUs((uint16_t)s_servo_pulse_us);
        return;
    }

    error_cc = (int32_t)s_ball_target_cc - s_vision.position_cc;
    s_ball_integral_cc_ms = clamp_i32(
        s_ball_integral_cc_ms + error_cc * (int32_t)CONTROL_PERIOD_MS,
        -BALL_INTEGRAL_LIMIT_CC_MS, BALL_INTEGRAL_LIMIT_CC_MS);

    output_us =
        (error_cc * BALL_KP_US_PER_CM) / 100L +
        (s_ball_integral_cc_ms * BALL_KI_US_PER_CM_S) / 100000L -
        ((int32_t)s_vision.velocity_ccps * BALL_KD_US_PER_CM_S) / 100L;
    output_us = clamp_i32(output_us, -BALL_SERVO_MAX_OFFSET_US,
                         BALL_SERVO_MAX_OFFSET_US);
    requested_pulse = SERVO_CENTER_PULSE_US +
                      BALL_SERVO_DIRECTION_SIGN * output_us;

    pulse_step = requested_pulse - s_servo_pulse_us;
    pulse_step = clamp_i32(pulse_step, -BALL_SERVO_SLEW_US_PER_TICK,
                          BALL_SERVO_SLEW_US_PER_TICK);
    s_servo_pulse_us = (int16_t)(s_servo_pulse_us + pulse_step);
    BSP_Servo_SetPulseUs((uint16_t)s_servo_pulse_us);
}

static uint8_t finish_line_reached(uint32_t now_ms, uint32_t elapsed_ms)
{
    uint8_t on_stop_line = BSP_LineSensor_IsStopLine();

    if ((on_stop_line == 0U) && (elapsed_ms > 300U)) {
        s_departed_start_line = 1U;
    }
    if ((s_departed_start_line != 0U) && (elapsed_ms > 2000U) &&
        (on_stop_line != 0U)) {
        if (s_finish_line_ms == 0U) {
            s_finish_line_ms = now_ms;
        }
        if ((uint32_t)(now_ms - s_finish_line_ms) >= 50U) {
            return 1U;
        }
    } else {
        s_finish_line_ms = 0U;
    }
    return 0U;
}

static void static_ball_sequence(uint32_t now_ms, uint32_t elapsed_ms)
{
    int32_t error;

    if (elapsed_ms < 1200U) {
        s_ball_target_cc = (int16_t)((500L * elapsed_ms) / 1200L);
    } else if (elapsed_ms < 2000U) {
        s_ball_target_cc = 500;
    } else if (elapsed_ms < 4000U) {
        s_ball_target_cc =
            (int16_t)(500L - (1000L * (elapsed_ms - 2000U)) / 2000L);
    } else {
        s_ball_target_cc = -500;
    }
    ball_control(now_ms);

    error = absolute_i32((int32_t)s_vision.position_cc + 500L);
    if ((elapsed_ms >= 3800U) && (vision_is_fresh(now_ms) != 0U) &&
        (error <= BALL_STABLE_ERROR_CC) &&
        (absolute_i32(s_vision.velocity_ccps) <=
         BALL_STABLE_VELOCITY_CCPS)) {
        if (s_ball_stable_ms == 0U) {
            s_ball_stable_ms = now_ms;
        } else if ((uint32_t)(now_ms - s_ball_stable_ms) >= 300U) {
            stop_run(RUN_DONE, now_ms);
        }
    } else {
        s_ball_stable_ms = 0U;
    }
    if ((elapsed_ms >= 5000U) && (s_run_state == RUN_ACTIVE)) {
        stop_run(RUN_FAULT, now_ms);
    }
}

static uint32_t mode_time_limit_ms(void)
{
    switch (s_mode) {
    case H_TEST_LAP_STOP: return 20000U;
    case H_TEST_TO_B_CENTER: return 8000U;
    case H_TEST_LAP_CENTER:
    case H_TEST_LAP_TARGET: return 30000U;
    default: return 5000U;
    }
}

static void control_tick(uint32_t now_ms)
{
    uint32_t elapsed_ms;
    uint8_t ball_required;

    if (s_run_state != RUN_ACTIVE) {
        if ((s_run_state == RUN_DONE) &&
            (mode_needs_vision(s_mode) != 0U)) {
            ball_control(now_ms);
        }
        return;
    }

    elapsed_ms = now_ms - s_start_ms;
    ball_required = mode_needs_vision(s_mode);
    if ((ball_required != 0U) && (vision_is_fresh(now_ms) == 0U)) {
        stop_run(RUN_FAULT, now_ms);
        return;
    }

    if (s_mode == H_TEST_BALL_STATIC) {
        BSP_Motor_CoastAll();
        static_ball_sequence(now_ms, elapsed_ms);
        return;
    }

    if (imu_is_fresh(now_ms) == 0U) {
        stop_run(RUN_FAULT, now_ms);
        return;
    }

    drive_control(now_ms, elapsed_ms);
    if ((s_line_lost_ms != 0U) &&
        ((uint32_t)(now_ms - s_line_lost_ms) >= LINE_LOST_FAULT_MS)) {
        stop_run(RUN_FAULT, now_ms);
        return;
    }

    if (ball_required != 0U) {
        ball_control(now_ms);
    } else {
        BSP_Servo_SetPulseUs(SERVO_CENTER_PULSE_US);
    }

    if (s_mode == H_TEST_TO_B_CENTER) {
        if (counts_to_mm(s_travel_counts) >= AB_TARGET_DISTANCE_MM) {
            stop_run(RUN_DONE, now_ms);
            return;
        }
    } else if (finish_line_reached(now_ms, elapsed_ms) != 0U) {
        stop_run(RUN_DONE, now_ms);
        return;
    }

    if (elapsed_ms >= mode_time_limit_ms()) {
        stop_run(RUN_FAULT, now_ms);
    }
}

static void update_display(uint32_t now_ms)
{
    uint32_t elapsed_ms =
        (s_run_state == RUN_ACTIVE) ? now_ms - s_start_ms :
        ((s_run_state == RUN_READY) ? 0U : s_stop_ms - s_start_ms);

    if (s_start_denied != 0U) {
        BSP_OpenMV_LCD_ShowError();
    } else if (s_run_state == RUN_READY) {
        BSP_OpenMV_LCD_ShowMode((uint8_t)s_mode);
    } else {
        BSP_OpenMV_LCD_ShowElapsedMs(elapsed_ms);
    }
}

static void handle_buttons(uint8_t events, uint32_t now_ms)
{
    if ((events & BUTTON_EVENT_START) != 0U) {
        if (s_run_state == RUN_ACTIVE) {
            stop_run(RUN_FAULT, now_ms);
        } else if ((s_run_state == RUN_DONE) ||
                   (s_run_state == RUN_FAULT)) {
            s_run_state = RUN_READY;
            s_start_denied = 0U;
            BSP_Motor_CoastAll();
        } else {
            start_run(now_ms);
        }
    }
    if (s_run_state != RUN_READY) {
        return;
    }
    if ((events & BUTTON_EVENT_MODE) != 0U) {
        s_mode = (s_mode == H_TEST_LAP_TARGET) ?
                 H_TEST_LAP_STOP : (HTestMode)(s_mode + 1);
        s_start_denied = 0U;
        if (s_mode == H_TEST_LAP_TARGET) {
            s_manual_target_selected = 0U;
        }
        s_ball_target_cc =
            (s_mode == H_TEST_LAP_TARGET) ? s_manual_target_cc : 0;
    }
    if ((s_mode == H_TEST_LAP_TARGET) &&
        ((events & BUTTON_EVENT_MINUS) != 0U)) {
        s_manual_target_cc = (int16_t)clamp_i32(
            s_manual_target_cc - 100, -1000, 1000);
        s_manual_target_selected = 1U;
        s_ball_target_cc = s_manual_target_cc;
    }
    if ((s_mode == H_TEST_LAP_TARGET) &&
        ((events & BUTTON_EVENT_PLUS) != 0U)) {
        s_manual_target_cc = (int16_t)clamp_i32(
            s_manual_target_cc + 100, -1000, 1000);
        s_manual_target_selected = 1U;
        s_ball_target_cc = s_manual_target_cc;
    }
}

void HControl_Init(void)
{
    uint32_t now_ms = BSP_Time_Millis();

    memset(&s_vision, 0, sizeof(s_vision));
    memset(&s_imu, 0, sizeof(s_imu));
    s_mode = H_TEST_LAP_STOP;
    s_run_state = RUN_READY;
    s_manual_target_cc = 0;
    s_manual_target_selected = 0U;
    s_ball_target_cc = 0;
    s_vision_line_length = 0U;
    s_hwt_length = 0U;
    s_start_ms = now_ms;
    s_stop_ms = now_ms;
    s_next_control_ms = now_ms;
    s_next_display_ms = now_ms;
    s_start_denied = 0U;
    reset_controllers();

    BSP_UART_WriteString(MAIXCAM_UART, "$STM32,READY*\n");
    update_display(now_ms);
}

void HControl_Process(void)
{
    uint32_t now_ms = BSP_Time_Millis();
    uint8_t events;

    drain_uart(now_ms);
    events = BSP_Buttons_Scan(now_ms);
    if (events != 0U) {
        handle_buttons(events, now_ms);
    }

    while ((int32_t)(now_ms - s_next_control_ms) >= 0) {
        control_tick(s_next_control_ms);
        s_next_control_ms += CONTROL_PERIOD_MS;
        if ((uint32_t)(now_ms - s_next_control_ms) > 100U) {
            s_next_control_ms = now_ms + CONTROL_PERIOD_MS;
            break;
        }
    }
    if ((int32_t)(now_ms - s_next_display_ms) >= 0) {
        s_next_display_ms = now_ms + DISPLAY_PERIOD_MS;
        update_display(now_ms);
    }
}
