#include "odometry.h"
#include "vehicle_speed_config.h"
#include "encoder.h"

#define ODOMETRY_PI    3.14159265358979323846f

volatile VehicleOdometry_t g_vehicle_odometry;

static float Odometry_MillimetersPerCount(void)
{
    return (ODOMETRY_PI * VEHICLE_WHEEL_DIAMETER_MM) /
           VEHICLE_ENCODER_CPR;
}

void Odometry_Init(void)
{
    Odometry_Reset();
}

void Odometry_Reset(void)
{
    uint8_t index;

    Encoder_ResetTotals();
    for (index = 0U; index < 4U; index++)
    {
        g_vehicle_odometry.wheel_distance_mm[index] = 0.0f;
    }
    g_vehicle_odometry.left_distance_mm = 0.0f;
    g_vehicle_odometry.right_distance_mm = 0.0f;
    g_vehicle_odometry.center_distance_mm = 0.0f;
    g_vehicle_odometry.center_speed_mm_s = 0.0f;
}

void Odometry_Update10ms(void)
{
    uint8_t index;
    float millimeters_per_count;
    float left_delta;
    float right_delta;

    millimeters_per_count = Odometry_MillimetersPerCount();
    for (index = 0U; index < 4U; index++)
    {
        g_vehicle_odometry.wheel_distance_mm[index] =
            (float)Encoder_GetTotal((uint8_t)(index + 1U)) *
            millimeters_per_count;
    }

    g_vehicle_odometry.left_distance_mm =
        (g_vehicle_odometry.wheel_distance_mm[0] +
         g_vehicle_odometry.wheel_distance_mm[2]) * 0.5f;
    g_vehicle_odometry.right_distance_mm =
        (g_vehicle_odometry.wheel_distance_mm[1] +
         g_vehicle_odometry.wheel_distance_mm[3]) * 0.5f;
    g_vehicle_odometry.center_distance_mm =
        (g_vehicle_odometry.left_distance_mm +
         g_vehicle_odometry.right_distance_mm) * 0.5f;

    left_delta =
        ((float)Encoder_GetDelta(1U) +
         (float)Encoder_GetDelta(3U)) * 0.5f;
    right_delta =
        ((float)Encoder_GetDelta(2U) +
         (float)Encoder_GetDelta(4U)) * 0.5f;
    g_vehicle_odometry.center_speed_mm_s =
        ((left_delta + right_delta) * 0.5f) *
        millimeters_per_count * 100.0f;
}
