#include "stm32f10x.h"
#include "Delay.h"
#include "OpenMV_LCD.h"

/*
 * STM32F103C8T6 -> OpenMV LCD Shield
 * PA7  -> P0  LCD MOSI
 * PA5  -> P2  LCD SCLK
 * PA4  -> P3  LCD CS
 * PB10 -> P6  backlight
 * PB1  -> P7  LCD RESET
 * PB0  -> P8  LCD D/C (RS)
 * 3.3V -> 3.3V, GND -> GND
 *
 * The shield is a 1.8-inch 128 x 160 RGB565 TFT using ST7735R.
 * SPI is write-only mode 0; MISO is not required.
 */

#define LCD_CS_LOW()       (GPIOA->BRR  = GPIO_Pin_4)
#define LCD_CS_HIGH()      (GPIOA->BSRR = GPIO_Pin_4)
#define LCD_SCLK_LOW()     (GPIOA->BRR  = GPIO_Pin_5)
#define LCD_SCLK_HIGH()    (GPIOA->BSRR = GPIO_Pin_5)
#define LCD_MOSI_LOW()     (GPIOA->BRR  = GPIO_Pin_7)
#define LCD_MOSI_HIGH()    (GPIOA->BSRR = GPIO_Pin_7)
#define LCD_DC_COMMAND()   (GPIOB->BRR  = GPIO_Pin_0)
#define LCD_DC_DATA()      (GPIOB->BSRR = GPIO_Pin_0)
#define LCD_RESET_LOW()    (GPIOB->BRR  = GPIO_Pin_1)
#define LCD_RESET_HIGH()   (GPIOB->BSRR = GPIO_Pin_1)
#define LCD_BL_OFF()       (GPIOB->BRR  = GPIO_Pin_10)
#define LCD_BL_ON()        (GPIOB->BSRR = GPIO_Pin_10)

#define ST7735_SWRESET     0x01U
#define ST7735_SLPOUT      0x11U
#define ST7735_NORON       0x13U
#define ST7735_INVOFF      0x20U
#define ST7735_DISPON      0x29U
#define ST7735_CASET       0x2AU
#define ST7735_RASET       0x2BU
#define ST7735_RAMWR       0x2CU
#define ST7735_MADCTL      0x36U
#define ST7735_COLMOD      0x3AU
#define ST7735_FRMCTR1     0xB1U
#define ST7735_FRMCTR2     0xB2U
#define ST7735_FRMCTR3     0xB3U
#define ST7735_INVCTR      0xB4U
#define ST7735_PWCTR1      0xC0U
#define ST7735_PWCTR2      0xC1U
#define ST7735_PWCTR3      0xC2U
#define ST7735_PWCTR4      0xC3U
#define ST7735_PWCTR5      0xC4U
#define ST7735_VMCTR1      0xC5U
#define ST7735_GMCTRP1     0xE0U
#define ST7735_GMCTRN1     0xE1U

#define LCD_DIGIT_WIDTH    32U
#define LCD_DIGIT_HEIGHT   64U
#define LCD_DIGIT_GAP      6U
#define LCD_DIGIT_START_X  7U
#define LCD_DIGIT_START_Y  32U
#define LCD_SEGMENT_COLOR  OPENMV_LCD_CYAN
#define LCD_BACKGROUND     OPENMV_LCD_BLACK

static uint8_t s_last_digits[4] = {0xFFU, 0xFFU, 0xFFU, 0xFFU};
static uint8_t s_timer_dot_visible;

static void LCD_SPI_WriteByte(uint8_t byte)
{
	uint8_t bit;

	for (bit = 0U; bit < 8U; ++bit)
	{
		LCD_SCLK_LOW();
		if ((byte & 0x80U) != 0U)
		{
			LCD_MOSI_HIGH();
		}
		else
		{
			LCD_MOSI_LOW();
		}
		LCD_SCLK_HIGH();
		byte <<= 1U;
	}
	LCD_SCLK_LOW();
}

static void LCD_WriteCommand(uint8_t command)
{
	LCD_DC_COMMAND();
	LCD_CS_LOW();
	LCD_SPI_WriteByte(command);
	LCD_CS_HIGH();
}

static void LCD_WriteData(const uint8_t *data, uint8_t length)
{
	uint8_t i;

	LCD_DC_DATA();
	LCD_CS_LOW();
	for (i = 0U; i < length; ++i)
	{
		LCD_SPI_WriteByte(data[i]);
	}
	LCD_CS_HIGH();
}

