#include "esp8266.h"
#include "usart.h"
#include "esp8266_gettime.h"
#include <time.h>       // C标准时间库
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 引用外部变量
extern SemaphoreHandle_t BinarySem_WiFiRX;
extern RingBuffer_t wifi_rb;

// 接收缓存
static char http_rx_buf[1024]; 

// 星期查表数组 (为了方便打印，0留空，下标1对应周一)
const char *WEEK_STR[] = {
    "Error", 
    "Monday",    // 1
    "Tuesday",   // 2
    "Wednesday", // 3
    "Thursday",  // 4
    "Friday",    // 5
    "Saturday",  // 6
    "Sunday"     // 7
};

MyTime_t current_time;

/**
 * @brief  简单的 JSON 字段提取函数
 * @param  json_str: 完整的 JSON 字符串
 * @param  key: 要查找的键，例如 "\"y\":\""
 * @return 提取出的整数值
 */
int Parse_Json_Int_String(char *json_str, char *key)
{
    char *start = strstr(json_str, key);
    if (start != NULL)
    {
        // 指针移动到 key 之后
        start += strlen(key);
        // 转换为数字
        return atoi(start);
    }
    return 0;
}




/**
 * @brief  通过 HTTP API 获取时间 (含星期)
 */
void ESP8266_Get_Time_HTTP(void)
{
    uint16_t idx = 0;
    uint8_t byte = 0;
    
    printf("\r\n[HTTP] Starting Time Sync...\r\n");

    // 1. 建立 TCP 连接 (端口 80)
    if(!ESP8266_ConnectServer("TCP", "cn.apihz.cn", 80))
    {
        printf("[HTTP] Connect Server Failed!\r\n");
        return;
    }

    // 2. 构造 HTTP GET 请求包
    // 你的 API 地址
    char *req_header = 
        "GET /api/time/getapi.php?id=10012784&key=9e2f00ee049729778b7db842c52208e2&type=20 HTTP/1.1\r\n"
        "Host: cn.apihz.cn\r\n"
        "Connection: close\r\n"
        "\r\n";

    // 3. 进入透传模式
    UART3_SendStr("AT+CIPMODE=1\r\n");
    vTaskDelay(pdMS_TO_TICKS(200));
    UART3_SendStr("AT+CIPSEND\r\n");
    vTaskDelay(pdMS_TO_TICKS(200)); // 等待 >
		ESP8266_Clear_Buffer();
    // 4. 发送请求
    UART3_SendStr(req_header);
    
    // 5. 等待接收 (5秒超时)
    if(xSemaphoreTake(BinarySem_WiFiRX, pdMS_TO_TICKS(5000)) == pdTRUE)
    {

        vTaskDelay(pdMS_TO_TICKS(100)); // 稍作延时确保接收完整

        // 从 RingBuffer 读取
        memset(http_rx_buf, 0, sizeof(http_rx_buf));
        while(RB_Read(&wifi_rb, &byte))
        {
            if(idx < sizeof(http_rx_buf) - 1) http_rx_buf[idx++] = byte;
        }
        http_rx_buf[idx] = '\0';

        // 6. 解析数据
        char *json_body = strstr(http_rx_buf, "{");
        
        if(json_body != NULL && strstr(json_body, "\"code\":200"))
        {
            // 提取年月日时分秒
            current_time.year  = Parse_Json_Int_String(json_body, "\"y\":\"");
            current_time.month = Parse_Json_Int_String(json_body, "\"m\":\"");
            current_time.day   = Parse_Json_Int_String(json_body, "\"d\":\"");
            current_time.hour  = Parse_Json_Int_String(json_body, "\"h\":\"");
            current_time.min   = Parse_Json_Int_String(json_body, "\"i\":\"");
            current_time.sec   = Parse_Json_Int_String(json_body, "\"s\":\"");
            
            // 【新增】提取星期 (提取 "wenum":"2" 这一项)
            current_time.week  = Parse_Json_Int_String(json_body, "\"wenum\":\"");

            // 安全检查：防止 API 返回奇怪的数值导致数组越界
            if(current_time.week < 1 || current_time.week > 7) current_time.week = 0;

            printf("================================\r\n");
            printf("HTTP Time Sync Success!\r\n");
            printf("Date: %04d-%02d-%02d\r\n", current_time.year, current_time.month, current_time.day);
            printf("Time: %02d:%02d:%02d\r\n", current_time.hour, current_time.min, current_time.sec);
            // 打印星期
            printf("Week: %s (Raw: %d)\r\n", WEEK_STR[current_time.week], current_time.week);
            printf("================================\r\n");

            // TODO: 调用 RTC 设置函数，把 current_time.week 也传进去
            // RTC_Set(..., current_time.week);
        }
        else
        {
            printf("[HTTP] JSON Parse Failed or Code!=200\r\n");
            // 调试用：打印出来看看哪里不对
            // printf("%s\r\n", http_rx_buf);
        }
    }
    else
    {
        printf("[HTTP] Receive Timeout!\r\n");
    }

    // 7. 退出透传
    UART3_SendStr("+++");
    vTaskDelay(pdMS_TO_TICKS(1100)); 
    UART3_SendStr("AT+CIPMODE=0\r\n");
    vTaskDelay(pdMS_TO_TICKS(200)); 
    UART3_SendStr("AT+CIPCLOSE\r\n");
}


