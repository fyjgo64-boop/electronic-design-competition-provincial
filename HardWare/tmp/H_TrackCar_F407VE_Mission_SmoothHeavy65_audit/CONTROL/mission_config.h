#ifndef __MISSION_CONFIG_H
#define __MISSION_CONFIG_H

/* Track length: 2 x 1.5m straight plus two radius-0.5m semicircles. */
#define MISSION_NOMINAL_LAP_MM                 6141.6f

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

#endif
