#ifndef __MAIXCAM_UART_H
#define __MAIXCAM_UART_H

#include "stm32f4xx.h"

typedef enum
{
    MAIXCAM_CMD_NONE = 0,
    MAIXCAM_CMD_TASK,
    MAIXCAM_CMD_RUN,
    MAIXCAM_CMD_STOP,
    MAIXCAM_CMD_TARGET
} MaixCam_Command_t;

typedef struct
{
    volatile uint8_t selected_task;
    volatile uint8_t ball_validity; /* 0=lost, 1=measured, 2=short fallback */
    volatile int32_t ball_position_centi_cm;
    volatile int32_t ball_velocity_centi_cm_s;
    volatile uint16_t ball_score_milli;
    volatile int32_t target_position_centi_cm;
    volatile uint32_t ball_timestamp_ms;
    volatile uint32_t last_ball_rx_local_ms;
    volatile uint32_t received_frames;
    volatile uint32_t overflow_count;
} MaixCam_State_t;

extern volatile MaixCam_State_t g_maixcam_state;

/* USART1: PA9=TX -> MaixCAM2 A22, PA10=RX <- MaixCAM2 A21, common GND. */
void MaixCam_UART_Init(void);
void MaixCam_UART_Process(void);
void MaixCam_UART_RxIRQByte(uint8_t byte);
MaixCam_Command_t MaixCam_UART_TakeCommand(uint8_t *task);
uint8_t MaixCam_UART_BallFresh(uint32_t now_ms, uint32_t maximum_age_ms);

#endif
