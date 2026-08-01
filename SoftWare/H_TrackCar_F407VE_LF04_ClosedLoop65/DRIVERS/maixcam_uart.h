#ifndef __MAIXCAM_UART_H
#define __MAIXCAM_UART_H

#include "stm32f4xx.h"

typedef enum
{
    MAIXCAM_CMD_NONE = 0,
    MAIXCAM_CMD_TASK,
    MAIXCAM_CMD_RUN,
    MAIXCAM_CMD_STOP
} MaixCam_Command_t;

typedef struct
{
    volatile uint8_t selected_task;
    volatile uint8_t ball_valid;
    volatile int32_t ball_position_centi_cm;
    volatile uint32_t ball_timestamp_ms;
    volatile uint32_t received_frames;
    volatile uint32_t overflow_count;
} MaixCam_State_t;

extern volatile MaixCam_State_t g_maixcam_state;

/* USART1: PA9=TX, PA10=RX, 115200 8N1. */
void MaixCam_UART_Init(void);
void MaixCam_UART_Process(void);
void MaixCam_UART_RxIRQByte(uint8_t byte);
MaixCam_Command_t MaixCam_UART_TakeCommand(uint8_t *task);

#endif
