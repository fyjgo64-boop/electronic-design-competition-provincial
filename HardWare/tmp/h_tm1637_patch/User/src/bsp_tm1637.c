#include "bsp_tm1637.h"
#include "board_config.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"

#define TM1637_CMD_DATA_AUTO       0x40U
#define TM1637_CMD_ADDRESS         0xC0U
#define TM1637_CMD_DISPLAY_ON      0x88U
#define TM1637_SEG_DP              0x80U
#define TM1637_SEG_DASH            0x40U
#define TM1637_SEG_BLANK           0x00U

static const uint8_t s_digit_segments[10] = {
    0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
    0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
};

static uint8_t s_brightness = TM1637_DEFAULT_BRIGHTNESS;
static uint8_t s_present;

static void tm1637_delay_us(uint32_t delay_us)
{
    uint32_t cycles = (SystemCoreClock / 1000000U) * delay_us;
    uint32_t start = DWT->CYCCNT;

    while ((uint32_t)(DWT->CYCCNT - start) < cycles) {
    }
}

/*
 * The module has pull-ups to its 5 V VCC.  Both pins therefore remain
 * open-drain: writing a 1 only releases the bus, it never drives 3.3 V.
 */
static void tm1637_clk(uint8_t high)
{
    if (high != 0U) {
        GPIO_SetBits(TM1637_GPIO, TM1637_CLK_PIN);
    } else {
        GPIO_ResetBits(TM1637_GPIO, TM1637_CLK_PIN);
    }
}

static void tm1637_dio(uint8_t high)
{
    if (high != 0U) {
        GPIO_SetBits(TM1637_GPIO, TM1637_DIO_PIN);
    } else {
        GPIO_ResetBits(TM1637_GPIO, TM1637_DIO_PIN);
    }
}

static void tm1637_start(void)
{
    tm1637_clk(1U);
    tm1637_dio(1U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    tm1637_dio(0U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    tm1637_clk(0U);
}

static void tm1637_stop(void)
{
    tm1637_clk(0U);
    tm1637_dio(0U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    tm1637_clk(1U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    tm1637_dio(1U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
}

static uint8_t tm1637_write_byte(uint8_t value)
{
    uint8_t bit;
    uint8_t acknowledged;

    for (bit = 0U; bit < 8U; ++bit) {
        tm1637_clk(0U);
        tm1637_dio((uint8_t)(value & 0x01U));
        tm1637_delay_us(TM1637_HALF_CLOCK_US);
        tm1637_clk(1U);
        tm1637_delay_us(TM1637_HALF_CLOCK_US);
        value >>= 1U;
    }

    tm1637_clk(0U);
    tm1637_dio(1U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    tm1637_clk(1U);
    tm1637_delay_us(TM1637_HALF_CLOCK_US);
    acknowledged =
        (GPIO_ReadInputDataBit(TM1637_GPIO, TM1637_DIO_PIN) == Bit_RESET) ?
        1U : 0U;
    tm1637_clk(0U);
    tm1637_dio(0U);
    return acknowledged;
}

static void tm1637_write_segments(const uint8_t segments[4])
{
    uint8_t acknowledged = 1U;
    uint8_t index;

    tm1637_start();
    acknowledged &= tm1637_write_byte(TM1637_CMD_DATA_AUTO);
    tm1637_stop();

    tm1637_start();
    acknowledged &= tm1637_write_byte(TM1637_CMD_ADDRESS);
    for (index = 0U; index < 4U; ++index) {
        acknowledged &= tm1637_write_byte(segments[index]);
    }
    tm1637_stop();

    tm1637_start();
    acknowledged &= tm1637_write_byte(
        (uint8_t)(TM1637_CMD_DISPLAY_ON | (s_brightness & 0x07U)));
    tm1637_stop();
    s_present = acknowledged;
}

void BSP_TM1637_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(TM1637_GPIO_CLK, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = TM1637_CLK_PIN | TM1637_DIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    gpio.GPIO_OType = GPIO_OType_OD;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(TM1637_GPIO, &gpio);
    GPIO_SetBits(TM1637_GPIO, TM1637_CLK_PIN | TM1637_DIO_PIN);

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    BSP_TM1637_Clear();
}

void BSP_TM1637_SetBrightness(uint8_t brightness)
{
    s_brightness = (brightness > 7U) ? 7U : brightness;
}

void BSP_TM1637_ShowElapsedMs(uint32_t elapsed_ms)
{
    uint32_t centiseconds = elapsed_ms / 10U;
    uint8_t segments[4];

    if (centiseconds > 9999U) {
        centiseconds = 9999U;
    }
    segments[0] = s_digit_segments[(centiseconds / 1000U) % 10U];
    segments[1] = (uint8_t)(
        s_digit_segments[(centiseconds / 100U) % 10U] | TM1637_SEG_DP);
    segments[2] = s_digit_segments[(centiseconds / 10U) % 10U];
    segments[3] = s_digit_segments[centiseconds % 10U];
    tm1637_write_segments(segments);
}

void BSP_TM1637_ShowMode(uint8_t mode)
{
    uint8_t segments[4];

    segments[0] = 0x78U; /* t */
    segments[1] = TM1637_SEG_DASH;
    segments[2] = s_digit_segments[(mode / 10U) % 10U];
    segments[3] = s_digit_segments[mode % 10U];
    tm1637_write_segments(segments);
}

void BSP_TM1637_ShowError(void)
{
    uint8_t segments[4];

    segments[0] = 0x79U; /* E */
    segments[1] = 0x50U; /* r */
    segments[2] = 0x50U; /* r */
    segments[3] = TM1637_SEG_BLANK;
    tm1637_write_segments(segments);
}

void BSP_TM1637_Clear(void)
{
    uint8_t segments[4] = {
        TM1637_SEG_BLANK, TM1637_SEG_BLANK,
        TM1637_SEG_BLANK, TM1637_SEG_BLANK
    };

    tm1637_write_segments(segments);
}

uint8_t BSP_TM1637_IsPresent(void)
{
    return s_present;
}
