#include "openmv_lcd.h"
#include "delay.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_spi.h"

/* OpenMV LCD shield / ST7735R wiring supplied by the user. */
#define OPENMV_LCD_SPI                       SPI3
#define OPENMV_LCD_SPI_CLK                   RCC_APB1Periph_SPI3
#define OPENMV_LCD_SPI_GPIO                  GPIOC
#define OPENMV_LCD_SPI_GPIO_CLK              RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_SCK_PIN                   GPIO_Pin_10
#define OPENMV_LCD_SCK_PIN_SOURCE            GPIO_PinSource10
#define OPENMV_LCD_MOSI_PIN                  GPIO_Pin_12
#define OPENMV_LCD_MOSI_PIN_SOURCE           GPIO_PinSource12
#define OPENMV_LCD_CS_GPIO                   GPIOC
#define OPENMV_LCD_CS_GPIO_CLK               RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_CS_PIN                    GPIO_Pin_11
#define OPENMV_LCD_BL_GPIO                   GPIOC
#define OPENMV_LCD_BL_GPIO_CLK               RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_BL_PIN                    GPIO_Pin_8
#define OPENMV_LCD_CTRL_GPIO                 GPIOD
#define OPENMV_LCD_CTRL_GPIO_CLK             RCC_AHB1Periph_GPIOD
#define OPENMV_LCD_DC_PIN                    GPIO_Pin_2
#define OPENMV_LCD_RST_PIN                   GPIO_Pin_3

#define ST7735_SWRESET             0x01U
#define ST7735_SLPOUT              0x11U
#define ST7735_NORON               0x13U
#define ST7735_INVOFF              0x20U
#define ST7735_DISPON              0x29U
#define ST7735_CASET               0x2AU
#define ST7735_RASET               0x2BU
#define ST7735_RAMWR               0x2CU
#define ST7735_MADCTL              0x36U
#define ST7735_COLMOD              0x3AU
#define ST7735_FRMCTR1             0xB1U
#define ST7735_FRMCTR2             0xB2U
#define ST7735_FRMCTR3             0xB3U
#define ST7735_INVCTR              0xB4U
#define ST7735_PWCTR1              0xC0U
#define ST7735_PWCTR2              0xC1U
#define ST7735_PWCTR3              0xC2U
#define ST7735_PWCTR4              0xC3U
#define ST7735_PWCTR5              0xC4U
#define ST7735_VMCTR1              0xC5U
#define ST7735_GMCTRP1             0xE0U
#define ST7735_GMCTRN1             0xE1U

#define LCD_WIDTH                  160U
#define LCD_HEIGHT                 128U
#define LCD_BLACK                  0x0000U
#define LCD_CYAN                   0x07FFU
#define LCD_RED                    0xF800U

#define LCD_DIGIT_WIDTH            32U
#define LCD_DIGIT_GAP              6U
#define LCD_DIGIT_START_X          7U
#define LCD_DIGIT_START_Y          32U

#define LCD_CS_LOW()               GPIO_ResetBits(OPENMV_LCD_CS_GPIO, OPENMV_LCD_CS_PIN)
#define LCD_CS_HIGH()              GPIO_SetBits(OPENMV_LCD_CS_GPIO, OPENMV_LCD_CS_PIN)
#define LCD_DC_COMMAND()           GPIO_ResetBits(OPENMV_LCD_CTRL_GPIO, OPENMV_LCD_DC_PIN)
#define LCD_DC_DATA()              GPIO_SetBits(OPENMV_LCD_CTRL_GPIO, OPENMV_LCD_DC_PIN)
#define LCD_RESET_LOW()            GPIO_ResetBits(OPENMV_LCD_CTRL_GPIO, OPENMV_LCD_RST_PIN)
#define LCD_RESET_HIGH()           GPIO_SetBits(OPENMV_LCD_CTRL_GPIO, OPENMV_LCD_RST_PIN)
#define LCD_BL_OFF()               GPIO_ResetBits(OPENMV_LCD_BL_GPIO, OPENMV_LCD_BL_PIN)
#define LCD_BL_ON()                GPIO_SetBits(OPENMV_LCD_BL_GPIO, OPENMV_LCD_BL_PIN)

