#include "bsp_oled.h"
#include "board_config.h"
#include "bsp_time.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_spi.h"

#define OLED_WIDTH   128U
#define OLED_HEIGHT  64U

static uint8_t s_framebuffer[OLED_WIDTH * OLED_HEIGHT / 8U];

static const uint8_t s_digits[10][5] = {
    {0x3EU, 0x51U, 0x49U, 0x45U, 0x3EU},
    {0x00U, 0x42U, 0x7FU, 0x40U, 0x00U},
    {0x42U, 0x61U, 0x51U, 0x49U, 0x46U},
    {0x21U, 0x41U, 0x45U, 0x4BU, 0x31U},
    {0x18U, 0x14U, 0x12U, 0x7FU, 0x10U},
    {0x27U, 0x45U, 0x45U, 0x45U, 0x39U},
    {0x3CU, 0x4AU, 0x49U, 0x49U, 0x30U},
    {0x01U, 0x71U, 0x09U, 0x05U, 0x03U},
    {0x36U, 0x49U, 0x49U, 0x49U, 0x36U},
    {0x06U, 0x49U, 0x49U, 0x29U, 0x1EU}
};

static const uint8_t s_letters[26][5] = {
    {0x7EU, 0x11U, 0x11U, 0x11U, 0x7EU},
    {0x7FU, 0x49U, 0x49U, 0x49U, 0x36U},
    {0x3EU, 0x41U, 0x41U, 0x41U, 0x22U},
    {0x7FU, 0x41U, 0x41U, 0x22U, 0x1CU},
    {0x7FU, 0x49U, 0x49U, 0x49U, 0x41U},
    {0x7FU, 0x09U, 0x09U, 0x09U, 0x01U},
    {0x3EU, 0x41U, 0x49U, 0x49U, 0x7AU},
    {0x7FU, 0x08U, 0x08U, 0x08U, 0x7FU},
    {0x00U, 0x41U, 0x7FU, 0x41U, 0x00U},
    {0x20U, 0x40U, 0x41U, 0x3FU, 0x01U},
    {0x7FU, 0x08U, 0x14U, 0x22U, 0x41U},
    {0x7FU, 0x40U, 0x40U, 0x40U, 0x40U},
    {0x7FU, 0x02U, 0x0CU, 0x02U, 0x7FU},
    {0x7FU, 0x04U, 0x08U, 0x10U, 0x7FU},
    {0x3EU, 0x41U, 0x41U, 0x41U, 0x3EU},
    {0x7FU, 0x09U, 0x09U, 0x09U, 0x06U},
    {0x3EU, 0x41U, 0x51U, 0x21U, 0x5EU},
    {0x7FU, 0x09U, 0x19U, 0x29U, 0x46U},
    {0x46U, 0x49U, 0x49U, 0x49U, 0x31U},
    {0x01U, 0x01U, 0x7FU, 0x01U, 0x01U},
    {0x3FU, 0x40U, 0x40U, 0x40U, 0x3FU},
    {0x1FU, 0x20U, 0x40U, 0x20U, 0x1FU},
    {0x3FU, 0x40U, 0x38U, 0x40U, 0x3FU},
    {0x63U, 0x14U, 0x08U, 0x14U, 0x63U},
    {0x07U, 0x08U, 0x70U, 0x08U, 0x07U},
    {0x61U, 0x51U, 0x49U, 0x45U, 0x43U}
};

static void oled_select(uint8_t selected)
{
    if (selected != 0U) {
        GPIO_ResetBits(OLED_GPIO, OLED_CS_PIN);
    } else {
        GPIO_SetBits(OLED_GPIO, OLED_CS_PIN);
    }
}

static void oled_spi_write(uint8_t value)
{
    while (SPI_I2S_GetFlagStatus(OLED_SPI, SPI_I2S_FLAG_TXE) == RESET) {
    }
    SPI_I2S_SendData(OLED_SPI, value);
    while (SPI_I2S_GetFlagStatus(OLED_SPI, SPI_I2S_FLAG_BSY) != RESET) {
    }
}

static void oled_command(uint8_t command)
{
    GPIO_ResetBits(OLED_CTRL_GPIO, OLED_DC_PIN);
    oled_select(1U);
    oled_spi_write(command);
    oled_select(0U);
}

static void oled_data_begin(void)
{
    GPIO_SetBits(OLED_CTRL_GPIO, OLED_DC_PIN);
    oled_select(1U);
}

static void oled_data_end(void)
{
    oled_select(0U);
}

static void oled_set_pixel(uint8_t x, uint8_t y)
{
    if ((x < OLED_WIDTH) && (y < OLED_HEIGHT)) {
        uint16_t index = (uint16_t)x +
                         (uint16_t)(y >> 3U) * OLED_WIDTH;
        s_framebuffer[index] |= (uint8_t)(1U << (y & 7U));
    }
}

