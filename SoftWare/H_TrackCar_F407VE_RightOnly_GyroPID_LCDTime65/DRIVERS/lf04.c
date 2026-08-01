#include "lf04.h"

/* LF04 connector order: D1(left), D2, D3, D4(right), VCC, GND */
#define LF04_D1_PIN    GPIO_Pin_6
#define LF04_D2_PIN    GPIO_Pin_7
#define LF04_D3_PIN    GPIO_Pin_8
#define LF04_D4_PIN    GPIO_Pin_9

void LF04_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = LF04_D1_PIN | LF04_D2_PIN |
                    LF04_D3_PIN | LF04_D4_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);
}

uint8_t LF04_ReadRaw(void)
{
    uint8_t raw = 0;

    if (GPIO_ReadInputDataBit(GPIOB, LF04_D1_PIN) != Bit_RESET) raw |= 0x08;
    if (GPIO_ReadInputDataBit(GPIOB, LF04_D2_PIN) != Bit_RESET) raw |= 0x04;
    if (GPIO_ReadInputDataBit(GPIOB, LF04_D3_PIN) != Bit_RESET) raw |= 0x02;
    if (GPIO_ReadInputDataBit(GPIOB, LF04_D4_PIN) != Bit_RESET) raw |= 0x01;

    return raw;
}

LF04_Data_t LF04_Read(void)
{
    LF04_Data_t data;
    int16_t sum = 0;

    data.raw = LF04_ReadRaw();
#if LF04_BLACK_IS_LOW
    data.black_bits = (uint8_t)((~data.raw) & 0x0F);
#else
    data.black_bits = (uint8_t)(data.raw & 0x0F);
#endif
    data.active_count = 0;

    /* Positive error means the line is to the left of the vehicle. */
    if ((data.black_bits & 0x08) != 0) { sum += 300; data.active_count++; }
    if ((data.black_bits & 0x04) != 0) { sum += 100; data.active_count++; }
    if ((data.black_bits & 0x02) != 0) { sum -= 100; data.active_count++; }
    if ((data.black_bits & 0x01) != 0) { sum -= 300; data.active_count++; }

    if (data.active_count != 0)
    {
        data.error = (int16_t)(sum / data.active_count);
    }
    else
    {
        data.error = 0;
    }

    return data;
}
