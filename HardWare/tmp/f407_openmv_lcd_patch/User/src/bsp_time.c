#include "bsp_time.h"
#include "stm32f4xx.h"

static volatile uint32_t s_tick_ms;

void BSP_Time_Init(void)
{
    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        while (1) {
        }
    }
}

uint32_t BSP_Time_Millis(void)
{
    return s_tick_ms;
}

void BSP_Time_DelayMs(uint32_t ms)
{
    uint32_t start = s_tick_ms;
    while ((uint32_t)(s_tick_ms - start) < ms) {
    }
}

void BSP_Time_IncTick(void)
{
    ++s_tick_ms;
}
