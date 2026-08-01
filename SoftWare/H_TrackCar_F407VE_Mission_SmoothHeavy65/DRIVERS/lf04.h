#ifndef __LF04_H
#define __LF04_H

#include "stm32f4xx.h"

/* The LF04 shown by the user outputs LOW when a detector sees the black line. */
#define LF04_BLACK_IS_LOW    1

typedef struct
{
    uint8_t raw;          /* D1..D4 packed as bits 3..0 */
    uint8_t black_bits;   /* 1 means that detector sees black */
    uint8_t active_count;
    int16_t error;        /* +300 left ... -300 right */
} LF04_Data_t;

void LF04_Init(void);
uint8_t LF04_ReadRaw(void);
LF04_Data_t LF04_Read(void);

#endif
