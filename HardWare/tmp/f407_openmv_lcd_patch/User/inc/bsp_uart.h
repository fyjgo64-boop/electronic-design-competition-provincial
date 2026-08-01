#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>
#include "stm32f4xx_usart.h"

void BSP_UART_Init(void);
void BSP_UART_WriteByte(USART_TypeDef *uart, uint8_t byte);
void BSP_UART_Write(USART_TypeDef *uart, const uint8_t *data, uint16_t length);
void BSP_UART_WriteString(USART_TypeDef *uart, const char *text);
uint8_t BSP_UART_ReadByte(USART_TypeDef *uart, uint8_t *byte);
void BSP_UART_IRQHandler(USART_TypeDef *uart);

#endif
