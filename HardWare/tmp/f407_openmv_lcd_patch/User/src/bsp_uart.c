#include "bsp_uart.h"
#include "board_config.h"
#include "misc.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"

#define UART_RX_BUFFER_SIZE 256U

typedef struct {
    volatile uint16_t head;
    volatile uint16_t tail;
    uint8_t data[UART_RX_BUFFER_SIZE];
} UartRxBuffer;

static UartRxBuffer s_maixcam_rx;
static UartRxBuffer s_hwt101_rx;

static UartRxBuffer *uart_buffer(USART_TypeDef *uart)
{
    return (uart == USART1) ? &s_maixcam_rx : &s_hwt101_rx;
}

static void uart_configure(USART_TypeDef *uart, uint32_t baudrate)
{
    USART_InitTypeDef config;
    USART_StructInit(&config);
    config.USART_BaudRate = baudrate;
    config.USART_WordLength = USART_WordLength_8b;
    config.USART_StopBits = USART_StopBits_1;
    config.USART_Parity = USART_Parity_No;
    config.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    config.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(uart, &config);
    USART_ITConfig(uart, USART_IT_RXNE, ENABLE);
    USART_Cmd(uart, ENABLE);
}

void BSP_UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    NVIC_InitTypeDef nvic;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_USART2);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    gpio.GPIO_Pin = MAIXCAM_TX_PIN | MAIXCAM_RX_PIN |
                    HWT101_TX_PIN | HWT101_RX_PIN;
    GPIO_Init(GPIOA, &gpio);

    uart_configure(MAIXCAM_UART, MAIXCAM2_BAUDRATE);
    uart_configure(HWT101_UART, HWT101_BAUDRATE);

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    nvic.NVIC_IRQChannelPreemptionPriority = 2U;
    nvic.NVIC_IRQChannelSubPriority = 0U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    nvic.NVIC_IRQChannel = USART1_IRQn;
    NVIC_Init(&nvic);
    nvic.NVIC_IRQChannelSubPriority = 1U;
    nvic.NVIC_IRQChannel = USART2_IRQn;
    NVIC_Init(&nvic);
}

void BSP_UART_WriteByte(USART_TypeDef *uart, uint8_t byte)
{
    while (USART_GetFlagStatus(uart, USART_FLAG_TXE) == RESET) {
    }
    USART_SendData(uart, byte);
}

void BSP_UART_Write(USART_TypeDef *uart, const uint8_t *data, uint16_t length)
{
    uint16_t i;
    if (data == 0) {
        return;
    }
    for (i = 0U; i < length; ++i) {
        BSP_UART_WriteByte(uart, data[i]);
    }
}

void BSP_UART_WriteString(USART_TypeDef *uart, const char *text)
{
    if (text == 0) {
        return;
    }
    while (*text != '\0') {
        BSP_UART_WriteByte(uart, (uint8_t)*text);
        ++text;
    }
}

uint8_t BSP_UART_ReadByte(USART_TypeDef *uart, uint8_t *byte)
{
    UartRxBuffer *buffer = uart_buffer(uart);
    if ((byte == 0) || (buffer->head == buffer->tail)) {
        return 0U;
    }
    *byte = buffer->data[buffer->tail];
    buffer->tail = (uint16_t)((buffer->tail + 1U) % UART_RX_BUFFER_SIZE);
    return 1U;
}

void BSP_UART_IRQHandler(USART_TypeDef *uart)
{
    UartRxBuffer *buffer = uart_buffer(uart);
    uint16_t next;
    uint8_t byte;

    if (USART_GetITStatus(uart, USART_IT_RXNE) != RESET) {
        byte = (uint8_t)USART_ReceiveData(uart);
        next = (uint16_t)((buffer->head + 1U) % UART_RX_BUFFER_SIZE);
        if (next != buffer->tail) {
            buffer->data[buffer->head] = byte;
            buffer->head = next;
        }
    }
}
