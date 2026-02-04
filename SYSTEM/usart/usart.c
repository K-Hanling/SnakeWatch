#include "stm32f4xx.h"
#include "sys.h"
#include "usart.h"
#include "esp8266.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>



volatile uint8_t  g_usart1_rx_buf[RX1_BUF_SIZE];
volatile uint32_t g_usart1_rx_cnt=0;
volatile uint32_t g_usart1_rx_end=0;

// 引用外部变量
extern SemaphoreHandle_t BinarySem_WiFiRX; // 在 esp8266.c 中定义
extern RingBuffer_t wifi_rb;               // 在 esp8266.c 中定义

// =====================================0、重定向printf输出到usart串口1 ================================================//
#pragma import(__use_no_semihosting_swi)

struct __FILE { int handle; /* Add whatever you need here */ };
FILE __stdout;
FILE __stdin;

int fputc(int ch, FILE *f) 
{
	USART_SendData(USART1,ch);
		
	//等待数据发送成功
	while(USART_GetFlagStatus(USART1,USART_FLAG_TXE)==RESET);
	USART_ClearFlag(USART1,USART_FLAG_TXE);

	return ch;
}

void _sys_exit(int return_code) {

}


// =====================================一、UART片内外设初始化函数 ================================================//
/**
  * @brief  初始化USART1外设
  * @note   GEC-M4板子：
  *				UART1_1(丝印层)->RXD(网络标号)  =短接=  USART1_TX(网络标号、芯片引脚标号)
  *				UART1_2(丝印层)->TXD(网络标号)  =短接=  USART1_RX(网络标号、芯片引脚标号)
  * @param  None 
  * @retval None
  */
void usart1_init(uint32_t baudrate)
{
		// 0、片内外设信息初始化结构体
		GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef  NVIC_InitStructure;
	
		// 1、使能USART1的硬件时钟、相应的GPIO时钟
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
	
		// 2、将GPIO引脚PA9(TX1)、PA10(RX1)连接到所需外设(USART1)的复用模式下
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9,  GPIO_AF_USART1);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);
	
    // 3. GPIO 配置 (推荐 TX 上拉，RX 浮空/上拉皆可，防误触建议 RX 也上拉)
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10; // 合并写更简洁
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; // 两个都上拉，保证空闲电平稳定
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 4. USART 配置
    USART_InitStructure.USART_BaudRate 				= baudrate;							// 波特率：函数传参过来
    USART_InitStructure.USART_WordLength 			= USART_WordLength_8b;				// 数据位：8位
    USART_InitStructure.USART_StopBits 				= USART_StopBits_1;					// 停止位：1
    USART_InitStructure.USART_Parity 				= USART_Parity_No;					// 校验位：不需要奇偶校验位
    USART_InitStructure.USART_HardwareFlowControl 	= USART_HardwareFlowControl_None;	// 硬件流：不需要硬件流
    USART_InitStructure.USART_Mode 					= USART_Mode_Rx | USART_Mode_Tx;	// 模式：既要收又要发
    USART_Init(USART1, &USART_InitStructure);											// 使用该函数，将配置的信息写入到相应的寄存器中	

    // 5. NVIC 配置 (适配 FreeRTOS)
		NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
    // 注意：优先级必须大于 FreeRTOSConfig.h 中的 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY
    // STM32F4 通常 0-4 给内核，5-15 给用户
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6; 
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    // 6. 开启中断
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

    // 7. 开启串口
    USART_Cmd(USART1, ENABLE);
}


/**
  * @brief  初始化USART3外设
  * @note   GEC-M4板子：
  *			PB10(USART3_TX)
  *			PB11(USART3_RX)
  * @param  None 
  * @retval None
  */
