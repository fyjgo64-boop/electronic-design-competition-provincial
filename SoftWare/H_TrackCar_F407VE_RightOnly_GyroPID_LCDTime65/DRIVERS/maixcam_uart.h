#ifndef __MAIXCAM_UART_H
#define __MAIXCAM_UART_H

#include "stm32f4xx.h"

typedef enum
{
    MAIXCAM_CMD_NONE = 0,
    MAIXCAM_CMD_TASK,
    MAIXCAM_CMD_RUN,
    MAIXCAM_CMD_STOP,
    MAIXCAM_CMD_TARGET,
    MAIXCAM_CMD_SERVO_US,
    MAIXCAM_CMD_SERVO_ANGLE
} MaixCam_Command_t;

typedef struct
{
    volatile uint8_t selected_task;
    volatile uint8_t ball_validity; /* 0=lost, 1=measurement, 2=fallback/prediction */
    volatile int32_t ball_position_centi_cm;
    volatile int32_t ball_velocity_centi_cm_s;
    volatile uint16_t ball_score_milli;
    volatile int32_t target_position_centi_cm;
    volatile uint32_t ball_timestamp_ms;
    volatile uint32_t last_ball_rx_local_ms;
    volatile uint32_t last_any_rx_local_ms;
    volatile uint32_t received_frames;
    volatile uint32_t rx_overflow_count;
    volatile uint32_t command_overflow_count;
    volatile uint32_t uart_error_count;
} MaixCam_State_t;

extern volatile MaixCam_State_t g_maixcam_state;

/*
 * Official 3.3 V TTL connection, 115200 8N1:
 * PA9  USART1_TX -> MaixCAM2 A22 UART4_RX
 * PA10 USART1_RX <- MaixCAM2 A21 UART4_TX
 * GND             -- common signal ground
 */
void MaixCam_UART_Init(void);
void MaixCam_UART_Process(void);
void MaixCam_UART_SendString(const char *text);
void MaixCam_UART_SendMissionStatus(uint8_t task, uint8_t mission_state,
                                    uint32_t elapsed_ms, uint8_t ball_valid,
                                    int32_t ball_position_centi_cm);
MaixCam_Command_t MaixCam_UART_TakeCommand(uint8_t *task, int32_t *value);
uint8_t MaixCam_UART_BallFresh(uint32_t now_ms, uint32_t maximum_age_ms);

#endif
