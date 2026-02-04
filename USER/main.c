


#include "includes.h"
#include "snake_app.h"
#include "esp8266.h"
#include "esp8266_gettime.h"

// 定义全局信号量句柄
SemaphoreHandle_t BinarySem_WiFiRX = NULL;


/* 任务句柄 */
TaskHandle_t app_task_init_handle = NULL;
TaskHandle_t app_task_lvgl_handle = NULL;

/* 任务函数*/
static void app_task_init(void *pvParameters);  // 全局初始化
static void app_task_lvgl(void *pvParameters);	// LVGL定时调用
static void app_task_wifi(void *pvParameters);

// 主函数
int main(void)
{
	/* 设置系统中断优先级分组4 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

	/* 系统定时器中断频率为configTICK_RATE_HZ */
	SysTick_Config(SystemCoreClock / configTICK_RATE_HZ);
	
	/* 创建二值信号量 */
	BinarySem_WiFiRX = xSemaphoreCreateBinary();
	
	/* 创建app_task_init任务 */
	xTaskCreate((TaskFunction_t)app_task_init,			/* 任务入口函数 */
				(const char *)"app_task_init",			/* 任务名字 */
				(uint16_t)512,							/* 任务栈大小 */
				(void *)NULL,							/* 任务入口函数参数 */
				(UBaseType_t)5,							/* 任务的优先级 */
				(TaskHandle_t *)&app_task_init_handle); /* 任务控制块指针 */
	/* 开启任务调度 */
	vTaskStartScheduler();
}


// 全局初始化任务
static void app_task_init(void *pvParameters)
{

	usart1_init(115200);	// 串口1初始化波特率为115200bps
	usart3_init(115200);  // 串口2初始化
	
	delay_ms(1000);				// 串口延迟一会，确保芯片内部完成全部初始化,printf无乱码输出
	printf("\r\n This is LVGL test with FreeRTOS by Teacher.Wen\r\n");


	
	/* 初始化LVGL */
	lv_init();						// 初始化lvgl
	lv_port_disp_init();	// 初始化lvgl底层屏幕驱动
	lv_port_indev_init();	// lvgl输入接口初始化

	/* 初始化LVGL主页面 */
  snake_app_open();			// 初始化贪吃蛇

	tim3_init();					// 定时器3初始化

	/* 创建app_task_lvgl任务 */
	xTaskCreate((TaskFunction_t)app_task_lvgl,			/* 任务入口函数 */
				(const char *)"app_task_lvgl",			/* 任务名字 */
				(uint16_t)512,							/* 任务栈大小 */
				(void *)NULL,							/* 任务入口函数参数 */
				(UBaseType_t)7,							/* 任务的优先级 */
				(TaskHandle_t *)&app_task_lvgl_handle); /* 任务控制块指针 */
				
	xTaskCreate(app_task_wifi, "WiFi", 1024, NULL, 3, NULL);				
				

	vTaskDelete(NULL);
}


/**
 * @brief 定期检查与执行lvgl所有已注册的周期性任务
 * @param pvParameters:创建任务时传递的参数
 * @retval 无
 */
static void app_task_lvgl(void *pvParameters)
{
	for (;;)
	{

		//定期检查与执行lvgl所有已注册的周期性任务(诸如界面元素动画更新、定时数据刷新、系统状态监测等操作)
		lv_task_handler();

        //睡眠5个时钟节拍
        vTaskDelay(5);
	}
}

// WiFi 任务函数
void app_task_wifi(void *pvParameters)
{
	
		ESP8266_Init(); // 初始化ESP8266和消息队列
    // 初始化硬件
    printf("WiFi Task Started.\r\n");

	// 2. 连接 WiFi
    if(ESP8266_JoinAP("Han", "21111111"))
    {
        printf("WiFi Connected Success!\r\n");
        
        // ==================================================
        // 【关键修复】 治疗 "busy p..." 的特效药
        // ==================================================
        printf("Wait for ESP network stable...\r\n");
        vTaskDelay(pdMS_TO_TICKS(3000)); // 死等 3 秒，让 ESP 协议栈冷静一下
        
        // 3. 开始获取时间 (加个简单的重试机制)
        int retry = 3;
        while(retry--)
        {
            ESP8266_Get_Time_HTTP();
            
            // 简单判断一下是否成功 (通过判断年份是否更新)
            if(current_time.year > 2020) {
                break; // 成功了就跳出
            }
            
            printf("Retry HTTP Sync...\r\n");
            vTaskDelay(pdMS_TO_TICKS(2000)); // 失败了等 2 秒再试
        }
    }
    else
    {
        printf("WiFi Connect Failed.\r\n");
    }
		
    while(1)
    {
        vTaskDelay(1000);
    }
}















// 每隔一段时间会执行此函数功能(钩子函数)
// 滴答钩子是一种机制，允许用户在每次 FreeRTOS 的滴答中断（tick interrupt）发生时执行特定的代码
void vApplicationTickHook(void)
{
	lv_tick_inc(1); // 告诉 LVGL 已经过去了 1 毫秒
}

/*----------------------------------------------------------------------------------------*/

void vApplicationMallocFailedHook(void)
{
	/* vApplicationMallocFailedHook() will only be called if
	configUSE_MALLOC_FAILED_HOOK is set to 1 in FreeRTOSConfig.h.  It is a hook
	function that will get called if a call to pvPortMalloc() fails.
	pvPortMalloc() is called internally by the kernel whenever a task, queue,
	timer or semaphore is created.  It is also called by various parts of the
	demo application.  If heap_1.c or heap_2.c are used, then the size of the
	heap available to pvPortMalloc() is defined by configTOTAL_HEAP_SIZE in
	FreeRTOSConfig.h, and the xPortGetFreeHeapSize() API function can be used
	to query the size of free heap space that remains (although it does not
	provide information on how the remaining heap might be fragmented). */
	taskDISABLE_INTERRUPTS();
	for (;;)
		;
}
/*-----------------------------------------------------------*/

void vApplicationIdleHook(void)
{
	/* vApplicationIdleHook() will only be called if configUSE_IDLE_HOOK is set
	to 1 in FreeRTOSConfig.h.  It will be called on each iteration of the idle
	task.  It is essential that code added to this hook function never attempts
	to block in any way (for example, call xQueueReceive() with a block time
	specified, or call vTaskDelay()).  If the application makes use of the
	vTaskDelete() API function (as this demo application does) then it is also
	important that vApplicationIdleHook() is permitted to return to its calling
	function, because it is the responsibility of the idle task to clean up
	memory allocated by the kernel to any task that has since been deleted. */
}
/*-----------------------------------------------------------*/

void vApplicationStackOverflowHook(TaskHandle_t pxTask, char *pcTaskName)
{
	(void)pcTaskName;
	(void)pxTask;

	/* Run time stack overflow checking is performed if
	configCHECK_FOR_STACK_OVERFLOW is defined to 1 or 2.  This hook
	function is called if a stack overflow is detected. */
	taskDISABLE_INTERRUPTS();
	for (;;)
		;
}