void usart3_init(uint32_t baudrate)
{

	
	// 0、片内外设信息初始化结构体
	GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef  NVIC_InitStructure;
	
	// 1、使能USART3的硬件时钟、相应的GPIO时钟
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
	
	// 2、将GPIO引脚PB10(TX3)、PB11(RX3)连接到所需外设(USART3)的复用模式下
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource10, GPIO_AF_USART3);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource11, GPIO_AF_USART3);
	
	// 3、配置GPIO片内外设的引脚PB10(TX3)、PB11(RX3)
	GPIO_InitStructure.GPIO_Pin 	= GPIO_Pin_10 | GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode 	= GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed 	= GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_OType 	= GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd 	= GPIO_PuPd_UP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
	
	// 4、USART3的外设信息配置
    USART_InitStructure.USART_BaudRate 				= baudrate;							// 波特率：函数传参过来
    USART_InitStructure.USART_WordLength 			= USART_WordLength_8b;				// 数据位：8位
    USART_InitStructure.USART_StopBits 				= USART_StopBits_1;					// 停止位：1
    USART_InitStructure.USART_Parity 				= USART_Parity_No;					// 校验位：不需要奇偶校验位
    USART_InitStructure.USART_HardwareFlowControl 	= USART_HardwareFlowControl_None;	// 硬件流：不需要硬件流
    USART_InitStructure.USART_Mode 					= USART_Mode_Rx | USART_Mode_Tx;	// 模式：既要收又要发
    USART_Init(USART3, &USART_InitStructure);											// 使用该函数，将配置的信息写入到相应的寄存器中			
	
	// 5、给USART3外设在NVIC上进行配置
	NVIC_InitStructure.NVIC_IRQChannel 					 = USART3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority 		 = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd 				 = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
	
	// 6、使能USART3中断
	USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
	USART_ITConfig(USART3, USART_IT_IDLE, ENABLE);
	 
	// 7、可以不用DMA(当你的CPU运算串口数据力有未殆时，可以使用DMA来负担，现在不需要)
	// DMA_Init();
	// DMA_Cmd();
	
	// 8、使能USART3外设
	USART_Cmd(USART3, ENABLE);

}



// =====================================二、UART片内外设发送数据函数 ================================================//



void usart1_send_bytes(uint8_t *buf,uint32_t len)
{
	uint8_t *p = buf;
	
	while(len--)
	{
		USART_SendData(USART1,*p);
		
		p++;
		
		//等待数据发送成功
		while(USART_GetFlagStatus(USART1,USART_FLAG_TXE)==RESET);
//		USART_ClearFlag(USART1,USART_FLAG_TXE);
	}
}





// 发送字符串函数实现
void UART3_SendStr(const char *str)
{
    while(*str)
    {
        USART_SendData(USART3, *str++);
        while(USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET);
    }
}



// =====================================三、UART片内外设接收数据函数 ================================================//

/**
  * @brief  UART1的接收数据中断服务函数(上位机->下位机)
  * @note   下位机(单片机)接收来自上位机(电脑的串口助手、手机蓝牙的APP、手机WiFi的APP)的信息，并进行处理
  * @param  None 
  * @retval None
  */
void USART1_IRQHandler(void)     
{
    uint8_t r_data = 0;
    if(USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
    {
        r_data = USART_ReceiveData(USART1);
        
        // 1. 溢出保护 
        if(g_usart1_rx_cnt < RX1_BUF_SIZE) 
        {
            g_usart1_rx_buf[g_usart1_rx_cnt] = r_data;
            
            // 2. 协议判断
            if(r_data == '#') {
                g_usart1_rx_end = 1;
                // 可以在这里加个 \0 方便 printf
                 if(g_usart1_rx_cnt < RX1_BUF_SIZE) g_usart1_rx_buf[g_usart1_rx_cnt+1] = '\0';
            }
            else {
                g_usart1_rx_cnt++;
            }
        }
        else 
        {
            // 缓冲区满了，强制复位或者覆盖最后一个字节，防止内存越界
            g_usart1_rx_cnt = 0; 
        }
        
        // 3. 绝对不要在中断里写 while 发送回显！！
        // USART_ClearITPendingBit 只有在没读 DR 时才需要，这里读了 DR 自动清除，但写上也无害
    }       
}



/**
  * @brief  UART3的接收数据中断服务函数(上位机->下位机)
  * @note   下位机(单片机)接收来自上位机(电脑的串口助手、手机蓝牙的APP、手机WiFi的APP)的信息，并进行处理
  * @param  None 
  * @retval None
  */
void USART3_IRQHandler(void)
{
    uint8_t r_data;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    volatile uint32_t temp;

    // 1. 接收非空中断 (字节流)
    if(USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        r_data = USART_ReceiveData(USART3);
        // 存入环形缓冲
        RB_Write(&wifi_rb, r_data);
    }

    // 2. 空闲中断 (帧结束)
    if(USART_GetITStatus(USART3, USART_IT_IDLE) != RESET)
    {
        // 清除 IDLE 标志 (顺序：读SR -> 读DR)
        temp = USART3->SR;
        temp = USART3->DR;
        (void)temp; // 消除未使用的警告

        // 通知任务处理
        if(BinarySem_WiFiRX != NULL)
        {
            xSemaphoreGiveFromISR(BinarySem_WiFiRX, &xHigherPriorityTaskWoken);
        }
        
        // 触发任务切换
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

// =====================================四、消息队列 ================================================//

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



