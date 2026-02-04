#ifndef __MYIIC_H
#define __MYIIC_H
#include "sys.h"

//////////////////////////////////////////////////////////////////////////////////	 
// 本程序适配 STM32F407ZET6
// 引脚定义：SCL -> PD6, SDA -> PD7
////////////////////////////////////////////////////////////////////////////////// 	  

// IO方向设置
// STM32F4 使用 MODER 寄存器控制模式 (2位控制1个引脚)
// PD7 对应 MODER 的 [15:14] 位
// 00: 输入, 01: 输出, 10: 复用, 11: 模拟

// SDA_IN: 将 MODER[15:14] 清零 (变成输入模式)
#define SDA_IN()  {GPIOD->MODER &= ~(3<<(7*2)); GPIOD->MODER |= 0<<(7*2);}	

// SDA_OUT: 将 MODER[15:14] 设为 01 (变成通用输出模式)
#define SDA_OUT() {GPIOD->MODER &= ~(3<<(7*2)); GPIOD->MODER |= 1<<(7*2);}

// IO操作函数	 
#define IIC_SCL    PDout(6) // SCL
#define IIC_SDA    PDout(7) // SDA	 
#define READ_SDA   PDin(7)  // 输入SDA 

// IIC所有操作函数
void IIC_Init(void);                // 初始化IIC的IO口				 
void IIC_Start(void);				// 发送IIC开始信号
void IIC_Stop(void);	  			// 发送IIC停止信号
void IIC_Send_Byte(u8 txd);			// IIC发送一个字节
u8 IIC_Read_Byte(unsigned char ack);// IIC读取一个字节
u8 IIC_Wait_Ack(void); 				// IIC等待ACK信号
void IIC_Ack(void);					// IIC发送ACK信号
void IIC_NAck(void);				// IIC不发送ACK信号

void IIC_Write_One_Byte(u8 daddr,u8 addr,u8 data);
void IIC_Read_One_Byte(u8 daddr,u8 addr,u8* data);

void IIC_WriteBytes(u8 WriteAddr,u8* data,u8 dataLength);
void IIC_ReadBytes(u8 deviceAddr, u8 writeAddr,u8* data,u8 dataLength);

#endif

