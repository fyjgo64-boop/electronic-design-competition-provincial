#include "openmv_lcd.h"
#include "delay.h"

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
#define LCD_TEXT_COLUMNS            26U
#define LCD_TEXT_ROWS                8U

#define LCD_BLACK                  0x0000U
#define LCD_WHITE                  0xFFFFU
#define LCD_CYAN                   0x07FFU
#define LCD_GREEN                  0x07E0U
#define LCD_YELLOW                 0xFFE0U
#define LCD_RED                    0xF800U
#define LCD_BLUE                   0x001FU

/*
 * OpenMV LCD Shield Rev 2 wiring (3.3 V only):
 *   PC10 = SCK, PC12 = MOSI, PC11 = CS, PC8 = LED,
 *   PD2 = RS/DC, PD3 = RST.  MISO is not required.
 *
 * Software SPI is intentional here.  It matches the already verified F103
 * screen-only project, removes SPI3/alternate-function ambiguity during
 * hardware bring-up, and is still fast enough for the 10 Hz text display.
 */
#define LCD_CS_LOW()       GPIO_ResetBits(GPIOC, GPIO_Pin_11)
#define LCD_CS_HIGH()      GPIO_SetBits(GPIOC, GPIO_Pin_11)
#define LCD_SCK_LOW()      GPIO_ResetBits(GPIOC, GPIO_Pin_10)
#define LCD_SCK_HIGH()     GPIO_SetBits(GPIOC, GPIO_Pin_10)
#define LCD_MOSI_LOW()     GPIO_ResetBits(GPIOC, GPIO_Pin_12)
#define LCD_MOSI_HIGH()    GPIO_SetBits(GPIOC, GPIO_Pin_12)
#define LCD_DC_COMMAND()   GPIO_ResetBits(GPIOD, GPIO_Pin_2)
#define LCD_DC_DATA()      GPIO_SetBits(GPIOD, GPIO_Pin_2)
#define LCD_RESET_LOW()    GPIO_ResetBits(GPIOD, GPIO_Pin_3)
#define LCD_RESET_HIGH()   GPIO_SetBits(GPIOD, GPIO_Pin_3)
#define LCD_BL_OFF()       GPIO_ResetBits(GPIOC, GPIO_Pin_8)
#define LCD_BL_ON()        GPIO_SetBits(GPIOC, GPIO_Pin_8)

static const uint8_t s_line_y[LCD_TEXT_ROWS] =
{
    2U, 18U, 32U, 46U, 60U, 78U, 94U, 110U
};

/* ASCII 0x20 through 0x5A, five columns per 5x7 glyph. */
static const uint8_t s_font5x7[59][5] =
{
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00},
    {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00},
    {0x14,0x08,0x3E,0x08,0x14}, {0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08},
    {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E},
    {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00}, {0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08}, {0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E},
    {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41},
    {0x7F,0x09,0x09,0x09,0x01}, {0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x0C,0x02,0x7F},
    {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E},
    {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F}, {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63}, {0x07,0x08,0x70,0x08,0x07},
    {0x61,0x51,0x49,0x45,0x43}
};

static char s_line_cache[LCD_TEXT_ROWS][LCD_TEXT_COLUMNS];
static uint16_t s_line_color[LCD_TEXT_ROWS];

static void lcd_spi_write_byte(uint8_t value)
{
    uint8_t bit;

    for (bit = 0U; bit < 8U; ++bit)
    {
        LCD_SCK_LOW();
        if ((value & 0x80U) != 0U)
        {
            LCD_MOSI_HIGH();
        }
        else
        {
            LCD_MOSI_LOW();
        }
        LCD_SCK_HIGH();
        value <<= 1U;
    }
    LCD_SCK_LOW();
}

static void lcd_write_command(uint8_t command)
{
    LCD_DC_COMMAND();
    LCD_CS_LOW();
    lcd_spi_write_byte(command);
    LCD_CS_HIGH();
}

static void lcd_write_data(const uint8_t *data, uint8_t length)
{
    uint8_t index;

    LCD_DC_DATA();
    LCD_CS_LOW();
    for (index = 0U; index < length; ++index)
    {
        lcd_spi_write_byte(data[index]);
    }
    LCD_CS_HIGH();
}