typedef enum {
    LCD_UI_UNKNOWN = 0,
    LCD_UI_MODE,
    LCD_UI_TIMER,
    LCD_UI_ERROR
} lcd_ui_state_t;

static const uint8_t s_segment_masks[10] = {
    0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
    0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
};

static uint8_t s_last_digits[4] = {0xFFU, 0xFFU, 0xFFU, 0xFFU};
static uint8_t s_timer_dot_visible;
static lcd_ui_state_t s_ui_state = LCD_UI_UNKNOWN;

static void lcd_spi_wait_idle(void)
{
    while (SPI_I2S_GetFlagStatus(OPENMV_LCD_SPI, SPI_I2S_FLAG_TXE) == RESET) {
    }
    while (SPI_I2S_GetFlagStatus(OPENMV_LCD_SPI, SPI_I2S_FLAG_BSY) == SET) {
    }
}

static void lcd_spi_write_byte(uint8_t value)
{
    while (SPI_I2S_GetFlagStatus(OPENMV_LCD_SPI, SPI_I2S_FLAG_TXE) == RESET) {
    }
    SPI_I2S_SendData(OPENMV_LCD_SPI, value);
}

static void lcd_write_command(uint8_t command)
{
    LCD_DC_COMMAND();
    LCD_CS_LOW();
    lcd_spi_write_byte(command);
    lcd_spi_wait_idle();
    LCD_CS_HIGH();
}

static void lcd_write_data(const uint8_t *data, uint8_t length)
{
    uint8_t index;

    LCD_DC_DATA();
    LCD_CS_LOW();
    for (index = 0U; index < length; ++index) {
        lcd_spi_write_byte(data[index]);
    }
    lcd_spi_wait_idle();
    LCD_CS_HIGH();
}

static void lcd_write_command_data(uint8_t command,
                                   const uint8_t *data, uint8_t length)
{
    lcd_write_command(command);
    if ((data != 0) && (length != 0U)) {
        lcd_write_data(data, length);
    }
}

static void lcd_set_window(uint16_t x0, uint16_t y0,
                           uint16_t x1, uint16_t y1)
{
    uint8_t data[4];

    data[0] = (uint8_t)(x0 >> 8U);
    data[1] = (uint8_t)x0;
    data[2] = (uint8_t)(x1 >> 8U);
    data[3] = (uint8_t)x1;
    lcd_write_command_data(ST7735_CASET, data, 4U);

    data[0] = (uint8_t)(y0 >> 8U);
    data[1] = (uint8_t)y0;
    data[2] = (uint8_t)(y1 >> 8U);
    data[3] = (uint8_t)y1;
    lcd_write_command_data(ST7735_RASET, data, 4U);
    lcd_write_command(ST7735_RAMWR);
}

static void lcd_fill_rect(uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height,
                          uint16_t color)
{
    uint32_t pixel_count;
    uint8_t high;
    uint8_t low;

    if ((x >= LCD_WIDTH) || (y >= LCD_HEIGHT) ||
        (width == 0U) || (height == 0U)) {
        return;
    }
    if ((uint32_t)x + width > LCD_WIDTH) {
        width = (uint16_t)(LCD_WIDTH - x);
    }
    if ((uint32_t)y + height > LCD_HEIGHT) {
        height = (uint16_t)(LCD_HEIGHT - y);
    }

    lcd_set_window(x, y, (uint16_t)(x + width - 1U),
                   (uint16_t)(y + height - 1U));
    pixel_count = (uint32_t)width * height;
    high = (uint8_t)(color >> 8U);
    low = (uint8_t)color;

    LCD_DC_DATA();
    LCD_CS_LOW();
    while (pixel_count-- != 0U) {
        lcd_spi_write_byte(high);
        lcd_spi_write_byte(low);
    }
    lcd_spi_wait_idle();
    LCD_CS_HIGH();
}

