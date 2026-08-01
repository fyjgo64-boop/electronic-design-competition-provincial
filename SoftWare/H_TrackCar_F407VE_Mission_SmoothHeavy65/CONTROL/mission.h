#ifndef __MISSION_H
#define __MISSION_H

#include "stm32f4xx.h"

typedef enum
{
    MISSION_WAIT_START = 0,
    MISSION_RUNNING,
    MISSION_APPROACH,
    MISSION_FINISHED,
    MISSION_FALLBACK_FINISHED,
    MISSION_FAULT_ENCODER,
    MISSION_FAULT_TIMEOUT
} MissionState_t;

typedef struct
{
    volatile MissionState_t state;
    volatile uint32_t elapsed_ms;
    volatile uint32_t final_time_ms;
    volatile float distance_mm;
    volatile uint8_t finish_armed;
    volatile uint8_t finish_pattern_samples;
    volatile uint8_t lf04_black_bits;
    volatile uint8_t lf04_active_count;
    volatile uint8_t speed_fault_mask;
} MissionStatus_t;

extern volatile MissionStatus_t g_mission_status;

void Mission_Init(void);
void Mission_Update10ms(void);
uint32_t Mission_GetDisplayTimeMs(void);

#endif