static void lcd_write_command_data(uint8_t command,
                                   const uint8_t *data, uint8_t length)
{
    lcd_write_command(command);
    if ((data != 0) && (length != 0U))
    {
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
    uint32_t count;
    uint8_t high;
    uint8_t low;

    lcd_set_window(x, y, (uint16_t)(x + width - 1U),
                   (uint16_t)(y + height - 1U));
    count = (uint32_t)width * height;
    high = (uint8_t)(color >> 8U);
    low = (uint8_t)color;
    LCD_DC_DATA();
    LCD_CS_LOW();
    while (count-- != 0U)
    {
        lcd_spi_write_byte(high);
        lcd_spi_write_byte(low);
    }
    LCD_CS_HIGH();
}

static const uint8_t *lcd_get_glyph(char character)
{
    uint8_t code;

    code = (uint8_t)character;
    if ((code < 0x20U) || (code > 0x5AU))
    {
        code = (uint8_t)'?';
    }
    return s_font5x7[code - 0x20U];
}

static void lcd_draw_character(uint16_t x, uint16_t y, char character,
                               uint16_t foreground, uint16_t background)
{
    const uint8_t *glyph;
    uint8_t row;
    uint8_t column;
    uint16_t color;

    glyph = lcd_get_glyph(character);
    lcd_set_window(x, y, (uint16_t)(x + 5U), (uint16_t)(y + 7U));
    LCD_DC_DATA();
    LCD_CS_LOW();
    for (row = 0U; row < 8U; ++row)
    {
        for (column = 0U; column < 6U; ++column)
        {
            color = background;
            if ((column < 5U) && (row < 7U) &&
                ((glyph[column] & (uint8_t)(1U << row)) != 0U))
            {
                color = foreground;
            }
            lcd_spi_write_byte((uint8_t)(color >> 8U));
            lcd_spi_write_byte((uint8_t)color);
        }
    }
    LCD_CS_HIGH();
}

static void lcd_draw_line(uint8_t row, const char *text, uint16_t color)
{
    uint8_t column;
    char character;
    uint8_t color_changed;

    if (row >= LCD_TEXT_ROWS)
    {
        return;
    }
    color_changed = (s_line_color[row] != color) ? 1U : 0U;
    for (column = 0U; column < LCD_TEXT_COLUMNS; ++column)
    {
        character = (text[column] != '\0') ? text[column] : ' ';
        if ((color_changed != 0U) ||
            (s_line_cache[row][column] != character))
        {
            lcd_draw_character((uint16_t)(2U + (uint16_t)column * 6U),
                               s_line_y[row], character,
                               color, LCD_BLACK);
            s_line_cache[row][column] = character;
        }
        if (text[column] == '\0')
        {
            while (++column < LCD_TEXT_COLUMNS)
            {
                if ((color_changed != 0U) ||
                    (s_line_cache[row][column] != ' '))
                {
                    lcd_draw_character(
                        (uint16_t)(2U + (uint16_t)column * 6U),
                        s_line_y[row], ' ', color, LCD_BLACK);
                    s_line_cache[row][column] = ' ';
                }
            }
            break;
        }
    }
    s_line_color[row] = color;
}

static void line_clear(char line[LCD_TEXT_COLUMNS + 1U])
{
    uint8_t i;

    for (i = 0U; i < LCD_TEXT_COLUMNS; ++i)
    {
        line[i] = ' ';
    }
    line[LCD_TEXT_COLUMNS] = '\0';
}

static void line_put_text(char line[LCD_TEXT_COLUMNS + 1U],
                          uint8_t position, const char *text)
{
    while ((*text != '\0') && (position < LCD_TEXT_COLUMNS))
    {
        line[position++] = *text++;
    }
}

static void line_put_unsigned(char line[LCD_TEXT_COLUMNS + 1U],
                              uint8_t position, uint32_t value,
                              uint8_t digits)
{
    uint8_t i;

    for (i = 0U; i < digits; ++i)
    {
        line[(uint8_t)(position + digits - 1U - i)] =
            (char)('0' + (value % 10UL));
        value /= 10UL;
    }
}

static void line_put_signed4(char line[LCD_TEXT_COLUMNS + 1U],
                             uint8_t position, int16_t value)
{
    int32_t magnitude;

    magnitude = value;
    if (magnitude < 0)
    {
        line[position] = '-';
        magnitude = -magnitude;
    }
    else
    {
        line[position] = '+';
    }
    if (magnitude > 9999L)
    {
        magnitude = 9999L;
    }
    line_put_unsigned(line, (uint8_t)(position + 1U),
                      (uint32_t)magnitude, 4U);
}

static char hex_digit(uint8_t value)
{
    value &= 0x0FU;
    return (value < 10U) ? (char)('0' + value) :
                           (char)('A' + value - 10U);
}

static void lcd_gpio_spi_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC |
                           RCC_AHB1Periph_GPIOD, ENABLE);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_12;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOC, &gpio);

    gpio.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_Init(GPIOD, &gpio);

    LCD_CS_HIGH();
    LCD_SCK_LOW();
    LCD_MOSI_LOW();
    LCD_DC_DATA();
    LCD_RESET_HIGH();
    LCD_BL_OFF();
}

