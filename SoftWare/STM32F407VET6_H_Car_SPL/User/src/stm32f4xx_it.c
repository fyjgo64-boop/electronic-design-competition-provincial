#include "stm32f4xx_it.h"
#include "bsp_time.h"
#include "bsp_uart.h"
#include "stm32f4xx.h"

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    while (1) {
    }
}

void MemManage_Handler(void)
{
    while (1) {
    }
}

void BusFault_Handler(void)
{
    while (1) {
    }
}

void UsageFault_Handler(void)
{
    while (1) {
    }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
    BSP_Time_IncTick();
}

void USART1_IRQHandler(void)
{
    BSP_UART_IRQHandler(USART1);
}

void USART2_IRQHandler(void)
{
    BSP_UART_IRQHandler(USART2);
}