static void LCD_WriteCommandData(uint8_t command,
								 const uint8_t *data, uint8_t length)
{
	LCD_WriteCommand(command);
	if ((data != 0) && (length != 0U))
	{
		LCD_WriteData(data, length);
	}
}

static void LCD_SetWindow(uint16_t x0, uint16_t y0,
						  uint16_t x1, uint16_t y1)
{
	uint8_t data[4];

	data[0] = (uint8_t)(x0 >> 8U);
	data[1] = (uint8_t)x0;
	data[2] = (uint8_t)(x1 >> 8U);
	data[3] = (uint8_t)x1;
	LCD_WriteCommandData(ST7735_CASET, data, 4U);

	data[0] = (uint8_t)(y0 >> 8U);
	data[1] = (uint8_t)y0;
	data[2] = (uint8_t)(y1 >> 8U);
	data[3] = (uint8_t)y1;
	LCD_WriteCommandData(ST7735_RASET, data, 4U);

	LCD_WriteCommand(ST7735_RAMWR);
}

static void LCD_GPIO_Init(void)
{
	GPIO_InitTypeDef gpio;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
						  RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_StructInit(&gpio);
	gpio.GPIO_Pin = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_7;
	gpio.GPIO_Speed = GPIO_Speed_50MHz;
	gpio.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_Init(GPIOA, &gpio);

	gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_10;
	GPIO_Init(GPIOB, &gpio);

	LCD_CS_HIGH();
	LCD_SCLK_LOW();
	LCD_MOSI_LOW();
	LCD_DC_DATA();
	LCD_RESET_HIGH();
	LCD_BL_OFF();
}

void OpenMV_LCD_Init(void)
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
	uint8_t i;

	LCD_GPIO_Init();
	Delay_ms(20U);
	LCD_RESET_LOW();
	Delay_ms(20U);
	LCD_RESET_HIGH();
	Delay_ms(120U);

	LCD_WriteCommand(ST7735_SWRESET);
	Delay_ms(150U);
	LCD_WriteCommand(ST7735_SLPOUT);
	Delay_ms(120U);

	LCD_WriteCommandData(ST7735_FRMCTR1, frame_rate, 3U);
	LCD_WriteCommandData(ST7735_FRMCTR2, frame_rate, 3U);
	LCD_WriteCommandData(ST7735_FRMCTR3, frame_rate_3, 6U);
	data = 0x07U;
	LCD_WriteCommandData(ST7735_INVCTR, &data, 1U);
	LCD_WriteCommandData(ST7735_PWCTR1, power_1, 3U);
	data = 0xC5U;
	LCD_WriteCommandData(ST7735_PWCTR2, &data, 1U);
	LCD_WriteCommandData(ST7735_PWCTR3, power_3, 2U);
	LCD_WriteCommandData(ST7735_PWCTR4, power_4, 2U);
	LCD_WriteCommandData(ST7735_PWCTR5, power_5, 2U);
	data = 0x0EU;
	LCD_WriteCommandData(ST7735_VMCTR1, &data, 1U);
	LCD_WriteCommand(ST7735_INVOFF);

	/* MY | MV | BGR: landscape 160 x 128, RGB565 byte order. */
	data = 0xA8U;
	LCD_WriteCommandData(ST7735_MADCTL, &data, 1U);
	data = 0x05U;
	LCD_WriteCommandData(ST7735_COLMOD, &data, 1U);
	LCD_WriteCommandData(ST7735_GMCTRP1, gamma_positive, 16U);
	LCD_WriteCommandData(ST7735_GMCTRN1, gamma_negative, 16U);

	LCD_WriteCommand(ST7735_NORON);
	Delay_ms(10U);
	LCD_WriteCommand(ST7735_DISPON);
	Delay_ms(100U);
	LCD_BL_ON();

	OpenMV_LCD_Fill(LCD_BACKGROUND);
	for (i = 0U; i < 4U; ++i)
	{
		s_last_digits[i] = 0xFFU;
	}
	s_timer_dot_visible = 0U;
}