void OpenMV_LCD_Init(void)
{
    static const uint8_t frame_rate[] = {0x01U, 0x2CU, 0x2DU};
    static const uint8_t frame_rate_3[] =
        {0x01U,0x2CU,0x2DU,0x01U,0x2CU,0x2DU};
    static const uint8_t power_1[] = {0xA2U,0x02U,0x84U};
    static const uint8_t power_3[] = {0x0AU,0x00U};
    static const uint8_t power_4[] = {0x8AU,0x2AU};
    static const uint8_t power_5[] = {0x8AU,0xEEU};
    static const uint8_t gamma_positive[] =
    {
        0x02U,0x1CU,0x07U,0x12U,0x37U,0x32U,0x29U,0x2DU,
        0x29U,0x25U,0x2BU,0x39U,0x00U,0x01U,0x03U,0x10U
    };
    static const uint8_t gamma_negative[] =
    {
        0x03U,0x1DU,0x07U,0x06U,0x2EU,0x2CU,0x29U,0x2DU,
        0x2EU,0x2EU,0x37U,0x3FU,0x00U,0x00U,0x02U,0x10U
    };
    uint8_t data;
    uint8_t row;
    uint8_t column;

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
    data = 0x07U; lcd_write_command_data(ST7735_INVCTR, &data, 1U);
    lcd_write_command_data(ST7735_PWCTR1, power_1, 3U);
    data = 0xC5U; lcd_write_command_data(ST7735_PWCTR2, &data, 1U);
    lcd_write_command_data(ST7735_PWCTR3, power_3, 2U);
    lcd_write_command_data(ST7735_PWCTR4, power_4, 2U);
    lcd_write_command_data(ST7735_PWCTR5, power_5, 2U);
    data = 0x0EU; lcd_write_command_data(ST7735_VMCTR1, &data, 1U);
    lcd_write_command(ST7735_INVOFF);
    data = 0xA8U;
    lcd_write_command_data(ST7735_MADCTL, &data, 1U);
    data = 0x05U;
    lcd_write_command_data(ST7735_COLMOD, &data, 1U);
    lcd_write_command_data(ST7735_GMCTRP1, gamma_positive, 16U);
    lcd_write_command_data(ST7735_GMCTRN1, gamma_negative, 16U);
    lcd_write_command(ST7735_NORON);
    delay_ms(10U);
    lcd_write_command(ST7735_DISPON);
    delay_ms(100U);

    /* Visible power-on self-test.  No colours means a wiring/power problem. */
    LCD_BL_ON();
    lcd_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, LCD_RED);
    delay_ms(250U);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, LCD_GREEN);
    delay_ms(250U);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, LCD_BLUE);
    delay_ms(250U);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, LCD_BLACK);

    for (row = 0U; row < LCD_TEXT_ROWS; ++row)
    {
        s_line_color[row] = 0x0001U;
        for (column = 0U; column < LCD_TEXT_COLUMNS; ++column)
        {
            s_line_cache[row][column] = '\0';
        }
    }
    lcd_draw_line(0U, "H FINAL / PID 100HZ", LCD_CYAN);
}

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
                                     uint8_t vision_validity)
{
    char line[LCD_TEXT_COLUMNS + 1U];
    uint8_t i;
    uint16_t color;
    uint32_t centiseconds;

    for (i = 0U; i < 4U; ++i)
    {
        line_clear(line);
        line[0] = 'M';
        line[1] = (char)('1' + i);
        line[3] = 'T';
        line_put_signed4(line, 4U, target[i]);
        line[10] = 'V';
        line_put_signed4(line, 11U, measured[i]);
        line[17] = 'P';
        line_put_signed4(line, 18U, pwm[i]);
        color = LCD_YELLOW;
        if ((fault_mask & (uint8_t)(1U << i)) != 0U)
        {
            color = LCD_RED;
        }
        else if ((reached_mask & (uint8_t)(1U << i)) != 0U)
        {
            color = LCD_GREEN;
        }
        lcd_draw_line((uint8_t)(i + 1U), line, color);
    }

    line_clear(line);
    line_put_text(line, 0U, "Q:");
    line[2] = (char)('0' + selected_task);
    line_put_text(line, 4U, "B:");
    line_put_signed4(line, 6U, (int16_t)ball_position_centi_cm);
    line_put_text(line, 12U, "V:");
    line[14] = (char)('0' + vision_validity);
    line_put_text(line, 17U, "OK:");
    line[20] = hex_digit(reached_mask);
    lcd_draw_line(5U, line, (vision_validity != 0U) ? LCD_GREEN : LCD_RED);

    line_clear(line);
    line_put_text(line, 0U, "TG:");
    line_put_signed4(line, 3U, (int16_t)ball_target_centi_cm);
    line_put_text(line, 10U, "SV:");
    line_put_unsigned(line, 13U, servo_pulse_us, 4U);
    line_put_text(line, 19U, "F:");
    line[21] = hex_digit(fault_mask);
    lcd_draw_line(6U, line, (fault_mask != 0U) ? LCD_RED : LCD_WHITE);

    /* Keep time and run state on the last row for the official timing item. */
    line_clear(line);
    line_put_text(line, 0U, "TIME:");
    centiseconds = elapsed_ms / 10UL;
    if (centiseconds > 99999UL) centiseconds = 99999UL;
    line_put_unsigned(line, 5U, centiseconds / 100UL, 3U);
    line[8] = '.';
    line_put_unsigned(line, 9U, centiseconds % 100UL, 2U);
    line_put_text(line, 13U, (running != 0U) ? "RUN" : "STOP");
    lcd_draw_line(7U, line, (running != 0U) ? LCD_GREEN : LCD_CYAN);
}
