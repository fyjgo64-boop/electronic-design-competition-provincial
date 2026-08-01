#ifndef __MISSION_CONFIG_H
#define __MISSION_CONFIG_H

/* Track length: 2 x 1.5m straight plus two radius-0.5m semicircles. */
#define MISSION_NOMINAL_LAP_MM                 6141.6f
#define MISSION_NOMINAL_HALF_LAP_MM            3070.8f

/* Ignore the A marker until the vehicle has completed most of a lap. */
#define MISSION_FINISH_ARM_DISTANCE_MM         5000.0f
#define MISSION_FINISH_ARM_TIME_MS             10000UL

/* Reduce speed before A so the coast-stop error stays small. */
#define MISSION_DECEL_START_DISTANCE_MM        5400.0f
#define MISSION_DECEL_START_TIME_MS           26000UL
#define MISSION_APPROACH_SPEED_PERCENT            60U

/* A's perpendicular 5cm marker normally covers at least three LF04 channels. */
#define MISSION_FINISH_MIN_ACTIVE_SENSORS          3U
#define MISSION_FINISH_CONFIRM_SAMPLES             4U

/* Distance fallback and hard safety timeout. */
#define MISSION_FALLBACK_STOP_DISTANCE_MM       6250.0f
#define MISSION_SAFETY_TIMEOUT_MS              40000UL

/* Question 4: A to B is one half-lap and must finish within 8 seconds. */
#define MISSION_B_FINISH_ARM_DISTANCE_MM        2400.0f
#define MISSION_B_DECEL_START_DISTANCE_MM       2650.0f
#define MISSION_B_FALLBACK_STOP_DISTANCE_MM     3180.0f
#define MISSION_B_SAFETY_TIMEOUT_MS             8000UL

/* Question 3 must complete +5 cm -> -5 cm and settle within 5 seconds. */
#define MISSION_BALL_TRANSFER_TIMEOUT_MS        5000UL
#define MISSION_BALL_FIRST_TARGET_CENTI_CM       500
#define MISSION_BALL_SECOND_TARGET_CENTI_CM     -500
#define MISSION_BALL_TURN_POSITION_CENTI_CM      450
#define MISSION_BALL_FINAL_TOLERANCE_CENTI_CM    100
#define MISSION_BALL_FINAL_SETTLE_SAMPLES         20U

#endif
