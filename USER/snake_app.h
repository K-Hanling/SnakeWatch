#ifndef SNAKE_APP_H
#define SNAKE_APP_H

#include "lvgl.h"
#include "snake_tiny.h"

/* 游戏配置常量 */
#define GAME_SCREEN_W   320			// 像素高度
#define GAME_SCREEN_H   240			// 像素宽度
#define GAME_CELL_SIZE  20   		// 格子大小 
#define GAME_SNAKE_LEN  30			// 蛇身最大长度
#define GAME_SPEED_MS   400			// 一帧的间隔时间

/* 应用上下文结构体 (App Context) */
typedef struct {
    /* --- 内核数据 --- */
    SnakeTiny core;                   // 贪吃蛇内核实例
    SnakePoint* body_buf;             // [动态分配] 蛇身坐标缓存
    uint16_t max_len;                 // 最大允许长度
    
    /* --- UI 句柄 --- */
    lv_obj_t* game_bg;                // 游戏背景容器
    lv_obj_t** snake_node_objs;       // [动态分配] 蛇身对象指针数组 (lv_obj_t* [])
    lv_obj_t* food_obj;               // 食物对象
    
    /* --- 控制句柄 --- */
    lv_timer_t* game_timer;           // 逻辑定时器
    
} SnakeApp_t;

/* --- 对外接口 --- */
void snake_app_open(void);  // 打开应用 (分配内存)
void snake_app_close(void); // 关闭应用 (释放内存)

#endif // SNAKE_APP_H

