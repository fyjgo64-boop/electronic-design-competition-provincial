#ifndef __HWT101_H
#define __HWT101_H

#include "stm32f4xx.h"

#define HWT101_UART_BAUDRATE  9600U

typedef struct
{
    volatile uint32_t rx_byte_count;
    volatile uint32_t valid_frame_count;
    volatile uint32_t gyro_frame_count;
    volatile uint32_t angle_frame_count;
    volatile uint32_t checksum_error_count;
    volatile uint32_t uart_error_count;
    volatile uint8_t last_frame_type;
    volatile uint8_t online;

    volatile int16_t gyro_x_raw;
    volatile int16_t gyro_y_raw;
    volatile int16_t gyro_z_raw;
    volatile int16_t roll_raw;
    volatile int16_t pitch_raw;
    volatile int16_t yaw_raw;
    volatile int16_t temperature_raw;

    volatile float gyro_z_dps;
    volatile float yaw_deg;
    volatile float temperature_c;
} HWT101_Data_t;

extern volatile HWT101_Data_t g_hwt101_data;

void HWT101_Init(void);
void HWT101_SendByte(uint8_t data);

#endif
