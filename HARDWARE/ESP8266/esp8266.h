#ifndef __ESP8266_H
#define __ESP8266_H

#include "stm32f4xx.h"
#include <stdbool.h>

// WiFi连接信息
#define WIFI_SSID   "Your_SSID"
#define WIFI_PSWD   "Your_Password"

// 核心控制函数
void ESP8266_Init(void);
bool ESP8266_SendCmd(char *cmd, char *reply, uint32_t timeout_ms);

// 业务功能函数
bool ESP8266_Reset(void);
bool ESP8266_JoinAP(char *ssid, char *pswd);
bool ESP8266_ConnectServer(char *mode, char *ip, uint16_t port);
bool ESP8266_EnterTransMode(void); // 进入透传
bool ESP8266_ExitTransMode(void);  // 退出透传
void ESP8266_Clear_Buffer(void);

#endif