void OpenMV_LCD_FillRect(uint16_t x, uint16_t y,
						 uint16_t width, uint16_t height,
						 uint16_t color)
{
	uint32_t pixel_count;
	uint8_t high;
	uint8_t low;

	if ((x >= OPENMV_LCD_WIDTH) || (y >= OPENMV_LCD_HEIGHT) ||
		(width == 0U) || (height == 0U))
	{
		return;
	}
	if ((uint32_t)x + width > OPENMV_LCD_WIDTH)
	{
		width = OPENMV_LCD_WIDTH - x;
	}
	if ((uint32_t)y + height > OPENMV_LCD_HEIGHT)
	{
		height = OPENMV_LCD_HEIGHT - y;
	}

	LCD_SetWindow(x, y, (uint16_t)(x + width - 1U),
				  (uint16_t)(y + height - 1U));
	pixel_count = (uint32_t)width * height;
	high = (uint8_t)(color >> 8U);
	low = (uint8_t)color;

	LCD_DC_DATA();
	LCD_CS_LOW();
	while (pixel_count-- != 0U)
	{
		LCD_SPI_WriteByte(high);
		LCD_SPI_WriteByte(low);
	}
	LCD_CS_HIGH();
}

void OpenMV_LCD_Fill(uint16_t color)
{
	OpenMV_LCD_FillRect(0U, 0U, OPENMV_LCD_WIDTH,
						 OPENMV_LCD_HEIGHT, color);
}

static void LCD_DrawSegment(uint16_t x, uint16_t y,
						uint8_t segment, uint16_t color)
{
	switch (segment)
	{
		case 0U: OpenMV_LCD_FillRect(x + 6U,  y,       20U, 5U,  color); break;
		case 1U: OpenMV_LCD_FillRect(x + 26U, y + 5U,  5U, 24U, color); break;
		case 2U: OpenMV_LCD_FillRect(x + 26U, y + 35U, 5U, 24U, color); break;
		case 3U: OpenMV_LCD_FillRect(x + 6U,  y + 59U, 20U, 5U,  color); break;
		case 4U: OpenMV_LCD_FillRect(x + 1U,  y + 35U, 5U, 24U, color); break;
		case 5U: OpenMV_LCD_FillRect(x + 1U,  y + 5U,  5U, 24U, color); break;
		default: OpenMV_LCD_FillRect(x + 6U, y + 29U, 20U, 5U, color); break;
	}
}

static void LCD_ShowDigit(uint8_t position, uint8_t digit)
{
	static const uint8_t segment_masks[10] = {
		0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
		0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
	};
	uint8_t old_mask;
	uint8_t new_mask;
	uint8_t changed;
	uint8_t segment;
	uint16_t x;

	if ((position >= 4U) || (digit > 9U))
	{
		return;
	}
	x = LCD_DIGIT_START_X +
		(uint16_t)position * (LCD_DIGIT_WIDTH + LCD_DIGIT_GAP);
	old_mask = (s_last_digits[position] <= 9U) ?
		segment_masks[s_last_digits[position]] : 0U;
	new_mask = segment_masks[digit];
	changed = old_mask ^ new_mask;

	for (segment = 0U; segment < 7U; ++segment)
	{
		uint8_t mask = (uint8_t)(1U << segment);
		if ((changed & mask) != 0U)
		{
			LCD_DrawSegment(x, LCD_DIGIT_START_Y, segment,
				((new_mask & mask) != 0U) ?
				LCD_SEGMENT_COLOR : LCD_BACKGROUND);
		}
	}
	s_last_digits[position] = digit;
}

void OpenMV_LCD_ShowFourDigits(uint16_t value)
{
	uint8_t digits[4];

	value %= 10000U;
	digits[0] = (uint8_t)(value / 1000U);
	digits[1] = (uint8_t)((value / 100U) % 10U);
	digits[2] = (uint8_t)((value / 10U) % 10U);
	digits[3] = (uint8_t)(value % 10U);

	LCD_ShowDigit(0U, digits[0]);
	LCD_ShowDigit(1U, digits[1]);
	LCD_ShowDigit(2U, digits[2]);
	LCD_ShowDigit(3U, digits[3]);
}

void OpenMV_LCD_ShowTimer(uint16_t centiseconds)
{
	OpenMV_LCD_ShowFourDigits((uint16_t)(centiseconds % 10000U));
	if (s_timer_dot_visible == 0U)
	{
		/* Fixed decimal point: the four digits are displayed as SS.hh. */
		OpenMV_LCD_FillRect(79U, 91U, 5U, 5U, LCD_SEGMENT_COLOR);
		s_timer_dot_visible = 1U;
	}
}