static void lcd_fill(uint16_t color)
{
    lcd_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, color);
}

static void lcd_reset_digit_cache(void)
{
    uint8_t index;

    for (index = 0U; index < 4U; ++index) {
        s_last_digits[index] = 0xFFU;
    }
}

static void lcd_draw_segment(uint16_t x, uint16_t y,
                             uint8_t segment, uint16_t color)
{
    switch (segment) {
    case 0U: lcd_fill_rect((uint16_t)(x + 6U), y, 20U, 5U, color); break;
    case 1U: lcd_fill_rect((uint16_t)(x + 26U), (uint16_t)(y + 5U), 5U, 24U, color); break;
    case 2U: lcd_fill_rect((uint16_t)(x + 26U), (uint16_t)(y + 35U), 5U, 24U, color); break;
    case 3U: lcd_fill_rect((uint16_t)(x + 6U), (uint16_t)(y + 59U), 20U, 5U, color); break;
    case 4U: lcd_fill_rect((uint16_t)(x + 1U), (uint16_t)(y + 35U), 5U, 24U, color); break;
    case 5U: lcd_fill_rect((uint16_t)(x + 1U), (uint16_t)(y + 5U), 5U, 24U, color); break;
    default: lcd_fill_rect((uint16_t)(x + 6U), (uint16_t)(y + 29U), 20U, 5U, color); break;
    }
}

static void lcd_show_digit(uint8_t position, uint8_t digit)
{
    uint8_t old_mask;
    uint8_t new_mask;
    uint8_t changed;
    uint8_t segment;
    uint8_t mask;
    uint16_t x;

    if ((position >= 4U) || (digit > 9U)) {
        return;
    }
    x = (uint16_t)(LCD_DIGIT_START_X +
        (uint16_t)position * (LCD_DIGIT_WIDTH + LCD_DIGIT_GAP));
    old_mask = (s_last_digits[position] <= 9U) ?
        s_segment_masks[s_last_digits[position]] : 0U;
    new_mask = s_segment_masks[digit];
    changed = (uint8_t)(old_mask ^ new_mask);

    for (segment = 0U; segment < 7U; ++segment) {
        mask = (uint8_t)(1U << segment);
        if ((changed & mask) != 0U) {
            lcd_draw_segment(x, LCD_DIGIT_START_Y, segment,
                ((new_mask & mask) != 0U) ? LCD_CYAN : LCD_BLACK);
        }
    }
    s_last_digits[position] = digit;
}

static void lcd_show_four_digits(uint16_t value)
{
    uint8_t digits[4];

    value %= 10000U;
    digits[0] = (uint8_t)(value / 1000U);
    digits[1] = (uint8_t)((value / 100U) % 10U);
    digits[2] = (uint8_t)((value / 10U) % 10U);
    digits[3] = (uint8_t)(value % 10U);
    lcd_show_digit(0U, digits[0]);
    lcd_show_digit(1U, digits[1]);
    lcd_show_digit(2U, digits[2]);
    lcd_show_digit(3U, digits[3]);
}

