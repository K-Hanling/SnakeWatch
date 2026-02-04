/* ringbuffer.c 实现 (放在 usart.c 也行) */
#include "ringbuff.h"

RingBuffer_t wifi_rb;

void RB_Init(RingBuffer_t *rb) {
    rb->head = 0;
    rb->tail = 0;
}

// 写入数据（供中断调用）
void RB_Write(RingBuffer_t *rb, uint8_t data) {
    uint16_t next = (rb->head + 1) % WIFI_RX_BUF_SIZE;
    if (next != rb->tail) { // 缓冲区未满
        rb->buffer[rb->head] = data;
        rb->head = next;
    }
    // 如果满了，为了稳定性选择丢弃新数据，保证旧数据完整
}

// 读取数据（供任务调用）
// 返回 1 表示读成功，0 表示缓冲区空
uint8_t RB_Read(RingBuffer_t *rb, uint8_t *data) {
    if (rb->head == rb->tail) {
        return 0; // 空
    }
    *data = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % WIFI_RX_BUF_SIZE;
    return 1;
}

// 获取当前积压的数据量
uint16_t RB_GetCount(RingBuffer_t *rb) {
    if (rb->head >= rb->tail) return rb->head - rb->tail;
    return WIFI_RX_BUF_SIZE - (rb->tail - rb->head);
}