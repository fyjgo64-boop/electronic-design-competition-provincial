#include "usart.h"

void uart_init(u32 bound) {
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    // 正确使能时钟（分开处理GPIO和USART）
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);          // GPIOA时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);        // USART1时钟

    // 配置PA9和PA10为USART1功能
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);     // TX- PA9
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);    // RX- PA10

    // 初始化TX引脚（PA9）
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;                  // 复用模式
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;                // 推挽输出
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;                  // 上拉
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 初始化RX引脚（PA10）
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;                  // 复用模式
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;                  // 上拉
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 配置USART1参数
    USART_InitStructure.USART_BaudRate = bound;                   // 波特率
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;  // 8位数据
    USART_InitStructure.USART_StopBits = USART_StopBits_1;       // 1停止位
    USART_InitStructure.USART_Parity = USART_Parity_No;          // 无校验
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx; // 收发模式
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; // 无流控
    USART_Init(USART1, &USART_InitStructure);

    USART_Cmd(USART1, ENABLE);                                   // 使能USART1
}

void uart1_send_char(char ch) {
    USART_SendData(USART1, (uint8_t)ch);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET); // 等待发送完成
}

void uart1_send_string(char *str) {
    if (str == NULL) return;                                      // 检查空指针
    while (*str != '\0') {
        uart1_send_char(*str++);
    }
}
