#include "tm1637.h"
#include "delay.h"

#define TM1637_GPIO_PORT       GPIOC
#define TM1637_CLK_PIN         GPIO_Pin_4
#define TM1637_DIO_PIN         GPIO_Pin_5
#define TM1637_BIT_DELAY_US     3U

volatile uint32_t g_tm1637_ack_error_count = 0UL;

static uint8_t s_brightness = TM1637_BRIGHTNESS_DEFAULT;

static const uint8_t s_digit_segments[10] =
{
    0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
    0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
};

static void TM1637_Delay(void)
{
    delay_us(TM1637_BIT_DELAY_US);
}

static void TM1637_CLK_Low(void)
{
    GPIO_ResetBits(TM1637_GPIO_PORT, TM1637_CLK_PIN);
}

static void TM1637_CLK_Release(void)
{
    GPIO_SetBits(TM1637_GPIO_PORT, TM1637_CLK_PIN);
}

static void TM1637_DIO_Low(void)
{
    GPIO_ResetBits(TM1637_GPIO_PORT, TM1637_DIO_PIN);
}

static void TM1637_DIO_Release(void)
{
    GPIO_SetBits(TM1637_GPIO_PORT, TM1637_DIO_PIN);
}

static void TM1637_Start(void)
{
    TM1637_DIO_Release();
    TM1637_CLK_Release();
    TM1637_Delay();
    TM1637_DIO_Low();
    TM1637_Delay();
    TM1637_CLK_Low();
}

static void TM1637_Stop(void)
{
    TM1637_CLK_Low();
    TM1637_DIO_Low();
    TM1637_Delay();
    TM1637_CLK_Release();
    TM1637_Delay();
    TM1637_DIO_Release();
    TM1637_Delay();
}

static uint8_t TM1637_WriteByte(uint8_t value)
{
    uint8_t bit_index;
    uint8_t acknowledged;

    for (bit_index = 0U; bit_index < 8U; bit_index++)
    {
        TM1637_CLK_Low();
        if ((value & 0x01U) != 0U)
        {
            TM1637_DIO_Release();
        }
        else
        {
            TM1637_DIO_Low();
        }
        TM1637_Delay();
        TM1637_CLK_Release();
        TM1637_Delay();
        value >>= 1;
    }

    TM1637_CLK_Low();
    TM1637_DIO_Release();
    TM1637_Delay();
    TM1637_CLK_Release();
    TM1637_Delay();
    acknowledged =
        (GPIO_ReadInputDataBit(TM1637_GPIO_PORT, TM1637_DIO_PIN) == Bit_RESET) ?
        1U : 0U;
    TM1637_CLK_Low();
    TM1637_Delay();

    if (acknowledged == 0U)
    {
        g_tm1637_ack_error_count++;
    }
    return acknowledged;
}

static void TM1637_WriteSegments(const uint8_t segments[4])
{
    uint8_t index;

    TM1637_Start();
    TM1637_WriteByte(0x40U);
    TM1637_Stop();

    TM1637_Start();
    TM1637_WriteByte(0xC0U);
    for (index = 0U; index < 4U; index++)
    {
        TM1637_WriteByte(segments[index]);
    }
    TM1637_Stop();

    TM1637_Start();
    TM1637_WriteByte((uint8_t)(0x88U | s_brightness));
    TM1637_Stop();
}

void TM1637_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = TM1637_CLK_PIN | TM1637_DIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_OD;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    GPIO_Init(TM1637_GPIO_PORT, &gpio);

    TM1637_CLK_Release();
    TM1637_DIO_Release();
    g_tm1637_ack_error_count = 0UL;
    s_brightness = TM1637_BRIGHTNESS_DEFAULT;
    TM1637_Clear();
}

void TM1637_SetBrightness(uint8_t brightness)
{
    if (brightness > 7U)
    {
        brightness = 7U;
    }
    s_brightness = brightness;
}

void TM1637_ShowTimeMs(uint32_t time_ms)
{
    uint32_t centiseconds;
    uint32_t seconds;
    uint8_t segments[4];

    centiseconds = time_ms / 10UL;
    if (centiseconds > 9999UL)
    {
        centiseconds = 9999UL;
    }

    seconds = centiseconds / 100UL;
    centiseconds %= 100UL;

    segments[0] = s_digit_segments[(seconds / 10UL) % 10UL];
    segments[1] = (uint8_t)
        (s_digit_segments[seconds % 10UL] | 0x80U);
    segments[2] = s_digit_segments[(centiseconds / 10UL) % 10UL];
    segments[3] = s_digit_segments[centiseconds % 10UL];
    TM1637_WriteSegments(segments);
}

void TM1637_ShowDashes(void)
{
    uint8_t segments[4] = {0x40U, 0x40U, 0x40U, 0x40U};
    TM1637_WriteSegments(segments);
}

void TM1637_Clear(void)
{
    uint8_t segments[4] = {0U, 0U, 0U, 0U};
    TM1637_WriteSegments(segments);
}
