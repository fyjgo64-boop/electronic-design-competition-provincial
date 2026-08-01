#include "maixcam_uart.h"

#include <string.h>

#include "timebase.h"

#define MAIXCAM_RX_RING_SIZE          256U
#define MAIXCAM_FRAME_SIZE            128U
#define MAIXCAM_COMMAND_QUEUE_SIZE      8U

typedef struct
{
    MaixCam_Command_t command;
    uint8_t task;
    int32_t value;
} MaixCam_QueuedCommand_t;

volatile MaixCam_State_t g_maixcam_state;

static volatile uint8_t s_rx_ring[MAIXCAM_RX_RING_SIZE];
static volatile uint16_t s_rx_head;
static volatile uint16_t s_rx_tail;
static MaixCam_QueuedCommand_t s_command_queue[MAIXCAM_COMMAND_QUEUE_SIZE];
static uint8_t s_command_head;
static uint8_t s_command_tail;

static void MaixCam_SendChar(char value)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) { }
    USART_SendData(USART1, (uint16_t)(uint8_t)value);
}

void MaixCam_UART_SendString(const char *text)
{
    if (text == 0) return;
    while (*text != '\0') MaixCam_SendChar(*text++);
}

static char *AppendUnsigned(char *dst, uint32_t value)
{
    char reverse[10];
    uint8_t length = 0U;

    do
    {
        reverse[length++] = (char)('0' + value % 10UL);
        value /= 10UL;
    } while ((value != 0UL) && (length < sizeof(reverse)));
    while (length != 0U) *dst++ = reverse[--length];
    return dst;
}

static char *AppendFixed100(char *dst, int32_t value)
{
    uint32_t magnitude;

    if (value < 0)
    {
        *dst++ = '-';
        magnitude = (uint32_t)(-value);
    }
    else
    {
        *dst++ = '+';
        magnitude = (uint32_t)value;
    }
    dst = AppendUnsigned(dst, magnitude / 100UL);
    *dst++ = '.';
    *dst++ = (char)('0' + (magnitude / 10UL) % 10UL);
    *dst++ = (char)('0' + magnitude % 10UL);
    return dst;
}

void MaixCam_UART_SendMissionStatus(uint8_t task, uint8_t mission_state,
                                    uint32_t elapsed_ms, uint8_t ball_valid,
                                    int32_t ball_position_centi_cm)
{
    char frame[64];
    char *cursor = frame;
    const char prefix[] = "$STATE,";
    uint8_t index;

    for (index = 0U; prefix[index] != '\0'; ++index) *cursor++ = prefix[index];
    cursor = AppendUnsigned(cursor, task);
    *cursor++ = ',';
    cursor = AppendUnsigned(cursor, mission_state);
    *cursor++ = ',';
    cursor = AppendUnsigned(cursor, elapsed_ms);
    *cursor++ = ',';
    cursor = AppendUnsigned(cursor, ball_valid);
    *cursor++ = ',';
    cursor = AppendFixed100(cursor, ball_position_centi_cm);
    *cursor++ = '*';
    *cursor++ = '\n';
    *cursor = '\0';
    MaixCam_UART_SendString(frame);
}

static int32_t ParseInteger(const char *text)
{
    int32_t sign = 1;
    int32_t value = 0;

    if (*text == '-') { sign = -1; text++; }
    else if (*text == '+') { text++; }
    while ((*text >= '0') && (*text <= '9'))
    {
        value = value * 10 + (int32_t)(*text - '0');
        text++;
    }
    return sign * value;
}

static int32_t ParseFixed100(const char *text)
{
    int32_t sign = 1;
    int32_t integer = 0;
    int32_t fraction = 0;
    uint8_t digits = 0U;

    if (*text == '-') { sign = -1; text++; }
    else if (*text == '+') { text++; }
    while ((*text >= '0') && (*text <= '9'))
    {
        integer = integer * 10 + (int32_t)(*text - '0');
        text++;
    }
    if (*text == '.')
    {
        text++;
        while ((*text >= '0') && (*text <= '9') && (digits < 2U))
        {
            fraction = fraction * 10 + (int32_t)(*text - '0');
            digits++;
            text++;
        }
    }
    if (digits == 1U) fraction *= 10;
    return sign * (integer * 100 + fraction);
}

