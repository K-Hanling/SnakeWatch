#include "esp8266.h"
#include "usart.h"      // 包含 usart3_send_bytes
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

// 引用外部定义的信号量和缓冲区
extern SemaphoreHandle_t BinarySem_WiFiRX;
extern RingBuffer_t wifi_rb;

// 内部使用的临时缓存，用于从环形队列读出一包数据进行匹配
static char esp_rx_buf[1024]; 

/**
  * @brief  发送AT指令并等待特定响应 (FreeRTOS 专用版)
  * @param  cmd: AT指令，如 "AT+RST\r\n"
  * @param  reply: 期待的响应字符串，如 "OK"
  * @param  timeout_ms: 超时时间 (毫秒)
  * @retval true: 成功, false: 失败/超时
  */
bool ESP8266_SendCmd(char *cmd, char *reply, uint32_t timeout_ms)
{
    uint16_t idx = 0;
    uint8_t byte = 0;
    char *str_ptr = NULL;
    TickType_t start_tick = xTaskGetTickCount();
    
    // 1. 发送前先清空旧的信号量 (防止之前的残留触发误判)
    xSemaphoreTake(BinarySem_WiFiRX, 0);
    
    // 2. 清空环形缓冲区 (可选，但在命令模式下清空能避免读到旧数据)
    // 注意：如果是透传模式下接收数据，则不能随意清空
    while(RB_Read(&wifi_rb, &byte));
	
		memset(esp_rx_buf, 0, sizeof(esp_rx_buf));
	
    // 3. 发送 AT 指令
    // 你的底层发送函数，注意这里不需要互斥锁，因为只有一个任务在操作WiFi
    printf("[ESP_TX]: %s", cmd); // 调试打印
    UART3_SendStr(cmd);          // 对应你原来的底层发送

    // 4. 循环等待响应 (因为可能分多次中断接收)
    while((xTaskGetTickCount() - start_tick) < pdMS_TO_TICKS(timeout_ms))
    {
        // 挂起任务等待串口 IDLE 中断唤醒
        if(xSemaphoreTake(BinarySem_WiFiRX, pdMS_TO_TICKS(100)) == pdTRUE)
        {
            // 收到数据了，从 RingBuffer 搬运到 esp_rx_buf
            while(RB_Read(&wifi_rb, &byte))
            {
                if(idx < sizeof(esp_rx_buf) - 1)
                {
                    esp_rx_buf[idx++] = byte;
                }
            }
            esp_rx_buf[idx] = '\0'; // 补结束符

            // 调试打印接收到的数据
            printf("[ESP_RX]: %s\r\n", esp_rx_buf); 

            // 检查是否包含期待的字符串
            str_ptr = strstr(esp_rx_buf, reply);
            if(str_ptr != NULL)
            {
                return true; // 找到了！
            }
        }
        // 没找到，继续循环等待剩余时间...
    }

    printf("[ESP_ERR]: Cmd Timeout!\r\n");
    return false; // 超时
}

// 彻底清空环形缓冲区和信号量
void ESP8266_Clear_Buffer(void)
{
    uint8_t temp;
    // 1. 狂读 RingBuffer，直到读空
    while(RB_Read(&wifi_rb, &temp));
    
    // 2. 也是为了清空可能已经产生的信号量
    xSemaphoreTake(BinarySem_WiFiRX, 0);
}


// ================================================
//  下面是基于 SendCmd 封装的具体功能
// ================================================

void ESP8266_Init(void)
{	
		// 初始化环形队列
    RB_Init(&wifi_rb);	

    // 稍作延时等待模块上电稳定
    vTaskDelay(pdMS_TO_TICKS(5000));
    ESP8266_Reset();
    ESP8266_SendCmd("ATE0\r\n", "OK", 1500); // 关闭回显
	
		// 确保是单连接模式 (0)，否则 CIPSTART 会报错
		ESP8266_SendCmd("AT+CIPMUX=0\r\n", "OK", 1000);
}

