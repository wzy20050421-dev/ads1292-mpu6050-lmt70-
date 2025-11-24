#ifndef __IIC_H
#define __IIC_H
#include "sys.h" 
#include "delay.h"

// --- 引脚定义 ---
#define IIC_SCL_PIN     GPIO_Pin_8
#define IIC_SDA_PIN     GPIO_Pin_9
#define IIC_GPIO_PORT   GPIOB
#define IIC_GPIO_CLK    RCC_APB2Periph_GPIOB

// --- 宏操作 ---
#define SHT_SCL_H       GPIO_SetBits(IIC_GPIO_PORT, IIC_SCL_PIN)
#define SHT_SCL_L       GPIO_ResetBits(IIC_GPIO_PORT, IIC_SCL_PIN)
#define SHT_SDA_H       GPIO_SetBits(IIC_GPIO_PORT, IIC_SDA_PIN)
#define SHT_SDA_L       GPIO_ResetBits(IIC_GPIO_PORT, IIC_SDA_PIN)
#define IIC_READ_SDA    GPIO_ReadInputDataBit(IIC_GPIO_PORT, IIC_SDA_PIN)

// --- 函数声明 (匹配 mpu6050.c 的调用) ---
void IIC_init(void);    // 注意这里改名为 IIC_init 匹配 main.c
void IIC_start(void);
void IIC_stop(void);
void IIC_sendbyte(u8 txd);
u8 IIC_recvbyte(u8 ack);
u8 IIC_wait_ack(void);
void IIC_ack(void);
void IIC_nack(void);

#endif