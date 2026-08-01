#include "maixcam_uart.h"

#include <string.h>

#define MAIXCAM_RX_RING_SIZE 256U
#define MAIXCAM_FRAME_SIZE    96U

volatile MaixCam_State_t g_maixcam_state;

static volatile uint8_t s_rx_ring[MAIXCAM_RX_RING_SIZE];
static volatile uint16_t s_rx_head;
static volatile uint16_t s_rx_tail;
static volatile MaixCam_Command_t s_pending_command;

static void MaixCam_UART_SendChar(char c)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(USART1, (uint16_t)(uint8_t)c);
}

static void MaixCam_UART_SendString(const char *text)
{
    while (*text != '\0')
    {
        MaixCam_UART_SendChar(*text++);
    }
}

static uint8_t ParseTaskNumber(const char *frame, const char *prefix)
{
    uint32_t prefix_length = (uint32_t)strlen(prefix);
    char value;

    if (strncmp(frame, prefix, prefix_length) != 0)
    {
        return 0U;
    }
    value = frame[prefix_length];
    if ((value < '1') || (value > '6') || (frame[prefix_length + 1U] != '*'))
    {
        return 0U;
    }
    return (uint8_t)(value - '0');
}

static int32_t ParseCentiCm(const char *text)
{
    int32_t sign = 1;
    int32_t integer = 0;
    int32_t fraction = 0;
    uint8_t fraction_digits = 0U;

    if (*text == '-')
    {
        sign = -1;
        text++;
    }
    else if (*text == '+')
    {
        text++;
    }

    while ((*text >= '0') && (*text <= '9'))
    {
        integer = integer * 10 + (int32_t)(*text - '0');
        text++;
    }
    if (*text == '.')
    {
        text++;
        while ((*text >= '0') && (*text <= '9') && (fraction_digits < 2U))
        {
            fraction = fraction * 10 + (int32_t)(*text - '0');
            fraction_digits++;
            text++;
        }
    }
    if (fraction_digits == 0U)
    {
        fraction = 0;
    }
    else if (fraction_digits == 1U)
    {
        fraction *= 10;
    }
    return sign * (integer * 100 + fraction);
}

static uint32_t ParseUnsigned(const char *text)
{
    uint32_t value = 0U;
    while ((*text >= '0') && (*text <= '9'))
    {
        value = value * 10U + (uint32_t)(*text - '0');
        text++;
    }
    return value;
}

static void ParseBallFrame(const char *frame)
{
    const char *position;
    const char *timestamp;
    uint8_t comma_count = 0U;
    const char *cursor;

    if (strncmp(frame, "$BALL,", 6U) != 0)
    {
        return;
    }
    if ((frame[6] != '0') && (frame[6] != '1'))
    {
        return;
    }

    g_maixcam_state.ball_valid = (uint8_t)(frame[6] == '1');
    position = frame + 8U;
    g_maixcam_state.ball_position_centi_cm =
        (g_maixcam_state.ball_valid != 0U) ? ParseCentiCm(position) : 0;

    /* Timestamp is the fifth comma-separated field. */
    timestamp = 0;
    for (cursor = frame; (*cursor != '\0') && (*cursor != '*'); cursor++)
    {
        if (*cursor == ',')
        {
            comma_count++;
            if (comma_count == 5U)
            {
                timestamp = cursor + 1;
                break;
            }
        }
    }
    if (timestamp != 0)
    {
        g_maixcam_state.ball_timestamp_ms = ParseUnsigned(timestamp);
    }
}

static void ParseFrame(const char *frame)
{
    uint8_t task;

    g_maixcam_state.received_frames++;
    task = ParseTaskNumber(frame, "$TASK,");
    if (task != 0U)
    {
        g_maixcam_state.selected_task = task;
        s_pending_command = MAIXCAM_CMD_TASK;
        MaixCam_UART_SendString("$ACK,TASK,");
        MaixCam_UART_SendChar((char)('0' + task));
        MaixCam_UART_SendString("*\n");
        return;
    }

    task = ParseTaskNumber(frame, "$RUN,");
    if (task != 0U)
    {
        g_maixcam_state.selected_task = task;
        s_pending_command = MAIXCAM_CMD_RUN;
        MaixCam_UART_SendString("$ACK,RUN,");
        MaixCam_UART_SendChar((char)('0' + task));
        MaixCam_UART_SendString("*\n");
        return;
    }

    if (strcmp(frame, "$STOP*") == 0)
    {
        s_pending_command = MAIXCAM_CMD_STOP;
        MaixCam_UART_SendString("$ACK,STOP*\n");
        return;
    }

    ParseBallFrame(frame);
}

void MaixCam_UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    memset((void *)&g_maixcam_state, 0, sizeof(g_maixcam_state));
    g_maixcam_state.selected_task = 1U;
    s_rx_head = 0U;
    s_rx_tail = 0U;
    s_pending_command = MAIXCAM_CMD_NONE;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOA, &gpio);

    USART_StructInit(&usart);
    usart.USART_BaudRate = 115200U;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &usart);

    nvic.NVIC_IRQChannel = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 2U;
    nvic.NVIC_IRQChannelSubPriority = 1U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);
    MaixCam_UART_SendString("$READY,STM32F407VE*\n");
}

void MaixCam_UART_RxIRQByte(uint8_t byte)
{
    uint16_t next = (uint16_t)((s_rx_head + 1U) % MAIXCAM_RX_RING_SIZE);
    if (next == s_rx_tail)
    {
        g_maixcam_state.overflow_count++;
        return;
    }
    s_rx_ring[s_rx_head] = byte;
    s_rx_head = next;
}

void MaixCam_UART_Process(void)
{
    static char frame[MAIXCAM_FRAME_SIZE];
    static uint16_t frame_length = 0U;
    static uint8_t collecting = 0U;
    uint8_t byte;

    while (s_rx_tail != s_rx_head)
    {
        byte = s_rx_ring[s_rx_tail];
        s_rx_tail = (uint16_t)((s_rx_tail + 1U) % MAIXCAM_RX_RING_SIZE);

        if (byte == '$')
        {
            collecting = 1U;
            frame_length = 0U;
            frame[frame_length++] = '$';
            continue;
        }
        if (collecting == 0U)
        {
            continue;
        }
        if (frame_length >= (MAIXCAM_FRAME_SIZE - 1U))
        {
            collecting = 0U;
            frame_length = 0U;
            g_maixcam_state.overflow_count++;
            continue;
        }
        frame[frame_length++] = (char)byte;
        if (byte == '*')
        {
            frame[frame_length] = '\0';
            ParseFrame(frame);
            collecting = 0U;
            frame_length = 0U;
        }
    }
}

MaixCam_Command_t MaixCam_UART_TakeCommand(uint8_t *task)
{
    MaixCam_Command_t command;

    __disable_irq();
    command = s_pending_command;
    s_pending_command = MAIXCAM_CMD_NONE;
    if (task != 0)
    {
        *task = g_maixcam_state.selected_task;
    }
    __enable_irq();
    return command;
}