static void lcd_gpio_spi_init(void)
{
    GPIO_InitTypeDef gpio;
    SPI_InitTypeDef spi;

    RCC_AHB1PeriphClockCmd(OPENMV_LCD_SPI_GPIO_CLK |
                          OPENMV_LCD_CS_GPIO_CLK |
                          OPENMV_LCD_BL_GPIO_CLK |
                          OPENMV_LCD_CTRL_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(OPENMV_LCD_SPI_CLK, ENABLE);

    GPIO_PinAFConfig(OPENMV_LCD_SPI_GPIO,
                     OPENMV_LCD_SCK_PIN_SOURCE, GPIO_AF_SPI3);
    GPIO_PinAFConfig(OPENMV_LCD_SPI_GPIO,
                     OPENMV_LCD_MOSI_PIN_SOURCE, GPIO_AF_SPI3);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = OPENMV_LCD_SCK_PIN | OPENMV_LCD_MOSI_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(OPENMV_LCD_SPI_GPIO, &gpio);

    gpio.GPIO_Pin = OPENMV_LCD_CS_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(OPENMV_LCD_CS_GPIO, &gpio);
    gpio.GPIO_Pin = OPENMV_LCD_BL_PIN;
    GPIO_Init(OPENMV_LCD_BL_GPIO, &gpio);
    gpio.GPIO_Pin = OPENMV_LCD_DC_PIN | OPENMV_LCD_RST_PIN;
    GPIO_Init(OPENMV_LCD_CTRL_GPIO, &gpio);

    LCD_CS_HIGH();
    LCD_DC_DATA();
    LCD_RESET_HIGH();
    LCD_BL_OFF();

    SPI_I2S_DeInit(OPENMV_LCD_SPI);
    SPI_StructInit(&spi);
    spi.SPI_Direction = SPI_Direction_1Line_Tx;
    spi.SPI_Mode = SPI_Mode_Master;
    spi.SPI_DataSize = SPI_DataSize_8b;
    spi.SPI_CPOL = SPI_CPOL_Low;
    spi.SPI_CPHA = SPI_CPHA_1Edge;
    spi.SPI_NSS = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_4;
    spi.SPI_FirstBit = SPI_FirstBit_MSB;
    spi.SPI_CRCPolynomial = 7U;
    SPI_Init(OPENMV_LCD_SPI, &spi);
    SPI_Cmd(OPENMV_LCD_SPI, ENABLE);
}

void BSP_OpenMV_LCD_Init(void)
{
    static const uint8_t frame_rate[] = {0x01U, 0x2CU, 0x2DU};
    static const uint8_t frame_rate_3[] = {
        0x01U, 0x2CU, 0x2DU, 0x01U, 0x2CU, 0x2DU
    };
    static const uint8_t power_1[] = {0xA2U, 0x02U, 0x84U};
    static const uint8_t power_3[] = {0x0AU, 0x00U};
    static const uint8_t power_4[] = {0x8AU, 0x2AU};
    static const uint8_t power_5[] = {0x8AU, 0xEEU};
    static const uint8_t gamma_positive[] = {
        0x02U, 0x1CU, 0x07U, 0x12U, 0x37U, 0x32U, 0x29U, 0x2DU,
        0x29U, 0x25U, 0x2BU, 0x39U, 0x00U, 0x01U, 0x03U, 0x10U
    };
    static const uint8_t gamma_negative[] = {
        0x03U, 0x1DU, 0x07U, 0x06U, 0x2EU, 0x2CU, 0x29U, 0x2DU,
        0x2EU, 0x2EU, 0x37U, 0x3FU, 0x00U, 0x00U, 0x02U, 0x10U
    };
    uint8_t data;

    lcd_gpio_spi_init();
    delay_ms(20U);
    LCD_RESET_LOW();
    delay_ms(20U);
    LCD_RESET_HIGH();
    delay_ms(120U);

    lcd_write_command(ST7735_SWRESET);
    delay_ms(150U);
    lcd_write_command(ST7735_SLPOUT);
    delay_ms(120U);
    lcd_write_command_data(ST7735_FRMCTR1, frame_rate, 3U);
    lcd_write_command_data(ST7735_FRMCTR2, frame_rate, 3U);
    lcd_write_command_data(ST7735_FRMCTR3, frame_rate_3, 6U);
    data = 0x07U;
    lcd_write_command_data(ST7735_INVCTR, &data, 1U);
    lcd_write_command_data(ST7735_PWCTR1, power_1, 3U);
    data = 0xC5U;
    lcd_write_command_data(ST7735_PWCTR2, &data, 1U);
    lcd_write_command_data(ST7735_PWCTR3, power_3, 2U);
    lcd_write_command_data(ST7735_PWCTR4, power_4, 2U);
    lcd_write_command_data(ST7735_PWCTR5, power_5, 2U);
    data = 0x0EU;
    lcd_write_command_data(ST7735_VMCTR1, &data, 1U);
    lcd_write_command(ST7735_INVOFF);
    data = 0xA8U; /* MY | MV | BGR, landscape 160 x 128. */
    lcd_write_command_data(ST7735_MADCTL, &data, 1U);
    data = 0x05U; /* RGB565. */
    lcd_write_command_data(ST7735_COLMOD, &data, 1U);
    lcd_write_command_data(ST7735_GMCTRP1, gamma_positive, 16U);
    lcd_write_command_data(ST7735_GMCTRN1, gamma_negative, 16U);
    lcd_write_command(ST7735_NORON);
    delay_ms(10U);
    lcd_write_command(ST7735_DISPON);
    delay_ms(100U);

    lcd_fill(LCD_BLACK);
    lcd_reset_digit_cache();
    s_timer_dot_visible = 0U;
    s_ui_state = LCD_UI_UNKNOWN;
    LCD_BL_ON();
}

void BSP_OpenMV_LCD_ShowElapsedMs(uint32_t elapsed_ms)
{
    uint8_t seconds;
    uint8_t centiseconds;

    /* Display format is SS.CC: 00.00s to 99.99s. */
    if (elapsed_ms > 99990U) {
        elapsed_ms = 99990U;
    }
    seconds = (uint8_t)(elapsed_ms / 1000U);
    centiseconds = (uint8_t)((elapsed_ms % 1000U) / 10U);
    if (s_ui_state == LCD_UI_ERROR) {
        lcd_fill(LCD_BLACK);
        lcd_reset_digit_cache();
        s_timer_dot_visible = 0U;
    }
    lcd_show_digit(0U, (uint8_t)(seconds / 10U));
    lcd_show_digit(1U, (uint8_t)(seconds % 10U));
    lcd_show_digit(2U, (uint8_t)(centiseconds / 10U));
    lcd_show_digit(3U, (uint8_t)(centiseconds % 10U));
    if (s_timer_dot_visible == 0U) {
        lcd_fill_rect(79U, 91U, 5U, 5U, LCD_CYAN);
        s_timer_dot_visible = 1U;
    }
    s_ui_state = LCD_UI_TIMER;
}

void BSP_OpenMV_LCD_ShowMode(uint8_t mode)
{
    if (s_ui_state == LCD_UI_ERROR) {
        lcd_fill(LCD_BLACK);
        lcd_reset_digit_cache();
        s_timer_dot_visible = 0U;
    }
    if (s_timer_dot_visible != 0U) {
        lcd_fill_rect(79U, 91U, 5U, 5U, LCD_BLACK);
        s_timer_dot_visible = 0U;
    }
    lcd_show_four_digits((uint16_t)mode);
    s_ui_state = LCD_UI_MODE;
}

void BSP_OpenMV_LCD_ShowError(void)
{
    uint8_t position;
    uint16_t x;

    if (s_ui_state == LCD_UI_ERROR) {
        return;
    }
    lcd_fill(LCD_BLACK);
    for (position = 0U; position < 4U; ++position) {
        x = (uint16_t)(LCD_DIGIT_START_X +
            (uint16_t)position * (LCD_DIGIT_WIDTH + LCD_DIGIT_GAP));
        lcd_draw_segment(x, LCD_DIGIT_START_Y, 6U, LCD_RED);
    }
    lcd_reset_digit_cache();
    s_timer_dot_visible = 0U;
    s_ui_state = LCD_UI_ERROR;
}

void BSP_OpenMV_LCD_Clear(void)
{
    lcd_fill(LCD_BLACK);
    lcd_reset_digit_cache();
    s_timer_dot_visible = 0U;
    s_ui_state = LCD_UI_UNKNOWN;
}
