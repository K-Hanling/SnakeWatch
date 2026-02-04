#ifndef __USART_H__
#define __USART_H__

#include <stdint.h>

// 二、宏定义(函数、变量、常量)
#define UART2_RUN 	0					// UART2接收的数据，回发到UART2(连接蓝牙的手机)上
#define UART2_DEBUG 1					// UART2接收的数据，回发到UART1(连接a-a口线的电脑)上
#define UART3_ESP8266_RECV_MSG_DEBUG 0	// UART3接收的数据，会发到UART1(连接a-a口线的电脑)上

#define RX1_BUF_SIZE 256
#define RX2_BUF_SIZE 256
#define RX3_BUF_SIZE 256

#define TX1_BUF_SIZE 256
#define TX2_BUF_SIZE 256
#define TX3_BUF_SIZE 256

extern volatile uint8_t  g_usart1_rx_buf[RX1_BUF_SIZE];
extern volatile uint32_t g_usart1_rx_cnt;
extern volatile uint32_t g_usart1_rx_end;

extern volatile uint8_t  g_usart3_rx_buf[RX3_BUF_SIZE];
extern volatile uint32_t g_usart3_rx_cnt;
extern volatile uint32_t g_usart3_rx_end;
extern volatile uint16_t g_usart3_rx_len;

extern void usart1_init(uint32_t baud);
extern void usart3_init(uint32_t baud);

extern void usart1_send_bytes(uint8_t *buf,uint32_t len);

extern void UART3_SendStr(const char *str);
extern void usart3_send_bytes(uint8_t *buf,uint32_t len);


#define WIFI_RX_BUF_SIZE  1024  // 根据你的RAM调整，建议大一点

typedef struct {
    uint8_t  buffer[WIFI_RX_BUF_SIZE];
    volatile uint16_t head; // 写入位置
    volatile uint16_t tail; // 读取位置
} RingBuffer_t;

/* 全局变量声明 */
extern RingBuffer_t wifi_rb;

/* 函数声明 */
void RB_Init(RingBuffer_t *rb);
void RB_Write(RingBuffer_t *rb, uint8_t data);
uint8_t RB_Read(RingBuffer_t *rb, uint8_t *data);
uint16_t RB_GetCount(RingBuffer_t *rb);

#endif