bool ESP8266_Reset(void)
{
    if(ESP8266_SendCmd("AT+RST\r\n", "OK", 1500))
    {
        // 复位后模块会输出乱码和 ready，需要多等一会儿
        vTaskDelay(pdMS_TO_TICKS(2000)); 
        return true;
    }
    return false;
}

// 4. 连接 WiFi
bool ESP8266_JoinAP(char *ssid, char *pswd)
{
    char cmd[100];
    
    // 退出透传，防止干扰
    UART3_SendStr("+++");
    vTaskDelay(pdMS_TO_TICKS(1500));
    
	
    // 设置模式
    ESP8266_SendCmd("AT+CWMODE=1\r\n", "OK", 1500);
    ESP8266_SendCmd("ATE0\r\n", "OK", 1500); // 关回显
    ESP8266_SendCmd("AT+RST\r\n", "OK", 1500);
    vTaskDelay(pdMS_TO_TICKS(2000)); // 等待重启

    sprintf(cmd, "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pswd);
    
    // 连接热点给 15秒 超时
    return ESP8266_SendCmd(cmd, "WIFI GOT IP", 15000);
}

bool ESP8266_ConnectServer(char *mode, char *ip, uint16_t port)
{
    char cmd_buf[128];
    // 1. 清空接收缓存 (防止旧数据干扰)
    ESP8266_Clear_Buffer();
    // 2. 拼接指令
    sprintf(cmd_buf, "AT+CIPSTART=\"%s\",\"%s\",%d\r\n", mode, ip, port);
    
    // 3. 发送指令
    UART3_SendStr(cmd_buf);
    
    // 4. 开始宽容等待 (给足 10秒，DNS解析有时候真的很慢)
    // 注意：这里不用 ESP8266_SendCmd 封装函数，因为我们要判断多种情况
    if(xSemaphoreTake(BinarySem_WiFiRX, pdMS_TO_TICKS(10000)) == pdTRUE)
    {
        // 延时一小会确保数据收全
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        // 读取数据到 buffer (假设你有把 RingBuffer 读到 esp_process_buf 的机制)
        // 这里为了演示，我简写了读取过程，你需要把 RingBuffer 里的数据读出来！
        // ---------------------------------------------------------
        char esp_process_buf[256] = {0}; 
        uint8_t byte;
        int idx=0;
        while(RB_Read(&wifi_rb, &byte) && idx < 255) {
            esp_process_buf[idx++] = byte;
        }
        // ---------------------------------------------------------
        
        printf("Connect Log: %s\r\n", esp_process_buf); // 打印出来看看到底回了啥！

        // 判定标准 A: 正常连接成功
        if(strstr(esp_process_buf, "CONNECT")) return true;
        
        // 判定标准 B: 正常连接成功 (有的固件只回 OK)
        if(strstr(esp_process_buf, "OK")) return true;
        
        // 判定标准 C: 已经是连接状态 (算成功，直接用)
        if(strstr(esp_process_buf, "ALREADY")) return true;
        
        // 判定标准 D: DNS 失败 (明确失败)
        if(strstr(esp_process_buf, "DNS FAIL")) {
            printf("Error: DNS Failed. Check Router.\r\n");
            return false;
        }
    }
    
    printf("Error: Connect Timeout or No Response.\r\n");
    return false;
}

// 进入透传模式
bool ESP8266_EnterTransMode(void)
{
    if(!ESP8266_SendCmd("AT+CIPMODE=1\r\n", "OK", 500)) return false;
    if(!ESP8266_SendCmd("AT+CIPSEND\r\n", ">", 500)) return false;
    return true;
}

// 退出透传模式 (这里有个技巧)
bool ESP8266_ExitTransMode(void)
{
    // 1. 退出透传不需要回车换行，且不能有间隔
    UART3_SendStr("+++"); 
    
    // 2. 等待至少 1 秒 (ESP8266 要求)
    vTaskDelay(pdMS_TO_TICKS(1100));
    
    // 3. 发送普通指令验证是否退出成功
    return ESP8266_SendCmd("AT\r\n", "OK", 500);
}