static uint32_t ParseUnsigned(const char *text)
{
    uint32_t value = 0UL;
    while ((*text >= '0') && (*text <= '9'))
    {
        value = value * 10UL + (uint32_t)(*text - '0');
        text++;
    }
    return value;
}

static uint16_t ParseScoreMilli(const char *text)
{
    uint32_t value = 0UL;
    uint8_t digits = 0U;

    while ((*text >= '0') && (*text <= '9'))
    {
        value = value * 10UL + (uint32_t)(*text - '0');
        text++;
    }
    value *= 1000UL;
    if (*text == '.')
    {
        text++;
        while ((*text >= '0') && (*text <= '9') && (digits < 3U))
        {
            value += (uint32_t)(*text - '0') *
                ((digits == 0U) ? 100UL : ((digits == 1U) ? 10UL : 1UL));
            digits++;
            text++;
        }
    }
    if (value > 1000UL) value = 1000UL;
    return (uint16_t)value;
}

static const char *NextField(const char *field)
{
    while ((*field != '\0') && (*field != '*') && (*field != ',')) field++;
    return (*field == ',') ? field + 1 : 0;
}

static uint8_t ParseTaskNumber(const char *frame, const char *prefix)
{
    uint32_t length = (uint32_t)strlen(prefix);
    char value;

    if (strncmp(frame, prefix, length) != 0) return 0U;
    value = frame[length];
    if ((value < '1') || (value > '6') || (frame[length + 1U] != '*')) return 0U;
    return (uint8_t)(value - '0');
}

static void QueueCommand(MaixCam_Command_t command, uint8_t task, int32_t value)
{
    uint8_t next;

    /* STOP is safety-critical: discard older UI commands if the queue is full. */
    if (command == MAIXCAM_CMD_STOP) s_command_tail = s_command_head;
    next = (uint8_t)((s_command_head + 1U) % MAIXCAM_COMMAND_QUEUE_SIZE);
    if (next == s_command_tail)
    {
        g_maixcam_state.command_overflow_count++;
        return;
    }
    s_command_queue[s_command_head].command = command;
    s_command_queue[s_command_head].task = task;
    s_command_queue[s_command_head].value = value;
    s_command_head = next;
}

static void ParseBall(const char *frame)
{
    const char *position;
    const char *velocity;
    const char *score;
    const char *timestamp;
    uint8_t validity;

    if (strncmp(frame, "$BALL,", 6U) != 0) return;
    if ((frame[6] < '0') || (frame[6] > '2') || (frame[7] != ',')) return;
    validity = (uint8_t)(frame[6] - '0');
    position = frame + 8U;
    velocity = NextField(position);
    score = (velocity != 0) ? NextField(velocity) : 0;
    timestamp = (score != 0) ? NextField(score) : 0;
    if ((velocity == 0) || (score == 0) || (timestamp == 0)) return;

    g_maixcam_state.ball_validity = validity;
    g_maixcam_state.ball_position_centi_cm =
        (validity != 0U) ? ParseFixed100(position) : 0;
    g_maixcam_state.ball_velocity_centi_cm_s =
        (validity != 0U) ? ParseFixed100(velocity) : 0;
    g_maixcam_state.ball_score_milli =
        (validity != 0U) ? ParseScoreMilli(score) : 0U;
    g_maixcam_state.ball_timestamp_ms = ParseUnsigned(timestamp);
    g_maixcam_state.last_ball_rx_local_ms = Timebase_Millis();
}

