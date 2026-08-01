#include "stm32f4xx.h"                  // Device header
#include "stdio.h"
#ifndef __I2C_H
#define __I2C_H




void I2C1_Init(void);// I2C1³õÊ¼»¯º¯Êý
void I2C1_Start(void);
void I2C1_Stop(void);
unsigned char I2C1_SendData(uint8_t slaveAddr, uint8_t* data, uint8_t len);
unsigned char I2C1_ReceiveData(uint8_t slaveAddr, uint8_t reg,uint8_t* data, uint8_t len);

#endif
