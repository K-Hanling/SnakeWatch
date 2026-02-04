#ifndef RINGBUFF_H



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