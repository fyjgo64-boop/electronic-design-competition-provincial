#ifndef __H_MISSION_H
#define __H_MISSION_H

#include "stm32f4xx.h"

typedef enum
{
    H_MISSION_READY = 0,
    H_MISSION_ARMED,
    H_MISSION_RUNNING,
    H_MISSION_COMPLETE,
    H_MISSION_STOPPED,
    H_MISSION_FAULT_VISION,
    H_MISSION_FAULT_MOTOR,
    H_MISSION_FAULT_TIMEOUT,
    H_MISSION_FAULT_LINE
} HMission_Mode_t;

typedef struct
{
    volatile uint8_t selected_task;
    volatile HMission_Mode_t mode;
    volatile uint8_t armed;
    volatile uint8_t task3_phase;
    volatile uint8_t start_zone_left;
    volatile uint8_t finish_detected;
    volatile uint8_t sensor_black_bits;
    volatile uint8_t sensor_active_count;
    volatile int16_t line_correction;
    volatile int16_t gyro_correction;
    volatile int16_t left_target;
    volatile int16_t right_target;
    volatile int32_t task6_target_centi_cm;
    volatile uint32_t start_ms;
    volatile uint32_t elapsed_ms;
    volatile uint16_t settle_cycles;
    volatile uint16_t leave_cycles;
    volatile uint16_t finish_cycles;
} HMission_State_t;

extern volatile HMission_State_t g_h_mission_state;

void HMission_Init(void);
void HMission_ProcessCommands(void);
void HMission_PhysicalStart(void);
void HMission_Update10ms(void);
uint8_t HMission_IsRunning(void);

#endif
