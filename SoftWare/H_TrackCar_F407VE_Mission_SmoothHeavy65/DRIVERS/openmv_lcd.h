#ifndef __OPENMV_LCD_H
#define __OPENMV_LCD_H

#include "stm32f4xx.h"

/* OpenMV LCD Shield Rev 2 / ST7735R, landscape 160 x 128 RGB565. */
void OpenMV_LCD_Init(void);
void OpenMV_LCD_ShowSpeedDiagnostics(const int16_t target[4],
                                     const int16_t measured[4],
                                     const int16_t pwm[4],
                                     uint8_t reached_mask,
                                     uint8_t fault_mask,
                                     uint32_t elapsed_ms,
                                     uint8_t running,
                                     uint8_t selected_task,
                                     int32_t ball_position_centi_cm,
                                     int32_t ball_target_centi_cm,
                                     uint16_t servo_pulse_us,
                                     uint8_t vision_validity);

#endif
