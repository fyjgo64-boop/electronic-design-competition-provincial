#ifndef __VEHICLE_SPEED_CONFIG_H
#define __VEHICLE_SPEED_CONFIG_H

/*
 * WHEELTEC MG513X GMR official data:
 *   encoder = 500 ppr, gearbox = 1:28, timer quadrature decoding = x4.
 * Therefore one output-shaft revolution is 500 x 28 x 4 = 56000 counts.
 * The old 31008 value made odometry 1.806 times too large and could arm the
 * finish logic roughly halfway around the track.
 */
#define VEHICLE_WHEEL_DIAMETER_MM          65.0f
#define VEHICLE_ENCODER_CPR             56000.0f

/*
 * Raised-wheel measurements at PWM=400. About 1300 counts/10 ms corresponds
 * to about 140 rpm with 56000 counts/rev, which is consistent with a 370 rpm
 * motor at roughly 40% PWM. Keep these only as initial feed-forward values;
 * the closed-loop diagnostics must be checked with the vehicle on the floor.
 */
#define VEHICLE_REFERENCE_PWM               400
#define VEHICLE_M1_REFERENCE_COUNTS         1376
#define VEHICLE_M2_REFERENCE_COUNTS         1322
#define VEHICLE_M3_REFERENCE_COUNTS         1393
#define VEHICLE_M4_REFERENCE_COUNTS         1314

#endif