static void oled_get_glyph(char character, uint8_t glyph[5])
{
    const uint8_t *source = 0;
    uint8_t i;

    if ((character >= '0') && (character <= '9')) {
        source = s_digits[(uint8_t)(character - '0')];
    } else if ((character >= 'A') && (character <= 'Z')) {
        source = s_letters[(uint8_t)(character - 'A')];
    } else if ((character >= 'a') && (character <= 'z')) {
        source = s_letters[(uint8_t)(character - 'a')];
    }

    if (source != 0) {
        for (i = 0U; i < 5U; ++i) {
            glyph[i] = source[i];
        }
        return;
    }

    for (i = 0U; i < 5U; ++i) {
        glyph[i] = 0U;
    }
    switch (character) {
    case '-': glyph[1] = glyph[2] = glyph[3] = 0x08U; break;
    case '+': glyph[1] = 0x08U; glyph[2] = 0x1CU; glyph[3] = 0x08U; break;
    case '.': glyph[2] = 0x60U; break;
    case ':': glyph[2] = 0x36U; break;
    case '/': glyph[0] = 0x20U; glyph[1] = 0x10U; glyph[2] = 0x08U;
              glyph[3] = 0x04U; glyph[4] = 0x02U; break;
    case '?': glyph[0] = 0x02U; glyph[1] = 0x01U; glyph[2] = 0x51U;
              glyph[3] = 0x09U; glyph[4] = 0x06U; break;
    default: break;
    }
}

void BSP_OLED_Init(void)
{
    GPIO_InitTypeDef gpio;
    SPI_InitTypeDef spi;

    RCC_AHB1PeriphClockCmd(OLED_GPIO_CLK | OLED_CTRL_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(OLED_SPI_CLK, ENABLE);

    GPIO_PinAFConfig(OLED_GPIO, OLED_SCK_PIN_SOURCE, GPIO_AF_SPI3);
    GPIO_PinAFConfig(OLED_GPIO, OLED_MOSI_PIN_SOURCE, GPIO_AF_SPI3);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = OLED_SCK_PIN | OLED_MOSI_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(OLED_GPIO, &gpio);

    gpio.GPIO_Pin = OLED_CS_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(OLED_GPIO, &gpio);

    gpio.GPIO_Pin = OLED_DC_PIN | OLED_RESET_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(OLED_CTRL_GPIO, &gpio);
    GPIO_SetBits(OLED_GPIO, OLED_CS_PIN);

    SPI_I2S_DeInit(OLED_SPI);
    SPI_StructInit(&spi);
    spi.SPI_Direction = SPI_Direction_1Line_Tx;
    spi.SPI_Mode = SPI_Mode_Master;
    spi.SPI_DataSize = SPI_DataSize_8b;
    spi.SPI_CPOL = SPI_CPOL_Low;
    spi.SPI_CPHA = SPI_CPHA_1Edge;
    spi.SPI_NSS = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_8;
    spi.SPI_FirstBit = SPI_FirstBit_MSB;
    SPI_Init(OLED_SPI, &spi);
    SPI_Cmd(OLED_SPI, ENABLE);

    GPIO_ResetBits(OLED_CTRL_GPIO, OLED_RESET_PIN);
    BSP_Time_DelayMs(10U);
    GPIO_SetBits(OLED_CTRL_GPIO, OLED_RESET_PIN);
    BSP_Time_DelayMs(10U);

    oled_command(0xAEU);
    oled_command(0xD5U); oled_command(0x80U);
    oled_command(0xA8U); oled_command(0x3FU);
    oled_command(0xD3U); oled_command(0x00U);
    oled_command(0x40U);
    oled_command(0x8DU); oled_command(0x14U);
    oled_command(0x20U); oled_command(0x00U);
    oled_command(0xA1U);
    oled_command(0xC8U);
    oled_command(0xDAU); oled_command(0x12U);
    oled_command(0x81U); oled_command(0x8FU);
    oled_command(0xD9U); oled_command(0xF1U);
    oled_command(0xDBU); oled_command(0x40U);
    oled_command(0xA4U);
    oled_command(0xA6U);
    oled_command(0xAFU);

    BSP_OLED_Clear();
    BSP_OLED_Update();
}

void BSP_OLED_Clear(void)
{
    uint16_t i;
    for (i = 0U; i < sizeof(s_framebuffer); ++i) {
        s_framebuffer[i] = 0U;
    }
}

void BSP_OLED_DrawText(uint8_t x, uint8_t y, const char *text, uint8_t scale)
{
    uint8_t glyph[5];
    uint8_t column;
    uint8_t row;
    uint8_t sx;
    uint8_t sy;

    if ((text == 0) || ((scale != 1U) && (scale != 2U))) {
        return;
    }
    while ((*text != '\0') && (x < OLED_WIDTH)) {
        oled_get_glyph(*text, glyph);
        for (column = 0U; column < 5U; ++column) {
            for (row = 0U; row < 7U; ++row) {
                if ((glyph[column] & (1U << row)) != 0U) {
                    for (sx = 0U; sx < scale; ++sx) {
                        for (sy = 0U; sy < scale; ++sy) {
                            oled_set_pixel((uint8_t)(x + column * scale + sx),
                                           (uint8_t)(y + row * scale + sy));
                        }
                    }
                }
            }
        }
        x = (uint8_t)(x + 6U * scale);
        ++text;
    }
}

void BSP_OLED_Update(void)
{
    uint16_t i;

    oled_command(0x21U);
    oled_command(0x00U);
    oled_command(0x7FU);
    oled_command(0x22U);
    oled_command(0x00U);
    oled_command(0x07U);
    oled_data_begin();
    for (i = 0U; i < sizeof(s_framebuffer); ++i) {
        oled_spi_write(s_framebuffer[i]);
    }
    oled_data_end();
}
