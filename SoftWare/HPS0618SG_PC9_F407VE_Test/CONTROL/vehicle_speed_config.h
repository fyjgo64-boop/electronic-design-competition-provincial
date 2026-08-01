#ifndef __VEHICLE_SPEED_CONFIG_H
#define __VEHICLE_SPEED_CONFIG_H

/* Confirmed mechanical data. */
#define VEHICLE_WHEEL_DIAMETER_MM          65.0f
#define VEHICLE_ENCODER_CPR             31008.0f

/*
 * Raised-wheel measurements at PWM=400, recorded with the same motors and
 * encoders before the wheel change. Counts/rev and motor speed do not scale
 * with tyre diameter, so these remain safe initial feed-forward references.
 * Re-measure with 65mm wheels later for final calibration.
 */
#define VEHICLE_REFERENCE_PWM               400
#define VEHICLE_M1_REFERENCE_COUNTS         1376
#define VEHICLE_M2_REFERENCE_COUNTS         1322
#define VEHICLE_M3_REFERENCE_COUNTS         1393
#define VEHICLE_M4_REFERENCE_COUNTS         1314

#endif