static void ParseFrame(const char *frame)
{
    uint8_t task;
    int32_t value;

    g_maixcam_state.received_frames++;
    g_maixcam_state.last_any_rx_local_ms = Timebase_Millis();

    if (strncmp(frame, "$HELLO,", 7U) == 0)
    {
        MaixCam_UART_SendString("$READY,STM32F407VE,H1-H6*\n");
        return;
    }
    task = ParseTaskNumber(frame, "$TASK,");
    if (task != 0U)
    {
        g_maixcam_state.selected_task = task;
        QueueCommand(MAIXCAM_CMD_TASK, task, 0);
        MaixCam_UART_SendString("$ACK,TASK*\n");
        return;
    }
    task = ParseTaskNumber(frame, "$RUN,");
    if (task != 0U)
    {
        g_maixcam_state.selected_task = task;
        QueueCommand(MAIXCAM_CMD_RUN, task, 0);
        MaixCam_UART_SendString("$ACK,RUN,WAIT_PE4*\n");
        return;
    }
    if (strcmp(frame, "$STOP*") == 0)
    {
        QueueCommand(MAIXCAM_CMD_STOP, g_maixcam_state.selected_task, 0);
        MaixCam_UART_SendString("$ACK,STOP*\n");
        return;
    }
    if (strncmp(frame, "$TARGET,", 8U) == 0)
    {
        value = ParseFixed100(frame + 8U);
        if (value < -1150) value = -1150;
        if (value > 1150) value = 1150;
        g_maixcam_state.target_position_centi_cm = value;
        QueueCommand(MAIXCAM_CMD_TARGET, g_maixcam_state.selected_task, value);
        MaixCam_UART_SendString("$ACK,TARGET*\n");
        return;
    }
    if (strncmp(frame, "$SERVO,", 7U) == 0)
    {
        QueueCommand(MAIXCAM_CMD_SERVO_US, g_maixcam_state.selected_task,
                     ParseInteger(frame + 7U));
        MaixCam_UART_SendString("$ACK,SERVO*\n");
        return;
    }
    if (strncmp(frame, "$ANGLE,", 7U) == 0)
    {
        QueueCommand(MAIXCAM_CMD_SERVO_ANGLE, g_maixcam_state.selected_task,
                     ParseInteger(frame + 7U));
        MaixCam_UART_SendString("$ACK,ANGLE*\n");
        return;
    }
    ParseBall(frame);
}

void MaixCam_UART_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    memset((void *)&g_maixcam_state, 0, sizeof(g_maixcam_state));
    g_maixcam_state.selected_task = 2U;
    s_rx_head = 0U;
    s_rx_tail = 0U;
    s_command_head = 0U;
    s_command_tail = 0U;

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
    MaixCam_UART_SendString("$READY,STM32F407VE,H1-H6*\n");
}

void USART1_IRQHandler(void)
{
    uint16_t status = USART1->SR;
    uint8_t byte;
    uint16_t next;

    if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) != 0U)
        g_maixcam_state.uart_error_count++;
    if ((status & USART_SR_RXNE) != 0U)
    {
        byte = (uint8_t)USART1->DR;
        next = (uint16_t)((s_rx_head + 1U) % MAIXCAM_RX_RING_SIZE);
        if (next == s_rx_tail) g_maixcam_state.rx_overflow_count++;
        else
        {
            s_rx_ring[s_rx_head] = byte;
            s_rx_head = next;
        }
    }
    else if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) != 0U)
    {
        (void)USART1->DR;
    }
}

void MaixCam_UART_Process(void)
{
    static char frame[MAIXCAM_FRAME_SIZE];
    static uint16_t length;
    static uint8_t collecting;
    uint8_t byte;

    while (s_rx_tail != s_rx_head)
    {
        byte = s_rx_ring[s_rx_tail];
        s_rx_tail = (uint16_t)((s_rx_tail + 1U) % MAIXCAM_RX_RING_SIZE);
        if (byte == '$')
        {
            collecting = 1U;
            length = 0U;
            frame[length++] = '$';
            continue;
        }
        if (collecting == 0U) continue;
        if (length >= MAIXCAM_FRAME_SIZE - 1U)
        {
            collecting = 0U;
            length = 0U;
            g_maixcam_state.rx_overflow_count++;
            continue;
        }
        frame[length++] = (char)byte;
        if (byte == '*')
        {
            frame[length] = '\0';
            ParseFrame(frame);
            collecting = 0U;
            length = 0U;
        }
    }
}

MaixCam_Command_t MaixCam_UART_TakeCommand(uint8_t *task, int32_t *value)
{
    MaixCam_QueuedCommand_t item;

    if (s_command_tail == s_command_head) return MAIXCAM_CMD_NONE;
    item = s_command_queue[s_command_tail];
    s_command_tail = (uint8_t)((s_command_tail + 1U) % MAIXCAM_COMMAND_QUEUE_SIZE);
    if (task != 0) *task = item.task;
    if (value != 0) *value = item.value;
    return item.command;
}

uint8_t MaixCam_UART_BallFresh(uint32_t now_ms, uint32_t maximum_age_ms)
{
    if (g_maixcam_state.ball_validity == 0U) return 0U;
    return ((uint32_t)(now_ms - g_maixcam_state.last_ball_rx_local_ms) <=
            maximum_age_ms) ? 1U : 0U;
}
