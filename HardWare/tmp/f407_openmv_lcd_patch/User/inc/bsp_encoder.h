#ifndef BSP_ENCODER_H
#define BSP_ENCODER_H

#include <stdint.h>

typedef enum {
    ENCODER_1 = 0,
    ENCODER_2,
    ENCODER_3,
    ENCODER_4,
    ENCODER_COUNT
} EncoderId;

void BSP_Encoder_Init(void);
int32_t BSP_Encoder_GetCount(EncoderId encoder);
int32_t BSP_Encoder_ReadDelta(EncoderId encoder);
void BSP_Encoder_Reset(EncoderId encoder);

#endif
