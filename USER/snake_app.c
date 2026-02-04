
#include "snake_app.h"
#include "usart.h"
#include <stdlib.h>
#include <stdio.h>

/* 全局应用指针 (仅用于 open/close 管理，内部逻辑不依赖它) */
static SnakeApp_t * p_app = NULL;

/* =========================== 私有辅助函数 =========================== */

/**
 * @brief  内部重置游戏逻辑（不死循环，不重新malloc）
 */
static void _app_reset_logic(SnakeApp_t * app)
{
    /* 1. 重置内核 */
    snake_init(&app->core, GAME_SCREEN_W, GAME_SCREEN_H, GAME_CELL_SIZE, 
               app->body_buf, app->max_len, 12345);
    
    /* 2. 重置 UI 显示（全部隐藏） */
    for (int i = 0; i < app->max_len; i++) {
        if(app->snake_node_objs[i]) {
            lv_obj_add_flag(app->snake_node_objs[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    
    /* 3. 恢复定时器 */
    if(app->game_timer) {
        lv_timer_resume(app->game_timer);
    }
}

/**
 * @brief  刷新界面
 * @param  app: 通过参数传入上下文，不使用全局变量
 */
static void _draw_game_scene(SnakeApp_t * app)
{
    uint16_t i;

    /* 1. 更新蛇身 */
    for (i = 0; i < app->max_len; i++)
    {
        if (i < app->core.len) 
        {
            lv_obj_t * node = app->snake_node_objs[i];
            
            /* 取消隐藏并设置新坐标 */
            lv_obj_clear_flag(node, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(node, 
                           app->core.body[i].x * GAME_CELL_SIZE, 
                           app->core.body[i].y * GAME_CELL_SIZE);
        }
        else 
        {
            /* 超出长度的部分隐藏 */
            lv_obj_add_flag(app->snake_node_objs[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* 2. 更新食物 */
    lv_obj_set_pos(app->food_obj, 
                   app->core.food.x * GAME_CELL_SIZE, 
                   app->core.food.y * GAME_CELL_SIZE);
}

/* =========================== 事件回调 =========================== */

/**
 * @brief  定时器回调
 * @note   从 timer->user_data 获取 app 指针
 */
static void _game_timer_cb(lv_timer_t * timer)
{
    /* 关键：获取上下文 */
    SnakeApp_t * app = (SnakeApp_t *)timer->user_data; 
    
    if (!app) return; // 安全检查

    /* 1. 逻辑步进 */
    SnakeEvent evt = snake_tick(&app->core);
    
    /* 2. 死亡判定 */
    if (evt == SNAKE_EVT_DIE_WALL || evt == SNAKE_EVT_DIE_SELF)
    {
        lv_timer_pause(timer);
        // 这里可以弹窗，为了简单我们直接重置
        printf("Dead! Score: %d\n", app->core.len);
        _app_reset_logic(app);
        _draw_game_scene(app);
        return;
    }
    
    /* 3. 刷新画面 */
    _draw_game_scene(app);
}

/**
 * @brief  点击事件回调
 * @note   从 e->user_data 获取 app 指针
 */
static void _click_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    /* 关键：获取上下文 */
    SnakeApp_t * app = (SnakeApp_t *)lv_event_get_user_data(e);

    if(code == LV_EVENT_CLICKED && app != NULL)
    {
        lv_indev_t * indev = lv_indev_get_act();
        lv_point_t p;
        lv_indev_get_point(indev, &p);

        /* 获取容器中心坐标 (更稳健的做法) */
        lv_obj_t * bg = lv_event_get_target(e);
        lv_area_t coords;
        lv_obj_get_coords(bg, &coords);
        lv_coord_t cx = coords.x1 + lv_area_get_width(&coords) / 2;
        lv_coord_t cy = coords.y1 + lv_area_get_height(&coords) / 2;

        int16_t dx = p.x - cx;
        int16_t dy = p.y - cy;

        if (abs(dx) > abs(dy)) {
            snake_set_dir(&app->core, dx > 0 ? SNAKE_RIGHT : SNAKE_LEFT);
        } else {
            snake_set_dir(&app->core, dy > 0 ? SNAKE_DOWN : SNAKE_UP);			
        }

    }
}

/* =========================== 生命周期管理 =========================== */

void snake_app_open(void)
{
    if (p_app != NULL) return; // 防止重复打开

    /* 1. 分配上下文结构体 */
    p_app = (SnakeApp_t *)malloc(sizeof(SnakeApp_t));
    if (!p_app) return;
    
    /* 2. 资源配置 */
    p_app->max_len = GAME_SNAKE_LEN; // 根据机型内存设定
    
    /* 3. 分配内核数据缓存 */
    p_app->body_buf = (SnakePoint *)malloc(sizeof(SnakePoint) * p_app->max_len);
    p_app->snake_node_objs = (lv_obj_t **)malloc(sizeof(lv_obj_t*) * p_app->max_len);
    
    if (!p_app->body_buf || !p_app->snake_node_objs) {
        // 内存不足，执行清理
        snake_app_close(); 
        return;
    }

    /* 4. 初始化 UI 容器 */
    p_app->game_bg = lv_obj_create(lv_scr_act());
    lv_obj_set_size(p_app->game_bg, GAME_SCREEN_W, GAME_SCREEN_H);
    lv_obj_set_style_bg_color(p_app->game_bg, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_pad_all(p_app->game_bg, 0, 0);
    lv_obj_set_style_border_width(p_app->game_bg, 0, 0);
    lv_obj_set_style_radius(p_app->game_bg, 0, 0);
    lv_obj_center(p_app->game_bg);
    lv_obj_clear_flag(p_app->game_bg, LV_OBJ_FLAG_SCROLLABLE);

    /* 5. 创建蛇身对象池 */
    for (int i = 0; i < p_app->max_len; i++)
    {
        p_app->snake_node_objs[i] = lv_obj_create(p_app->game_bg);
        lv_obj_set_size(p_app->snake_node_objs[i], GAME_CELL_SIZE, GAME_CELL_SIZE);
        lv_obj_set_style_radius(p_app->snake_node_objs[i], 4, 0);
        lv_obj_set_style_bg_color(p_app->snake_node_objs[i], lv_palette_main(LV_PALETTE_GREEN), 0);
        lv_obj_set_style_border_width(p_app->snake_node_objs[i], 0, 0);
        lv_obj_clear_flag(p_app->snake_node_objs[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(p_app->snake_node_objs[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* 6. 创建食物对象 */
    p_app->food_obj = lv_obj_create(p_app->game_bg);
    lv_obj_set_size(p_app->food_obj, GAME_CELL_SIZE, GAME_CELL_SIZE);
    lv_obj_set_style_radius(p_app->food_obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(p_app->food_obj, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_set_style_border_width(p_app->food_obj, 0, 0);
    lv_obj_clear_flag(p_app->food_obj, LV_OBJ_FLAG_CLICKABLE);

    /* 7. 初始化内核逻辑 (复用 reset 函数) */
    _app_reset_logic(p_app);

    /* 8. 绑定事件 (传入 p_app 指针!) */
    lv_obj_add_event_cb(p_app->game_bg, _click_event_cb, LV_EVENT_CLICKED, p_app);

    /* 9. 创建定时器 (传入 p_app 指针!) */
    p_app->game_timer = lv_timer_create(_game_timer_cb, GAME_SPEED_MS, p_app);

    /* 10. 首帧刷新 */
    _draw_game_scene(p_app);
}

void snake_app_close(void)
{
    if (p_app == NULL) return;

    /* 1. 删除定时器 */
    if (p_app->game_timer) {
        lv_timer_del(p_app->game_timer);
        p_app->game_timer = NULL;
    }

    /* 2. 删除 LVGL 对象 (删除父容器会自动递归删除蛇身和食物) */
    if (p_app->game_bg) {
        lv_obj_del(p_app->game_bg);
        p_app->game_bg = NULL;
    }

    /* 3. 释放堆内存 */
    if (p_app->body_buf) free(p_app->body_buf);
    if (p_app->snake_node_objs) free(p_app->snake_node_objs);

    /* 4. 释放结构体 */
    free(p_app);
    p_app = NULL;
}

