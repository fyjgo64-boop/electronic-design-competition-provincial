#include "hwt101.h"

#define HWT101_FRAME_HEADER       0x55U
#define HWT101_FRAME_GYRO         0x52U
#define HWT101_FRAME_ANGLE        0x53U
#define HWT101_FRAME_LENGTH       11U

volatile HWT101_Data_t g_hwt101_data;

static uint8_t s_frame[HWT101_FRAME_LENGTH];
static uint8_t s_frame_index = 0U;

static int16_t HWT101_ReadInt16LE(const uint8_t *data)
{
    return (int16_t)(((uint16_t)data[1] << 8) | (uint16_t)data[0]);
}

static void HWT101_DecodeFrame(const uint8_t *frame)
{
    int16_t temperature;

    g_hwt101_data.last_frame_type = frame[1];
    g_hwt101_data.valid_frame_count++;
    g_hwt101_data.online = 1U;

    if (frame[1] == HWT101_FRAME_GYRO)
    {
        g_hwt101_data.gyro_x_raw = HWT101_ReadInt16LE(&frame[2]);
        g_hwt101_data.gyro_y_raw = HWT101_ReadInt16LE(&frame[4]);
        g_hwt101_data.gyro_z_raw = HWT101_ReadInt16LE(&frame[6]);
        temperature = HWT101_ReadInt16LE(&frame[8]);
        g_hwt101_data.temperature_raw = temperature;

        /* WIT standard 0x52 packet: raw / 32768 * 2000 deg/s. */
        g_hwt101_data.gyro_z_dps =
            ((float)g_hwt101_data.gyro_z_raw * 2000.0f) / 32768.0f;
        g_hwt101_data.temperature_c = (float)temperature / 100.0f;
        g_hwt101_data.gyro_frame_count++;
    }
    else if (frame[1] == HWT101_FRAME_ANGLE)
    {
        g_hwt101_data.roll_raw = HWT101_ReadInt16LE(&frame[2]);
        g_hwt101_data.pitch_raw = HWT101_ReadInt16LE(&frame[4]);
        g_hwt101_data.yaw_raw = HWT101_ReadInt16LE(&frame[6]);
        temperature = HWT101_ReadInt16LE(&frame[8]);
        g_hwt101_data.temperature_raw = temperature;

        g_hwt101_data.yaw_deg =
            ((float)g_hwt101_data.yaw_raw * 180.0f) / 32768.0f;
        g_hwt101_data.temperature_c = (float)temperature / 100.0f;
        g_hwt101_data.angle_frame_count++;
    }
}

static void HWT101_ParseByte(uint8_t data)
{
    uint8_t index;
    uint8_t checksum = 0U;

    if (s_frame_index == 0U)
    {
        if (data == HWT101_FRAME_HEADER)
        {
            s_frame[0] = data;
            s_frame_index = 1U;
        }
        return;
    }

    s_frame[s_frame_index++] = data;
    if (s_frame_index < HWT101_FRAME_LENGTH)
    {
        return;
    }

    for (index = 0U; index < (HWT101_FRAME_LENGTH - 1U); index++)
    {
        checksum = (uint8_t)(checksum + s_frame[index]);
    }

    if (checksum == s_frame[HWT101_FRAME_LENGTH - 1U])
    {
        HWT101_DecodeFrame(s_frame);
    }
    else
    {
        g_hwt101_data.checksum_error_count++;
    }
    s_frame_index = 0U;
}

void HWT101_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    g_hwt101_data.rx_byte_count = 0U;
    g_hwt101_data.valid_frame_count = 0U;
    g_hwt101_data.gyro_frame_count = 0U;
    g_hwt101_data.angle_frame_count = 0U;
    g_hwt101_data.checksum_error_count = 0U;
    g_hwt101_data.uart_error_count = 0U;
    g_hwt101_data.last_frame_type = 0U;
    g_hwt101_data.online = 0U;
    g_hwt101_data.gyro_z_dps = 0.0f;
    g_hwt101_data.yaw_deg = 0.0f;
    g_hwt101_data.temperature_c = 0.0f;
    s_frame_index = 0U;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_USART2);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOA, &gpio);

    USART_StructInit(&usart);
    usart.USART_BaudRate = HWT101_UART_BAUDRATE;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART2, &usart);

    nvic.NVIC_IRQChannel = USART2_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 1U;
    nvic.NVIC_IRQChannelSubPriority = 1U;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART2, ENABLE);
}

void HWT101_SendByte(uint8_t data)
{
    while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(USART2, data);
}

void USART2_IRQHandler(void)
{
    uint16_t status;
    uint8_t data;

    status = USART2->SR;
    if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) != 0U)
    {
        g_hwt101_data.uart_error_count++;
    }

    if ((status & USART_SR_RXNE) != 0U)
    {
        data = (uint8_t)USART2->DR;
        g_hwt101_data.rx_byte_count++;
        HWT101_ParseByte(data);
    }
    else if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) != 0U)
    {
        (void)USART2->DR;
    }
}
