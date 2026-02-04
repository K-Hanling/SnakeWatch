#ifndef __ESP8266_GETTIME_H
#define __ESP8266_GETTIME_H
#include <stdint.h>

// NTP 协议从 1900年开始算，Unix时间戳从 1970年开始算
// 差值是 70年 = 2208988800 秒
#define NTP_TIMESTAMP_DELTA 2208988800UL

// 定义时间结构体，增加了 week
typedef struct {
    int year;
    int month;
    int day;
    int hour;
    int min;
    int sec;
    int week; // 1=周一, 2=周二 ... 7=周日
} MyTime_t;

extern MyTime_t current_time;

// 星期查表数组 (为了方便打印，0留空，下标1对应周一)
extern const char *WEEK_STR[];

typedef struct {
  uint8_t li_vn_mode;      // Leap indicator, version, mode
  uint8_t stratum;         // Stratum level
  uint8_t poll;            // Poll interval
  uint8_t precision;       // Precision
  uint32_t root_delay;     // Root delay
  uint32_t root_dispersion;// Root dispersion
  uint32_t reference_id;   // Reference ID
  uint32_t ref_ts_sec;     // Reference timestamp seconds
  uint32_t ref_ts_frac;    // Reference timestamp fraction
  uint32_t orig_ts_sec;    // Origin timestamp seconds
  uint32_t orig_ts_frac;   // Origin timestamp fraction
  uint32_t recv_ts_sec;    // Receive timestamp seconds
  uint32_t recv_ts_frac;   // Receive timestamp fraction
  uint32_t trans_ts_sec;   // Transmit timestamp seconds (我们主要用这个)
  uint32_t trans_ts_frac;  // Transmit timestamp fraction
} ntp_packet_t;


extern void ESP8266_Get_Time_HTTP(void);




#endif

